#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "directions.h"
#include "act_move.h"
#include "affect.h"
#include "area.h"
#include "character.h"
#include "clan.h"
#include "comm.h"
#include "combat.h"
#include "const.h"
#include "db.h"
#include "game.h"
#include "handler.h"
#include "input.h"
#include "object.h"
#include "recycle.h"
#include "room.h"
#include "skills.h"
#include "string_util.h"

/* Room vnums are signed shorts. The index keeps route search linear in the room count. */
#define DIRECTION_VNUM_COUNT ((unsigned int)USHRT_MAX + 1)

static const char *const direction_names[] = {"north",
                                              "east",
                                              "south",
                                              "west",
                                              "up",
                                              "down"};

typedef struct {
    ROOM_INDEX_DATA *room;
    int previous;
    int direction;
} DIRECTION_STEP;

static bool direction_room_allowed(CHAR_DATA *ch, ROOM_INDEX_DATA *room) {
    if (!room || !room->area || room->area->under_develop || !can_see_room(ch, room) || !is_room_clan(ch, room)) {
        return false;
    }
    if (room->clan && ch->clan == room->clan &&
        (IS_SET(ch->mhs, MHS_BANISH) || (ch->pcdata && IS_SET(ch->pcdata->clan_flags, CLAN_NO_HALL)))) {
        return false;
    }
    if (!is_room_owner(ch, room) && room_is_private(ch, room)) {
        return false;
    }
    if (!IS_NPC(ch) && ch->pcdata && !IS_IMMORTAL(ch)) {
        bool own_guild = false;
        bool other_guild = false;
        for (int i = 0; i < MAX_CLASS; i++) {
            for (int j = 0; j < MAX_GUILD; j++) {
                if (class_table[i].guild[j] != room->vnum) {
                    continue;
                }
                if (i == ch->class || i == ch->pcdata->old_class) {
                    own_guild = true;
                } else {
                    other_guild = true;
                }
            }
        }
        if (other_guild && !own_guild) {
            return false;
        }
    }
    return true;
}

static bool direction_area_available(CHAR_DATA *ch, AREA_DATA *area) {
    if (area->under_develop) {
        return false;
    }
    for (int i = 0; i < MAX_KEY_HASH; i++) {
        for (ROOM_INDEX_DATA *room = room_index_hash[i]; room; room = room->next) {
            if (room->area == area && direction_room_allowed(ch, room)) {
                return true;
            }
        }
    }
    return false;
}

/* Door commands check room and carried objects before checking exits. */
static bool direction_object_conflict(CHAR_DATA *ch, ROOM_INDEX_DATA *room, char *target) {
    for (OBJ_DATA *obj = room->contents; obj; obj = obj->next_content) {
        if (obj->name && is_name(target, obj->name)) {
            return true;
        }
    }
    for (OBJ_DATA *obj = ch->carrying; obj; obj = obj->next_content) {
        if (obj->name && is_name(target, obj->name)) {
            return true;
        }
    }
    return false;
}

/* Secret doors must be addressed by keyword, not by direction. */
static bool direction_door_target(CHAR_DATA *ch, ROOM_INDEX_DATA *room, EXIT_DATA *exit, int direction, char *target,
                                  size_t size, bool *object_conflict) {
    char fallback[MAX_INPUT_LENGTH] = "";
    *object_conflict = false;
    if (!IS_SET(exit->exit_info, EX_SECRET)) {
        snprintf(fallback, sizeof(fallback), "%s", direction_names[direction]);
        if (!direction_object_conflict(ch, room, fallback)) {
            snprintf(target, size, "%s", fallback);
            return true;
        }
    }
    if (exit->keyword) {
        char word[MAX_INPUT_LENGTH];
        char *rest = exit->keyword;
        while (*rest) {
            rest = one_argument(rest, word);
            if (strlen(word) < 2) {
                continue;
            }
            bool direction_word = false;
            for (int i = 0; i < 6; i++) {
                if (str_cmp(word, direction_names[i])) {
                    direction_word = true;
                    break;
                }
            }
            if (direction_word) {
                continue;
            }
            int first_match = -1;
            for (int i = 0; i < 6; i++) {
                EXIT_DATA *other = room->exit[i];
                if (other && IS_SET(other->exit_info, EX_ISDOOR) && other->keyword && is_name(word, other->keyword)) {
                    first_match = i;
                    break;
                }
            }
            if (first_match != direction) {
                continue;
            }
            if (!direction_object_conflict(ch, room, word)) {
                snprintf(target, size, "%s", word);
                return true;
            }
            if (!*fallback) {
                snprintf(fallback, sizeof(fallback), "%s", word);
            }
        }
    }
    if (!*fallback) {
        return false;
    }
    snprintf(target, size, "%s", fallback);
    *object_conflict = true;
    return true;
}

static bool direction_edge_allowed(CHAR_DATA *ch, ROOM_INDEX_DATA *from, EXIT_DATA *exit, int direction,
                                   bool allow_requirements) {
    ROOM_INDEX_DATA *to = exit->u1.to_room;
    if (!direction_room_allowed(ch, to)) {
        return false;
    }
    bool flying = IS_AFFECTED(ch, AFF_FLYING) || IS_IMMORTAL(ch);
    if (!allow_requirements && !flying &&
        (from->sector_type == SECT_AIR || to->sector_type == SECT_AIR ||
         ((from->sector_type == SECT_WATER_NOSWIM || to->sector_type == SECT_WATER_NOSWIM) && !has_boat(ch)))) {
        return false;
    }
    if (!IS_SET(exit->exit_info, EX_CLOSED) ||
        (IS_AFFECTED(ch, AFF_PASS_DOOR) && !IS_SET(exit->exit_info, EX_NOPASS))) {
        return true;
    }
    char target[MAX_INPUT_LENGTH];
    bool object_conflict;
    if (!IS_SET(exit->exit_info, EX_ISDOOR) || !direction_door_target(ch,
                                                                      from,
                                                                      exit,
                                                                      direction,
                                                                      target,
                                                                      sizeof(target),
                                                                      &object_conflict)) {
        return false;
    }
    if (object_conflict && !allow_requirements) {
        return false;
    }
    if (!IS_SET(exit->exit_info, EX_LOCKED)) {
        return true;
    }
    if (exit->key >= 0 && has_key(ch, exit->key)) {
        return true;
    }
    if (!allow_requirements) {
        return false;
    }
    return (exit->key > 0 && get_obj_index(exit->key)) || (exit->key >= 0 && !IS_SET(exit->exit_info, EX_PICKPROOF));
}

static int direction_search(CHAR_DATA *ch, AREA_DATA *area, DIRECTION_STEP *steps, int *visited,
                            bool allow_requirements) {
    memset(visited, 0xff, DIRECTION_VNUM_COUNT * sizeof(*visited));
    int count = 1;
    steps[0] = (DIRECTION_STEP){ch->in_room, -1, -1};
    visited[(unsigned short)ch->in_room->vnum] = 0;
    for (int head = 0; head < count; head++) {
        ROOM_INDEX_DATA *room = steps[head].room;
        if (room->area == area) {
            return head;
        }
        for (int dir = 0; dir < 6; dir++) {
            EXIT_DATA *exit = room->exit[dir];
            if (!exit || !exit->u1.to_room ||
                !direction_edge_allowed(ch,
                                        room,
                                        exit,
                                        dir,
                                        allow_requirements)) {
                continue;
            }
            unsigned short vnum = (unsigned short)exit->u1.to_room->vnum;
            if (visited[vnum] >= 0) {
                continue;
            }
            visited[vnum] = count;
            steps[count++] = (DIRECTION_STEP){exit->u1.to_room, head, dir};
        }
    }
    return -1;
}

static void direction_add_action(BUFFER *route, bool *first, char *action) {
    if (!*first) {
        add_buf(route, ", ");
    }
    add_buf(route, action);
    *first = false;
}

static void direction_flush_moves(BUFFER *route, bool *first, int *direction, int *count) {
    if (*count == 0) {
        return;
    }
    char action[32];
    if (*count == 1) {
        snprintf(action, sizeof(action), "%c", direction_names[*direction][0]);
    } else {
        snprintf(action,
                 sizeof(action),
                 "%d%c",
                 *count,
                 direction_names[*direction][0]);
    }
    direction_add_action(route, first, action);
    *count = 0;
}

static void direction_add_warning(BUFFER *warnings, char *warning) {
    if (!strstr(buf_string(warnings), warning)) {
        add_buf(warnings, warning);
    }
}

static void direction_show_route(CHAR_DATA *ch, AREA_DATA *area, DIRECTION_STEP *steps, int destination,
                                 bool needs_requirements) {
    int *path = calloc(DIRECTION_VNUM_COUNT, sizeof(*path));
    if (!path) {
        send_to_char("Directions are temporarily unavailable.\n\r", ch);
        return;
    }
    int length = 0;
    for (int n = destination; steps[n].previous >= 0; n = steps[n].previous) {
        path[length++] = n;
    }
    BUFFER *warnings = new_buf();
    BUFFER *route = new_buf();
    BUFFER *output = new_buf();
    char line[MAX_STRING_LENGTH];
    bool first = true;
    int last_direction = -1;
    int count = 0;
    for (int i = length - 1; i >= 0; i--) {
        DIRECTION_STEP *step = &steps[path[i]];
        ROOM_INDEX_DATA *from = steps[step->previous].room;
        EXIT_DATA *exit = from->exit[step->direction];
        char target[MAX_INPUT_LENGTH];
        bool object_conflict;
        bool pass_door = IS_AFFECTED(ch, AFF_PASS_DOOR) && !IS_SET(exit->exit_info, EX_NOPASS);
        if (IS_SET(exit->exit_info, EX_CLOSED) && !pass_door &&
            direction_door_target(ch,
                                  from,
                                  exit,
                                  step->direction,
                                  target,
                                  sizeof(target),
                                  &object_conflict)) {
            direction_flush_moves(route, &first, &last_direction, &count);
            if (object_conflict) {
                snprintf(line, sizeof(line),
                         "Warning: an item matching '%s' may intercept door commands; put it in a container or move it "
                         "away.\n\r",
                         target);
                direction_add_warning(warnings, line);
            }
            if (IS_SET(exit->exit_info, EX_LOCKED)) {
                OBJ_INDEX_DATA *key = exit->key > 0 ? get_obj_index(exit->key) : NULL;
                if (key) {
                    if (!has_key(ch, exit->key)) {
                        snprintf(line,
                                 sizeof(line),
                                 "Warning: unlock %s requires %s, which you do not have.\n\r",
                                 target,
                                 key->short_descr);
                        direction_add_warning(warnings, line);
                    }
                    snprintf(line, sizeof(line), "unlock %s", target);
                    direction_add_action(route, &first, line);
                } else {
                    snprintf(line, sizeof(line), "Warning: %s is locked and may need to be picked.\n\r", target);
                    direction_add_warning(warnings, line);
                    snprintf(line, sizeof(line), "pick %s", target);
                    direction_add_action(route, &first, line);
                }
                if (key && !IS_SET(exit->exit_info, EX_PICKPROOF) && !has_key(ch, exit->key)) {
                    snprintf(line, sizeof(line), "Warning: you may also be able to pick %s.\n\r", target);
                    direction_add_warning(warnings, line);
                }
            }
            snprintf(line, sizeof(line), "open %s", target);
            direction_add_action(route, &first, line);
        }
        if (!IS_IMMORTAL(ch) && (from->sector_type == SECT_AIR || step->room->sector_type == SECT_AIR)) {
            direction_add_warning(warnings, "Warning: this route requires flight.\n\r");
        }
        if (!IS_IMMORTAL(ch) &&
            (from->sector_type == SECT_WATER_NOSWIM || step->room->sector_type == SECT_WATER_NOSWIM)) {
            direction_add_warning(warnings, "Warning: this route requires a boat or flight.\n\r");
        }
        if ((from->sector_type == SECT_WATER_SWIM || step->room->sector_type == SECT_WATER_SWIM) && !has_boat(ch) &&
            !IS_SET(ch->mhs, MHS_HIGHLANDER) && !is_affected(ch, gsn_water_breathing) &&
            check_immune(ch, DAM_DROWNING) != IS_IMMUNE) {
            direction_add_warning(
                warnings, "Warning: swimming can cause drowning damage; a boat or water breathing prevents it.\n\r");
        }
        if (count > 0 && last_direction != step->direction) {
            direction_flush_moves(route, &first, &last_direction, &count);
        }
        last_direction = step->direction;
        count++;
    }
    direction_flush_moves(route, &first, &last_direction, &count);
    snprintf(line, sizeof(line), "Walking directions to %s:\n\r", area->name);
    add_buf(output, line);
    if (warnings->state == BUFFER_OVERFLOW || route->state == BUFFER_OVERFLOW) {
        send_to_char("The route is too long to display. Try again from closer to the area.\n\r", ch);
    } else {
        if (*buf_string(warnings)) {
            add_buf(output, buf_string(warnings));
        } else if (needs_requirements) {
            add_buf(output, "Warning: this route may require preparation.\n\r");
        }
        add_buf(output, "\n\r");
        add_buf(output, buf_string(route));
        add_buf(output, "\n\r\n\rRoutes may change, and dangerous creatures or other obstacles may be present.\n\r");
        if (output->state == BUFFER_OVERFLOW) {
            send_to_char("The route is too long to display. Try again from closer to the area.\n\r", ch);
        } else {
            page_to_char(buf_string(output), ch);
        }
    }
    free_buf(output);
    free_buf(route);
    free_buf(warnings);
    free(path);
}

void do_directions(CHAR_DATA *ch, char *argument) {
    while (isspace((unsigned char)*argument)) {
        argument++;
    }
    char query[MAX_INPUT_LENGTH];
    snprintf(query, sizeof(query), "%s", argument);
    size_t length = strlen(query);
    while (length > 0 && isspace((unsigned char)query[length - 1])) {
        query[--length] = '\0';
    }
    argument = query;
    if (!*argument) {
        send_to_char("Directions to which area?\n\r", ch);
        return;
    }
    AREA_DATA *match = NULL;
    int matches = 0;
    for (AREA_DATA *area = area_first; area; area = area->next) {
        if (area->name && str_cmp(argument, area->name) && direction_area_available(ch, area)) {
            match = area;
            matches = 1;
            break;
        }
    }
    if (!match) {
        for (AREA_DATA *area = area_first; area; area = area->next) {
            if (area->name && str_infix(argument, area->name) && direction_area_available(ch, area)) {
                match = area;
                matches++;
            }
        }
    }
    if (!matches) {
        send_to_char("No available area matches that name.\n\r", ch);
        return;
    }
    if (matches > 1) {
        BUFFER *output = new_buf();
        add_buf(output, "Several areas match; please enter a more specific name:\n\r");
        for (AREA_DATA *area = area_first; area; area = area->next) {
            if (area->name && str_infix(argument, area->name) && direction_area_available(ch, area)) {
                char line[MAX_STRING_LENGTH];
                snprintf(line, sizeof(line), "  %s\n\r", area->name);
                add_buf(output, line);
            }
        }
        if (output->state == BUFFER_OVERFLOW) {
            send_to_char("Too many areas match; please enter a more specific name.\n\r", ch);
        } else {
            page_to_char(buf_string(output), ch);
        }
        free_buf(output);
        return;
    }
    if (ch->in_room->area == match) {
        send_to_char("You are already in that area.\n\r", ch);
        return;
    }
    DIRECTION_STEP *steps = calloc(DIRECTION_VNUM_COUNT, sizeof(*steps));
    int *visited = malloc(DIRECTION_VNUM_COUNT * sizeof(*visited));
    if (!steps || !visited) {
        free(steps);
        free(visited);
        send_to_char("Directions are temporarily unavailable.\n\r", ch);
        return;
    }
    int result = direction_search(ch,
                                  match,
                                  steps,
                                  visited,
                                  false);
    bool needs_requirements = result < 0;
    if (needs_requirements) {
        result = direction_search(ch,
                                  match,
                                  steps,
                                  visited,
                                  true);
    }
    if (result < 0) {
        send_to_char("No walking route to that area is currently known.\n\r", ch);
    } else {
        direction_show_route(ch,
                             match,
                             steps,
                             result,
                             needs_requirements);
    }
    free(steps);
    free(visited);
}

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
#include "const.h"
#include "db.h"
#include "game.h"
#include "handler.h"
#include "input.h"
#include "object.h"
#include "recycle.h"
#include "room.h"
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

/* Secret doors must be addressed by keyword, not by direction. */
static bool direction_door_target(ROOM_INDEX_DATA *room, EXIT_DATA *exit, int direction, char *target, size_t size) {
    if (!IS_SET(exit->exit_info, EX_SECRET)) {
        snprintf(target, size, "%s", direction_names[direction]);
        return true;
    }
    if (!exit->keyword || !*exit->keyword) {
        return false;
    }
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
        if (first_match == direction) {
            snprintf(target, size, "%s", word);
            return true;
        }
    }
    return false;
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
    if (!IS_SET(exit->exit_info, EX_ISDOOR) || !direction_door_target(from,
                                                                      exit,
                                                                      direction,
                                                                      target,
                                                                      sizeof(target))) {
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
    BUFFER *output = new_buf();
    char line[MAX_STRING_LENGTH];
    snprintf(line, sizeof(line), "Walking directions to %s:\n\r", area->name);
    add_buf(output, line);
    if (needs_requirements) {
        add_buf(output, "This route needs additional equipment or a way to pass a locked door.\n\r");
    }
    for (int i = length - 1; i >= 0; i--) {
        DIRECTION_STEP *step = &steps[path[i]];
        ROOM_INDEX_DATA *from = steps[step->previous].room;
        EXIT_DATA *exit = from->exit[step->direction];
        char target[MAX_INPUT_LENGTH];
        bool pass_door = IS_AFFECTED(ch, AFF_PASS_DOOR) && !IS_SET(exit->exit_info, EX_NOPASS);
        if (IS_SET(exit->exit_info, EX_CLOSED) && !pass_door &&
            direction_door_target(from,
                                  exit,
                                  step->direction,
                                  target,
                                  sizeof(target))) {
            if (IS_SET(exit->exit_info, EX_LOCKED)) {
                OBJ_INDEX_DATA *key = exit->key > 0 ? get_obj_index(exit->key) : NULL;
                if (key) {
                    snprintf(line,
                             sizeof(line),
                             "  Unlock %s (requires %s)%s.\n\r",
                             target,
                             key->short_descr,
                             has_key(ch, exit->key) ? "" : "; you do not have the key");
                } else {
                    snprintf(line, sizeof(line), "  The %s is locked; it may need to be picked.\n\r", target);
                }
                add_buf(output, line);
                if (!IS_SET(exit->exit_info, EX_PICKPROOF) && exit->key >= 0 && !has_key(ch, exit->key)) {
                    snprintf(line, sizeof(line), "  You may also be able to pick %s.\n\r", target);
                    add_buf(output, line);
                }
            }
            snprintf(line, sizeof(line), "  Open %s.\n\r", target);
            add_buf(output, line);
        }
        if (!IS_AFFECTED(ch, AFF_FLYING) && !IS_IMMORTAL(ch) &&
            (from->sector_type == SECT_AIR || step->room->sector_type == SECT_AIR)) {
            add_buf(output, "  This part of the route requires flight.\n\r");
        } else if (!IS_AFFECTED(ch, AFF_FLYING) &&
                   (from->sector_type == SECT_WATER_NOSWIM || step->room->sector_type == SECT_WATER_NOSWIM) &&
                   !has_boat(ch)) {
            add_buf(output, "  This part of the route requires a boat or flight.\n\r");
        }
        snprintf(line, sizeof(line), "  %s\n\r", direction_names[step->direction]);
        add_buf(output, line);
    }
    add_buf(output, "Routes may change, and dangerous creatures or other obstacles may be present.\n\r");
    if (output->state == BUFFER_OVERFLOW) {
        send_to_char("The route is too long to display. Try again from closer to the area.\n\r", ch);
    } else {
        page_to_char(buf_string(output), ch);
    }
    free_buf(output);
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

#include "../src/affect.h"
#include "../src/area.h"
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/db.h"
#include "../src/directions.h"
#include "../src/interp.h"
#include "../src/object.h"
#include "../src/room.h"
#include "../src/skills.h"

static bool directions_case(int mode) {
    AREA_DATA start = {.name = "Starting Land"};
    AREA_DATA target = {.name = "Cuthbert's Fief"};
    AREA_DATA another = {.name = "Cuthbert's Tower"};
    ROOM_INDEX_DATA rooms[4] = {0};
    EXIT_DATA exits[4] = {0};
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA descriptor = {0};
    OBJ_INDEX_DATA key = {0};
    OBJ_DATA item = {0};
    AFFECT_DATA water_breathing = {0};
    char output[8192] = {0};
    ROOM_INDEX_DATA *old_hash[MAX_KEY_HASH];
    AREA_DATA *old_areas = area_first;
    OBJ_INDEX_DATA *old_key = obj_index_hash[5];
    memcpy(old_hash, room_index_hash, sizeof(old_hash));
    memset(room_index_hash, 0, sizeof(old_hash));
    start.next = &target;
    target.next = mode == 3 ? &another : NULL;
    area_first = &start;
    for (int i = 0; i < 4; i++) {
        rooms[i].vnum = 101 + i;
        rooms[i].name = "Test room";
        rooms[i].area = i < 2 ? &start : &target;
        room_index_hash[rooms[i].vnum % MAX_KEY_HASH] = &rooms[i];
    }
    if (mode == 3) {
        rooms[3].area = &another;
    }
    exits[0].u1.to_room = &rooms[1];
    exits[1].u1.to_room = &rooms[2];
    exits[2].u1.to_room = &rooms[3];
    rooms[0].exit[DIR_NORTH] = &exits[0];
    rooms[1].exit[DIR_EAST] = &exits[1];
    rooms[0].exit[DIR_WEST] = &exits[2];
    if (mode == 1) {
        rooms[0].exit[DIR_WEST] = NULL;
        exits[1].exit_info = EX_ISDOOR | EX_CLOSED | EX_LOCKED | EX_SECRET;
        exits[1].keyword = "rock";
        exits[1].key = 5;
        key.vnum = 5;
        key.short_descr = "a brass key";
        obj_index_hash[5] = &key;
    } else if (mode == 2) {
        rooms[0].exit[DIR_WEST] = NULL;
        rooms[1].exit[DIR_EAST] = NULL;
    } else if (mode == 4) {
        rooms[0].exit[DIR_WEST] = NULL;
        rooms[2].sector_type = SECT_WATER_NOSWIM;
    } else if (mode == 5) {
        rooms[0].exit[DIR_WEST] = NULL;
        rooms[2].room_flags = ROOM_GODS_ONLY;
        rooms[3].room_flags = ROOM_GODS_ONLY;
    } else if (mode == 7) {
        rooms[0].exit[DIR_WEST] = NULL;
        exits[1].exit_info = EX_ISDOOR | EX_CLOSED | EX_SECRET;
        exits[1].keyword = "rock hatch";
        exits[3].exit_info = EX_ISDOOR;
        exits[3].keyword = "rock";
        exits[3].u1.to_room = &rooms[0];
        rooms[1].exit[DIR_NORTH] = &exits[3];
    } else if (mode >= 9 && mode <= 11) {
        rooms[0].exit[DIR_WEST] = NULL;
        exits[1].exit_info = EX_ISDOOR | EX_CLOSED | EX_SECRET;
        exits[1].keyword = mode == 9 ? "rock hatch" : "rock";
        item.name = "rock pebble";
        if (mode == 11) {
            rooms[1].contents = &item;
        }
    } else if (mode >= 12 && mode <= 17) {
        rooms[0].exit[DIR_WEST] = NULL;
        rooms[2].sector_type = (mode == 13 || mode == 14) ? SECT_AIR : SECT_WATER_SWIM;
    } else if (mode == 18) {
        rooms[0].exit[DIR_WEST] = NULL;
        exits[1].exit_info = EX_ISDOOR | EX_CLOSED;
        exits[1].keyword = "gate";
        item.name = "east token";
    } else if (mode == 6) {
        exits[2].exit_info = EX_ISDOOR | EX_CLOSED | EX_LOCKED;
        exits[2].key = 5;
        key.vnum = 5;
        key.short_descr = "a brass key";
        obj_index_hash[5] = &key;
    }
    ch.name = "Test";
    ch.pcdata = &pc;
    ch.desc = &descriptor;
    ch.in_room = &rooms[0];
    ch.class = class_lookup("warrior");
    ch.level = 40;
    if (mode == 9 || mode == 10 || mode == 18) {
        ch.carrying = &item;
    } else if (mode == 14 || mode == 15) {
        ch.affected_by = AFF_FLYING;
    } else if (mode == 16) {
        item.item_type = ITEM_BOAT;
        item.name = "boat";
        ch.carrying = &item;
    } else if (mode == 17) {
        water_breathing.type = gsn_water_breathing;
        ch.affected = &water_breathing;
    }
    descriptor.character = &ch;
    descriptor.outbuf = output;
    descriptor.outsize = sizeof(output);
    if (mode == 8) {
        ch.position = POS_STANDING;
        char command[] = "directions Cuth";
        interpret(&ch, command);
    } else {
        do_directions(&ch, "Cuth");
    }
    bool result;
    switch (mode) {
    case 0:
        result = strstr(output, "\n\r\n\rw\n\r") != NULL;
        break;
    case 1:
        result = strstr(output, "unlock rock requires a brass key, which you do not have") &&
                 strstr(output, "n, unlock rock, open rock, e");
        break;
    case 2:
        result = strstr(output, "No walking route") != NULL;
        break;
    case 3:
        result = strstr(output, "Several areas match") && strstr(output, "Cuthbert's Fief") &&
                 strstr(output, "Cuthbert's Tower");
        break;
    case 4:
        result = strstr(output, "requires a boat or flight") != NULL;
        break;
    case 5:
        result = strstr(output, "No available area") != NULL;
        break;
    case 6:
        result = strstr(output, "\n\r\n\rn, e\n\r") != NULL;
        break;
    case 7:
        result = strstr(output, "open hatch") != NULL;
        break;
    case 8:
        result = strstr(output, "Walking directions to Cuthbert's Fief") != NULL;
        break;
    case 9:
        result = strstr(output, "open hatch") && !strstr(output, "may intercept");
        break;
    case 10:
    case 11:
        result = strstr(output, "item matching 'rock' may intercept door commands") != NULL;
        break;
    case 12:
    case 15:
        result = strstr(output, "swimming can cause drowning damage") != NULL;
        break;
    case 13:
    case 14:
        result = strstr(output, "this route requires flight") != NULL;
        break;
    case 16:
    case 17:
        result = strstr(output, "swimming can cause drowning damage") == NULL;
        break;
    default:
        result = strstr(output, "open gate") != NULL;
        break;
    }
    area_first = old_areas;
    obj_index_hash[5] = old_key;
    memcpy(room_index_hash, old_hash, sizeof(old_hash));
    return result;
}

static bool compact_directions_case(int mode) {
    AREA_DATA start = {.name = "Starting Land"};
    AREA_DATA target = {.name = "Cuthbert's Fief"};
    ROOM_INDEX_DATA rooms[7] = {0};
    EXIT_DATA exits[6] = {0};
    const int mixed_directions[] = {DIR_EAST,
                                    DIR_EAST,
                                    DIR_NORTH,
                                    DIR_NORTH,
                                    DIR_NORTH,
                                    DIR_WEST};
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA descriptor = {0};
    char output[8192] = {0};
    ROOM_INDEX_DATA *old_hash[MAX_KEY_HASH];
    AREA_DATA *old_areas = area_first;
    memcpy(old_hash, room_index_hash, sizeof(old_hash));
    memset(room_index_hash, 0, sizeof(old_hash));
    start.next = &target;
    area_first = &start;
    for (int i = 0; i < 7; i++) {
        rooms[i].vnum = 201 + i;
        rooms[i].name = "Test room";
        rooms[i].area = i == 6 ? &target : &start;
        if (mode == 2 && i > 0) {
            rooms[i].sector_type = SECT_WATER_NOSWIM;
        }
        room_index_hash[rooms[i].vnum % MAX_KEY_HASH] = &rooms[i];
        if (i < 6) {
            exits[i].u1.to_room = &rooms[i + 1];
            rooms[i].exit[mode == 3 ? mixed_directions[i] : DIR_EAST] = &exits[i];
        }
    }
    if (mode == 1 || mode == 4) {
        exits[2].exit_info = EX_ISDOOR | EX_CLOSED;
        if (mode == 4) {
            SET_BIT(exits[2].exit_info, EX_LOCKED);
        }
    }
    ch.name = "Test";
    ch.pcdata = &pc;
    ch.desc = &descriptor;
    ch.in_room = &rooms[0];
    ch.class = class_lookup("warrior");
    ch.level = 40;
    descriptor.character = &ch;
    descriptor.outbuf = output;
    descriptor.outsize = sizeof(output);
    do_directions(&ch, "Cuth");
    bool result;
    if (mode == 0) {
        result = strstr(output, "\n\r\n\r6e\n\r") != NULL;
    } else if (mode == 1) {
        result = strstr(output, "\n\r\n\r2e, open east, 4e\n\r") != NULL;
    } else if (mode == 2) {
        const char *warning = "Warning: this route requires a boat or flight.";
        char *first_warning = strstr(output, warning);
        result = first_warning && !strstr(first_warning + strlen(warning), warning) &&
                 strstr(first_warning, "\n\r\n\r6e\n\r");
    } else if (mode == 3) {
        result = strstr(output, "\n\r\n\r2e, 3n, w\n\r") != NULL;
    } else {
        result = strstr(output, "east is locked and may need to be picked") &&
                 strstr(output, "2e, pick east, open east, 4e") && !strstr(output, "you may also be able to pick");
    }
    area_first = old_areas;
    memcpy(room_index_hash, old_hash, sizeof(old_hash));
    return result;
}

static void run_directions_tests(void) {
    ok(directions_case(0), "directions finds the nearest room in a partially matched area");
    ok(directions_case(1), "directions identifies a locked secret door and its required key");
    ok(directions_case(2), "directions reports an unreachable area");
    ok(directions_case(3), "directions lists ambiguous area names");
    ok(directions_case(4), "directions warns when a route requires a boat or flight");
    ok(directions_case(5), "directions does not reveal areas restricted to immortals");
    ok(directions_case(6), "directions prefers an open route over a shorter locked route");
    ok(directions_case(7), "directions chooses an unambiguous secret-door keyword");
    ok(directions_case(8), "the directions command is available through the command interpreter");
    ok(directions_case(9), "directions chooses a secret-door keyword that avoids a carried item");
    ok(directions_case(10), "directions warns when a carried item intercepts the only secret-door keyword");
    ok(directions_case(11), "directions warns when a room item intercepts the only secret-door keyword");
    ok(directions_case(12), "directions warns about drowning in swimmable water");
    ok(directions_case(13), "directions identifies air routes that require flight");
    ok(directions_case(14), "directions identifies flight requirements while the player is already flying");
    ok(directions_case(15), "directions warns that flying does not prevent swimming damage");
    ok(directions_case(16), "directions does not warn about drowning when carrying a boat");
    ok(directions_case(17), "directions does not warn about drowning with water breathing");
    ok(directions_case(18), "directions avoids an item that conflicts with a normal door direction");
    ok(compact_directions_case(0), "directions compresses consecutive moves");
    ok(compact_directions_case(1), "door commands split direction runs in the right order");
    ok(compact_directions_case(2), "repeated terrain requirements appear once above the route");
    ok(compact_directions_case(3), "directions compresses mixed runs in the correct order");
    ok(compact_directions_case(4), "unknown keys produce a single pick warning and an ordered pick command");
}

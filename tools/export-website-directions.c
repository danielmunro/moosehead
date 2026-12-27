#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <jansson.h>
#include "types.h"
#include "area.h"
#include "character.h"
#include "comm.h"
#include "const.h"
#include "db.h"
#include "directions.h"
#include "lookup.h"
#include "room.h"

int main(void) {
    current_time = time(NULL);
    boot_db();
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA desc = {0};
    char output[32000] = {0};
    ch.name = "Traveler";
    ch.level = 51;
    ch.class = class_lookup("warrior");
    ch.race = race_lookup("human");
    ch.pcdata = &pc;
    ch.desc = &desc;
    ch.in_room = get_room_index(ROOM_VNUM_TEMPLE);
    desc.character = &ch;
    desc.outbuf = output;
    desc.outsize = sizeof(output);
    desc.fcommand = true;
    if (!ch.in_room) {
        fprintf(stderr, "Recall room not found\n");
        return 1;
    }
    json_t *areas = json_array();
    for (AREA_DATA *a = area_first; a; a = a->next) {
        if (!a->name || a->under_develop) {
            continue;
        }
        output[0] = '\0';
        desc.outtop = 0;
        do_directions(&ch, a->name);
        if (strstr(output, "No available area matches")) {
            continue;
        }
        json_t *entry = json_object();
        if (!json_object_set_new(entry, "name", json_string(a->name)) &&
            !json_object_set_new(entry, "directions", json_string(output)) &&
            !json_object_set_new(entry, "credits", json_string(a->credits ? a->credits : ""))) {
            json_array_append_new(areas, entry);
        } else {
            fprintf(stderr, "Invalid area text: %s\n", a->name);
            json_decref(entry);
            json_decref(areas);
            return 1;
        }
    }
    int result = json_dump_file(areas, "/out/routes.json", JSON_INDENT(2) | JSON_ENSURE_ASCII);
    json_decref(areas);
    return result != 0;
}

#include "../src/character.h"
#include "../src/comm.h"
#include "../src/handler.h"
#include "../src/object.h"
#include "../src/recycle.h"
#include "../src/room.h"
#include "../src/string_util.h"

bool check_reconnect(DESCRIPTOR_DATA *d, char *name, bool fConn);

static bool reconnect_light_case(bool check_visibility) {
    CHAR_DATA player = {0};
    PC_DATA pc = {0};
    ROOM_INDEX_DATA room = {0};
    OBJ_DATA light = {0};
    DESCRIPTOR_DATA descriptor = {0};
    char output[4096] = {0};
    CHAR_DATA *old_char_list = char_list;
    DESCRIPTOR_DATA *old_descriptors = descriptor_list;

    player.name = "Reconnectfixture";
    player.pcdata = &pc;
    player.in_room = &room;
    player.carrying = &light;
    player.position = POS_STANDING;
    room.people = &player;
    room.room_flags = ROOM_DARK;
    room.light = 1;
    light.item_type = ITEM_LIGHT;
    light.wear_loc = WEAR_LIGHT;
    light.value[2] = 10;
    descriptor.host = "localhost";
    descriptor.outbuf = output;
    descriptor.outsize = sizeof(output);
    descriptor.character = new_char();
    descriptor.character->pcdata = new_pcdata();
    descriptor.character->name = str_dup(player.name);
    char_list = &player;
    descriptor_list = NULL;

    bool connected = check_reconnect(&descriptor, player.name, true);
    bool result = connected && (check_visibility ? !room_is_dark(&room) : room.light == 1);
    char_list = old_char_list;
    descriptor_list = old_descriptors;
    return result;
}

static void run_reconnect_tests(void) {
    ok(reconnect_light_case(false), "reconnecting preserves the room's equipped-light count");
    ok(reconnect_light_case(true), "a dark room remains illuminated when its light bearer reconnects");
}

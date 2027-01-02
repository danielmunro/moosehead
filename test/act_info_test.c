#include "../src/character.h"
#include "../src/comm.h"
#include "../src/interp.h"

static bool currency_display_case(int mode) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA descriptor = {0};
    char output[8192] = {0};
    ch.name = "Test";
    ch.pcdata = &pc;
    ch.desc = &descriptor;
    ch.race = race_lookup("human");
    ch.class = class_lookup("warrior");
    ch.level = 40;
    ch.gold = 383;
    ch.silver = 12;
    pc.surname = "";
    pc.bank_eggs = mode == 3 ? 0 : 1;
    pc.bank_shards = mode == 3 ? 2 : 0;
    descriptor.character = &ch;
    descriptor.outbuf = output;
    descriptor.outsize = sizeof(output);
    if (mode == 2) {
        do_worth(&ch, "");
        return strstr(output, "carrying 383 gold and 12 silver") != NULL;
    }
    do_score(&ch, "");
    if (mode == 0) {
        return strstr(output, "carrying 383 gold, 12 silver") != NULL;
    }
    if (mode == 3) {
        return strstr(output, "2 shards") != NULL;
    }
    return strstr(output, "You have 0 exp and are carrying 383 gold, 12 silver.\n\r"
                          "In the bank: 0 gold, 0 silver, 1 egg") != NULL;
}

static bool score_birthsign_case(int sign, const char *expected) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA descriptor = {0};
    char output[8192] = {0};
    ch.name = "Test";
    ch.pcdata = &pc;
    ch.desc = &descriptor;
    ch.race = race_lookup("human");
    ch.class = class_lookup("warrior");
    ch.level = 40;
    pc.surname = "";
    pc.birthsign = sign;
    descriptor.character = &ch;
    descriptor.outbuf = output;
    descriptor.outsize = sizeof(output);
    do_score(&ch, "");
    return strstr(output, expected) != NULL;
}

static void run_act_info_tests(void) {
    ok(score_birthsign_case(BIRTHSIGN_DRAGON, "Birthsign: the Dragon\n\r"), "score shows the chosen birthsign");
    ok(score_birthsign_case(BIRTHSIGN_NONE, "Birthsign: none\n\r"), "score shows when no birthsign is chosen");
    ok(score_birthsign_case(BIRTHSIGN_COUNT + 1, "Birthsign: none\n\r"), "score handles an invalid birthsign safely");
    ok(currency_display_case(0), "score labels carried gold and silver");
    ok(currency_display_case(1), "score shows the bank balance after carried currency");
    ok(currency_display_case(2), "worth labels carried gold and silver");
    ok(currency_display_case(3), "score shows a shard-only bank balance");
}

#include <limits.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../src/area.h"
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/game.h"
#include "../src/handler.h"
#include "../src/recycle.h"
#include "../src/remort.h"
#include "../src/room.h"
#include "../src/skills.h"
#include "../src/string_util.h"

void do_level(CHAR_DATA *ch, char *argument);

static bool remort_xp_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        CHAR_DATA *ch = new_char();
        ch->pcdata = new_pcdata();
        ch->name = str_dup("Remorttest");
        ch->race = race_lookup(mode == 5 ? "dwarf" : "human");
        ch->class = class_lookup("warrior");
        ch->pcdata->points = mode == 5 ? 80 : 40;
        ch->level = LEVEL_HERO;
        ch->position = POS_STANDING;
        AREA_DATA area = {0};
        ROOM_INDEX_DATA room = {0};
        room.area = &area;
        ch->in_room = &room;
        room.people = ch;
        char_list = ch;
        int rate = exp_per_level(ch, ch->pcdata->points);
        int initial = mode == 0   ? LEVEL_HERO * rate
                      : mode == 1 ? (LEVEL_HERO + 26) * rate
                      : mode == 2 ? LEVEL_HERO * rate + rate / 2
                      : mode == 3 ? LEVEL_HERO * rate - 1
                      : mode == 4 ? INT_MAX
                                  : (LEVEL_HERO + 26) * rate;
        int expected = mode == 0   ? 25 * rate
                       : mode == 1 ? 51 * rate
                       : mode == 2 ? 25 * rate + rate / 2
                       : mode == 3 ? 25 * rate
                       : mode == 4 ? INT_MAX - 26 * rate
                                   : 51 * rate;
        ch->exp = initial;
        bank_save_test_active = true;
        bank_save_test_success = true;
        bank_save_test_calls = 0;
        char choice[] = "garou";
        do_remort(ch, choice);
        bool success = bank_save_test_calls == 1 && bank_save_test_candidate.level == 25 &&
                       bank_save_test_candidate.exp == expected;
        if (success && mode == 6) {
            CHAR_DATA *returned = new_char();
            returned->pcdata = new_pcdata();
            returned->name = str_dup("Remorttest");
            returned->race = race_lookup("human");
            returned->class = class_lookup("warrior");
            returned->pcdata->points = 40;
            returned->level = bank_save_test_candidate.level;
            returned->exp = bank_save_test_candidate.exp;
            returned->act = bank_save_test_candidate.act;
            for (int i = 0; i < MAX_STATS; i++) {
                returned->perm_stat[i] = 10;
            }
            for (int i = 0; i < 26; i++) {
                do_level(returned, "");
            }
            success = returned->level == LEVEL_HERO && returned->exp == expected;
        }
        _exit(success ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void run_remort_tests(void) {
    ok(remort_xp_case(0), "remort retains the usual level 25 XP threshold");
    ok(remort_xp_case(1), "remort preserves enough excess XP to reach level 51 again");
    ok(remort_xp_case(2), "remort preserves partial-level excess XP");
    ok(remort_xp_case(3), "remort retains the level 25 XP minimum");
    ok(remort_xp_case(4), "remort preserves excess XP without overflowing");
    ok(remort_xp_case(5), "remort preserves excess using the character's XP rate");
    ok(remort_xp_case(6), "preserved remort XP can be spent to reach level 51");
}

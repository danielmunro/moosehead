#include "../src/birthsign.h"
#include "../src/const.h"
#include "../src/character.h"
#include "../src/handler.h"
#include "../src/magic.h"
#include "../src/skills.h"
#include "../src/recycle.h"
#include "../src/room.h"

bool cast_spell(CHAR_DATA *ch, char *argument, bool fChant, bool fFocus);

void test_skill_level_only_reclass_has_skill() {
    // given
    CHAR_DATA ch;

    // when
    ch.race = race_lookup("human");
    ch.class = class_lookup("samurai");
    int sn = skill_lookup("chee");

    // then - the skill level should be determined by the primary class
    ok(skill_table[sn].skill_level[ch.class] == skill_level(&ch, sn));
}

static int focused_cast_preserves_high_level_case(void) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        ROOM_INDEX_DATA room = {0};
        CHAR_DATA *ch = new_char();
        ch->pcdata = new_pcdata();
        ch->name = str_dup("Focuscaster");
        ch->race = race_lookup("elf");
        ch->class = class_lookup("mage");
        ch->pcdata->old_class = ch->class;
        ch->level = 60;
        ch->position = POS_STANDING;
        ch->hit = ch->max_hit = 1000;
        ch->mana = ch->max_mana = 1000;
        ch->in_room = &room;
        room.people = ch;
        int armor = skill_lookup("armor");
        gsn_focus = skill_lookup("focus");
        ch->pcdata->learned[armor] = 100;
        ch->pcdata->learned[gsn_focus] = 100;
        int normal_level = compute_casting_level(ch, armor);
        char argument[] = "armor";
        bool cast = cast_spell(ch, argument, false, true);
        AFFECT_DATA *affect = ch->affected;
        _exit(cast && normal_level > 53 && affect && affect->type == armor && affect->level == normal_level &&
                      ch->hit == 1000
                  ? 0
                  : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void test_old_forces_casting_level(void) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->race = race_lookup("elf");
    ch->class = class_lookup("druid");
    ch->pcdata->old_class = class_lookup("mage");
    ch->level = 51;
    ch->mana = 1600;
    int sn = skill_lookup("armor");
    int base = compute_casting_level(ch, sn);
    ch->pcdata->birthsign = BIRTHSIGN_OLD_FORCES;
    ok(compute_casting_level(ch, sn) == base + 1, "Old Forces grants one casting level after the curve");
    free_char(ch);
}

void run_skills_tests() {
    diag("Running skills test");

    test_skill_level_only_reclass_has_skill();
    test_old_forces_casting_level();
    ok(focused_cast_preserves_high_level_case() == 0, "focus preserves casting level above the cap without HP cost");

    diag("Finished skills test");
}

#include "../src/const.h"
#include "../src/handler.h"
#include "../src/magic.h"
#include "../src/skills.h"

void test_skill_level_only_reclass_has_skill() {
    // given
    CHAR_DATA ch = {0};
    PC_DATA pcdata = {0};
    ch.pcdata = &pcdata;

    // when
    ch.race = race_lookup("human");
    ch.class = class_lookup("samurai");
    int sn = skill_lookup("chee");

    // then - the skill level should be determined by the primary class
    ok(skill_table[sn].skill_level[ch.class] == skill_level(&ch, sn),
       "a reclass-specific skill keeps its class level");
}

void test_reclass_uses_old_class_skill_level() {
    CHAR_DATA ch = {0};
    PC_DATA pcdata = {0};
    ch.pcdata = &pcdata;
    ch.race = race_lookup("human");
    ch.class = class_lookup("samurai");
    pcdata.old_class = class_lookup("warrior");
    int sn = skill_lookup("bash");
    ok(skill_level(&ch, sn) == skill_table[sn].skill_level[pcdata.old_class],
       "a reclass inherits the original class skill level");
}

void test_reclass_averages_other_parent_skill() {
    CHAR_DATA ch = {0};
    PC_DATA pcdata = {0};
    ch.pcdata = &pcdata;
    ch.race = race_lookup("human");
    ch.class = class_lookup("samurai");
    pcdata.old_class = class_lookup("mage");
    int sn = skill_lookup("bash");
    int warrior = class_lookup("warrior");
    int expected = (skill_table[sn].skill_level[warrior] + skill_table[sn].skill_level[ch.class]) / 2;
    ok(skill_level(&ch, sn) == expected, "a reclass averages a skill available to its other parent");
}

void run_skills_tests() {
    diag("Running skills test");

    test_skill_level_only_reclass_has_skill();
    test_reclass_uses_old_class_skill_level();
    test_reclass_averages_other_parent_skill();

    diag("Finished skills test");
}

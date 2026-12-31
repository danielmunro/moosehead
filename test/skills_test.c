#include "../src/birthsign.h"
#include "../src/affect.h"
#include "../src/clan.h"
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

static bool feast_case(int outcome) {
    CHAR_DATA caster = {0}, recipient = {0};
    PC_DATA caster_pc = {0}, recipient_pc = {0};
    CLAN_DATA caster_clan = {0}, recipient_clan = {0};
    CLAN_CHAR caster_member = {0}, recipient_member = {0};
    ROOM_INDEX_DATA room = {0};
    AFFECT_DATA anointment = {0};
    caster.name = "Caster";
    recipient.name = "Recipient";
    caster.pcdata = &caster_pc;
    recipient.pcdata = &recipient_pc;
    caster_pc.clan_info = &caster_member;
    recipient_pc.clan_info = &recipient_member;
    caster_member.clan = &caster_clan;
    recipient_member.clan = &recipient_clan;
    caster.level = recipient.level = 20;
    caster.race = recipient.race = race_lookup("human");
    caster.in_room = recipient.in_room = &room;
    caster.position = recipient.position = POS_STANDING;
    recipient_pc.condition[COND_HUNGER] = 10;
    recipient_pc.condition[COND_FULL] = 10;
    recipient_pc.condition[COND_THIRST] = 10;
    recipient.affected_by_ext = AFF_EXT_ANNOINTMENT;
    recipient.affected = &anointment;
    anointment.where = TO_AFFECTS_EXT;
    anointment.bitvector = AFF_EXT_ANNOINTMENT;
    anointment.modifier = 5;
    int feast = skill_lookup("feast");
    spell_feast(feast,
                20,
                &caster,
                &recipient,
                TARGET_CHAR);
    switch (outcome) {
    case 0:
        return caster_pc.quit_time == 0 && recipient_pc.quit_time == 0;
    case 1:
        return !IS_SET(caster.wiznet, PLR_RUFFIAN);
    case 2:
        return IS_SET(recipient.affected_by_ext, AFF_EXT_ANNOINTMENT) && anointment.modifier == 5;
    case 3:
        return recipient_pc.condition[COND_HUNGER] == 20 && recipient_pc.condition[COND_FULL] == 20 &&
               recipient_pc.condition[COND_THIRST] == 20;
    default:
        return false;
    }
}

void run_skills_tests() {
    diag("Running skills test");

    ok(feast_case(0), "feast does not impose player combat timers");
    ok(feast_case(1), "feast does not flag its caster as a ruffian");
    ok(feast_case(2), "feast does not consume anointment protection");
    ok(feast_case(3), "feast nourishes an unrelated player");
    test_skill_level_only_reclass_has_skill();
    test_old_forces_casting_level();
    ok(focused_cast_preserves_high_level_case() == 0, "focus preserves casting level above the cap without HP cost");

    diag("Finished skills test");
}

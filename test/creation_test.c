#include <gc.h>
#include <string.h>
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/const.h"
#include "../src/lookup.h"
#include "../src/recycle.h"
#include "../src/recreate.h"
#include "../src/skills.h"
#include "../src/string_util.h"

void creation_finalize(DESCRIPTOR_DATA *d, bool def);
void creation_input(DESCRIPTOR_DATA *d, char *argument);
void nanny(DESCRIPTOR_DATA *d, char *argument);

static CHAR_DATA *finalized_character(const char *new_class, int origin, int preferred_stat, bool reclassing,
                                      bool defaults) {
    CHAR_DATA *ch = new_char();
    DESCRIPTOR_DATA *d = new_descriptor();
    ch->pcdata = new_pcdata();
    ch->gen_data = new_gen_data();
    ch->name = str_dup("Creationtest");
    ch->race = race_lookup("human");
    ch->class = class_lookup(new_class);
    ch->pcdata->old_class = origin;
    ch->pcdata->pref_stat = preferred_stat;
    ch->desc = d;
    d->character = ch;
    d->host = str_dup("localhost");
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    if (reclassing) {
        SET_BIT(ch->act, PLR_RECLASS);
    }
    creation_finalize(d, defaults);
    return ch;
}

static int finalized_origin(const char *new_class, int origin, int preferred_stat, bool reclassing, bool defaults) {
    return finalized_character(new_class,
                               origin,
                               preferred_stat,
                               reclassing,
                               defaults)
        ->pcdata->old_class;
}

static bool finalized_has_group(const char *new_class, int origin, int preferred_stat, bool reclassing, bool defaults,
                                const char *group) {
    int group_index = group_lookup(group);
    if (group_index < 0) {
        return false;
    }
    CHAR_DATA *ch = finalized_character(new_class,
                                        origin,
                                        preferred_stat,
                                        reclassing,
                                        defaults);
    return ch->pcdata->group_known[group_index];
}

static bool reclass_creation_flow_case(void) {
    CHAR_DATA *ch = new_char();
    DESCRIPTOR_DATA *d = new_descriptor();
    ch->pcdata = new_pcdata();
    ch->gen_data = new_gen_data();
    ch->name = str_dup("Creationtest");
    ch->race = race_lookup("human");
    ch->class = class_lookup("druid");
    ch->pcdata->old_class = CLASS_MAGE;
    ch->desc = d;
    d->character = ch;
    d->host = str_dup("localhost");
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    d->outbuf[0] = '\0';
    d->connected = CON_DEFAULT_CHOICE;
    d->reclass_creation = true;
    SET_BIT(ch->act, PLR_RECLASS);
    char defaults[] = "n";
    creation_input(d, defaults);
    if (d->connected != CON_PICK_STATS_DEFAULT) {
        return false;
    }
    char stat[] = "wis";
    creation_input(d, stat);
    return d->connected == CON_READ_MOTD && d->reclass_creation && !IS_SET(ch->act, PLR_RECLASS) &&
           ch->pcdata->old_class == CLASS_MAGE && ch->level == 0;
}

static bool recreate_finalization_case(bool defaults) {
    CHAR_DATA *ch = new_char();
    DESCRIPTOR_DATA *d = new_descriptor();
    ch->pcdata = new_pcdata();
    ch->gen_data = new_gen_data();
    ch->name = str_dup("Recreationtest");
    ch->race = race_lookup("human");
    ch->class = class_lookup("warrior");
    ch->pcdata->old_class = ch->class;
    ch->pcdata->pref_stat = STAT_STR;
    ch->pcdata->created_date = 123;
    ch->clan = 42;
    ch->desc = d;
    d->character = ch;
    d->host = str_dup("localhost");
    d->recreate_creation = true;
    ch->pcdata->learned[0] = 80;
    creation_finalize(d, defaults);
    bool success = ch->pcdata->created_date == 123 && ch->clan == 42;
    for (int i = 0; i < MAX_SKILL; i++) {
        if (ch->pcdata->learned[i] > 1) {
            success = false;
        }
    }
    free_char(ch);
    free_descriptor(d);
    return success;
}

static bool recreate_draft_creation_flow(void) {
    CHAR_DATA *original = new_char();
    original->pcdata = new_pcdata();
    original->name = str_dup("Draftfixture");
    original->id = 123;
    original->level = 45;
    original->exp = 90000;
    original->pcdata->learned[0] = 80;
    CHAR_DATA *draft = recreate_new_draft(original);
    DESCRIPTOR_DATA *d = new_descriptor();
    d->character = draft;
    d->host = str_dup("localhost");
    d->recreate_creation = true;
    d->connected = CON_GET_SURNAME;
    d->outsize = 8192;
    d->outbuf = GC_MALLOC(d->outsize);
    d->outbuf[0] = '\0';
    draft->desc = d;
    char surname[] = "Newname", race[] = "human", sex[] = "male", class_name[] = "warrior";
    char defaults[] = "n", stat[] = "str";
    creation_input(d, surname);
    creation_input(d, race);
    creation_input(d, sex);
    creation_input(d, class_name);
    creation_input(d, defaults);
    nanny(d, stat);
    bool result = d->connected == CON_RECREATE_CONFIRM && draft->race == race_lookup("human") &&
                  draft->class == class_lookup("warrior") && draft->pcdata->surname &&
                  strcmp(draft->pcdata->surname, "Newname") == 0 && original->level == 45 && original->exp == 90000 &&
                  original->pcdata->learned[0] == 80;
    for (int i = 0; i < MAX_SKILL; i++) {
        if (draft->pcdata->learned[i] > 1) {
            result = false;
        }
    }
    free_char(draft);
    free_char(original);
    free_descriptor(d);
    return result;
}

static bool recreate_cancel_flow(void) {
    CHAR_DATA *original = new_char();
    original->pcdata = new_pcdata();
    original->name = str_dup("Draftfixture");
    original->id = 123;
    original->level = 45;
    original->exp = 90000;
    CHAR_DATA *draft = recreate_new_draft(original);
    DESCRIPTOR_DATA *d = new_descriptor();
    d->character = draft;
    d->recreate_original = original;
    d->recreate_creation = true;
    d->connected = CON_GET_NEW_RACE;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    d->outbuf[0] = '\0';
    original->desc = d;
    draft->desc = d;
    char cancel[] = "cancel";
    nanny(d, cancel);
    bool result = d->character == original && !d->recreate_original && !d->recreate_creation &&
                  d->connected == CON_PLAYING && original->desc == d && original->level == 45 && original->exp == 90000;
    original->desc = NULL;
    free_char(original);
    free_descriptor(d);
    return result;
}

static bool custom_creation_requires_weapon(void) {
    CHAR_DATA *ch = new_char();
    DESCRIPTOR_DATA *d = new_descriptor();
    ch->pcdata = new_pcdata();
    ch->gen_data = new_gen_data();
    ch->desc = d;
    d->character = ch;
    d->connected = CON_GEN_GROUPS;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    d->outbuf[0] = '\0';
    char done[] = "done";
    creation_input(d, done);
    bool result = d->connected == CON_GEN_GROUPS && strstr(d->outbuf, "You have no weapons") != NULL;
    free_char(ch);
    free_descriptor(d);
    return result;
}

static void run_creation_tests(void) {
    ok(recreate_cancel_flow(), "cancelling a recreation draft restores the original character");
    ok(recreate_draft_creation_flow(), "recreation builds a separate default character without changing the original");
    ok(custom_creation_requires_weapon(), "custom creation reports a missing weapon without leaving the menu");
    ok(recreate_finalization_case(true), "default recreation finalization keeps identity and resets skill proficiency");
    ok(recreate_finalization_case(false), "custom recreation finalization keeps identity and resets skill proficiency");
    ok(reclass_creation_flow_case(), "reclass creation retains its origin and completion checkpoint");
    struct origin_case {
        const char *name;
        int stat;
    } cases[] = {{"druid", STAT_WIS}, {"assassin", STAT_STR}, {"samurai", STAT_STR}, {"wizard", STAT_WIS}};
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        ok(finalized_origin(cases[i].name,
                            CLASS_MAGE,
                            cases[i].stat,
                            true,
                            true) == CLASS_MAGE,
           "default reclass retains mage origin for %s", cases[i].name);
    }
    ok(finalized_origin("druid",
                        CLASS_CLERIC,
                        STAT_INT,
                        true,
                        true) == CLASS_CLERIC,
       "default reclass retains non-mage origin");
    ok(finalized_origin("druid",
                        CLASS_MAGE,
                        STAT_WIS,
                        true,
                        false) == CLASS_MAGE,
       "customized reclass retains mage origin");
    ok(finalized_origin("druid",
                        0,
                        STAT_WIS,
                        false,
                        true) == CLASS_CLERIC,
       "new default druid chooses cleric origin for wisdom");
    ok(finalized_origin("druid",
                        0,
                        STAT_INT,
                        false,
                        true) == CLASS_MAGE,
       "new default druid chooses mage origin for intelligence");
    struct package_case {
        const char *class_name;
        int origin;
        const char *group;
    } packages[] = {
        {"monk", CLASS_THIEF, "thiefmonk default"},           {"monk", CLASS_CLERIC, "clericmonk default"},
        {"paladin", CLASS_CLERIC, "clericpaladin default"},   {"paladin", CLASS_WARRIOR, "warriorpaladin default"},
        {"berzerker", CLASS_THIEF, "thiefberzerker default"}, {"berzerker", CLASS_WARRIOR, "warriorberzerker default"},
        {"druid", CLASS_MAGE, "magedruid default"},           {"druid", CLASS_CLERIC, "clericdruid default"},
        {"assassin", CLASS_THIEF, "thiefassassin default"},   {"assassin", CLASS_MAGE, "mageassassin default"},
        {"samurai", CLASS_WARRIOR, "warriorsamurai default"}, {"samurai", CLASS_MAGE, "magesamurai default"},
    };
    for (size_t i = 0; i < sizeof(packages) / sizeof(packages[0]); i++) {
        ok(finalized_has_group(packages[i].class_name,
                               packages[i].origin,
                               STAT_WIS,
                               true,
                               true,
                               packages[i].group),
           "default reclass gives %s to %s origin %d",
           packages[i].group,
           packages[i].class_name,
           packages[i].origin);
    }
    ok(finalized_has_group("druid",
                           0,
                           STAT_WIS,
                           false,
                           true,
                           "clericdruid default"),
       "new wisdom druid gets cleric default group");
    ok(finalized_has_group("druid",
                           0,
                           STAT_INT,
                           false,
                           true,
                           "magedruid default"),
       "new intelligence druid gets mage default group");
    ok(finalized_has_group("druid",
                           class_lookup("elementalist"),
                           STAT_WIS,
                           true,
                           true,
                           "magedruid default"),
       "unusual origins retain the class default group");
    ok(!finalized_has_group("druid",
                            CLASS_CLERIC,
                            STAT_WIS,
                            true,
                            false,
                            "clericdruid default"),
       "customized creation does not add the default group");
}

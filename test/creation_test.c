#include <gc.h>
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/const.h"
#include "../src/lookup.h"
#include "../src/recycle.h"
#include "../src/skills.h"
#include "../src/string_util.h"

void creation_finalize(DESCRIPTOR_DATA *d, bool def);
void creation_input(DESCRIPTOR_DATA *d, char *argument);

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

static void run_creation_tests(void) {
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

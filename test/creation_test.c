#include <gc.h>
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/const.h"
#include "../src/lookup.h"
#include "../src/recycle.h"
#include "../src/string_util.h"

void creation_finalize(DESCRIPTOR_DATA *d, bool def);

static int finalized_origin(const char *new_class, int origin, int preferred_stat, bool reclassing, bool defaults) {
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
    return ch->pcdata->old_class;
}

static void run_creation_tests(void) {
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
}

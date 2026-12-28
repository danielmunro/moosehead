#include "../src/birthsign.h"
#include "../src/area.h"
#include "../src/act_move.h"
#include "../src/interp.h"
#include "../src/act_obj.h"
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/handler.h"
#include "../src/object.h"
#include "../src/magic.h"
#include "../src/skills.h"
#include "../src/fight.h"
#include "../src/db.h"
#include "../src/combat.h"
#include "../src/recycle.h"
#include "../src/room.h"
#include <gc.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int creation_step(DESCRIPTOR_DATA *d, bool forward, bool accept);
int hit_gain(CHAR_DATA *ch);
int mana_gain(CHAR_DATA *ch);
int move_gain(CHAR_DATA *ch);

static bool immortal_birthsign_case(int mode) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA d = {0};
    char output[4096] = {0};
    ch.name = "Admin";
    ch.pcdata = &pc;
    ch.desc = &d;
    ch.level = 20;
    ch.max_hit = ch.hit = 120;
    ch.max_mana = ch.mana = 100;
    ch.max_move = ch.move = 100;
    pc.birthsign = BIRTHSIGN_WINTER;
    pc.birth_hp_bonus = 20;
    d.character = &ch;
    d.outbuf = output;
    d.outsize = sizeof(output);
    bank_save_test_active = true;
    bank_save_test_real = false;
    bank_save_test_success = mode != 2;
    bank_save_test_calls = 0;
    char clear[] = "character self birthsign none";
    char set[] = "character self birthsign the dark shades";
    char invalid[] = "character self birthsign unknown";
    do_set(&ch, mode == 1 ? set : mode == 3 ? invalid : clear);
    bool result;
    if (mode == 0) {
        result = pc.birthsign == BIRTHSIGN_NONE && ch.max_hit == 100 && ch.hit == 100 && bank_save_test_calls == 1;
    } else if (mode == 1) {
        result = pc.birthsign == BIRTHSIGN_DARK_SHADES && ch.max_hit == 100 && ch.max_mana == 140 &&
                 pc.birth_mana_bonus == 40 && bank_save_test_calls == 1;
    } else if (mode == 2) {
        result = pc.birthsign == BIRTHSIGN_WINTER && ch.max_hit == 120 && ch.hit == 120 && pc.birth_hp_bonus == 20 &&
                 bank_save_test_calls == 1;
    } else {
        result = pc.birthsign == BIRTHSIGN_WINTER && ch.max_hit == 120 && bank_save_test_calls == 0;
    }
    bank_save_test_active = false;
    return result;
}

static bool defer_birthsign_case(bool custom) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA d = {0};
    char output[4096] = {0};
    ch.pcdata = &pc;
    ch.desc = &d;
    pc.birthsign = BIRTHSIGN_WINTER;
    d.character = &ch;
    d.connected = CON_ASK_BIRTHSIGN;
    d.birthsign_default_creation = !custom;
    d.outbuf = output;
    d.outsize = sizeof(output);
    char answer[] = "no";
    creation_input(&d, answer);
    return pc.birthsign == BIRTHSIGN_NONE && !d.birthsign_choose_now &&
           d.connected == (custom ? CON_PICK_STATS : CON_PICK_STATS_DEFAULT);
}

static bool nature_movement_case(int mode) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        alarm(5);
        AREA_DATA area = {0};
        ROOM_INDEX_DATA start = {0}, destination = {0};
        EXIT_DATA exit = {0};
        CHAR_DATA *ch = new_char();
        ch->pcdata = new_pcdata();
        ch->pcdata->birthsign = mode == 0 ? BIRTHSIGN_NONE : BIRTHSIGN_NATURE;
        ch->race = race_lookup("human");
        ch->class = class_lookup("warrior");
        ch->pcdata->old_class = ch->class;
        ch->name = "Walker";
        ch->level = 25;
        ch->move = 100;
        ch->position = POS_STANDING;
        if (mode == 2) {
            SET_BIT(ch->affected_by, AFF_SLOW);
        }
        start.name = "Start";
        start.area = &area;
        start.vnum = 32700;
        start.sector_type = SECT_MOUNTAIN;
        start.room_flags = ROOM_INDOORS;
        start.people = ch;
        ch->in_room = &start;
        destination.name = "Destination";
        destination.area = &area;
        destination.vnum = 32701;
        destination.sector_type = SECT_FOREST;
        destination.room_flags = ROOM_INDOORS;
        exit.u1.to_room = &destination;
        start.exit[DIR_NORTH] = &exit;
        move_char(ch, DIR_NORTH, false);
        int expected = mode == 0 ? 96 : mode == 1 ? 99 : 98;
        _exit(ch->in_room == &destination && ch->move == expected ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool birthsign_flee_case(int mode) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        alarm(5);
        unsigned seed;
        for (seed = 1; seed < 100000; seed++) {
            srandom(seed);
            (void)number_percent(); /* Initial apply_chi roll. */
            bool missed = true;
            for (int i = 0; i < 6; i++) {
                if (number_door() == 0) {
                    missed = false;
                }
            }
            if (missed) {
                int retry_roll = number_percent();
                if (retry_roll >= 10 && retry_roll < 25 && number_door() == 0) {
                    break;
                }
            }
        }
        if (seed == 100000) {
            _exit(2);
        }
        AREA_DATA area = {0};
        ROOM_INDEX_DATA start = {0}, destination = {0};
        EXIT_DATA exit = {0};
        MOB_INDEX_DATA victim_index = {0};
        CHAR_DATA *ch = new_char(), *victim = new_char();
        ch->pcdata = new_pcdata();
        ch->pcdata->birthsign = mode ? BIRTHSIGN_LONG_SHADOWS : BIRTHSIGN_NONE;
        ch->race = race_lookup("human");
        ch->class = class_lookup("warrior");
        ch->pcdata->old_class = ch->class;
        ch->name = "Runner";
        ch->level = 25;
        ch->move = 100;
        ch->position = POS_FIGHTING;
        victim->name = "Opponent";
        victim->short_descr = "an opponent";
        victim->act = ACT_IS_NPC;
        victim->pIndexData = &victim_index;
        victim->position = POS_FIGHTING;
        ch->fighting = victim;
        victim->fighting = ch;
        start.name = "Start";
        start.area = &area;
        start.vnum = 32700;
        start.room_flags = ROOM_INDOORS;
        start.people = ch;
        ch->in_room = victim->in_room = &start;
        ch->next_in_room = victim;
        destination.name = "Destination";
        destination.area = &area;
        destination.vnum = 32701;
        destination.room_flags = ROOM_INDOORS;
        exit.u1.to_room = &destination;
        if (mode == 2) {
            exit.exit_info = EX_CLOSED;
        }
        start.exit[0] = &exit;
        srandom(seed);
        do_flee(ch, "");
        if (mode == 1 && ch->in_room != &destination) {
            fprintf(stderr,
                    "flee fixture: seed=%u room=%p destination=%p move=%d\n",
                    seed, (void *)ch->in_room, (void *)&destination,
                    ch->move);
        }
        _exit((mode == 1 ? ch->in_room == &destination : ch->in_room == &start) ? 0 : 1);
    }
    int status;
    if (child <= 0 || waitpid(child, &status, 0) != child) {
        return false;
    }
    if (WIFSIGNALED(status)) {
        fprintf(stderr, "flee fixture terminated by signal %d\n", WTERMSIG(status));
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool race_warning_case(const char *race, const char *warning) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA d = {0};
    ch.pcdata = &pc;
    ch.race = race_lookup(race);
    ch.desc = &d;
    d.character = &ch;
    d.outsize = 8192;
    d.outbuf = GC_MALLOC(d.outsize);
    d.outbuf[0] = '\0';
    birthsign_show(&ch);
    bool shown = strstr(d.outbuf, warning) != NULL;
    GC_FREE(d.outbuf);
    return shown;
}

static bool contextual_race_warning_case(bool shifted) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA d = {0};
    ch.pcdata = &pc;
    ch.desc = &d;
    ch.race = race_lookup(shifted ? "human" : "dragon");
    if (shifted) {
        ch.mhs = MHS_SHAPESHIFTED;
        ch.save_race = race_lookup("dragon");
    } else {
        pc.birthsign = BIRTHSIGN_WINTER;
        d.connected = CON_GET_BIRTHSIGN;
    }
    d.character = &ch;
    d.outsize = 8192;
    d.outbuf = GC_MALLOC(d.outsize);
    d.outbuf[0] = '\0';
    birthsign_show(&ch);
    bool shown = strstr(d.outbuf, "Your race already resists fire") != NULL;
    GC_FREE(d.outbuf);
    return shown;
}

static bool long_shadows_steal_case(void) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        AREA_DATA area = {0};
        ROOM_INDEX_DATA room = {0};
        MOB_INDEX_DATA victim_index = {0};
        DESCRIPTOR_DATA descriptor = {0};
        CHAR_DATA *ch = new_char(), *victim = new_char();
        ch->pcdata = new_pcdata();
        ch->name = "Thieftest";
        ch->race = race_lookup("human");
        ch->class = class_lookup("thief");
        ch->pcdata->old_class = ch->class;
        ch->pcdata->birthsign = BIRTHSIGN_LONG_SHADOWS;
        ch->level = 51;
        ch->in_room = &room;
        victim->name = "Target";
        victim->short_descr = "a target";
        victim->act = ACT_IS_NPC;
        victim->pIndexData = &victim_index;
        victim->position = POS_SLEEPING;
        victim->level = 51;
        victim->gold = 100;
        victim->in_room = &room;
        room.area = &area;
        room.people = ch;
        ch->next_in_room = victim;
        descriptor.character = ch;
        descriptor.outsize = 4096;
        descriptor.outbuf = GC_MALLOC(descriptor.outsize);
        descriptor.outbuf[0] = '\0';
        ch->desc = &descriptor;
        gsn_steal = skill_lookup("steal");
        ch->pcdata->learned[gsn_steal] = 60;
        if (get_skill(ch, gsn_steal) != 60) {
            _exit(2);
        }
        unsigned seed;
        for (seed = 1; seed < 10000; seed++) {
            srandom(seed);
            if (number_percent() >= 97) {
                break;
            }
        }
        if (seed == 10000) {
            _exit(3);
        }
        srandom(seed);
        char item[] = "gold";
        steal(ch, item, victim);
        _exit(ch->gold > 0 && strstr(descriptor.outbuf, "The Long Shadows guide") ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool shadows_skill_case(bool hiding) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        AREA_DATA area = {0};
        ROOM_INDEX_DATA room = {0};
        DESCRIPTOR_DATA descriptor = {0};
        CHAR_DATA *ch = new_char();
        ch->pcdata = new_pcdata();
        ch->name = "Shadowtest";
        ch->race = race_lookup("human");
        ch->class = class_lookup("thief");
        ch->pcdata->old_class = ch->class;
        ch->pcdata->birthsign = BIRTHSIGN_SHADOWS;
        ch->level = 51;
        ch->move = ch->max_move = 100;
        ch->in_room = &room;
        room.area = &area;
        room.people = ch;
        descriptor.character = ch;
        descriptor.outsize = 4096;
        descriptor.outbuf = GC_MALLOC(descriptor.outsize);
        descriptor.outbuf[0] = '\0';
        ch->desc = &descriptor;
        int sn = skill_lookup(hiding ? "hide" : "sneak");
        if (hiding) {
            gsn_hide = sn;
        } else {
            gsn_sneak = sn;
        }
        ch->pcdata->learned[sn] = 60;
        int skill = get_skill(ch, sn);
        if (skill != 60) {
            _exit(2);
        }
        int threshold = hiding ? skill / (HAS_KIT(ch, "ninja") ? 2 : 3) : skill;
        unsigned seed;
        for (seed = 1; seed < 10000; seed++) {
            srandom(seed);
            (void)number_percent(); /* Initial apply_chi roll. */
            int roll = number_percent();
            if (roll >= threshold && roll < threshold + 5) {
                break;
            }
        }
        if (seed == 10000) {
            _exit(3);
        }
        srandom(seed);
        if (hiding) {
            do_hide(ch, "");
        } else {
            do_sneak(ch, "");
        }
        _exit(IS_AFFECTED(ch, hiding ? AFF_HIDE : AFF_SNEAK) && strstr(descriptor.outbuf, "The Shadows help") ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool elemental_shield_case(bool cold) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        AREA_DATA area = {0};
        ROOM_INDEX_DATA room = {0};
        CHAR_DATA *ordinary = new_char(), *protected = new_char();
        ordinary->pcdata = new_pcdata();
        protected->pcdata = new_pcdata();
        ordinary->name = "Ordinary";
        protected->name = "Protected";
        ordinary->race = protected->race = race_lookup("human");
        ordinary->class = protected->class = class_lookup("mage");
        ordinary->pcdata->old_class = protected->pcdata->old_class = ordinary->class;
        ordinary->level = protected->level = 50;
        ordinary->hit = ordinary->max_hit = protected->hit = protected->max_hit = 200;
        ordinary->vuln_flags = protected->vuln_flags = cold ? VULN_COLD : VULN_FIRE;
        protected->pcdata->birthsign = cold ? BIRTHSIGN_FROST_GIANT : BIRTHSIGN_HEAT;
        ordinary->in_room = protected->in_room = &room;
        room.area = &area;
        room.people = ordinary;
        ordinary->next_in_room = protected;
        int type = cold ? DAM_COLD : DAM_FIRE;
        unsigned seed;
        for (seed = 1; seed < 10000; seed++) {
            srandom(seed);
            if (saves_spell(50, ordinary, type) && dice(5, 10) >= 10) {
                break;
            }
        }
        if (seed == 10000) {
            _exit(2);
        }
        int sn = skill_lookup(cold ? "frost shield" : "flame shield");
        srandom(seed);
        if (cold) {
            spell_frost_shield(sn,
                               50,
                               ordinary,
                               ordinary,
                               TARGET_CHAR);
        } else {
            spell_flame_shield(sn,
                               50,
                               ordinary,
                               ordinary,
                               TARGET_CHAR);
        }
        srandom(seed);
        if (cold) {
            spell_frost_shield(sn,
                               50,
                               protected,
                               protected,
                               TARGET_CHAR);
        } else {
            spell_flame_shield(sn,
                               50,
                               protected,
                               protected,
                               TARGET_CHAR);
        }
        int damage = 200 - ordinary->hit;
        _exit(damage >= 10 && 200 - protected->hit == damage - damage / 10 ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool ancient_spell_case(bool curse) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        AREA_DATA area = {0};
        ROOM_INDEX_DATA room = {0};
        CHAR_DATA *caster = new_char(), *victim = new_char();
        DESCRIPTOR_DATA descriptor = {0};
        caster->pcdata = new_pcdata();
        victim->pcdata = new_pcdata();
        caster->name = "Caster";
        victim->name = "Victim";
        caster->race = victim->race = race_lookup("human");
        caster->class = victim->class = class_lookup("mage");
        caster->pcdata->old_class = victim->pcdata->old_class = caster->class;
        caster->level = victim->level = 50;
        caster->in_room = victim->in_room = &room;
        victim->pcdata->birthsign = BIRTHSIGN_ANCIENT_DARKNESS;
        room.area = &area;
        room.people = caster;
        caster->next_in_room = victim;
        descriptor.character = victim;
        descriptor.outsize = 4096;
        descriptor.outbuf = GC_MALLOC(descriptor.outsize);
        descriptor.outbuf[0] = '\0';
        victim->desc = &descriptor;
        int damage_type = curse ? DAM_NEGATIVE : DAM_OTHER;
        unsigned seed;
        for (seed = 1; seed < 10000; seed++) {
            srandom(seed);
            if (!saves_spell(50, victim, damage_type) && number_percent() < 25) {
                break;
            }
        }
        if (seed == 10000) {
            _exit(2);
        }
        srandom(seed);
        int sn = skill_lookup(curse ? "curse" : "blindness");
        if (curse) {
            spell_curse(sn,
                        50,
                        caster,
                        victim,
                        TARGET_CHAR);
        } else {
            spell_blindness(sn,
                            50,
                            caster,
                            victim,
                            TARGET_CHAR);
        }
        _exit(!victim->affected && strstr(descriptor.outbuf, "Ancient Darkness") ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool dragon_corpse_case(int mode) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        OBJ_INDEX_DATA corpse_index = {0}, money_index = {0}, silver_index = {0};
        MOB_INDEX_DATA mob_index = {0};
        AREA_DATA area = {0};
        ROOM_INDEX_DATA room = {0};
        CHAR_DATA killer = {0}, mob = {0};
        PC_DATA pc = {0};
        corpse_index.vnum = OBJ_VNUM_CORPSE_NPC;
        corpse_index.item_type = ITEM_CORPSE_NPC;
        corpse_index.name = "corpse";
        corpse_index.short_descr = "the corpse of %s";
        corpse_index.description = "The corpse of %s is here.";
        corpse_index.material = "flesh";
        corpse_index.new_format = true;
        money_index.vnum = OBJ_VNUM_COINS;
        money_index.item_type = ITEM_MONEY;
        money_index.name = "coins";
        money_index.short_descr = "%d silver and %d gold coins";
        money_index.description = "Some coins are here.";
        money_index.material = "metal";
        money_index.new_format = true;
        silver_index = money_index;
        silver_index.vnum = OBJ_VNUM_SILVER_SOME;
        silver_index.short_descr = "%d silver coins";
        OBJ_INDEX_DATA *indexes[] = {&corpse_index, &money_index, &silver_index};
        for (int i = 0; i < 3; i++) {
            int hash = indexes[i]->vnum % MAX_KEY_HASH;
            indexes[i]->next = obj_index_hash[hash];
            obj_index_hash[hash] = indexes[i];
        }
        killer.pcdata = &pc;
        pc.birthsign = mode == 1 ? BIRTHSIGN_NONE : BIRTHSIGN_DRAGON;
        if (mode == 2) {
            killer.act = ACT_IS_NPC;
        }
        mob.act = ACT_IS_NPC;
        mob.pIndexData = &mob_index;
        mob.short_descr = "a test mob";
        mob.in_room = &room;
        mob.gold = mode == 3 ? 0 : mode == 4 ? 4 : 10;
        mob.silver = mode == 4 ? 0 : 5;
        room.area = &area;
        make_corpse(&mob, &killer);
        OBJ_DATA *corpse = room.contents;
        OBJ_DATA *coins = corpse ? corpse->contains : NULL;
        int expected_silver = mode == 4 ? 80 : mode == 1 || mode == 2 ? 5 : 6;
        int expected_gold = mode == 3 ? 0 : mode == 4 ? 4 : mode == 1 || mode == 2 ? 10 : 12;
        _exit(coins && coins->value[0] == expected_silver && coins->value[1] == expected_gold ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool spring_regeneration_case(int resource) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        AREA_DATA area = {0};
        ROOM_INDEX_DATA room = {0};
        CHAR_DATA *ch = new_char();
        ch->pcdata = new_pcdata();
        ch->name = "Regeneration";
        ch->race = race_lookup("human");
        ch->class = class_lookup("warrior");
        ch->pcdata->old_class = ch->class;
        ch->level = 20;
        ch->position = POS_SLEEPING;
        ch->in_room = &room;
        ch->max_hit = ch->max_mana = ch->max_move = 1000;
        ch->hit = ch->mana = ch->move = 0;
        ch->pcdata->condition[COND_HUNGER] = 48;
        ch->pcdata->condition[COND_THIRST] = 48;
        room.area = &area;
        room.people = ch;
        room.heal_rate = room.mana_rate = 100;
        srandom(42);
        int base = resource == 0 ? hit_gain(ch) : resource == 1 ? mana_gain(ch) : move_gain(ch);
        ch->pcdata->birthsign = BIRTHSIGN_SPRING;
        srandom(42);
        int boosted = resource == 0 ? hit_gain(ch) : resource == 1 ? mana_gain(ch) : move_gain(ch);
        _exit(base > 0 && boosted == base + UMAX(1, base * 15 / 100) ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void run_birthsign_tests(void) {
    ok(immortal_birthsign_case(0), "immortal can clear a birthsign and remove its resource bonus");
    ok(immortal_birthsign_case(1), "immortal can set a multiword birthsign and apply its resource bonus");
    ok(immortal_birthsign_case(2), "failed immortal birthsign save restores the sign and resources");
    ok(immortal_birthsign_case(3), "invalid immortal birthsign is rejected without saving");
    ok(defer_birthsign_case(false), "default creation can defer birthsign selection");
    ok(defer_birthsign_case(true), "custom creation can defer birthsign selection");
    ok(nature_movement_case(0), "ordinary movement averages mountain and forest terrain costs");
    ok(nature_movement_case(1), "Nature reduces actual mountain and forest movement cost");
    ok(nature_movement_case(2), "slow doubles Nature's adjusted movement cost");
    ok(race_warning_case("dragon", "Your race already resists fire"),
       "dragon birthsign selection warns about fire resistance");
    ok(race_warning_case("faerie", "Your race already resists fire"),
       "faerie magic resistance triggers the fire warning");
    ok(race_warning_case("faerie", "Your race already resists cold"),
       "faerie magic resistance triggers the cold warning");
    ok(!race_warning_case("human", "Your race already resists"),
       "human birthsign selection does not show an overlap warning");
    ok(contextual_race_warning_case(false), "racial warnings remain visible when revisiting birthsign selection");
    ok(contextual_race_warning_case(true), "racial warnings use the permanent race when shapeshifted");
    ok(long_shadows_steal_case(), "Long Shadows turns a failed theft into success and tells the player");
    ok(shadows_skill_case(false), "Shadows turns a failed sneak into success and tells the player");
    ok(shadows_skill_case(true), "Shadows turns a failed hide into success and tells the player");
    ok(elemental_shield_case(false), "Heat reduces vulnerable casters' flame shield self-damage");
    ok(elemental_shield_case(true), "Frost Giant reduces vulnerable casters' frost shield self-damage");
    ok(ancient_spell_case(false), "Ancient Darkness can prevent blindness and tells the player");
    ok(ancient_spell_case(true), "Ancient Darkness can prevent a curse and tells the player");
    ok(dragon_corpse_case(0), "Dragon adds gold and silver to an NPC corpse after its killing blow");
    ok(dragon_corpse_case(1), "ordinary killing blows do not add corpse coins");
    ok(dragon_corpse_case(2), "NPC killing blows do not inherit a player's Dragon sign");
    ok(dragon_corpse_case(3), "Dragon adds to silver-only NPC corpses");
    ok(dragon_corpse_case(4), "Dragon adds silver when a gold-only corpse contains fewer than five gold");
    ok(spring_regeneration_case(0), "Spring increases actual outdoor HP regeneration");
    ok(spring_regeneration_case(1), "Spring increases actual outdoor mana regeneration");
    ok(spring_regeneration_case(2), "Spring increases actual outdoor movement regeneration");
    ok(birthsign_flee_case(0), "ordinary fleeing fails when all six chosen exits are missing");
    ok(birthsign_flee_case(1), "Long Shadows can retry a failed flee on a roll between 10 and 24 and escape");
    ok(birthsign_flee_case(2), "Long Shadows cannot flee through a closed exit");
    ok(birthsign_lookup("  the dragon  ") == BIRTHSIGN_DRAGON, "birthsign lookup accepts a full month name");
    ok(birthsign_lookup("DRAGON") == BIRTHSIGN_DRAGON, "birthsign lookup accepts a name without the article");
    ok(birthsign_lookup("17") == BIRTHSIGN_GREAT_EVIL, "birthsign lookup accepts a month number");
    ok(birthsign_lookup("18") == BIRTHSIGN_NONE, "birthsign lookup rejects an out-of-range number");

    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA d = {0};
    ch.pcdata = &pc;
    ch.desc = &d;
    d.character = &ch;
    d.connected = CON_GET_NEW_SEX;
    ok(creation_step(&d, true, false) == CON_GET_NEW_CLASS, "creation selects class after sex");
    d.connected = CON_DEFAULT_CHOICE;
    d.birthsign_default_creation = true;
    ok(creation_step(&d, true, false) == CON_ASK_BIRTHSIGN, "default creation asks whether to choose a birthsign");
    d.connected = CON_ASK_BIRTHSIGN;
    ok(creation_step(&d, true, true) == CON_GET_BIRTHSIGN, "choosing now opens the birthsign list");
    ok(creation_step(&d, true, false) == CON_PICK_STATS_DEFAULT, "deferring opens default attributes");
    ok(creation_step(&d, false, false) == CON_DEFAULT_CHOICE, "back from the prompt returns to the default choice");
    d.connected = CON_GET_BIRTHSIGN;
    ok(creation_step(&d, true, false) == CON_PICK_STATS_DEFAULT, "birthsign leads to default attributes");
    ok(creation_step(&d, false, false) == CON_ASK_BIRTHSIGN, "back from birthsign returns to the choice prompt");
    d.connected = CON_PICK_STATS_DEFAULT;
    d.birthsign_choose_now = true;
    ok(creation_step(&d, false, false) == CON_GET_BIRTHSIGN, "back from default attributes returns to the chosen sign");
    d.birthsign_choose_now = false;
    ok(creation_step(&d, false, false) == CON_ASK_BIRTHSIGN, "back after deferral returns to the choice prompt");
    d.birthsign_default_creation = false;
    d.connected = CON_PICK_WEAPON;
    ok(creation_step(&d, true, false) == CON_ASK_BIRTHSIGN, "custom creation asks about birthsign after the weapon");
    d.connected = CON_ASK_BIRTHSIGN;
    ok(creation_step(&d, true, false) == CON_PICK_STATS, "deferring opens custom attributes");
    ok(creation_step(&d, false, false) == CON_PICK_WEAPON, "back from custom prompt returns to weapon selection");
    d.connected = CON_GET_BIRTHSIGN;
    ok(creation_step(&d, true, false) == CON_PICK_STATS, "birthsign leads to custom attributes");
    d.connected = CON_PICK_STATS;
    d.birthsign_choose_now = true;
    ok(creation_step(&d, false, false) == CON_GET_BIRTHSIGN, "back from custom attributes returns to birthsign");
    d.reclass_creation = true;
    d.connected = CON_PICK_WEAPON;
    ok(creation_step(&d, true, false) == CON_PICK_STATS, "reclass skips birthsign selection");
    d.reclass_creation = false;
    d.recreate_creation = true;
    d.recreate_original = &ch;
    pc.birthsign = BIRTHSIGN_DRAGON;
    ok(creation_step(&d, true, false) == CON_ASK_BIRTHSIGN, "recreation asks about choosing a new birthsign");
    pc.birthsign = BIRTHSIGN_NONE;
    ok(creation_step(&d, true, false) == CON_ASK_BIRTHSIGN, "recreation without a sign also asks about selection");

    d.recreate_creation = false;
    d.recreate_original = NULL;
    d.outsize = 8192;
    d.outbuf = GC_MALLOC(d.outsize);
    d.outbuf[0] = '\0';
    bank_save_test_active = true;
    bank_save_test_real = false;
    bank_save_test_success = true;
    do_birthsign(&ch, "dragon");
    ok(pc.birthsign == BIRTHSIGN_DRAGON, "birthsign command saves the chosen sign");
    do_birthsign(&ch, "winter");
    ok(pc.birthsign == BIRTHSIGN_DRAGON, "birthsign command cannot change an existing choice");
    pc.birthsign = BIRTHSIGN_FROST_GIANT;
    ok(birthsign_reduce_damage(&ch, DAM_COLD, 0, 100) == 90, "Frost Giant reduces cold damage by ten percent");
    ok(birthsign_reduce_damage(&ch, DAM_COLD, IS_VULNERABLE, 133) == 120,
       "minor resistance applies after vulnerability");
    ok(birthsign_reduce_damage(&ch, DAM_COLD, IS_RESISTANT, 67) == 67,
       "minor resistance does not stack with full resistance");
    ok(birthsign_reduce_damage(&ch, DAM_COLD, IS_IMMUNE, 0) == 0, "minor resistance does not alter immunity");
    ok(birthsign_reduce_damage(&ch, DAM_COLD, 0, 9) == 9, "minor resistance rounds small reductions down");
    ok(birthsign_reduce_damage(&ch, DAM_FIRE, 0, 100) == 100, "Frost Giant does not reduce fire damage");
    pc.birthsign = BIRTHSIGN_HEAT;
    ok(birthsign_reduce_damage(&ch, DAM_FIRE, 0, 100) == 90, "Heat reduces fire damage by ten percent");
    ROOM_INDEX_DATA room = {0};
    ch.in_room = &room;
    pc.birthsign = BIRTHSIGN_SPRING;
    ok(birthsign_regeneration(&ch, 100) == 115, "Spring increases outdoor regeneration by fifteen percent");
    ok(birthsign_regeneration(&ch, 1) == 2, "Spring grants at least one point of positive regeneration");
    ok(birthsign_regeneration(&ch, 0) == 0, "Spring does not create regeneration");
    room.room_flags = ROOM_INDOORS;
    ok(birthsign_regeneration(&ch, 100) == 100, "Spring does not increase regeneration indoors");
    pc.birthsign = BIRTHSIGN_DRAGON;
    ok(birthsign_corpse_bonus_silver(&ch, 4, 0) == 80, "Dragon calculates twenty percent of the total coin value");
    pc.birthsign = BIRTHSIGN_WINTER;
    ok(birthsign_corpse_bonus_silver(&ch, 4, 0) == 0, "other birthsigns do not add corpse coins");
    pc.birthsign = BIRTHSIGN_SHADOWS;
    ok(birthsign_helps_skill(&ch,
                             BIRTHSIGN_SHADOWS,
                             60,
                             22,
                             20),
       "Shadows turns a narrow skill failure into success");
    ok(!birthsign_helps_skill(&ch,
                              BIRTHSIGN_SHADOWS,
                              0,
                              2,
                              0),
       "Shadows does not grant unlearned skills");
    ok(!birthsign_helps_skill(&ch,
                              BIRTHSIGN_SHADOWS,
                              60,
                              19,
                              20),
       "Shadows does not claim an ordinary success");
    ch.level = 51;
    ch.hit = 25;
    ch.max_hit = 100;
    pc.birthsign = BIRTHSIGN_GRAND_STRUGGLE;
    ok(birthsign_damroll(&ch) == 4, "Grand Struggle grants level-scaled damroll at the threshold");
    ch.hit = 24;
    ok(birthsign_damroll(&ch) == 7 && birthsign_hitroll(&ch) == 3,
       "Grand Struggle adds combat bonuses below the health threshold");
    pc.birthsign = BIRTHSIGN_FUTILITY;
    ok(birthsign_saves(&ch) == -4, "Futility grants four save bonuses at level fifty-one");
    pc.birthsign = BIRTHSIGN_GREAT_EVIL;
    ch.alignment = -350;
    ok(birthsign_hitroll(&ch) == 4 && birthsign_damroll(&ch) == 4, "Great Evil rewards evil alignment");
    ch.alignment = 0;
    ok(birthsign_hitroll(&ch) == -4 && birthsign_damroll(&ch) == -4, "Great Evil penalizes neutral alignment");
    pc.birthsign = BIRTHSIGN_SUN;
    ch.alignment = 350;
    ok(birthsign_armor(&ch) == -12 && birthsign_saves(&ch) == -4, "Sun rewards good alignment");
    ch.alignment = 0;
    ok(birthsign_armor(&ch) == 12 && birthsign_saves(&ch) == 4, "Sun penalizes neutral alignment");
    pc.birthsign = BIRTHSIGN_NATURE;
    room.room_flags = 0;
    ok(birthsign_armor(&ch) == -12, "Nature improves armor outdoors");
    ok(birthsign_hitroll(&ch) == 0, "Nature does not improve hitroll outdoors");
    ok(birthsign_damroll(&ch) == 0, "Nature does not improve damroll outdoors");
    int nature_sectors[] = {SECT_FIELD,
                            SECT_FOREST,
                            SECT_HILLS,
                            SECT_MOUNTAIN,
                            SECT_WATER_SWIM,
                            SECT_AIR,
                            SECT_DESERT};
    bool all_reduced = true;
    for (size_t i = 0; i < sizeof(nature_sectors) / sizeof(nature_sectors[0]); i++) {
        if (birthsign_terrain_cost(&ch, nature_sectors[i], 6) != 1) {
            all_reduced = false;
        }
    }
    ok(all_reduced, "Nature reduces each eligible terrain cost to one");
    ok(birthsign_terrain_cost(&ch, SECT_CITY, 2) == 2, "Nature leaves city movement cost unchanged");
    ok(birthsign_terrain_cost(&ch, SECT_MAGELAB_SIMPLE, 0) == 0,
       "Nature leaves special sector movement cost unchanged");
    pc.birthsign = BIRTHSIGN_BATTLE;
    ok(birthsign_hitroll(&ch) == 2, "Battle grants two hitroll");
    ok(birthsign_damroll(&ch) == 2, "Battle grants two damroll");
    ok(birthsign_armor(&ch) == -8, "Battle grants minus eight armor class");
    ok(birthsign_terrain_cost(&ch, SECT_MOUNTAIN, 6) == 6, "Other birthsigns leave natural terrain cost unchanged");
    pc.birthsign = BIRTHSIGN_NATURE;
    room.room_flags = ROOM_INDOORS;
    ok(birthsign_armor(&ch) == 0, "Nature does not improve armor indoors");
    ok(birthsign_hitroll(&ch) == 0, "Nature does not improve hitroll indoors");
    ok(birthsign_damroll(&ch) == 0, "Nature does not improve damroll indoors");
    ch.level = 1;
    ch.hit = ch.max_hit = 100;
    pc.birthsign = BIRTHSIGN_FUTILITY;
    ok(birthsign_saves(&ch) == -1, "Futility grants its first save bonus at level one");
    ch.level = 14;
    ok(birthsign_saves(&ch) == -1, "Futility remains at one save bonus at level fourteen");
    ch.level = 15;
    ok(birthsign_saves(&ch) == -2, "Futility gains its second save bonus at level fifteen");
    ch.level = 30;
    ok(birthsign_saves(&ch) == -3, "Futility gains its third save bonus at level thirty");
    ch.level = 45;
    ok(birthsign_saves(&ch) == -4, "Futility gains its fourth save bonus at level forty-five");
    ch.level = 1;
    pc.birthsign = BIRTHSIGN_GRAND_STRUGGLE;
    ok(birthsign_damroll(&ch) == 1, "Grand Struggle grants its first damroll at level one");
    pc.birthsign = BIRTHSIGN_SUN;
    ch.alignment = 350;
    ok(birthsign_saves(&ch) == -1 && birthsign_armor(&ch) == -3,
       "Sun grants its first good-alignment bonus at level one");
    ch.alignment = 0;
    ok(birthsign_saves(&ch) == 1 && birthsign_armor(&ch) == 3, "Sun applies its first alignment penalty at level one");
    pc.birthsign = BIRTHSIGN_GREAT_EVIL;
    ch.alignment = -350;
    ok(birthsign_hitroll(&ch) == 1 && birthsign_damroll(&ch) == 1,
       "Great Evil grants its first evil-alignment bonus at level one");
    ch.alignment = 0;
    ok(birthsign_hitroll(&ch) == -1 && birthsign_damroll(&ch) == -1,
       "Great Evil applies its first alignment penalty at level one");
    ch.level = 14;
    pc.birthsign = BIRTHSIGN_GRAND_STRUGGLE;
    ok(birthsign_damroll(&ch) == 1, "Grand Struggle remains at one damroll at level fourteen");
    ch.level = 15;
    ok(birthsign_damroll(&ch) == 2, "Grand Struggle gains its second damroll at level fifteen");
    pc.birthsign = BIRTHSIGN_SUN;
    ch.alignment = 350;
    ok(birthsign_saves(&ch) == -2 && birthsign_armor(&ch) == -6, "Sun gains its second bonus at level fifteen");
    ch.alignment = 0;
    ok(birthsign_saves(&ch) == 2 && birthsign_armor(&ch) == 6, "Sun increases its penalty at level fifteen");
    pc.birthsign = BIRTHSIGN_GREAT_EVIL;
    ch.alignment = -350;
    ok(birthsign_hitroll(&ch) == 2 && birthsign_damroll(&ch) == 2,
       "Great Evil gains its second bonus at level fifteen");
    ch.alignment = 0;
    ok(birthsign_hitroll(&ch) == -2 && birthsign_damroll(&ch) == -2,
       "Great Evil increases its penalty at level fifteen");
    pc.birthsign = BIRTHSIGN_WINTER;
    ch.level = 20;
    ch.hit = ch.max_hit = 100;
    ch.mana = ch.max_mana = 100;
    ch.move = ch.max_move = 100;
    birthsign_refresh_resources(&ch);
    ok(ch.max_hit == 120, "Winter grants one maximum hit point per level");
    birthsign_refresh_resources(&ch);
    ok(ch.max_hit == 120, "refreshing birthsign resources does not stack bonuses");
    ch.level = 21;
    birthsign_refresh_resources(&ch);
    ok(ch.max_hit == 121, "Winter resource bonus follows level changes");
    pc.birthsign = BIRTHSIGN_WINTER_WOLF;
    birthsign_refresh_resources(&ch);
    ok(ch.max_hit == 100 && ch.max_move == 142, "resource refresh replaces the prior sign's bonus");
    pc.birthsign = BIRTHSIGN_DARK_SHADES;
    birthsign_refresh_resources(&ch);
    ok(ch.max_move == 100 && ch.max_mana == 142, "Dark Shades grants two maximum mana per level");
    pc.birthsign = BIRTHSIGN_NONE;
    birthsign_refresh_resources(&ch);
    ok(!birthsign_blocks_malady(&ch, 1), "other signs do not resist blindness and curse");
    CHAR_DATA *reset_player = new_char();
    reset_player->pcdata = new_pcdata();
    reset_player->level = 20;
    reset_player->pcdata->birthsign = BIRTHSIGN_WINTER;
    reset_player->pcdata->perm_hit = 100;
    reset_player->pcdata->perm_mana = 100;
    reset_player->pcdata->perm_move = 100;
    reset_char(reset_player);
    ok(reset_player->max_hit == 120, "character reset applies the winter resource bonus");
    reset_char(reset_player);
    ok(reset_player->max_hit == 120, "repeated character reset does not stack resource bonuses");
    ok(reset_player->pcdata->perm_hit == 100, "birthsign resource bonus does not change permanent level gains");
    free_char(reset_player);
    pc.birthsign = BIRTHSIGN_ANCIENT_DARKNESS;
    ok(birthsign_blocks_malady(&ch, 24), "Ancient Darkness resists a roll at the 25 percent boundary");
    ok(!birthsign_blocks_malady(&ch, 25), "Ancient Darkness does not resist a roll above 25 percent");
    pc.birthsign = BIRTHSIGN_NONE;
    bank_save_test_success = false;
    do_birthsign(&ch, "dragon");
    ok(pc.birthsign == BIRTHSIGN_NONE, "birthsign selection is undone if saving fails");
    do_birthsign(&ch, "winter");
    ok(pc.birthsign == BIRTHSIGN_NONE && ch.max_hit == 100,
       "a failed birthsign save also removes the temporary resource bonus");
    bank_save_test_active = false;
    GC_FREE(d.outbuf);
}

#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../src/act_comm.h"
#include "../src/affect.h"
#include "../src/area.h"
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/db.h"
#include "../src/handler.h"
#include "../src/fight.h"
#include "../src/magic.h"
#include "../src/skills.h"
#include "../src/mercenary.h"
#include "../src/recycle.h"
#include "../src/room.h"
#include "../src/string_util.h"

static int mercenary_lifecycle_child(int scenario) {
    AREA_DATA area = {0};
    ROOM_INDEX_DATA owner_room = {.vnum = 19900, .area = &area};
    ROOM_INDEX_DATA merc_room = {.vnum = 19901, .area = &area};
    MOB_INDEX_DATA prototype = {0};
    if ((scenario >= 10 && scenario <= 15) || scenario == 21 || (scenario >= 35 && scenario <= 39) ||
        (scenario >= 42 && scenario <= 49) || (scenario >= 55 && scenario <= 60)) {
        owner_room.vnum = MERCENARY_OFFICE_VNUM;
    }
    prototype.vnum = (scenario >= 10 && scenario <= 15) || scenario == 21 || (scenario >= 35 && scenario <= 39) ||
                             (scenario >= 42 && scenario <= 49) || (scenario >= 55 && scenario <= 60)
                         ? MERCENARY_GUARDIAN_VNUM
                         : 19902;
    prototype.new_format = true;
    prototype.act = ACT_IS_NPC;
    prototype.level = 10;
    if ((scenario >= 35 && scenario <= 39) || scenario == 40 || scenario == 41) {
        prototype.level = 51;
        prototype.hit[0] = prototype.hit[1] = 1;
        prototype.hit[2] = 4999;
        prototype.mana[0] = prototype.mana[1] = 1;
        prototype.mana[2] = 999;
        prototype.damage[0] = 3;
        prototype.damage[1] = 8;
        prototype.damage[2] = 25;
        prototype.hitroll = 20;
        for (int i = 0; i < 4; i++) {
            prototype.ac[i] = -25;
        }
    }
    prototype.race = race_lookup("human");
    prototype.player_name = "test mercenary";
    prototype.short_descr = "a test mercenary";
    prototype.long_descr = "A test mercenary is here.";
    prototype.description = "A test mercenary.";
    prototype.material = "flesh";
    prototype.next = mob_index_hash[prototype.vnum % MAX_KEY_HASH];
    mob_index_hash[prototype.vnum % MAX_KEY_HASH] = &prototype;
    owner_room.next = room_index_hash[owner_room.vnum % MAX_KEY_HASH];
    room_index_hash[owner_room.vnum % MAX_KEY_HASH] = &owner_room;
    merc_room.next = room_index_hash[merc_room.vnum % MAX_KEY_HASH];
    room_index_hash[merc_room.vnum % MAX_KEY_HASH] = &merc_room;
    CHAR_DATA *owner = new_char();
    owner->pcdata = new_pcdata();
    owner->level = 51;
    if ((scenario >= 35 && scenario <= 39) || scenario == 40 || scenario == 41) {
        owner->level = scenario == 38 ? 51 : (scenario == 39 ? 19 : 20);
    }
    owner->name = str_dup("testowner");
    owner->next = char_list;
    char_list = owner;
    char_to_room(owner, &owner_room);
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[0];
    contract->active = true;
    contract->role = MERCENARY_GUARDIAN;
    contract->vnum = prototype.vnum;
    contract->room_vnum = merc_room.vnum;
    contract->ticks = 71;
    contract->hit = 321;
    contract->max_hit = 1000;
    contract->mana = 200;
    contract->max_mana = 500;
    if (scenario == 40) {
        contract->max_hit = 5000;
        contract->max_mana = 1000;
    } else if (scenario == 41) {
        contract->stat_level = 10;
        contract->max_hit = 1020;
        contract->max_mana = 196;
        contract->mana = 150;
    }
    contract->move = 120;
    contract->max_move = 300;
    contract->position = POS_FIGHTING;
    if (scenario == 23) {
        merc_room.room_flags = ROOM_IMP_ONLY;
    } else if (scenario == 24) {
        contract->room_vnum = 29998;
    }
    if (scenario == 20) {
        owner->id = 123456;
        AFFECT_DATA *affect = new_affect();
        affect->type = skill_lookup("bless");
        affect->where = TO_AFFECTS;
        affect->duration = 5;
        affect->location = APPLY_HIT;
        affect->modifier = 10;
        affect->caster_id = -1;
        contract->affects = affect;
        AFFECT_DATA *flash = new_affect();
        flash->type = skill_lookup("bless");
        flash->where = TO_AFFECTS;
        flash->duration = 2;
        flash->location = APPLY_HITROLL;
        flash->modifier = 1;
        flash->caster_id = -1;
        contract->flash_affects = flash;
    }
    if (scenario == 32) {
        owner->level = 37;
    }
    mercenary_restore(owner);
    CHAR_DATA *mob = contract->mobile;
    if (scenario == 23 || scenario == 24) {
        return contract->active && !mob && contract->ticks == 71 ? 0 : 1;
    }
    if (!mob) {
        return 1;
    }
    if (scenario == 40) {
        return mob->max_hit == 1960 && mob->hit == 321 && mob->max_mana == 392 && mob->mana == 200 ? 0 : 1;
    }
    if (scenario == 41) {
        return mob->max_hit == 2000 && mob->hit == 321 && mob->max_mana == 392 && mob->mana == 150 ? 0 : 1;
    }
    if (scenario == 0) {
        return mob->in_room == &merc_room && mob->hit == 321 && mob->max_hit == 1000 && mob->position == POS_STANDING &&
                       mob->master == owner && is_same_group(mob, owner)
                   ? 0
                   : 1;
    }
    if (scenario == 1) {
        mercenary_restore(owner);
        return contract->mobile == mob && prototype.count == 1 ? 0 : 1;
    }
    if (scenario == 2) {
        mob->hit = 111;
        MERCENARY_CONTRACT snapshot;
        return mercenary_snapshot(contract, &snapshot) && snapshot.hit == 111 && snapshot.room_vnum == merc_room.vnum &&
                       contract->hit == 321
                   ? 0
                   : 1;
    }
    if (scenario == 3) {
        extract_char(mob, true);
        return !contract->active && !contract->mobile ? 0 : 1;
    }
    if (scenario == 4) {
        mercenary_owner_extracted(owner);
        return contract->active && !contract->mobile && prototype.count == 0 ? 0 : 1;
    }
    if (scenario == 5) {
        owner->desc = NULL;
        return !mercenary_tick(mob) && contract->ticks == 70 ? 0 : 1;
    }
    if (scenario == 6) {
        contract->ticks = 1;
        mob->fighting = owner;
        if (mercenary_tick(mob) || !contract->active || contract->ticks != 0) {
            return 1;
        }
        mob->fighting = NULL;
        return mercenary_depart_if_expired(mob) && !contract->active ? 0 : 1;
    }
    if (scenario == 7) {
        contract->ticks = 1;
        owner->vault_gold = 1000;
        owner->gold = 500;
        owner->pcdata->mercenary_auto_renew = true;
        return !mercenary_tick(mob) && contract->ticks == 72 && owner->vault_gold == 0 && owner->gold == 500 ? 0 : 1;
    }
    if ((scenario >= 10 && scenario <= 15) || scenario == 21 || (scenario >= 35 && scenario <= 39) ||
        (scenario >= 42 && scenario <= 49) || (scenario >= 55 && scenario <= 60)) {
        MOB_INDEX_DATA clerk_index = {.vnum = MERCENARY_CLERK_VNUM};
        CHAR_DATA *clerk = new_char();
        clerk->act = ACT_IS_NPC;
        clerk->pIndexData = &clerk_index;
        clerk->position = POS_STANDING;
        clerk->name = str_dup("clerk");
        char_to_room(clerk, &owner_room);
        owner->vault_gold = scenario == 11 ? 999 : 2000;
        owner->gold = scenario == 11 ? 0 : 777;
        if (scenario == 12) {
            owner->pcdata->mercenaries[1].active = true;
            owner->pcdata->mercenaries[2].active = true;
            return !mercenary_hire(owner, MERCENARY_GUARDIAN) && owner->vault_gold == 2000 ? 0 : 1;
        }
        if (scenario == 13) {
            clerk->position = POS_SLEEPING;
            return !mercenary_hire(owner, MERCENARY_GUARDIAN) && owner->vault_gold == 2000 ? 0 : 1;
        }
        if (scenario == 11) {
            return !mercenary_hire(owner, MERCENARY_GUARDIAN) && owner->vault_gold == 999 ? 0 : 1;
        }
        if (scenario == 21) {
            owner->vault_gold = 3000;
        }
        if (scenario >= 55 && scenario <= 60) {
            if (scenario == 55 || scenario == 59) {
                owner->vault_gold = 0;
                owner->gold = 1000;
            } else if (scenario == 56) {
                owner->vault_gold = 1200;
                owner->gold = 500;
            } else if (scenario == 57) {
                owner->vault_gold = 300;
                owner->gold = 900;
            } else {
                owner->vault_gold = 300;
                owner->gold = 699;
            }
            if (scenario == 59) {
                DESCRIPTOR_DATA descriptor = {0};
                char output[1024] = {0};
                descriptor.character = owner;
                descriptor.outbuf = output;
                descriptor.outsize = sizeof(output);
                owner->desc = &descriptor;
                char input[] = "hire guardian";
                do_mercenary(owner, input);
                return strstr(output, "You hire a mercenary") ? 0 : 1;
            }
            bool hired = mercenary_hire(owner, MERCENARY_GUARDIAN);
            if (scenario == 55) {
                return hired && owner->gold == 0 ? 0 : 1;
            }
            if (scenario == 56) {
                return hired && owner->vault_gold == 200 && owner->gold == 500 ? 0 : 1;
            }
            if (scenario == 57) {
                return hired && owner->vault_gold == 0 && owner->gold == 200 ? 0 : 1;
            }
            if (scenario == 58) {
                return !hired ? 0 : 1;
            }
            return owner->vault_gold == 300 && owner->gold == 699 ? 0 : 1;
        }
        if (scenario >= 42 && scenario <= 47) {
            static const int levels[] = {19,
                                         20,
                                         34,
                                         35,
                                         50,
                                         51};
            int index = scenario - 42;
            owner->level = levels[index];
            if (index < 2) {
                mercenary_dismiss(owner, 0);
            } else if (index >= 4) {
                owner->pcdata->mercenaries[1].active = true; /* Also count unavailable hires. */
            }
            bool hired = mercenary_hire(owner, MERCENARY_GUARDIAN);
            bool expected = (index % 2) == 1;
            return hired == expected ? 0 : 1;
        }
        if (scenario == 48) {
            owner->level = 34;
            mercenary_hire(owner, MERCENARY_GUARDIAN);
            return owner->vault_gold == 2000 ? 0 : 1;
        }
        if (scenario == 49) {
            owner->level = 34;
            DESCRIPTOR_DATA descriptor = {0};
            char output[1024] = {0};
            descriptor.character = owner;
            descriptor.outbuf = output;
            descriptor.outsize = sizeof(output);
            owner->desc = &descriptor;
            char input[] = "hire guardian";
            do_mercenary(owner, input);
            return strstr(output, "level 20, two at level 35, and three at level 51") ? 0 : 1;
        }
        if (scenario >= 35 && scenario <= 39) {
            mercenary_dismiss(owner, 0);
        }
        if (scenario == 39) {
            return !mercenary_hire(owner, MERCENARY_GUARDIAN) ? 0 : 1;
        }
        if (!mercenary_hire(owner, MERCENARY_GUARDIAN)) {
            return 1;
        }
        MERCENARY_CONTRACT *hired = &owner->pcdata->mercenaries[scenario >= 35 && scenario <= 39 ? 0 : 1];
        if (scenario == 38) {
            return hired->mobile->max_hit == 5000 && hired->mobile->max_mana == 1000 && hired->mobile->damage[1] == 8 &&
                           hired->mobile->damroll == 25 && hired->mobile->hitroll == 20 &&
                           hired->mobile->armor[0] == -25
                       ? 0
                       : 1;
        }
        if (scenario == 35) {
            return hired->mobile->level == 20 && hired->mobile->max_hit == 1960 && hired->mobile->hit == 1960 &&
                           hired->mobile->max_mana == 392 && hired->mobile->damage[1] == 3 &&
                           hired->mobile->damroll == 9 && hired->mobile->hitroll == 7 && hired->mobile->armor[0] == -9
                       ? 0
                       : 1;
        }
        if (scenario == 36 || scenario == 37) {
            hired->mobile->hit = 100;
            hired->mobile->mana = 50;
            if (scenario == 37) {
                hired->mobile->max_hit += 40;
                hired->mobile->damroll += 7;
            }
            owner->level = 30;
            mercenary_update_levels(owner);
            if (scenario == 36) {
                return hired->mobile->max_hit == 2941 && hired->mobile->hit == 100 && hired->mobile->max_mana == 588 &&
                               hired->mobile->mana == 50
                           ? 0
                           : 1;
            }
            return hired->mobile->max_hit == 2981 && hired->mobile->damroll == 21 ? 0 : 1;
        }
        if (scenario == 21) {
            if (!mercenary_hire(owner, MERCENARY_GUARDIAN)) {
                return 1;
            }
            MERCENARY_CONTRACT *second = &owner->pcdata->mercenaries[2];
            owner->pcdata->mercenary_auto_renew = true;
            hired->ticks = second->ticks = 1;
            hired->mobile->fighting = second->mobile->fighting = owner;
            mercenary_tick(hired->mobile);
            mercenary_tick(second->mobile);
            return hired->ticks == MERCENARY_DURATION && second->ticks == 0 && owner->vault_gold == 0 ? 0 : 1;
        }
        if (scenario == 10) {
            return hired->active && hired->mobile && hired->mobile->master == owner &&
                           hired->ticks == MERCENARY_DURATION && owner->vault_gold == 1000 && owner->gold == 777
                       ? 0
                       : 1;
        }
        if (scenario == 14) {
            hired->mobile->hit = 10;
            return mercenary_renew(owner, 1) && hired->ticks == 2 * MERCENARY_DURATION && owner->vault_gold == 0 &&
                           hired->mobile->hit == 10
                       ? 0
                       : 1;
        }
        return mercenary_dismiss(owner, 1) && !hired->active && !hired->mobile && owner->vault_gold == 1000 ? 0 : 1;
    }
    if (scenario == 28) {
        owner->next = NULL;
        descriptor_list = NULL;
        bank_save_test_active = true;
        bank_save_test_real = false;
        bank_save_test_success = false;
        char argument[] = "none";
        force_quit(owner, argument);
        return IS_VALID(owner) && contract->active && contract->mobile == mob ? 0 : 1;
    }
    if (scenario == 26) {
        CHAR_DATA *leader = new_char();
        leader->name = str_dup("leader");
        leader->pcdata = new_pcdata();
        leader->next = char_list;
        char_list = leader;
        char_to_room(leader, &owner_room);
        owner->master = leader;
        add_to_group(owner, leader);
        die_follower(leader);
        return is_same_group(mob, owner) && !is_same_group(mob, leader) ? 0 : 1;
    }
    if (scenario == 27) {
        CHAR_DATA *attacker = new_char();
        attacker->act = ACT_IS_NPC;
        attacker->fighting = mob;
        char_to_room(attacker, &merc_room);
        contract->ticks = 0;
        if (mercenary_depart_if_expired(mob) || !contract->active) {
            return 1;
        }
        attacker->fighting = NULL;
        return mercenary_depart_if_expired(mob) && !contract->active ? 0 : 1;
    }
    if (scenario == 25) {
        DESCRIPTOR_DATA descriptor = {0};
        char output[1024] = {0};
        descriptor.character = owner;
        descriptor.outbuf = output;
        descriptor.outsize = sizeof(output);
        owner->desc = &descriptor;
        char input[] = "auto on";
        do_mercenary(owner, input);
        return owner->pcdata->mercenary_auto_renew && strstr(output, "enabled") ? 0 : 1;
    }
    if (scenario == 22) {
        CHAR_DATA player = {0};
        player.hit = 100;
        set_fighting(mob, &player);
        return mob->fighting == NULL && is_safe_spell(mob, &player, true, 0) &&
                       !damage(mob,
                               &player,
                               20,
                               0,
                               0,
                               false,
                               false) &&
                       player.hit == 100
                   ? 0
                   : 1;
    }
    if (scenario == 20) {
        return mob->hit == 321 && mob->max_hit == 1000 && mob->affected && mob->flash_affected &&
                       mob->affected->caster_id == owner->id && mob->flash_affected->caster_id == owner->id &&
                       mob->flash_affected->duration == 2
                   ? 0
                   : 1;
    }
    if (scenario == 19) {
        CHAR_DATA *leader = new_char();
        leader->name = str_dup("leader");
        leader->pcdata = new_pcdata();
        add_to_group(owner, leader);
        if (!is_same_group(mob, leader)) {
            return 1;
        }
        remove_from_group(owner);
        return is_same_group(mob, owner) && !is_same_group(mob, leader) ? 0 : 1;
    }
    if (scenario >= 16 && scenario <= 18) {
        char_from_room(mob);
        char_to_room(mob, &owner_room);
        owner_room.light = 1;
        owner->hit = 20;
        owner->max_hit = 100;
        owner->position = POS_STANDING;
        mob->mana = mob->max_mana = 500;
        mob->level = 60;
        if (scenario == 16 || scenario == 17) {
            contract->role = MERCENARY_HEALER;
            if (scenario == 17) {
                CHAR_DATA *attacker = new_char();
                attacker->name = str_dup("enemyplayer");
                attacker->fighting = owner;
                char_to_room(attacker, &owner_room);
            }
            mercenary_combat_action(mob);
            return scenario == 16 ? (owner->hit > 20 ? 0 : 1) : (owner->hit == 20 ? 0 : 1);
        }
        contract->role = MERCENARY_GUARDIAN;
        MOB_INDEX_DATA enemy_index = {.vnum = 19903};
        CHAR_DATA *enemy = new_char();
        enemy->act = ACT_IS_NPC;
        enemy->pIndexData = &enemy_index;
        enemy->name = str_dup("enemy");
        enemy->short_descr = str_dup("an enemy");
        enemy->position = POS_FIGHTING;
        char_to_room(enemy, &owner_room);
        owner->fighting = enemy;
        enemy->fighting = owner;
        gsn_rescue = skill_lookup("rescue");
        mercenary_combat_action(mob);
        return enemy->fighting == mob ? 0 : 1;
    }
    if (scenario == 50 || scenario == 51 || scenario == 52) {
        char_from_room(mob);
        char_to_room(mob, &owner_room);
        owner_room.light = 1;
        owner->hit = owner->max_hit = 100;
        owner->position = POS_STANDING;
        mob->hit = mob->max_hit;
        mob->mana = mob->max_mana = 500;
        mob->level = 60;
        contract->role = MERCENARY_HEALER;
        gsn_blindness = skill_lookup("blindness");
        gsn_curse = skill_lookup("curse");
        int condition = scenario == 50 ? gsn_blindness : scenario == 51 ? gsn_curse : skill_lookup("eye gouge");
        AFFECT_DATA affect = {0};
        affect.type = condition;
        affect.where = TO_AFFECTS;
        affect.level = 1;
        affect.duration = 3;
        affect_to_char(owner, &affect);
        mercenary_combat_action(mob);
        return mob->mana < 500 ? 0 : 1;
    }
    if (scenario == 32) {
        return mob->level == 37 ? 0 : 1;
    }
    if (scenario == 33) {
        owner->level = 42;
        mercenary_update_levels(owner);
        return mob->level == 42 ? 0 : 1;
    }
    if (scenario == 34) {
        owner->level = 28;
        mercenary_tick(mob);
        return mob->level == 28 ? 0 : 1;
    }
    if (scenario == 30 || scenario == 31) {
        DESCRIPTOR_DATA descriptor = {0};
        char output[2048] = {0};
        descriptor.character = owner;
        descriptor.outbuf = output;
        descriptor.outsize = sizeof(output);
        descriptor.connected = CON_PLAYING;
        owner->desc = &descriptor;
        owner->position = POS_STANDING;
        char_from_room(owner);
        char_to_room(owner, &merc_room);
        mob->race = race_lookup("giant");
        if (scenario == 30) {
            mercenary_death_line(mob);
            return strstr(output, "My watch is ended") ? 0 : 1;
        }
        owner->fighting = mob;
        for (int i = 0; i < 200; i++) {
            contract->ticks = 72;
            mercenary_tick(mob);
        }
        return !strstr(output, "says") ? 0 : 1;
    }
    if (scenario == 50 || scenario == 51) {
        DESCRIPTOR_DATA descriptor = {0};
        char output[1024] = {0};
        descriptor.character = owner;
        descriptor.outbuf = output;
        descriptor.outsize = sizeof(output);
        owner->desc = &descriptor;
        contract->identity = 4;
        if (scenario == 51) {
            contract->mobile = NULL;
        }
        char input[] = "status";
        do_mercenary(owner, input);
        return strstr(output, scenario == 50 ? "a test mercenary" : "Hroth the giant guardian") ? 0 : 1;
    }
    if (scenario == 52 || scenario == 53) {
        SET_BIT(owner->mhs, MHS_HIGHLANDER);
        die_follower(owner);
        if (scenario == 52) {
            return mob->master == owner && IS_AFFECTED(mob, AFF_CHARM) ? 0 : 1;
        }
        return is_same_group(mob, owner) ? 0 : 1;
    }
    if (scenario == 54) {
        accounts_ready = true;
        owner->pcdata->confirm_delete = true;
        bank_save_test_active = true;
        bank_save_test_real = false;
        bank_save_test_success = false;
        bank_save_test_calls = 0;
        char argument[] = "";
        do_delete(owner, argument);
        return !IS_VALID(owner) && bank_save_test_calls == 0 ? 0 : 1;
    }
    if (scenario == 29) {
        CHAR_DATA enemy = {.act = ACT_IS_NPC, .in_room = &merc_room};
        mob->fighting = &enemy;
        int movement = mob->move;
        mercenary_owner_fled(owner, &merc_room);
        return mob->move < movement && mob->in_room == &merc_room ? 0 : 1;
    }
    if (scenario == 9) {
        CHAR_DATA player = {0};
        CHAR_DATA pet = {.act = ACT_IS_NPC, .master = &player};
        return mercenary_blocks_pvp(mob, &player) && mercenary_blocks_pvp(&player, mob) &&
                       mercenary_blocks_pvp(mob, &pet) && !mercenary_blocks_pvp(mob, mob)
                   ? 0
                   : 1;
    }
    contract->ticks = 1;
    owner->vault_gold = 999;
    owner->pcdata->mercenary_auto_renew = true;
    mob->fighting = owner;
    if (mercenary_tick(mob) || contract->ticks != 0 || owner->vault_gold != 999) {
        return 1;
    }
    owner->vault_gold = 1000;
    return !mercenary_tick(mob) && contract->ticks == 0 && owner->vault_gold == 1000 ? 0 : 1;
}

static int mercenary_player_file_child(bool unnamed) {
    char directory[] = "/tmp/mhs-merc-save-XXXXXX";
    if (!mkdtemp(directory)) {
        return 1;
    }
    snprintf(bank_test_directory, sizeof(bank_test_directory), "%s", directory);
    bank_test_paths = true;
    string_space = GC_MALLOC(4500000);
    top_string = string_space;
    fBootDb = false;
    AREA_DATA area = {0};
    ROOM_INDEX_DATA owner_room = {.vnum = 19880, .area = &area};
    ROOM_INDEX_DATA merc_room = {.vnum = 19881, .area = &area};
    MOB_INDEX_DATA prototype = {0};
    prototype.vnum = 19882;
    prototype.new_format = true;
    prototype.act = ACT_IS_NPC;
    prototype.level = 10;
    prototype.race = race_lookup("human");
    prototype.player_name = "test mercenary";
    prototype.short_descr = "a test mercenary";
    prototype.long_descr = "A test mercenary is here.";
    prototype.description = "A test mercenary.";
    prototype.material = "flesh";
    prototype.next = mob_index_hash[prototype.vnum % MAX_KEY_HASH];
    mob_index_hash[prototype.vnum % MAX_KEY_HASH] = &prototype;
    owner_room.next = room_index_hash[owner_room.vnum % MAX_KEY_HASH];
    room_index_hash[owner_room.vnum % MAX_KEY_HASH] = &owner_room;
    merc_room.next = room_index_hash[merc_room.vnum % MAX_KEY_HASH];
    room_index_hash[merc_room.vnum % MAX_KEY_HASH] = &merc_room;
    char output[8192] = {0};
    DESCRIPTOR_DATA source = {
        .connected = CON_PLAYING, .host = "127.0.0.1", .outbuf = output, .outsize = sizeof(output)};
    char name[] = "Mercfixture";
    if (__real_load_char_obj(&source, name)) {
        return 1;
    }
    CHAR_DATA *owner = source.character;
    owner->pcdata->email = str_dup("");
    owner->vault_gold = 4321;
    owner->next = char_list;
    char_list = owner;
    char_to_room(owner, &owner_room);
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[0];
    contract->active = true;
    contract->role = MERCENARY_GUARDIAN;
    contract->identity = 4;
    contract->vnum = prototype.vnum;
    contract->room_vnum = merc_room.vnum;
    contract->ticks = 31;
    contract->hit = 600;
    contract->max_hit = 1000;
    contract->mana = contract->max_mana = 200;
    contract->move = contract->max_move = 100;
    contract->position = POS_STANDING;
    mercenary_restore(owner);
    if (!contract->mobile) {
        return 1;
    }
    contract->mobile->hit = 123;
    if (unnamed) {
        AFFECT_DATA *affect = new_affect();
        affect->type = -1;
        affect->where = TO_VULN;
        affect->duration = 1;
        affect->bitvector = VULN_DISTRACTION;
        affect_to_char(contract->mobile, affect);
        free_affect(affect);
    }
    if (!__real_save_char_obj(owner)) {
        return 1;
    }
    mercenary_owner_extracted(owner);
    owner->desc = NULL;
    extract_char(owner, true);
    DESCRIPTOR_DATA loaded = {.connected = CON_PLAYING, .host = "127.0.0.1"};
    if (!__real_load_char_obj(&loaded, name) || !loaded.character) {
        return 1;
    }
    CHAR_DATA *restored = loaded.character;
    restored->next = char_list;
    char_list = restored;
    char_to_room(restored, &owner_room);
    mercenary_restore(restored);
    MERCENARY_CONTRACT *record = &restored->pcdata->mercenaries[0];
    bool valid = restored->vault_gold == 4321 && record->ticks == 31 && record->mobile && record->mobile->hit == 123 &&
                 record->mobile->in_room == &merc_room && record->identity == 4 &&
                 record->mobile->race == race_lookup("giant") &&
                 strcmp(record->mobile->short_descr, "Hroth the giant guardian") == 0 && prototype.count == 1;
    if (unnamed) {
        valid = record->mobile && record->mobile->affected && record->mobile->affected->type == -1 &&
                IS_SET(record->mobile->vuln_flags, VULN_DISTRACTION);
    }
    char path[1024];
    snprintf(path,
             sizeof(path),
             "%s/%s",
             directory,
             name);
    unlink(path);
    rmdir(directory);
    return valid ? 0 : 1;
}

static bool mercenary_player_file_case(bool unnamed) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        alarm(5);
        _exit(mercenary_player_file_child(unnamed));
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool mercenary_lifecycle_case(int scenario) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        alarm(5);
        _exit(mercenary_lifecycle_child(scenario));
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

void run_mercenary_tests(void) {
    ok(mercenary_lifecycle_case(0), "mercenary restores in its saved room with saved resources");
    ok(mercenary_lifecycle_case(1), "repeated restoration does not create a duplicate mercenary");
    ok(mercenary_lifecycle_case(2), "player save snapshots current mercenary state without mutating the contract");
    ok(mercenary_lifecycle_case(3), "extracting a mercenary ends its contract");
    ok(mercenary_lifecycle_case(4), "extracting an owner removes the live mercenary and retains its contract");
    ok(mercenary_lifecycle_case(5), "a link-dead owner's mercenary contract keeps ticking");
    ok(mercenary_lifecycle_case(6), "an expired mercenary remains in combat and departs afterward");
    ok(mercenary_lifecycle_case(7), "automatic renewal charges vault gold and leaves carried gold untouched");
    ok(mercenary_lifecycle_case(8), "a failed automatic renewal is not retried during the final fight");
    ok(mercenary_lifecycle_case(9), "mercenaries cannot attack or be attacked by player-controlled characters");
    ok(mercenary_lifecycle_case(10), "hiring creates a grouped mercenary and charges only vault gold");
    ok(mercenary_lifecycle_case(11), "hiring fails without enough vault gold");
    ok(mercenary_lifecycle_case(12), "hiring cannot exceed three contracts");
    ok(mercenary_lifecycle_case(13), "hiring requires an awake clerk at the office");
    ok(mercenary_lifecycle_case(14), "manual renewal extends the contract without healing the mercenary");
    ok(mercenary_lifecycle_case(15), "dismissing a mercenary ends its contract without refund");
    ok(mercenary_lifecycle_case(16), "a healer tends an injured group member");
    ok(mercenary_lifecycle_case(17), "a healer does not heal an owner attacked by a player");
    ok(mercenary_lifecycle_case(50), "a healer treats blindness on an uninjured group member");
    ok(mercenary_lifecycle_case(51), "a healer treats a curse on an uninjured group member");
    ok(mercenary_lifecycle_case(52), "a healer treats eye gouge on an uninjured group member");
    ok(mercenary_lifecycle_case(18), "a guardian rescues its owner from an attacking mobile");
    ok(mercenary_lifecycle_case(19), "a mercenary follows its owner between groups");
    ok(mercenary_lifecycle_case(20), "restoration preserves resources and owner-cast normal and flash affects");
    ok(mercenary_lifecycle_case(21), "simultaneous renewal continues while vault gold remains");
    ok(mercenary_lifecycle_case(22), "combat entry, area spells, and damage respect the PvP restriction");
    ok(mercenary_lifecycle_case(23), "an inaccessible saved room retains the contract without spawning a mercenary");
    ok(mercenary_lifecycle_case(24), "a missing saved room retains the contract without spawning a mercenary");
    ok(mercenary_lifecycle_case(25), "the mercenary command enables automatic renewal");
    ok(mercenary_lifecycle_case(26), "a group leader's departure keeps mercenaries with their owners");
    ok(mercenary_lifecycle_case(27), "an expired mercenary waits while an enemy is attacking them");
    ok(mercenary_lifecycle_case(28), "a failed normal save prevents quitting with an active mercenary");
    ok(mercenary_lifecycle_case(29), "a fighting mercenary tries to flee when its employer escapes");
    ok(mercenary_lifecycle_case(30), "a dying mercenary speaks in their race's voice");
    ok(mercenary_lifecycle_case(31), "idle mercenary chatter is suppressed during combat");
    ok(mercenary_lifecycle_case(32), "a restored mercenary matches the employer's level");
    ok(mercenary_lifecycle_case(33), "mercenaries match their employer after leveling");
    ok(mercenary_lifecycle_case(34), "a mercenary matches later changes to its employer's level");
    ok(mercenary_lifecycle_case(35), "new mercenary combat stats scale to the employer's level");
    ok(mercenary_lifecycle_case(36), "level scaling preserves a mercenary's current health and mana");
    ok(mercenary_lifecycle_case(37), "level scaling preserves bonuses to mercenary stats");
    ok(mercenary_lifecycle_case(38), "level 51 mercenaries retain their role prototype strength");
    ok(mercenary_lifecycle_case(39), "players below level 20 cannot hire mercenaries");
    ok(mercenary_lifecycle_case(40), "legacy mercenary resources scale on restoration without healing");
    ok(mercenary_lifecycle_case(41), "restoration adjusts saved resources for an employer's changed level");
    ok(mercenary_lifecycle_case(42), "level 19 cannot hire a first mercenary");
    ok(mercenary_lifecycle_case(43), "level 20 can hire a first mercenary");
    ok(mercenary_lifecycle_case(44), "level 34 cannot hire a second mercenary");
    ok(mercenary_lifecycle_case(45), "level 35 can hire a second mercenary");
    ok(mercenary_lifecycle_case(46), "level 50 cannot hire a third mercenary, including unavailable contracts");
    ok(mercenary_lifecycle_case(47), "level 51 can hire a third mercenary");
    ok(mercenary_lifecycle_case(48), "a rejected hire does not spend vault gold");
    ok(mercenary_lifecycle_case(49), "the hire command explains the level limits");
    ok(mercenary_lifecycle_case(50), "mercenary status identifies live hires by name");
    ok(mercenary_lifecycle_case(51), "mercenary status identifies unavailable hires by name");
    ok(mercenary_lifecycle_case(52), "Highlander follower cleanup preserves a mercenary's master and charm");
    ok(mercenary_lifecycle_case(53), "Highlander follower cleanup keeps a mercenary in its owner's group");
    ok(mercenary_lifecycle_case(54), "character deletion extracts an owner without attempting a save");
    ok(mercenary_lifecycle_case(55), "a mercenary can be hired with carried gold");
    ok(mercenary_lifecycle_case(56), "hiring uses vault gold before carried gold");
    ok(mercenary_lifecycle_case(57), "hiring can combine vault gold and carried gold");
    ok(mercenary_lifecycle_case(58), "hiring fails when combined gold is insufficient");
    ok(mercenary_lifecycle_case(59), "the hire command accepts carried gold");
    ok(mercenary_lifecycle_case(60), "an unaffordable hire leaves both gold balances unchanged");
    ok(mercenary_player_file_case(false), "a player-file save and reload restores live mercenary state and location");
    ok(mercenary_player_file_case(true), "a player with an unnamed mercenary affect can save and restore it");
}

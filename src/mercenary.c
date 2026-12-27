#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mercenary.h"
#include "act_comm.h"
#include "affect.h"
#include "character.h"
#include "comm.h"
#include "const.h"
#include "db.h"
#include "handler.h"
#include "fight.h"
#include "interp.h"
#include "input.h"
#include "string_util.h"
#include "magic.h"
#include "skills.h"
#include "update.h"
#include "recycle.h"
#include "room.h"
#include "util.h"

typedef struct {
    const char *race;
    const char *name;
    int sex;
} MERCENARY_IDENTITY;

/* Saved identity numbers refer to these entries. Append new entries; do not reorder them. */
static const MERCENARY_IDENTITY identities[3][9] = {
    {{"ogre", "Grom", 1},
     {"ogre", "Urga", 2},
     {"ogre", "Mogra", 2},
     {"giant", "Hroth", 1},
     {"giant", "Ylva", 2},
     {"giant", "Thorgar", 1},
     {"rockbiter", "Crag", 1},
     {"rockbiter", "Flint", 1},
     {"rockbiter", "Shale", 2}},
    {{"elf", "Aelira", 2},
     {"elf", "Elandor", 1},
     {"elf", "Sylwen", 2},
     {"human", "Elise", 2},
     {"human", "Tomas", 1},
     {"human", "Mira", 2},
     {"gnome", "Tilda", 2},
     {"gnome", "Perrin", 1},
     {"gnome", "Nimblewick", 1}},
    {{"dwarf", "Torik", 1},
     {"dwarf", "Brynja", 2},
     {"dwarf", "Dorin", 1},
     {"lasher", "Veshra", 2},
     {"lasher", "Kazrak", 1},
     {"lasher", "Zareth", 1},
     {"yinn", "Karesh", 1},
     {"yinn", "Zahra", 2},
     {"yinn", "Naziri", 2}},
};

static void apply_identity(CHAR_DATA *mobile, const MERCENARY_CONTRACT *contract) {
    if (contract->role < MERCENARY_GUARDIAN || contract->role > MERCENARY_STRIKER || contract->identity < 1 ||
        contract->identity > 9) {
        return;
    }
    const MERCENARY_IDENTITY *identity = &identities[contract->role - MERCENARY_GUARDIAN][contract->identity - 1];
    static const char *roles[] = {"guardian", "healer", "striker"};
    const char *role = roles[contract->role - MERCENARY_GUARDIAN];
    char text[MAX_STRING_LENGTH];
    mobile->race = race_lookup(identity->race);
    mobile->affected_by |= race_table[mobile->race].aff;
    mobile->imm_flags |= race_table[mobile->race].imm;
    mobile->res_flags |= race_table[mobile->race].res;
    mobile->vuln_flags |= race_table[mobile->race].vuln;
    mobile->form = race_table[mobile->race].form;
    mobile->parts = race_table[mobile->race].parts;
    mobile->size = pc_race_table[mobile->race].size;
    mobile->sex = identity->sex;
    str_free(mobile->name);
    snprintf(text,
             sizeof(text),
             "%s %s %s mercenary hired",
             identity->name,
             identity->race,
             role);
    mobile->name = str_dup(text);
    str_free(mobile->short_descr);
    snprintf(text,
             sizeof(text),
             "%s the %s %s",
             identity->name,
             identity->race,
             role);
    mobile->short_descr = str_dup(text);
    str_free(mobile->long_descr);
    snprintf(text,
             sizeof(text),
             "%s the %s %s waits here.\n\r",
             identity->name,
             identity->race,
             role);
    mobile->long_descr = str_dup(text);
}

typedef struct {
    const char *race;
    const char *idle[2];
    const char *male;
    const char *female;
    const char *death;
} MERCENARY_VOICE;

static const MERCENARY_VOICE voices[] = {
    {"ogre",
     {"I'll hold the line. You watch our backs.", "A full belly and a good fight. That's enough for me."},
     "My brothers taught me to stand my ground.",
     "My sisters taught me to stand my ground.",
     "Go! I'll hold them as long as I can."},
    {"giant",
     {"I can see a long way from up here.", "A steady step will carry you farther than a hurried one."},
     "My father said even mountains yield to patience.",
     "My mother said even mountains yield to patience.",
     "Keep going. My watch is ended."},
    {"rockbiter",
     {"This stone has a good, solid feel to it.", "I miss the deep places, sometimes."},
     "My brother could tell good stone with his eyes closed.",
     "My sister could tell good stone with her eyes closed.",
     "Back to the stone..."},
    {"elf",
     {"Listen. The world tells you more when you're quiet.", "Even an old road can hold surprises."},
     "My father taught me to leave a place better than I found it.",
     "My mother taught me to leave a place better than I found it.",
     "Don't stop for me. Go!"},
    {"human",
     {"I've seen worse roads than this. Not many, mind you.", "A little rest now beats a long one later."},
     "My mother always said her son would find trouble on the road.",
     "My mother always said her daughter would find trouble on the road.",
     "Take care of the others..."},
    {"gnome",
     {"I brought supplies. The trick is remembering which pocket.", "A clever plan saves a great many bandages."},
     "My grandfather had a remedy for everything. Most of them even worked.",
     "My grandmother had a remedy for everything. Most of them even worked.",
     "I'm afraid this one is beyond my remedies..."},
    {"dwarf",
     {"Keep your footing and your weapon close.", "I've yet to meet a problem that liked a solid blow."},
     "My father forged my first blade.",
     "My mother forged my first blade.",
     "Make the blow count..."},
    {"lasher",
     {"I can feel the heat of a fight before it starts.", "Let's find something worthy of our time."},
     "My brother never could keep up with me.",
     "My sister never could keep up with me.",
     "My fire isn't out yet..."},
    {"yinn",
     {"A patient fighter sees the opening before it appears.",
      "Strength is useful. Knowing when to use it matters more."},
     "My teacher called me his most impatient pupil.",
     "My teacher called me her most impatient pupil.",
     "Finish what we started..."},
};

static const MERCENARY_VOICE *mercenary_voice(const CHAR_DATA *mobile) {
    for (size_t i = 0; i < sizeof(voices) / sizeof(voices[0]); i++) {
        if (mobile->race == race_lookup(voices[i].race)) {
            return &voices[i];
        }
    }
    return NULL;
}

static void mercenary_idle_chat(CHAR_DATA *mobile) {
    CHAR_DATA *owner = mobile->mercenary_owner;
    if (!mobile->in_room || !owner || owner->in_room != mobile->in_room || !owner->desc || !IS_AWAKE(mobile) ||
        is_affected(mobile, gsn_cone_of_silence)) {
        return;
    }
    for (CHAR_DATA *ch = mobile->in_room->people; ch; ch = ch->next_in_room) {
        if (ch->fighting) {
            return;
        }
    }
    const MERCENARY_VOICE *voice = mercenary_voice(mobile);
    if (!voice || number_percent() > 3) {
        return;
    }
    int choice = number_range(0, 2);
    const char *line = choice < 2 ? voice->idle[choice] : (mobile->sex == 2 ? voice->female : voice->male);
    act("$n says '$t'",
        mobile,
        line,
        NULL,
        TO_ROOM,
        false);
}

void mercenary_death_line(CHAR_DATA *mobile) {
    if (!mobile || !mobile->mercenary_owner || !mobile->in_room || is_affected(mobile, gsn_cone_of_silence)) {
        return;
    }
    const MERCENARY_VOICE *voice = mercenary_voice(mobile);
    if (voice) {
        act("$n gasps, '$t'",
            mobile,
            voice->death,
            NULL,
            TO_ROOM,
            false);
    }
}

static bool player_controlled(const CHAR_DATA *ch) {
    return ch && (!IS_NPC(ch) || (ch->master && !IS_NPC(ch->master)));
}

bool mercenary_blocks_pvp(const CHAR_DATA *attacker, const CHAR_DATA *victim) {
    if (!attacker || !victim || attacker == victim) {
        return false;
    }
    return (attacker->mercenary_owner && player_controlled(victim)) ||
           (victim->mercenary_owner && player_controlled(attacker));
}

static bool player_fighting_player(const CHAR_DATA *player) {
    if (!player || IS_NPC(player) || !player->in_room) {
        return false;
    }
    if (player->fighting && player_controlled(player->fighting)) {
        return true;
    }
    for (CHAR_DATA *ch = player->in_room->people; ch; ch = ch->next_in_room) {
        if (ch->fighting == player && player_controlled(ch)) {
            return true;
        }
    }
    return false;
}

void mercenary_combat_action(CHAR_DATA *mobile) {
    CHAR_DATA *owner = mobile ? mobile->mercenary_owner : NULL;
    if (!owner || !owner->pcdata || mobile->mercenary_slot < 0 || mobile->mercenary_slot >= MAX_MERCENARIES ||
        !mobile->in_room || !IS_AWAKE(mobile) || mobile->daze > 0 ||
        IS_SET(owner->mhs, MHS_GLADIATOR | MHS_HIGHLANDER)) {
        return;
    }
    if (!mobile->fighting && mobile->wait > 0) {
        mobile->wait = UMAX(0, mobile->wait - PULSE_VIOLENCE);
    }
    if (mobile->wait > 0) {
        return;
    }
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[mobile->mercenary_slot];
    if (!contract->active || contract->mobile != mobile) {
        return;
    }
    if (contract->role == MERCENARY_GUARDIAN && owner->in_room == mobile->in_room && !player_fighting_player(owner) &&
        owner->fighting && owner->fighting->fighting == owner && !player_controlled(owner->fighting) &&
        !IS_SET(owner->mhs, MHS_NORESCUE)) {
        char name[MAX_INPUT_LENGTH];
        snprintf(name, sizeof(name), "%s", owner->name);
        do_rescue(mobile, name);
    } else if (contract->role == MERCENARY_HEALER && !player_fighting_player(owner) &&
               !is_affected(mobile, gsn_cone_of_silence)) {
        CHAR_DATA *target = NULL;
        for (CHAR_DATA *ch = mobile->in_room->people; ch; ch = ch->next_in_room) {
            if (!is_same_group(mobile, ch) || !can_see(mobile, ch, false) || ch->position <= POS_DEAD ||
                ch->max_hit <= 0 ||
                (ch->hit >= ch->max_hit && !is_affected(ch, gsn_poison) && !is_affected(ch, gsn_plague) &&
                 !is_affected(ch, gsn_blindness) && !is_affected(ch, skill_lookup("eye gouge")) &&
                 !is_affected(ch, gsn_curse)) ||
                (!IS_NPC(ch) && player_fighting_player(ch))) {
                continue;
            }
            if (!target || (long)ch->hit * target->max_hit < (long)target->hit * ch->max_hit) {
                target = ch;
            }
        }
        const char *spell = "heal";
        if (target && target->hit >= target->max_hit / 2) {
            if (is_affected(target, gsn_blindness) || is_affected(target, skill_lookup("eye gouge"))) {
                spell = "cure blindness";
            } else if (is_affected(target, gsn_curse)) {
                spell = "remove curse";
            } else if (is_affected(target, gsn_poison)) {
                spell = "cure poison";
            } else if (is_affected(target, gsn_plague)) {
                spell = "cure disease";
            }
        }
        int skill = skill_lookup(spell);
        if (target && skill >= 0 && mobile->mana >= skill_table[skill].min_mana) {
            mobile->mana -= skill_table[skill].min_mana;
            WAIT_STATE(mobile, skill_table[skill].beats);
            act("$n calls on healing magic for $N.",
                mobile,
                NULL,
                target,
                TO_ROOM,
                false);
            skill_table[skill].spell_fun(skill,
                                         mobile->level,
                                         mobile,
                                         target,
                                         TARGET_CHAR);
        }
    } else if (contract->role == MERCENARY_STRIKER && mobile->fighting && IS_NPC(mobile->fighting) &&
               !mercenary_blocks_pvp(mobile, mobile->fighting) && mobile->max_hit > 0 &&
               mobile->hit > mobile->max_hit / 4) {
        do_kick(mobile, "");
    }
}

void mercenary_owner_fled(CHAR_DATA *owner, ROOM_INDEX_DATA *room) {
    if (!owner || IS_NPC(owner) || !owner->pcdata) {
        return;
    }
    for (int i = 0; i < MAX_MERCENARIES; i++) {
        CHAR_DATA *mobile = owner->pcdata->mercenaries[i].mobile;
        if (mobile && mobile->in_room == room && mobile->fighting) {
            do_flee(mobile, "");
        }
    }
}

bool mercenary_snapshot(const MERCENARY_CONTRACT *contract, MERCENARY_CONTRACT *snapshot) {
    *snapshot = *contract;
    CHAR_DATA *mobile = contract->mobile;
    if (!mobile) {
        return true;
    }
    if (!contract->active || !IS_VALID(mobile) || !mobile->mercenary_owner || !mobile->pIndexData || !mobile->in_room) {
        return false;
    }
    snapshot->stat_level = mobile->level;
    snapshot->vnum = mobile->pIndexData->vnum;
    snapshot->room_vnum = mobile->in_room->vnum;
    snapshot->hit = mobile->hit;
    snapshot->max_hit = mobile->max_hit;
    snapshot->mana = mobile->mana;
    snapshot->max_mana = mobile->max_mana;
    snapshot->move = mobile->move;
    snapshot->max_move = mobile->max_move;
    snapshot->position = mobile->position;
    snapshot->affected_by = mobile->affected_by;
    snapshot->affected_by_ext = mobile->affected_by_ext;
    snapshot->affects = mobile->affected;
    snapshot->flash_affects = mobile->flash_affected;
    return true;
}

static void restore_affects(CHAR_DATA *owner, CHAR_DATA *mobile, AFFECT_DATA *source, bool flash) {
    AFFECT_DATA **tail = flash ? &mobile->flash_affected : &mobile->affected;
    while (*tail) {
        tail = &(*tail)->next;
    }
    for (AFFECT_DATA *affect = source; affect; affect = affect->next) {
        AFFECT_DATA *copy = new_affect();
        *copy = *affect;
        copy->next = NULL;
        copy->caster_id = affect->caster_id == -1 ? owner->id : 0;
        *tail = copy;
        tail = &copy->next;
        affect_modify(mobile, copy, true, APPLY_BOTH);
    }
}

/* Scale around the role prototype, preserving bonuses and existing wounds. */
static int scaled_value(int value, int level, int reference) {
    return (int)((long)value * UMAX(1, level) / UMAX(1, reference));
}

static int prototype_resource(const sh_int dice_values[3]) {
    return dice_values[DICE_BONUS] + dice_values[DICE_NUMBER] * (dice_values[DICE_TYPE] + 1) / 2;
}

static void mercenary_rescale_resources(CHAR_DATA *mobile, int old_level, int new_level) {
    MOB_INDEX_DATA *prototype = mobile->pIndexData;
    int reference = UMAX(1, prototype->level);
    int hp = prototype_resource(prototype->hit);
    int mana = prototype_resource(prototype->mana);
    int max_hit = mobile->max_hit + scaled_value(hp, new_level, reference) - scaled_value(hp, old_level, reference);
    int max_mana =
        mobile->max_mana + scaled_value(mana, new_level, reference) - scaled_value(mana, old_level, reference);
    mobile->max_hit = URANGE(1, max_hit, SHRT_MAX);
    mobile->max_mana = URANGE(0, max_mana, SHRT_MAX);
    mobile->hit = UMIN(mobile->hit, mobile->max_hit);
    mobile->mana = UMIN(mobile->mana, mobile->max_mana);
}

static void mercenary_rescale(CHAR_DATA *mobile, int level) {
    MOB_INDEX_DATA *prototype = mobile->pIndexData;
    int old_level = mobile->level;
    int reference = UMAX(1, prototype->level);
    if (old_level == level) {
        return;
    }
    mercenary_rescale_resources(mobile, old_level, level);
    mobile->hitroll +=
        scaled_value(prototype->hitroll, level, reference) - scaled_value(prototype->hitroll, old_level, reference);
    mobile->damroll += scaled_value(prototype->damage[DICE_BONUS], level, reference) -
                       scaled_value(prototype->damage[DICE_BONUS], old_level, reference);
    for (int i = 0; i < 4; i++) {
        mobile->armor[i] +=
            scaled_value(prototype->ac[i], level, reference) - scaled_value(prototype->ac[i], old_level, reference);
    }
    mobile->damage[DICE_TYPE] = UMAX(1, scaled_value(prototype->damage[DICE_TYPE], level, reference));
    int stat_delta = UMIN(25, 11 + UMAX(1, level) / 4) - UMIN(25, 11 + UMAX(1, old_level) / 4);
    for (int i = 0; i < MAX_STATS; i++) {
        mobile->perm_stat[i] += stat_delta;
    }
    mobile->level = level;
}

void mercenary_update_levels(CHAR_DATA *owner) {
    if (!owner || IS_NPC(owner) || !owner->pcdata) {
        return;
    }
    for (int slot = 0; slot < MAX_MERCENARIES; slot++) {
        CHAR_DATA *mobile = owner->pcdata->mercenaries[slot].mobile;
        if (mobile) {
            mercenary_rescale(mobile, owner->level);
        }
    }
}

void mercenary_restore(CHAR_DATA *owner) {
    if (!owner || IS_NPC(owner) || !owner->pcdata || owner->pcdata->mercenary_data_invalid) {
        return;
    }
    for (int slot = 0; slot < MAX_MERCENARIES; slot++) {
        MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[slot];
        if (!contract->active || contract->mobile) {
            continue;
        }
        MOB_INDEX_DATA *prototype = get_mob_index(contract->vnum);
        ROOM_INDEX_DATA *room = get_room_index(contract->room_vnum);
        if (!prototype || !room || !can_see_room(owner, room) || !is_room_clan(owner, room) ||
            (!is_room_owner(owner, room) && room_is_private(owner, room))) {
            send_to_char("A mercenary could not return to their saved location. Your contract is retained.\n\r", owner);
            continue;
        }
        CHAR_DATA *mobile = create_mobile(prototype);
        mercenary_rescale(mobile, owner->level);
        apply_identity(mobile, contract);
        mobile->mercenary_owner = owner;
        mobile->mercenary_slot = slot;
        contract->mobile = mobile;
        char_to_room(mobile, room);
        restore_affects(owner, mobile, contract->affects, false);
        restore_affects(owner, mobile, contract->flash_affects, true);
        mobile->hit = contract->hit;
        mobile->max_hit = contract->max_hit;
        mobile->mana = contract->mana;
        mobile->max_mana = contract->max_mana;
        int saved_level = contract->stat_level > 0 ? contract->stat_level : prototype->level;
        if (saved_level != owner->level) {
            mercenary_rescale_resources(mobile, saved_level, owner->level);
        }
        mobile->move = contract->move;
        mobile->max_move = contract->max_move;
        mobile->position = contract->position == POS_FIGHTING ? POS_STANDING : contract->position;
        mobile->affected_by = contract->affected_by | AFF_CHARM;
        mobile->affected_by_ext = contract->affected_by_ext;
        mobile->gold = 0;
        mobile->silver = 0;
        mobile->master = owner;
        add_to_group(mobile, owner->leader ? owner->leader : owner);
    }
}

/* Return true if the current mobile was removed from the world. */
bool mercenary_depart_if_expired(CHAR_DATA *mobile) {
    CHAR_DATA *owner = mobile ? mobile->mercenary_owner : NULL;
    if (!owner || !owner->pcdata || mobile->mercenary_slot < 0 || mobile->mercenary_slot >= MAX_MERCENARIES) {
        return false;
    }
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[mobile->mercenary_slot];
    if (contract->mobile != mobile || !contract->active || contract->ticks > 0 || mobile->fighting) {
        return false;
    }
    for (CHAR_DATA *ch = mobile->in_room ? mobile->in_room->people : NULL; ch; ch = ch->next_in_room) {
        if (ch->fighting == mobile) {
            return false;
        }
    }
    send_to_char("A mercenary's contract has ended.\n\r", owner);
    act("$n leaves as $s contract ends.",
        mobile,
        NULL,
        NULL,
        TO_ROOM,
        false);
    extract_char(mobile, true);
    return true;
}

bool mercenary_tick(CHAR_DATA *mobile) {
    CHAR_DATA *owner = mobile ? mobile->mercenary_owner : NULL;
    if (!owner || !owner->pcdata || mobile->mercenary_slot < 0 || mobile->mercenary_slot >= MAX_MERCENARIES) {
        return false;
    }
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[mobile->mercenary_slot];
    if (contract->mobile != mobile || !contract->active) {
        return false;
    }
    mercenary_rescale(mobile, owner->level);
    if (contract->ticks > 0) {
        contract->ticks--;
        if (contract->ticks == 3) {
            send_to_char("A mercenary's contract expires in three ticks.\n\r", owner);
        }
        if (contract->ticks == 0 && owner->pcdata->mercenary_auto_renew) {
            if (owner->vault_gold >= MERCENARY_PRICE) {
                owner->vault_gold -= MERCENARY_PRICE;
                contract->ticks = MERCENARY_DURATION;
                send_to_char("A mercenary's contract has been renewed.\n\r", owner);
            } else {
                send_to_char("There is not enough gold to renew a mercenary's contract.\n\r", owner);
            }
        }
    }
    if (mercenary_depart_if_expired(mobile)) {
        return true;
    }
    mercenary_idle_chat(mobile);
    return false;
}

static bool mercenary_at_office(CHAR_DATA *owner) {
    if (!owner || !owner->in_room || owner->in_room->vnum != MERCENARY_OFFICE_VNUM) {
        return false;
    }
    for (CHAR_DATA *ch = owner->in_room->people; ch; ch = ch->next_in_room) {
        if (IS_NPC(ch) && ch->pIndexData && ch->pIndexData->vnum == MERCENARY_CLERK_VNUM && IS_AWAKE(ch)) {
            return true;
        }
    }
    return false;
}

bool mercenary_has_contracts(const CHAR_DATA *owner) {
    if (!owner || IS_NPC(owner) || !owner->pcdata) {
        return false;
    }
    for (int slot = 0; slot < MAX_MERCENARIES; slot++) {
        if (owner->pcdata->mercenaries[slot].active) {
            return true;
        }
    }
    return false;
}

static int mercenary_limit(int level) {
    if (level >= 51) {
        return 3;
    }
    if (level >= 35) {
        return 2;
    }
    return level >= 20 ? 1 : 0;
}

static int mercenary_count(const CHAR_DATA *owner) {
    int count = 0;
    for (int slot = 0; slot < MAX_MERCENARIES; slot++) {
        if (owner->pcdata->mercenaries[slot].active) {
            count++;
        }
    }
    return count;
}

static bool mercenary_hire_funds_available(const CHAR_DATA *owner) {
    int vault = UMAX(0, owner->vault_gold);
    return vault >= MERCENARY_PRICE || owner->gold >= MERCENARY_PRICE - vault;
}

bool mercenary_hire(CHAR_DATA *owner, int role) {
    if (!owner || IS_NPC(owner) || !owner->pcdata || owner->pcdata->mercenary_data_invalid ||
        !mercenary_at_office(owner) || owner->fighting || IS_SET(owner->mhs, MHS_GLADIATOR | MHS_HIGHLANDER) ||
        mercenary_count(owner) >= mercenary_limit(owner->level)) {
        return false;
    }
    int vnum;
    switch (role) {
    case MERCENARY_GUARDIAN:
        vnum = MERCENARY_GUARDIAN_VNUM;
        break;
    case MERCENARY_HEALER:
        vnum = MERCENARY_HEALER_VNUM;
        break;
    case MERCENARY_STRIKER:
        vnum = MERCENARY_STRIKER_VNUM;
        break;
    default:
        return false;
    }
    int slot;
    for (slot = 0; slot < MAX_MERCENARIES; slot++) {
        MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[slot];
        if (!contract->active && !contract->mobile && !contract->affects && !contract->flash_affects) {
            break;
        }
    }
    MOB_INDEX_DATA *prototype = get_mob_index(vnum);
    if (slot == MAX_MERCENARIES || !mercenary_hire_funds_available(owner) || !prototype) {
        return false;
    }
    CHAR_DATA *mobile = create_mobile(prototype);
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[slot];
    mercenary_rescale(mobile, owner->level);
    mobile->hit = mobile->max_hit;
    mobile->mana = mobile->max_mana;
    contract->active = true;
    contract->role = role;
    contract->identity = number_range(1, 9);
    apply_identity(mobile, contract);
    contract->vnum = vnum;
    contract->ticks = MERCENARY_DURATION;
    contract->mobile = mobile;
    mobile->mercenary_owner = owner;
    mobile->mercenary_slot = slot;
    mobile->gold = mobile->silver = 0;
    SET_BIT(mobile->affected_by, AFF_CHARM);
    char_to_room(mobile, owner->in_room);
    mobile->master = owner;
    add_to_group(mobile, owner->leader ? owner->leader : owner);
    int vault_payment = UMIN(MERCENARY_PRICE, UMAX(0, owner->vault_gold));
    owner->vault_gold -= vault_payment;
    owner->gold -= MERCENARY_PRICE - vault_payment;
    return true;
}

bool mercenary_renew(CHAR_DATA *owner, int slot) {
    if (!owner || IS_NPC(owner) || !owner->pcdata || !mercenary_at_office(owner) || slot < 0 ||
        slot >= MAX_MERCENARIES || owner->vault_gold < MERCENARY_PRICE) {
        return false;
    }
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[slot];
    if (!contract->active || !contract->mobile || contract->ticks > INT_MAX - MERCENARY_DURATION) {
        return false;
    }
    owner->vault_gold -= MERCENARY_PRICE;
    contract->ticks += MERCENARY_DURATION;
    return true;
}

bool mercenary_dismiss(CHAR_DATA *owner, int slot) {
    if (!owner || IS_NPC(owner) || !owner->pcdata || slot < 0 || slot >= MAX_MERCENARIES) {
        return false;
    }
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[slot];
    if (!contract->active) {
        return false;
    }
    if (contract->mobile) {
        act("$n departs after being dismissed.",
            contract->mobile,
            NULL,
            NULL,
            TO_ROOM,
            false);
        extract_char(contract->mobile, true);
        return true;
    }
    AFFECT_DATA *lists[] = {contract->affects, contract->flash_affects};
    for (int list = 0; list < 2; list++) {
        AFFECT_DATA *affect = lists[list];
        while (affect) {
            AFFECT_DATA *next = affect->next;
            free_affect(affect);
            affect = next;
        }
    }
    memset(contract, 0, sizeof(*contract));
    return true;
}

static const char *mercenary_role_name(int role) {
    switch (role) {
    case MERCENARY_GUARDIAN:
        return "guardian";
    case MERCENARY_HEALER:
        return "healer";
    case MERCENARY_STRIKER:
        return "striker";
    default:
        return "unknown";
    }
}

static int mercenary_role_lookup(const char *name) {
    for (int role = MERCENARY_GUARDIAN; role <= MERCENARY_STRIKER; role++) {
        if (str_cmp(name, mercenary_role_name(role))) {
            return role;
        }
    }
    return 0;
}

void do_mercenary(CHAR_DATA *ch, char *argument) {
    char action[MAX_INPUT_LENGTH], value[MAX_INPUT_LENGTH], message[MAX_STRING_LENGTH];
    argument = one_argument(argument, action);
    argument = one_argument(argument, value);
    if (IS_NPC(ch) || !ch->pcdata) {
        return;
    }
    if (argument[0]) {
        send_to_char("Type 'help mercenary' for the available options.\n\r", ch);
        return;
    }
    if (str_cmp(action, "list") && !value[0]) {
        send_to_char("Available mercenaries: guardian, healer, striker. Each costs 1,000 gold for 72 ticks.\n\r", ch);
        return;
    }
    if (str_cmp(action, "info")) {
        int role = mercenary_role_lookup(value);
        switch (role) {
        case MERCENARY_GUARDIAN:
            send_to_char("Guardians protect their employer and can rescue them from an attacker.\n\r", ch);
            return;
        case MERCENARY_HEALER:
            send_to_char("Healers tend wounded group members and can cure blindness, curses, poison, and disease.\n\r", ch);
            return;
        case MERCENARY_STRIKER:
            send_to_char("Strikers focus on attacking enemies and use kicks when they can.\n\r", ch);
            return;
        default:
            send_to_char("Choose guardian, healer, or striker.\n\r", ch);
            return;
        }
    }
    if (str_cmp(action, "status") && !value[0]) {
        snprintf(message, sizeof(message), "Automatic renewal: %s.\n\r",
                 ch->pcdata->mercenary_auto_renew ? "on" : "off");
        send_to_char(message, ch);
        bool any = false;
        for (int slot = 0; slot < MAX_MERCENARIES; slot++) {
            MERCENARY_CONTRACT *contract = &ch->pcdata->mercenaries[slot];
            if (!contract->active) {
                continue;
            }
            any = true;
            char identity[MAX_INPUT_LENGTH];
            if (contract->mobile) {
                snprintf(identity, sizeof(identity), "%s", contract->mobile->short_descr);
            } else if (contract->role >= MERCENARY_GUARDIAN && contract->role <= MERCENARY_STRIKER &&
                       contract->identity >= 1 && contract->identity <= 9) {
                const MERCENARY_IDENTITY *entry =
                    &identities[contract->role - MERCENARY_GUARDIAN][contract->identity - 1];
                snprintf(identity,
                         sizeof(identity),
                         "%s the %s %s",
                         entry->name,
                         entry->race,
                         mercenary_role_name(contract->role));
            } else {
                snprintf(identity, sizeof(identity), "%s", mercenary_role_name(contract->role));
            }
            if (contract->mobile) {
                snprintf(message,
                         sizeof(message),
                         "%d. %s: %d/%d hp, %d ticks remaining.\n\r",
                         slot + 1,
                         identity,
                         contract->mobile->hit,
                         contract->mobile->max_hit,
                         contract->ticks);
            } else {
                snprintf(message,
                         sizeof(message),
                         "%d. %s: unavailable; %d ticks remaining.\n\r",
                         slot + 1,
                         identity,
                         contract->ticks);
            }
            send_to_char(message, ch);
        }
        if (!any) {
            send_to_char("You have no active mercenary contracts.\n\r", ch);
        }
        return;
    }
    if (str_cmp(action, "auto")) {
        if (!str_cmp(value, "on") && !str_cmp(value, "off")) {
            send_to_char("Use 'mercenary auto on' or 'mercenary auto off'.\n\r", ch);
            return;
        }
        ch->pcdata->mercenary_auto_renew = str_cmp(value, "on");
        send_to_char(ch->pcdata->mercenary_auto_renew ? "Automatic renewal enabled.\n\r"
                                                      : "Automatic renewal disabled.\n\r",
                     ch);
        return;
    }
    if (str_cmp(action, "hire")) {
        int role = mercenary_role_lookup(value);
        if (!role) {
            send_to_char("Choose guardian, healer, or striker.\n\r", ch);
        } else if (!mercenary_at_office(ch)) {
            send_to_char("An awake guild clerk must be present at the Mercenary's Guild.\n\r", ch);
        } else if (mercenary_count(ch) >= mercenary_limit(ch->level)) {
            send_to_char("You can hire one mercenary at level 20, two at level 35, and three at level 51.\n\r", ch);
        } else if (!mercenary_hire_funds_available(ch)) {
            send_to_char("You do not have enough gold in your vault and on hand.\n\r", ch);
        } else if (!mercenary_hire(ch, role)) {
            send_to_char("You cannot hire that mercenary right now; check your contracts and event status.\n\r", ch);
        } else {
            snprintf(message, sizeof(message), "You hire a mercenary %s for 72 ticks.\n\r", mercenary_role_name(role));
            send_to_char(message, ch);
        }
        return;
    }
    if (str_cmp(action, "renew") || str_cmp(action, "dismiss")) {
        if (!is_number(value)) {
            send_to_char("Specify a contract number from 'mercenary status'.\n\r", ch);
            return;
        }
        long number = strtol(value, NULL, 10);
        if (number < 1 || number > MAX_MERCENARIES) {
            send_to_char("Specify a contract number from 'mercenary status'.\n\r", ch);
            return;
        }
        if (str_cmp(action, "renew")) {
            if (!mercenary_at_office(ch)) {
                send_to_char("Renew contracts with the clerk at the Mercenary's Guild.\n\r", ch);
            } else if (ch->vault_gold < MERCENARY_PRICE) {
                send_to_char("You do not have enough gold in your vault.\n\r", ch);
            } else if (!mercenary_renew(ch, (int)number - 1)) {
                send_to_char("That contract cannot be renewed.\n\r", ch);
            } else {
                send_to_char("The mercenary's contract has been renewed.\n\r", ch);
            }
        } else if (!mercenary_dismiss(ch, (int)number - 1)) {
            send_to_char("You have no mercenary on that contract.\n\r", ch);
        } else {
            send_to_char("You dismiss the mercenary without a refund.\n\r", ch);
        }
        return;
    }
    send_to_char("Type 'help mercenary' for the available options.\n\r", ch);
}

void mercenary_group_changed(CHAR_DATA *owner) {
    if (!owner || IS_NPC(owner) || !owner->pcdata) {
        return;
    }
    CHAR_DATA *leader = owner->leader ? owner->leader : owner;
    for (int slot = 0; slot < MAX_MERCENARIES; slot++) {
        CHAR_DATA *mobile = owner->pcdata->mercenaries[slot].mobile;
        if (mobile && mobile->leader != leader) {
            remove_from_group(mobile);
            add_to_group(mobile, leader);
        }
    }
}

void mercenary_owner_extracted(CHAR_DATA *owner) {
    if (!owner || IS_NPC(owner) || !owner->pcdata) {
        return;
    }
    for (int slot = 0; slot < MAX_MERCENARIES; slot++) {
        MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[slot];
        CHAR_DATA *mobile = contract->mobile;
        if (!mobile) {
            continue;
        }
        contract->mobile = NULL;
        mobile->mercenary_owner = NULL;
        extract_char(mobile, true);
    }
}

void mercenary_mobile_extracted(CHAR_DATA *mobile) {
    CHAR_DATA *owner = mobile ? mobile->mercenary_owner : NULL;
    if (!owner || !owner->pcdata || mobile->mercenary_slot < 0 || mobile->mercenary_slot >= MAX_MERCENARIES) {
        return;
    }
    MERCENARY_CONTRACT *contract = &owner->pcdata->mercenaries[mobile->mercenary_slot];
    if (contract->mobile != mobile) {
        return;
    }
    contract->mobile = NULL;
    contract->active = false;
    AFFECT_DATA *affect = contract->affects;
    while (affect) {
        AFFECT_DATA *next = affect->next;
        free_affect(affect);
        affect = next;
    }
    contract->affects = NULL;
    affect = contract->flash_affects;
    while (affect) {
        AFFECT_DATA *next = affect->next;
        free_affect(affect);
        affect = next;
    }
    contract->flash_affects = NULL;
    mobile->mercenary_owner = NULL;
}

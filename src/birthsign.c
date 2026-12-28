#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "birthsign.h"
#include "character.h"
#include "combat.h"
#include "comm.h"
#include "db.h"
#include "game.h"
#include "handler.h"
#include "room.h"
#include "save.h"
#include "string_util.h"

extern char *const month_name[];

static const char *const descriptions[BIRTHSIGN_COUNT] = {
    "+1 hitroll; +1 HP per level",
    "+1 hitroll; +2 movement per level",
    "10% less cold damage; does not stack with full resistance",
    "+1 casting level",
    "+1 damroll at level 1 and every 15 levels; +3 hitroll and damroll below 25% HP",
    "+15% HP, mana, and movement regeneration outdoors (minimum +1)",
    "Outdoors: -12 armor class; reduced movement cost in natural terrain",
    "-1 saving throw at level 1, and another -1 every 15 levels",
    "+20% coins from killing mobs",
    "Good alignment: -3 AC and -1 saves at level 1 and every 15 levels; otherwise the reverse",
    "10% less fire damage; does not stack with full resistance",
    "+2 hitroll; +2 damroll; -8 armor class",
    "+2 mana per level; -1 saving throw",
    "+5% to sneak and hide chances",
    "+5% to steal chances; 25% chance to retry a failed flee",
    "25% chance to resist blindness and curse",
    "Evil alignment: +1 hitroll and damroll at level 1 and every 15 levels; otherwise the reverse",
};

int birthsign_lookup(const char *argument) {
    char input[128];
    while (isspace((unsigned char)*argument)) {
        argument++;
    }
    snprintf(input, sizeof(input), "%s", argument);
    size_t length = strlen(input);
    while (length && isspace((unsigned char)input[length - 1])) {
        input[--length] = '\0';
    }
    if (!length) {
        return BIRTHSIGN_NONE;
    }
    char *end;
    long value = strtol(input, &end, 10);
    if (*end == '\0') {
        return value >= BIRTHSIGN_WINTER && value <= BIRTHSIGN_COUNT ? (int)value : BIRTHSIGN_NONE;
    }
    for (int i = 0; i < BIRTHSIGN_COUNT; i++) {
        const char *name = month_name[i];
        if (str_cmp(input, name) || (!strncmp(name, "the ", 4) && str_cmp(input, name + 4))) {
            return i + 1;
        }
    }
    return BIRTHSIGN_NONE;
}

static bool race_resists_element(const CHAR_DATA *ch, int damage_type) {
    int race = IS_SET(ch->mhs, MHS_SHAPESHIFTED) ? ch->save_race : ch->race;
    if (race <= 0 || race >= MAX_PC_RACE) {
        return false;
    }
    CHAR_DATA racial = {0};
    racial.imm_flags = race_table[race].imm;
    racial.res_flags = race_table[race].res;
    racial.vuln_flags = race_table[race].vuln;
    int protection = check_immune(&racial, damage_type);
    return protection == IS_RESISTANT || protection == IS_IMMUNE;
}

void birthsign_show(CHAR_DATA *ch) {
    char buf[256];
    if (ch->pcdata->birthsign >= BIRTHSIGN_WINTER && ch->pcdata->birthsign <= BIRTHSIGN_COUNT) {
        snprintf(buf, sizeof(buf), "Your birthsign: %s.\n\r", month_name[ch->pcdata->birthsign - 1]);
        send_to_char(buf, ch);
    }
    send_to_char("Birth months and bonuses:\n\r", ch);
    send_to_char("Lower armor class and saving throws are better.\n\r", ch);
    for (int i = 0; i < BIRTHSIGN_COUNT; i++) {
        snprintf(buf,
                 sizeof(buf),
                 "%2d. %-22s %s\n\r",
                 i + 1,
                 month_name[i],
                 descriptions[i]);
        send_to_char(buf, ch);
    }
    bool choosing = !ch->pcdata->birthsign || (ch->desc && ch->desc->connected == CON_GET_BIRTHSIGN);
    if (choosing && race_resists_element(ch, DAM_COLD)) {
        send_to_char(
            "Your race already resists cold; The Frost Giant adds no protection while that resistance remains.\n\r",
            ch);
    }
    if (choosing && race_resists_element(ch, DAM_FIRE)) {
        send_to_char("Your race already resists fire; The Heat adds no protection while that resistance remains.\n\r",
                     ch);
    }
}

void do_birthsign(CHAR_DATA *ch, char *argument) {
    if (IS_NPC(ch) || !ch->pcdata) {
        return;
    }
    if (!argument[0]) {
        birthsign_show(ch);
        if (!ch->pcdata->birthsign) {
            send_to_char("Choose once with birthsign <month or number>. This choice lasts until recreation.\n\r", ch);
        }
        return;
    }
    if (ch->pcdata->birthsign) {
        send_to_char("Your birthsign has already been chosen and cannot be changed.\n\r", ch);
        return;
    }
    int sign = birthsign_lookup(argument);
    if (!sign) {
        send_to_char("That is not a birth month. Type birthsign to see the choices.\n\r", ch);
        return;
    }
    ch->pcdata->birthsign = sign;
    birthsign_refresh_resources(ch);
    if (!save_char_obj(ch)) {
        ch->pcdata->birthsign = BIRTHSIGN_NONE;
        birthsign_refresh_resources(ch);
        send_to_char("Your birthsign could not be saved. Please try again.\n\r", ch);
        return;
    }
    char buf[160];
    snprintf(buf, sizeof(buf), "Your birthsign is %s.\n\r", month_name[sign - 1]);
    send_to_char(buf, ch);
}

int birthsign_reduce_damage(const CHAR_DATA *ch, int damage_type, int protection, int damage) {
    if (IS_NPC(ch) || !ch->pcdata || protection == IS_IMMUNE || protection == IS_RESISTANT) {
        return damage;
    }
    bool matches = (ch->pcdata->birthsign == BIRTHSIGN_FROST_GIANT && damage_type == DAM_COLD) ||
                   (ch->pcdata->birthsign == BIRTHSIGN_HEAT && damage_type == DAM_FIRE);
    return matches && damage > 0 ? damage - damage / 10 : damage;
}

int birthsign_regeneration(const CHAR_DATA *ch, int gain) {
    if (IS_NPC(ch) || !ch->pcdata || ch->pcdata->birthsign != BIRTHSIGN_SPRING || !ch->in_room || !IS_OUTSIDE(ch) ||
        gain <= 0) {
        return gain;
    }
    int bonus = UMAX(1, (int)((long long)gain * 15 / 100));
    return gain > INT_MAX - bonus ? INT_MAX : gain + bonus;
}

long long birthsign_corpse_bonus_silver(const CHAR_DATA *killer, int gold, int silver) {
    if (!killer || IS_NPC(killer) || !killer->pcdata || killer->pcdata->birthsign != BIRTHSIGN_DRAGON || gold < 0 ||
        silver < 0) {
        return 0;
    }
    return ((long long)gold * 100 + silver) / 5;
}

bool birthsign_helps_skill(const CHAR_DATA *ch, int sign, int skill, int roll, int threshold) {
    return !IS_NPC(ch) && ch->pcdata && ch->pcdata->birthsign == sign && skill > 0 && roll >= threshold &&
           roll < threshold + 5;
}

static bool has_sign(const CHAR_DATA *ch, int sign) {
    return !IS_NPC(ch) && ch->pcdata && ch->pcdata->birthsign == sign;
}

static bool struggling(const CHAR_DATA *ch) { return ch->max_hit > 0 && (long long)ch->hit * 4 < ch->max_hit; }

int birthsign_terrain_cost(const CHAR_DATA *ch, int sector, int cost) {
    if (!has_sign(ch, BIRTHSIGN_NATURE)) {
        return cost;
    }
    switch (sector) {
    case SECT_FIELD:
    case SECT_FOREST:
    case SECT_HILLS:
    case SECT_MOUNTAIN:
    case SECT_WATER_SWIM:
    case SECT_AIR:
    case SECT_DESERT:
        return 1;
    default:
        return cost;
    }
}

static bool nature_outdoors(const CHAR_DATA *ch) {
    return has_sign(ch, BIRTHSIGN_NATURE) && ch->in_room && IS_OUTSIDE(ch);
}

static int level_steps(const CHAR_DATA *ch, int interval) { return ch->level > 0 ? 1 + ch->level / interval : 0; }

int birthsign_hitroll(const CHAR_DATA *ch) {
    if (has_sign(ch, BIRTHSIGN_WINTER) || has_sign(ch, BIRTHSIGN_WINTER_WOLF)) {
        return 1;
    }
    if (has_sign(ch, BIRTHSIGN_BATTLE)) {
        return 2;
    }
    if (has_sign(ch, BIRTHSIGN_GRAND_STRUGGLE)) {
        return struggling(ch) ? 3 : 0;
    }
    if (has_sign(ch, BIRTHSIGN_GREAT_EVIL)) {
        return IS_EVIL(ch) ? level_steps(ch, 15) : -level_steps(ch, 15);
    }
    return 0;
}

int birthsign_damroll(const CHAR_DATA *ch) {
    if (has_sign(ch, BIRTHSIGN_BATTLE)) {
        return 2;
    }
    if (has_sign(ch, BIRTHSIGN_GRAND_STRUGGLE)) {
        return level_steps(ch, 15) + (struggling(ch) ? 3 : 0);
    }
    if (has_sign(ch, BIRTHSIGN_GREAT_EVIL)) {
        return IS_EVIL(ch) ? level_steps(ch, 15) : -level_steps(ch, 15);
    }
    return 0;
}

int birthsign_armor(const CHAR_DATA *ch) {
    if (has_sign(ch, BIRTHSIGN_BATTLE)) {
        return -8;
    }
    if (nature_outdoors(ch)) {
        return -12;
    }
    if (has_sign(ch, BIRTHSIGN_SUN)) {
        return (IS_GOOD(ch) ? -3 : 3) * level_steps(ch, 15);
    }
    return 0;
}

int birthsign_saves(const CHAR_DATA *ch) {
    if (has_sign(ch, BIRTHSIGN_DARK_SHADES)) {
        return -1;
    }
    if (has_sign(ch, BIRTHSIGN_FUTILITY)) {
        return ch->level > 0 ? -(1 + ch->level / 15) : 0;
    }
    if (has_sign(ch, BIRTHSIGN_SUN)) {
        return (IS_GOOD(ch) ? -1 : 1) * level_steps(ch, 15);
    }
    return 0;
}

void birthsign_rebase_resources(CHAR_DATA *ch) {
    if (!IS_NPC(ch) && ch->pcdata) {
        ch->pcdata->birth_hp_bonus = ch->pcdata->birth_mana_bonus = ch->pcdata->birth_move_bonus = 0;
    }
}

void birthsign_refresh_resources(CHAR_DATA *ch) {
    if (IS_NPC(ch) || !ch->pcdata) {
        return;
    }
    PC_DATA *pc = ch->pcdata;
    if (!has_sign(ch, BIRTHSIGN_WINTER) && !has_sign(ch, BIRTHSIGN_DARK_SHADES) &&
        !has_sign(ch, BIRTHSIGN_WINTER_WOLF) && !pc->birth_hp_bonus && !pc->birth_mana_bonus && !pc->birth_move_bonus) {
        return;
    }
    int hp = has_sign(ch, BIRTHSIGN_WINTER) ? UMAX(0, ch->level) : 0;
    int mana = has_sign(ch, BIRTHSIGN_DARK_SHADES) ? UMAX(0, ch->level) * 2 : 0;
    int move = has_sign(ch, BIRTHSIGN_WINTER_WOLF) ? UMAX(0, ch->level) * 2 : 0;
    int max_hp = URANGE(1, (int)ch->max_hit - pc->birth_hp_bonus + hp, SHRT_MAX);
    int max_mana = URANGE(1, (int)ch->max_mana - pc->birth_mana_bonus + mana, SHRT_MAX);
    int max_move = URANGE(1, (int)ch->max_move - pc->birth_move_bonus + move, SHRT_MAX);
    pc->birth_hp_bonus += max_hp - ch->max_hit;
    pc->birth_mana_bonus += max_mana - ch->max_mana;
    pc->birth_move_bonus += max_move - ch->max_move;
    ch->max_hit = max_hp;
    ch->max_mana = max_mana;
    ch->max_move = max_move;
    ch->hit = UMIN(ch->hit, ch->max_hit);
    ch->mana = UMIN(ch->mana, ch->max_mana);
    ch->move = UMIN(ch->move, ch->max_move);
}

bool birthsign_blocks_malady(const CHAR_DATA *ch, int roll) {
    return has_sign(ch, BIRTHSIGN_ANCIENT_DARKNESS) && roll >= 0 && roll < 25;
}

bool birthsign_resists_malady(CHAR_DATA *ch) {
    if (!has_sign(ch, BIRTHSIGN_ANCIENT_DARKNESS) || !birthsign_blocks_malady(ch, number_percent())) {
        return false;
    }
    send_to_char("The Ancient Darkness shields you from the affliction.\n\r", ch);
    return true;
}

#pragma once

#include "types.h"

/* Values are persisted in player files; do not reorder existing months. */
typedef enum {
    BIRTHSIGN_NONE = 0,
    BIRTHSIGN_WINTER,
    BIRTHSIGN_WINTER_WOLF,
    BIRTHSIGN_FROST_GIANT,
    BIRTHSIGN_OLD_FORCES,
    BIRTHSIGN_GRAND_STRUGGLE,
    BIRTHSIGN_SPRING,
    BIRTHSIGN_NATURE,
    BIRTHSIGN_FUTILITY,
    BIRTHSIGN_DRAGON,
    BIRTHSIGN_SUN,
    BIRTHSIGN_HEAT,
    BIRTHSIGN_BATTLE,
    BIRTHSIGN_DARK_SHADES,
    BIRTHSIGN_SHADOWS,
    BIRTHSIGN_LONG_SHADOWS,
    BIRTHSIGN_ANCIENT_DARKNESS,
    BIRTHSIGN_GREAT_EVIL,
    BIRTHSIGN_COUNT = BIRTHSIGN_GREAT_EVIL
} BIRTHSIGN;

int birthsign_lookup(const char *argument);
void birthsign_show(CHAR_DATA *ch);
void do_birthsign(CHAR_DATA *ch, char *argument);
int birthsign_reduce_damage(const CHAR_DATA *ch, int damage_type, int protection, int damage);

int birthsign_regeneration(const CHAR_DATA *ch, int gain);
long long birthsign_corpse_bonus_silver(const CHAR_DATA *killer, int gold, int silver);
bool birthsign_helps_skill(const CHAR_DATA *ch, int sign, int skill, int roll, int threshold);
int birthsign_terrain_cost(const CHAR_DATA *ch, int sector, int cost);
int birthsign_hitroll(const CHAR_DATA *ch);
int birthsign_damroll(const CHAR_DATA *ch);
int birthsign_armor(const CHAR_DATA *ch);
int birthsign_saves(const CHAR_DATA *ch);
void birthsign_refresh_resources(CHAR_DATA *ch);
void birthsign_rebase_resources(CHAR_DATA *ch);
bool birthsign_resists_malady(CHAR_DATA *ch);
bool birthsign_blocks_malady(const CHAR_DATA *ch, int roll);

#pragma once

#include "types.h"

/*
 * Values for containers (value[1]).
 * Used in #OBJECTS.
 */
#define CONT_CLOSEABLE 1
#define CONT_PICKPROOF 2
#define CONT_CLOSED 4
#define CONT_LOCKED 8
#define CONT_PUT_ON 16

/*
 * Equpiment wear locations.
 * Used in #RESETS.
 */
#define WEAR_HIDDEN -2
#define WEAR_NONE -1
#define WEAR_LIGHT 0
#define WEAR_FINGER_L 1
#define WEAR_FINGER_R 2
#define WEAR_NECK_1 3
#define WEAR_NECK_2 4
#define WEAR_BODY 5
#define WEAR_HEAD 6
#define WEAR_LEGS 7
#define WEAR_FEET 8
#define WEAR_HANDS 9
#define WEAR_ARMS 10
#define WEAR_SHIELD 11
#define WEAR_ABOUT 12
#define WEAR_WAIST 13
#define WEAR_WRIST_L 14
#define WEAR_WRIST_R 15
#define WEAR_WIELD 16
#define WEAR_HOLD 17
#define WEAR_FLOAT 18
#define WEAR_SECOND 19
#define MAX_WEAR 20

/*
 * Item types.
 * Used in #OBJECTS.
 */
#define ITEM_LIGHT 1
#define ITEM_SCROLL 2
#define ITEM_WAND 3
#define ITEM_STAFF 4
#define ITEM_WEAPON 5
#define ITEM_TREASURE 8
#define ITEM_ARMOR 9
#define ITEM_POTION 10
#define ITEM_CLOTHING 11
#define ITEM_FURNITURE 12
#define ITEM_TRASH 13
#define ITEM_CONTAINER 15
#define ITEM_DRINK_CON 17
#define ITEM_KEY 18
#define ITEM_FOOD 19
#define ITEM_MONEY 20
#define ITEM_BOAT 22
#define ITEM_CORPSE_NPC 23
#define ITEM_CORPSE_PC 24
#define ITEM_FOUNTAIN 25
#define ITEM_PILL 26
#define ITEM_PROTECT 27
#define ITEM_MAP 28
#define ITEM_PORTAL 29
#define ITEM_WARP_STONE 30
#define ITEM_ROOM_KEY 31
#define ITEM_GEM 32
#define ITEM_JEWELRY 33
#define ITEM_JUKEBOX 34
#define ITEM_TRAP 35
#define ITEM_GRENADE 36
#define ITEM_MIXER 37
#define ITEM_COMPONENT 38
#define ITEM_SPELL_PAGE 39
#define ITEM_PART 40
#define ITEM_FORGE 41
#define ITEM_HERB 42
#define ITEM_CAPSULE 43

/*
 * Extra flags.
 * Used in #OBJECTS.
 */
#define ITEM_GLOW (A)
#define ITEM_HUM (B)
/*
#define ITEM_DARK               (C)
*/
#define ITEM_IMM_LOAD (C)
#define ITEM_LOCK (D)
#define ITEM_EVIL (E)
#define ITEM_INVIS (F)
#define ITEM_MAGIC (G)
#define ITEM_NODROP (H)
#define ITEM_BLESS (I)
#define ITEM_ANTI_GOOD (J)
#define ITEM_ANTI_EVIL (K)
#define ITEM_ANTI_NEUTRAL (L)
#define ITEM_NOREMOVE (M)
#define ITEM_INVENTORY (N)
#define ITEM_NOPURGE (O)
#define ITEM_ROT_DEATH (P)
#define ITEM_VIS_DEATH (Q)
#define ITEM_NOSAC (R)
#define ITEM_NONMETAL (S)
#define ITEM_NOLOCATE (T)
#define ITEM_MELT_DROP (U)
#define ITEM_HAD_TIMER (V)
#define ITEM_SELL_EXTRACT (W)
#define ITEM_WEAR_TIMER (X)
#define ITEM_BURN_PROOF (Y)
#define ITEM_NOUNCURSE (Z)
#define ITEM_CLAN_CORPSE (aa)
#define ITEM_WARPED (bb)
#define ITEM_TELEPORT (cc)
#define ITEM_NOIDENTIFY (dd)

#define ITEM2_TEMP_UNCURSED (A)

/*
 * Wear flags.
 * Used in #OBJECTS.
 */
#define ITEM_TAKE (A)
#define ITEM_WEAR_FINGER (B)
#define ITEM_WEAR_NECK (C)
#define ITEM_WEAR_BODY (D)
#define ITEM_WEAR_HEAD (E)
#define ITEM_WEAR_LEGS (F)
#define ITEM_WEAR_FEET (G)
#define ITEM_WEAR_HANDS (H)
#define ITEM_WEAR_ARMS (I)
#define ITEM_WEAR_SHIELD (J)
#define ITEM_WEAR_ABOUT (K)
#define ITEM_WEAR_WAIST (L)
#define ITEM_WEAR_WRIST (M)
#define ITEM_WIELD (N)
#define ITEM_HOLD (O)
#define ITEM_NO_SAC (P)
#define ITEM_WEAR_FLOAT (Q)
#define ITEM_DRAGGABLE (R)

/* weapon class */
#define WEAPON_EXOTIC 0
#define WEAPON_SWORD 1
#define WEAPON_DAGGER 2
#define WEAPON_SPEAR 3
#define WEAPON_MACE 4
#define WEAPON_AXE 5
#define WEAPON_FLAIL 6
#define WEAPON_WHIP 7
#define WEAPON_POLEARM 8
#define WEAPON_GAROTTE 9

/* weapon types */
#define WEAPON_FLAMING (A)
#define WEAPON_FROST (B)
#define WEAPON_VAMPIRIC (C)
#define WEAPON_SHARP (D)
#define WEAPON_VORPAL (E)
#define WEAPON_TWO_HANDS (F)
#define WEAPON_SHOCKING (G)
#define WEAPON_POISON (H)
#define WEAPON_STUN (I)
#define WEAPON_HOLY (J)
#define WEAPON_FAVORED (K)
#define WEAPON_NETHER (L)
#define WEAPON_SCION (M)
#define WEAPON_RESIST_ENCHANT (N)

/* gate flags */
#define GATE_NORMAL_EXIT (A)
#define GATE_NOCURSE (B)
#define GATE_GOWITH (C)
#define GATE_BUGGY (D)
#define GATE_RANDOM (E)
#define GATE_RANDOM_ROOM (F)

/* furniture flags */
#define STAND_AT (A)
#define STAND_ON (B)
#define STAND_IN (C)
#define SIT_AT (D)
#define SIT_ON (E)
#define SIT_IN (F)
#define REST_AT (G)
#define REST_ON (H)
#define REST_IN (I)
#define SLEEP_AT (J)
#define SLEEP_ON (K)
#define SLEEP_IN (L)
#define PUT_AT (M)
#define PUT_ON (N)
#define PUT_IN (O)
#define PUT_INSIDE (P)

/*
 * Object macros.
 */
#define CAN_WEAR(obj, part) (IS_SET((obj)->wear_flags, (part)))
#define IS_OBJ_STAT(obj, stat) (IS_SET((obj)->extra_flags, (stat)))
#define IS_WEAPON_STAT(obj, stat) (IS_SET((obj)->value[4], (stat)))
#define WEIGHT_MULT(obj)                                                       \
    ((obj)->item_type == ITEM_CONTAINER ? (obj)->value[4] : 100)

/*
 * Prototype for an object.
 */
struct obj_index_data {
    OBJ_INDEX_DATA *next;
    EXTRA_DESCR_DATA *extra_descr;
    AFFECT_DATA *affected;
    AREA_DATA *area;
    bool new_format;
    char *name;
    char *short_descr;
    char *description;
    char *label;
    sh_int vnum;
    sh_int reset_num;
    char *material;
    sh_int item_type;
    long extra_flags;
    long extra_flags2;
    long wear_flags;
    sh_int level;
    sh_int condition;
    sh_int count;
    sh_int weight;
    sh_int wear_timer;
    int cost;
    int value[5];
};

/*
 * One object.
 */
struct obj_data {
    OBJ_DATA *next;
    OBJ_DATA *next_content;
    OBJ_DATA *contains;
    OBJ_DATA *in_obj;
    OBJ_DATA *on;
    OBJ_DATA *next_in_trade;
    CHAR_DATA *carried_by;
    EXTRA_DESCR_DATA *extra_descr;
    AFFECT_DATA *affected;
    OBJ_INDEX_DATA *pIndexData;
    ROOM_INDEX_DATA *in_room;
    bool valid;
    bool enchanted;
    int warps;
    int damaged;
    char *prev_owner;
    char *owner;
    char *name;
    char *short_descr;
    char *description;
    sh_int item_type;
    int extra_flags;
    int extra_flags2;
    int wear_flags;
    sh_int wear_loc;
    sh_int weight;
    sh_int wear_timer;
    int cost;
    sh_int level;
    sh_int condition;
    sh_int stolen_timer;
    int rarity;
    DAMAGE_DATA *loot_track;
    OBJ_DATA *loot_next;
    char *link_name;
    char *material;
    sh_int timer;
    int value[5];
    bool original; // Hasn't moved from its start spot
};

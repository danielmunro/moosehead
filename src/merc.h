/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku Mud improvments copyright (C) 1992, 1993 by Michael          *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  In order to use any part of this Merc Diku Mud, you must comply with   *
 *  both the original Diku license in 'license.doc' as well the Merc       *
 *  license in 'license.txt'.  In particular, you may not remove either of *
 *  these copyright notices.                                               *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefitting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

#include "types.h"

/*
 * String and memory management parameters.
 */
#define MAX_KEY_HASH 1024
#define MAX_STRING_LENGTH 4608
#define PAGELEN 22

/* Color equivalency definitions for escape sequences */
/*
Set Graphics Rendition:
         ESC[#;#;....;#m                Set display attributes where # is
                                            0 for normal display
                                            1 for bold on
                                            4 underline (mono only)
                                            5 blink on
                                            7 reverse video on
                                            8 nondisplayed (invisible)
                                            30 black foreground
                                            31 red foreground
                                            32 green foreground
                                            33 yellow foreground
                                            34 blue foreground
                                            35 magenta foreground
                                            36 cyan foreground
                                            37 white foreground
                                            40 black background
                                            41 red background
                                            42 green background
                                            43 yellow background
                                            44 blue background
                                            45 magenta background
                                            46 cyan background
                                            47 white background
*/
#define NORMAL "[0m"
#define BOLD "[1m"
#define BLINK "[5m"
#define BLACK "[30m"
#define RED "[31m"
#define GREEN "[32m"
#define YELLOW "[33m"
#define BLUE "[34m"
#define MAGENTA "[35m"
#define CYAN "[36m"
#define WHITE "[37m"

#define CLEAR "[0m"    /* Resets Colour        */
#define C_RED "[0;31m" /* Normal Colours       */
#define C_GREEN "[0;32m"
#define C_YELLOW "[0;33m"
#define C_BLUE "[0;34m"
#define C_MAGENTA "[0;35m"
#define C_CYAN "[0;36m"
#define C_WHITE "[0;37m"
#define C_D_GREY "[1;30m" /* Light Colors         */
#define C_B_RED "[1;31m"
#define C_B_GREEN "[1;32m"
#define C_B_YELLOW "[1;33m"
#define C_B_BLUE "[1;34m"
#define C_B_MAGENTA "[1;35m"
#define C_B_CYAN "[1;36m"
#define C_B_WHITE "[1;37m"

/*
 * Game parameters.
 * Increase the max'es if you add more of something.
 * Adjust the pulse numbers to suit yourself.
 */
#define MAX_SOCIALS 256
#define MAX_RANK 5
#define MAX_DEITY 11
#define MAX_SAC_PNTS 300
#define MAX_OBJ_SIZE 6
#define MAX_LEVEL 60
#define MAX_DISABLE 5
#define MAX_LOOT_ITEMS 4
#define LEVEL_HERO (MAX_LEVEL - 9)
#define LEVEL_IMMORTAL (MAX_LEVEL - 8)
#define MAX_IN_RECIPE 20
#define MAX_LIQUIDS 38

#define PULSE_PER_SECOND 5
#define PULSE_VIOLENCE (3 * PULSE_PER_SECOND)
#define PULSE_MOBILE (4 * PULSE_PER_SECOND)
#define PULSE_MUSIC (6 * PULSE_PER_SECOND)

#define PULSE_DOT (6 * PULSE_PER_SECOND)
#define PULSE_TICK (40 * PULSE_PER_SECOND)
#define PULSE_AREA (120 * PULSE_PER_SECOND)

#define IMPLEMENTOR MAX_LEVEL
#define CREATOR (MAX_LEVEL - 1)
#define SUPREME (MAX_LEVEL - 2)
#define DEITY (MAX_LEVEL - 3)
#define GOD (MAX_LEVEL - 4)
#define IMMORTAL (MAX_LEVEL - 5)
#define DEMI (MAX_LEVEL - 6)
#define ANGEL (MAX_LEVEL - 7)
#define AVATAR (MAX_LEVEL - 8)
#define HERO LEVEL_HERO

#define PC_LOWER_KILLS 0
#define PC_EQUAL_KILLS 1
#define PC_GREATER_KILLS 2
#define PC_DEATHS 3

#define PC_STOLEN_ITEMS 0
#define PC_STOLEN_GOLD 1
#define PC_SLICES 2

#define ALL_KILLS 0
#define REAL_KILLS 1

#define CLASS_MAGE 0
#define CLASS_CLERIC 1
#define CLASS_THIEF 2
#define CLASS_WARRIOR 3

#define GLADIATOR_VICTORIES 0
#define GLADIATOR_KILLS 1
#define GLADIATOR_TEAM_VICTORIES 2
#define GLADIATOR_TEAM_KILLS 3
#define GLADIATOR_PLAYS 4
#define GLADIATOR_TEAM_PLAYS 5

#define ICG_ADMIN 4
#define ICG_JUDGE 3
#define ICG_BUILD 2
#define ICG_QUEST 1
#define ICG_NONE 0

/* Pulse types */

#define PULSE_RECALL 1
#define PULSE_STEALMERIT 2

/* Item rarity */

#define RARITY_STOCK 1
#define RARITY_COMMON 2
#define RARITY_UNCOMMON 4
#define RARITY_RARE 8
#define RARITY_GEM 16
#define RARITY_IMPOSSIBLE 32
#define RARITY_ALL 63
#define RARITY_LOOTED 64 /* Just needs to be highest */

#define EDITMODE_HALL (A)
#define EDITMODE_PERSONAL (B)
#define EDITMODE_DESC (C)
#define EDITMODE_EDIT (D)
#define EDITMODE_RULES (E)
#define EDITMODE_CHARTER (F)

/* Portal vnums */
#define VNUM_PORTAL_HOAN 6102
#define VNUM_PORTAL_DROW 5100
#define VNUM_PORTAL_SANDS 5001
#define VNUM_PORTAL_THALOS 5300
#define VNUM_PORTAL_CANYON 9209
#define VNUM_PORTAL_PYRAMIDS 8701
#define VNUM_PORTAL_EMERALD 3521
#define VNUM_PORTAL_ATLANTIS 2318
#define VNUM_PORTAL_CAMELOT 17676
#define VNUM_PORTAL_THIEVES 6023
#define VNUM_PORTAL_NEW_THALOS 9606

#define HALL_TYPE_NONE 0
#define HALL_TYPE_BASIC 1
#define HALL_TYPE_ADVANCED 2       /* These are flags */
#define BASE_BONUS_TRIBUTE 2000000 /* 20000 tribute */

#define CLAN_FILE_VERSION 2

/* Clan type defines */
#define CLAN_ENEMY_SMALL 1
#define CLAN_ENEMY_MEDIUM 2
#define CLAN_ENEMY_LARGE 3
#define CLAN_ENEMY_FIGHTER 4
#define CLAN_ENEMY_CASTER 5
#define CLAN_ENEMY_FLAGGED 6
#define CLAN_ENEMY_UNFLAGGED 7
#define CLAN_ENEMY_REMORTED 8
#define CLAN_ENEMY_UNREMORTED 9
#define CLAN_ENEMY_LAW 10
#define CLAN_ENEMY_FAITH 11
#define CLAN_ENEMY_GREED 12
#define CLAN_ENEMY_MALICE 13
#define CLAN_ENEMY_PEACE 14
#define CLAN_ENEMY_CHAOS 15
#define CLAN_ENEMY_GANG 16

#define CLAN_TYPE_GANG 0
#define CLAN_TYPE_LAW 1
#define CLAN_TYPE_FAITH 2
#define CLAN_TYPE_GREED 4
#define CLAN_TYPE_MALICE 8
#define CLAN_TYPE_PEACE 16
#define CLAN_TYPE_CHAOS 32

#define CLAN_LONER 1
#define CLAN_OUTCAST 2

/*
 * Site ban structure.
 */

struct vnum_range_data {
    int min;
    int max;
    VNUM_RANGE_DATA *next;
};

struct buf_type {
    BUFFER *next;
    bool valid;
    sh_int state; /* error state of the buffer */
    sh_int size;  /* size in k */
    char *string; /* buffer's string */
};

/* for playing blackjack and other games */
struct card_data {
    sh_int suit;
    sh_int value;
    int deck;
};

#define SUIT_CLUBS 0
#define SUIT_HEARTS 1
#define SUIT_SPADES 2
#define SUIT_DIAMONDS 3

/*
 * Time and weather stuff.
 */
#define SUN_DARK 0
#define SUN_RISE 1
#define SUN_LIGHT 2
#define SUN_SET 3

#define SKY_CLOUDLESS 0
#define SKY_CLOUDY 1
#define SKY_RAINING 2
#define SKY_LIGHTNING 3

struct time_info_data {
    int hour;
    int day;
    int month;
    int year;
};

struct weather_data {
    int mmhg;
    int change;
    int sky;
    int sunlight;
};

/* Note and text edit related defines */

#define MAX_CUSTOM_DESC 1500
#define MAX_NOTE_DESC 4096

/* Break these up based on max length allowed - these are NOT flags */
#define LONG_EDIT_DESC 1 /* pedit or hedit long edit */
#define LONG_EDIT_NOTE 2 /* Any kind of note */
#define EDIT_TYPES 2     /* Update this as more are added, should be a count */

#define LONG_EDIT_EDIT 1
#define LONG_EDIT_NEWLINE 2
#define LONG_EDIT_PARAGRAPH 4
#define LONG_EDIT_DELETE 8

/* prepended to alloced memory */
/* struct mem_data {
   MEM_DATA *next, *prev;
   char perm;
}; */

/*
 * Recipes to create items
 */

struct recipe_data {
    RECIPE_DATA *next;
    int skill_sn;
    int difficulty;
    int recipe_num;
    int vnum_container;
    int vnum_complete;
    int vnum_parts[MAX_IN_RECIPE];
};

/**
 ** HERBALIST KIT
 **
 ** Herbs have a frequency and source terrain type.
 ** Frequencies are COMMON, UNCOMMON, and RARE.
 ** Terrains where herbs can be gathered are
 ** plains, mountains, hills, desert, and forest.
 ** They also have an addiction rating, 0 being non
 ** addictive, 100 being super-addictive.
 **/

#define FREQ_COMMON 0
#define FREQ_UNCOMMON 1
#define FREQ_RARE 2

struct herb_type {
    char *name;
    int vnum;
    int terrain;
    int frequency;
    int addiction;
};

/*
 * Per-class stuff.
 */

#define SAVE_FORTITUDE 0
#define SAVE_REFLEX 1
#define SAVE_WILLPOWER 2
#define STAT_STR 0
#define STAT_INT 1
#define STAT_WIS 2
#define STAT_DEX 3
#define STAT_CON 4
#define STAT_AGT 5
#define STAT_END 6
#define STAT_SOC 7

/*
 * A kill structure (indexed by level).
 */
struct kill_data {
    sh_int number;
    sh_int killed;
};

/***************************************************************************
 *                                                                         *
 *                   VALUES OF INTEREST TO AREA BUILDERS                   *
 *                   (Start of section ... start here)                     *
 *                                                                         *
 ***************************************************************************/

/*
 * Well known mob virtual numbers.
 * Defined in #MOBILES.
 */
/** SPELL COMPONENT VNUMS **/
#define VNUM_SPELLCOMP_SILENCE 11147

/** HERBALISM VNUMS **/
#define VNUM_HERB_SILK 0
#define VNUM_HERB_COWSLIP 0
#define VNUM_HERB_HENBANE 0
#define VNUM_HERB_MOSS 0
#define VNUM_HERB_MANTLE 0
#define VNUM_HERB_NETTLE 0
#define VNUM_HERB_CLARY 0
#define VNUM_HERB_VALLEY 0
#define VNUM_HERB_MANDRAKE 0
#define VNUM_HERB_MOUNTAIN 0
#define VNUM_HERB_LEEK 0
#define VNUM_HERB_FLAX 0
#define VNUM_HERB_NEEDLE 0
#define VNUM_HERB_JOSHUA 0
#define VNUM_HERB_NIGHTSHADE 0

#define MOB_VNUM_CLAN_GUARDIAN 14
#define MOB_VNUM_INSANE_MIME 12
#define MOB_VNUM_RAINBOW 13
#define MOB_VNUM_POISON_EATER 3723
#define MOB_VNUM_BOUNTY_ADMIN 8808
#define MOB_VNUM_HASSAN 3011

#define MOB_VNUM_FIDO 3090
#define MOB_VNUM_CITYGUARD 3060
#define MOB_VNUM_VAMPIRE 3404

#define MOB_VNUM_PATROLMAN 2106
#define GROUP_VNUM_TROLLS 2100
#define GROUP_VNUM_OGRES 2101

#define MOB_VNUM_CORPSE 2
#define MOB_VNUM_SKEL_WAR 3
#define MOB_VNUM_MIRROR_IMAGE 4
#define MOB_VNUM_ELEM_FIRE 5
#define MOB_VNUM_ELEM_AIR 6
#define MOB_VNUM_ELEM_WATER 7
#define MOB_VNUM_ELEM_EARTH 8
#define MOB_VNUM_ELEM_SPIRIT 9
#define MOB_VNUM_ELEM_ENERGY 10
/* Line below added 23-AUG-00 for summon_mount spell */
#define MOB_VNUM_WARHORSE 11
/* Line below added 28SEP00 by Boogums for summon_mouse spell */
#define MOB_VNUM_SPYMOUSE 12
#define MOB_VNUM_KING_FIRE 22500
#define MOB_VNUM_FIRE_1 22506
#define MOB_VNUM_FIRE_2 22508
#define MOB_VNUM_FIRE_3 22509
#define MOB_VNUM_FIRE_SALAMANDER 22510
#define MOB_VNUM_MAGMAN 22511
#define MOB_VNUM_WATER_1 22553

#define MOB_VNUM_WATER_2 22554
#define MOB_VNUM_WATER_3 22555
#define MOB_VNUM_ICE_DRAKE 22556
#define MOB_VNUM_WATER_WIERD 22557

// Seven deadly sins, maybe eventually includes cardinal virtues
#define VNUM_SINS_START 20000
#define VNUM_SINS_END 20030

/* RT ASCII conversions -- used so we can have letters in this file */

#define A 1
#define B 2
#define C 4
#define D 8
#define E 16
#define F 32
#define G 64
#define H 128

#define I 256
#define J 512
#define K 1024
#define L 2048
#define M 4096
#define N 8192
#define O 16384
#define P 32768

#define Q 65536
#define R 131072
#define S 262144
#define T 524288
#define U 1048576
#define V 2097152
#define W 4194304
#define X 8388608

#define Y 16777216
#define Z 33554432
#define aa 67108864 /* doubled due to conflicts */
#define bb 134217728
#define cc 268435456
#define dd 536870912
#define ee 1073741824

/*
 * SPELL SKILL BIT VECTORS
 * SS_ starts em, enjoy
*/
#define SS_SCRIBE (A)
#define SS_OUT_OF_ROOM (B)
#define SS_WAND (C)
#define SS_STAFF (D)

/*
 * Material bits for material table 
 */
#define MAT_ORGANIC (A)
#define MAT_MINERAL (B)
#define MAT_METAL (C)
#define MAT_WOOD (D)
#define MAT_COMPOSITE (E)
#define MAT_TEXTILE (F)
#define MAT_NONCORPOREAL (G)
#define MAT_LIQUID (H)

#define MAT_VULN_SOUND (I)
#define MAT_FLAMMABLE (J)
#define MAT_CONDUCTOR (K)
#define MAT_VULN_SHATTER (L)
#define MAT_VULN_COLD (M)
#define MAT_VULN_RUST (N)
#define MAT_VULN_SLICE (O)

#define MAT_FIREPROOF (P)
#define MAT_RUSTPROOF (Q)
#define MAT_SLICEPROOF (R)
#define MAT_ACIDPROOF (S)

/*
 * ACT bits for mobs.
 * Used in #MOBILES.
 */
#define ACT_IS_NPC (A)     /* Auto set for mobs    */
#define ACT_SENTINEL (B)   /* Stays in one room    */
#define ACT_SCAVENGER (C)  /* Picks up objects     */
#define ACT_AGGRESSIVE (F) /* Attacks PC's         */
#define ACT_STAY_AREA (G)  /* Won't leave area     */
#define ACT_WIMPY (H)
#define ACT_PET (I)      /* Auto set for pets    */
#define ACT_TRAIN (J)    /* Can train PC's       */
#define ACT_PRACTICE (K) /* Can practice PC's    */
#define ACT_UNDEAD (O)
#define ACT_IS_WEAPONSMITH (P)
#define ACT_CLERIC (Q)
#define ACT_MAGE (R)
#define ACT_THIEF (S)
#define ACT_WARRIOR (T)
#define ACT_NOALIGN (U)
#define ACT_NOPURGE (V)
#define ACT_OUTDOORS (W)
#define ACT_IS_ARMOURER (X)
#define ACT_INDOORS (Y)
#define ACT_MOUNT (Z)
#define ACT_IS_HEALER (aa)
#define ACT_GAIN (bb)
#define ACT_UPDATE_ALWAYS (cc)
#define ACT_IS_CHANGER (dd)
#define ACT_NOTRANS (ee)

/* damage classes */
#define DAM_NONE 0
#define DAM_BASH 1
#define DAM_PIERCE 2
#define DAM_SLASH 3
#define DAM_FIRE 4
#define DAM_COLD 5
#define DAM_LIGHTNING 6
#define DAM_ACID 7
#define DAM_POISON 8
#define DAM_NEGATIVE 9
#define DAM_HOLY 10
#define DAM_ENERGY 11
#define DAM_MENTAL 12
#define DAM_DISEASE 13
#define DAM_DROWNING 14
#define DAM_LIGHT 15
#define DAM_OTHER 16
#define DAM_HARM 17
#define DAM_CHARM 18
#define DAM_SOUND 19
#define DAM_NEUTRAL 20
#define DAM_VULN 21 /* Keep this at the end of the legal damages */

/* alignment ranges for deities */
#define ALIGN_NONE 0
#define ALIGN_EVIL 1
#define ALIGN_NEUTRAL 2
#define ALIGN_GOOD 3

/* OFF bits for mobiles */
#define OFF_AREA_ATTACK (A)
#define OFF_BACKSTAB (B)
#define OFF_BASH (C)
#define OFF_BERSERK (D)
#define OFF_DISARM (E)
#define OFF_DODGE (F)
#define OFF_FADE (G)
#define OFF_FAST (H)
#define OFF_KICK (I)
#define OFF_KICK_DIRT (J)
#define OFF_PARRY (K)
#define OFF_RESCUE (L)
#define OFF_TAIL (M)
#define OFF_TRIP (N)
#define OFF_CRUSH (O)
#define ASSIST_ALL (P)
#define ASSIST_ALIGN (Q)
#define ASSIST_RACE (R)
#define ASSIST_PLAYERS (S)
#define ASSIST_GUARD (T)
#define ASSIST_VNUM (U)
#define OFF_CHARGE (V)
#define ASSIST_ELEMENT (W)
#define OFF_BANE_TOUCH (X)

/* return values for check_imm */
#define IS_NORMAL 0
#define IS_IMMUNE 1
#define IS_RESISTANT 2
#define IS_VULNERABLE 3

/* IMM bits for mobs */
#define IMM_SUMMON (A)
#define IMM_CHARM (B)
#define IMM_MAGIC (C)
#define IMM_WEAPON (D)
#define IMM_BASH (E)
#define IMM_PIERCE (F)
#define IMM_SLASH (G)
#define IMM_FIRE (H)
#define IMM_COLD (I)
#define IMM_LIGHTNING (J)
#define IMM_ACID (K)
#define IMM_POISON (L)
#define IMM_NEGATIVE (M)
#define IMM_HOLY (N)
#define IMM_ENERGY (O)
#define IMM_MENTAL (P)
#define IMM_DISEASE (Q)
#define IMM_DROWNING (R)
#define IMM_LIGHT (S)
#define IMM_SOUND (T)
#define IMM_WOOD (X)
#define IMM_SILVER (Y)
#define IMM_IRON (Z)

/* RES bits for mobs */
#define RES_SUMMON (A)
#define RES_CHARM (B)
#define RES_MAGIC (C)
#define RES_WEAPON (D)
#define RES_BASH (E)
#define RES_PIERCE (F)
#define RES_SLASH (G)
#define RES_FIRE (H)
#define RES_COLD (I)
#define RES_LIGHTNING (J)
#define RES_ACID (K)
#define RES_POISON (L)
#define RES_NEGATIVE (M)
#define RES_HOLY (N)
#define RES_ENERGY (O)
#define RES_MENTAL (P)
#define RES_DISEASE (Q)
#define RES_DROWNING (R)
#define RES_LIGHT (S)
#define RES_SOUND (T)
#define RES_WOOD (X)
#define RES_SILVER (Y)
#define RES_IRON (Z)
#define RES_DELAY (bb)

/* VULN bits for mobs */
#define VULN_SUMMON (A)
#define VULN_CHARM (B)
#define VULN_MAGIC (C)
#define VULN_WEAPON (D)
#define VULN_BASH (E)
#define VULN_PIERCE (F)
#define VULN_SLASH (G)
#define VULN_FIRE (H)
#define VULN_COLD (I)
#define VULN_LIGHTNING (J)
#define VULN_ACID (K)
#define VULN_POISON (L)
#define VULN_NEGATIVE (M)
#define VULN_HOLY (N)
#define VULN_ENERGY (O)
#define VULN_MENTAL (P)
#define VULN_DISEASE (Q)
#define VULN_DROWNING (R)
#define VULN_LIGHT (S)
#define VULN_SOUND (T)
#define VULN_WOOD (X)
#define VULN_SILVER (Y)
#define VULN_IRON (Z)
#define VULN_DISTRACTION (aa)

/* body form */
#define FORM_EDIBLE (A)
#define FORM_POISON (B)
#define FORM_MAGICAL (C)
#define FORM_INSTANT_DECAY (D)
#define FORM_OTHER (E) /* defined by material bit */

/* actual form */
#define FORM_ANIMAL (G)
#define FORM_SENTIENT (H)
#define FORM_UNDEAD (I)
#define FORM_CONSTRUCT (J)
#define FORM_MIST (K)
#define FORM_INTANGIBLE (L)

#define FORM_BIPED (M)
#define FORM_CENTAUR (N)
#define FORM_INSECT (O)
#define FORM_SPIDER (P)
#define FORM_CRUSTACEAN (Q)
#define FORM_WORM (R)
#define FORM_BLOB (S)

#define FORM_MAMMAL (V)
#define FORM_BIRD (W)
#define FORM_REPTILE (X)
#define FORM_SNAKE (Y)
#define FORM_DRAGON (Z)
#define FORM_AMPHIBIAN (aa)
#define FORM_FISH (bb)
#define FORM_COLD_BLOOD (cc)
#define FORM_MINERAL (dd)

/* body parts */
#define PART_HEAD (A)
#define PART_ARMS (B)
#define PART_LEGS (C)
#define PART_HEART (D)
#define PART_BRAINS (E)
#define PART_GUTS (F)
#define PART_HANDS (G)
#define PART_FEET (H)
#define PART_FINGERS (I)
#define PART_EAR (J)
#define PART_EYE (K)
#define PART_LONG_TONGUE (L)
#define PART_EYESTALKS (M)
#define PART_TENTACLES (N)
#define PART_FINS (O)
#define PART_WINGS (P)
#define PART_TAIL (Q)
/* for combat */
#define PART_CLAWS (U)
#define PART_FANGS (V)
#define PART_HORNS (W)
#define PART_SCALES (X)
#define PART_TUSKS (Y)

/*
 * Sex.
 * Used in #MOBILES.
 */
#define SEX_NEUTRAL 0
#define SEX_MALE 1
#define SEX_FEMALE 2

/* AC types */
#define AC_PIERCE 0
#define AC_BASH 1
#define AC_SLASH 2
#define AC_EXOTIC 3

/* dice */
#define DICE_NUMBER 0
#define DICE_TYPE 1
#define DICE_BONUS 2

/* size */
#define SIZE_TINY 0
#define SIZE_SMALL 1
#define SIZE_MEDIUM 2
#define SIZE_LARGE 3
#define SIZE_HUGE 4
#define SIZE_GIANT 5

/* object size */
#define OBJ_OSFA 0
#define OBJ_TINY 1
#define OBJ_SMALL 2
#define OBJ_MEDIUM 3
#define OBJ_LARGE 4
#define OBJ_HUGE 5
#define OBJ_GIANT 6

/*
 * Well known object virtual numbers.
 * Defined in #OBJECTS.
 */
#define OBJ_VNUM_SHADE_STONE 8808
#define OBJ_VNUM_BOUNTY_EAR 8812
#define OBJ_VNUM_SPIRIT_LINK 3298
#define OBJ_VNUM_CUTTING_1 3295
#define OBJ_VNUM_CUTTING_2 3296
#define OBJ_VNUM_CUTTING_3 3297
#define OBJ_VNUM_SCROLL_SILENCE 33
#define OBJ_VNUM_TINYFAVOR 3727
#define OBJ_VNUM_LESSERFAVOR 3294
#define OBJ_VNUM_NORMALFAVOR 9608
#define OBJ_VNUM_GREATERFAVOR 11148
#define OBJ_VNUM_FRACTAL 1206
#define OBJ_VNUM_FEATHER 12063
#define OBJ_VNUM_ASHES 12064
#define OBJ_VNUM_AMULET 12065
#define OBJ_VNUM_NETHER_SHIELD 3037
#define OBJ_VNUM_ROBES 1236
#define OBJ_VNUM_SILVER_ONE 1
#define OBJ_VNUM_GOLD_ONE 2
#define OBJ_VNUM_GOLD_SOME 3
#define OBJ_VNUM_SILVER_SOME 4
#define OBJ_VNUM_COINS 5
#define OBJ_VNUM_FOUNTAIN 6
#define OBJ_VNUM_FOG 7
#define OBJ_VNUM_GRAIL 2405
#define OBJ_VNUM_CORPSE_NPC 10
#define OBJ_VNUM_CORPSE_PC 11
#define OBJ_VNUM_SEVERED_HEAD 12
#define OBJ_VNUM_TORN_HEART 13
#define OBJ_VNUM_SLICED_ARM 14
#define OBJ_VNUM_SLICED_LEG 15
#define OBJ_VNUM_GUTS 16
#define OBJ_VNUM_BRAINS 17

#define OBJ_VNUM_MUSHROOM 20
#define OBJ_VNUM_LIGHT_BALL 21
#define OBJ_VNUM_SPRING 22
#define OBJ_VNUM_DISC 23
#define OBJ_VNUM_PORTAL 25
#define OBJ_VNUM_WALL_FIRE 31
#define OBJ_VNUM_WALL_ICE 32
#define OBJ_VNUM_PLAT_BRICK 3142
#define OBJ_VNUM_HOLY_OIL 1266

#define OBJ_VNUM_POTION_ACCURACY 26
#define OBJ_VNUM_POTION_SPEED 27
#define OBJ_VNUM_POTION_MAGIC_RESISTANCE 28
#define OBJ_VNUM_POTION_VISION 3034
#define OBJ_VNUM_POTION_RESTORATION 29
#define OBJ_VNUM_POTION_MOLOTOV 3019

#define OBJ_VNUM_ROSE 1001

#define OBJ_VNUM_BLOOD 34

#define OBJ_VNUM_EGG 3007
#define OBJ_VNUM_BRICK 3142
#define OBJ_VNUM_SHARD 22044
#define OBJ_VNUM_DIAMOND 3377
#define OBJ_VNUM_PIT 3010
#define OBJ_VNUM_MATOOK_PIT 15113
#define OBJ_VNUM_DEMISE_PIT 31400
#define OBJ_VNUM_HONOR_PIT 31500
#define OBJ_VNUM_POSSE_PIT 31600
#define OBJ_VNUM_ZEALOT_PIT 31800
#define OBJ_VNUM_WARLOCK_PIT 31900
#define OBJ_VNUM_FLUZEL_PIT 16514

#define OBJ_VNUM_SCHOOL_MACE 3700
#define OBJ_VNUM_SCHOOL_DAGGER 3701
#define OBJ_VNUM_SCHOOL_SWORD 3702
#define OBJ_VNUM_SCHOOL_SPEAR 3717
#define OBJ_VNUM_SCHOOL_STAFF 3718
#define OBJ_VNUM_SCHOOL_AXE 3719
#define OBJ_VNUM_SCHOOL_FLAIL 3720
#define OBJ_VNUM_SCHOOL_WHIP 3721
#define OBJ_VNUM_SCHOOL_POLEARM 3722

#define OBJ_VNUM_SCHOOL_VEST 3703
#define OBJ_VNUM_SCHOOL_SHIELD 3704
#define OBJ_VNUM_SCHOOL_BANNER 3716
#define OBJ_VNUM_MAP 2445
#define OBJ_VNUM_MAP_BOINGA 2444

#define OBJ_VNUM_WHISTLE 2116

#define VNUM_FIRE_SEGMENT 22516
#define VNUM_WATER_SEGMENT 22558
/*
 *Scrolls and inks for the scribe kit
*/
#define OBJ_VNUM_SCRIBE_PARCHMENT 3056
#define OBJ_VNUM_SCRIBE_VELLUM 3055
#define OBJ_VNUM_SCRIBE_PAPYRUS 3048
#define OBJ_VNUM_SCRIBE_RICEPAPER 3038
#define OBJ_VNUM_SCRIBE_KOZO 3049
#define OBJ_VNUM_SCRIBE_INDIGO 3057
#define OBJ_VNUM_SCRIBE_BISTRE 3058
#define OBJ_VNUM_SCRIBE_SEPIA 3059
#define OBJ_VNUM_SCRIBE_DBLOOD 3078

/*wands for wand maker kit*/
#define OBJ_VNUM_WAND_PINE 3128
#define OBJ_VNUM_WAND_APPLE 3141
#define OBJ_VNUM_WAND_OAK 8147
#define OBJ_VNUM_WAND_WILLOW 2397
#define OBJ_VNUM_WAND_YEW 7827

/*staves for the staffmaker kit*/
#define OBJ_VNUM_POOR_STAFF 9604
#define OBJ_VNUM_MEDIUM_STAFF 9605
#define OBJ_VNUM_HIGH_STAFF 9606

#define OBJ_VNUM_WHETSTONE 33

/* Maladiction damage values */
#define MALA_LESSER_DAMAGE 4
#define MALA_NORMAL_DAMAGE 7
#define MALA_GREATER_DAMAGE 10

/* Deity favor values */
#define FAVOR_RARITY 4

#define DEITY_FAVOR_ACTIVATE 0
#define DEITY_TRIAL_ACTIVATE 1
#define DEITY_TRIAL_SUCCESS 2
#define DEITY_TRIAL_FAIL_DEATH 3
#define DEITY_TRIAL_FAIL_TIMER 4
#define DEITY_TRIAL_FAIL_PK 5
#define DEITY_TRIAL_FAIL_QUIT 6
#define DEITY_TRIAL_FAIL_ABANDON 7
#define DEITY_TRIAL_FAIL_REQS 8

/* Clan guardian NPC settings */
#define GUARDIAN_ATTACK 1
#define GUARDIAN_ASSIST 2
#define GUARDIAN_FOLLOW 4
#define GUARDIAN_SNEAK 8
#define GUARDIAN_PEACE 16
#define GUARDIAN_SENTINEL 32

/* Quest defines.  Not all quest functions use all defines. */
#define QSTEP_MOVE 1
#define QSTEP_WIN 2
#define QSTEP_DRAW 3
#define QSTEP_LOSE 4
#define QSTEP_QUIT 5
#define QSTEP_NPC_DEAD 6

// Tasks are negative values but use the quest handler - DO NOT STORE IN quest_wins !!!
#define TASK_POISON_EATER -1
#define TASK_RAINBOW -2
#define TASK_CLAN_GUARDIAN -3

// Quests, increment QUEST_COUNT as more are added
#define QUEST_MIME 0
#define QUEST_BOUNTY_KILL 1
#define QUEST_BOUNTY_CLAIM 2
#define QUEST_UNKNOWN                                                          \
    QUEST_COUNT // Yes, this changes - it just means we don't know which quest it is

// These are referenced in this order (Including some logic/math) so if any
// are added be sure to fix/update as needed
#define BOUNTY_MOB_NAME 1
#define BOUNTY_ROOM_NAME 2
#define BOUNTY_ITEM_NAME 3
#define BOUNTY_MOB_DESC 4
#define BOUNTY_ROOM_DESC 5
#define BOUNTY_ITEM_DESC 6

#define BOUNTY_AWARD_STONE 1
#define BOUNTY_AWARD_UPGRADED 2
#define BOUNTY_AWARD_HARD 4
#define BOUNTY_AWARD_DOWNGRADED 8

/* DEBUG CODE - COMMENT OUT BEFORE LIVE */
//#define DEITY_TRIAL_DEBUG_CODE

#define LINK_NORMAL 5

/***************************************************************************
 *                                                                         *
 *                   VALUES OF INTEREST TO AREA BUILDERS                   *
 *                   (End of this section ... stop here)                   *
 *                                                                         *
 ***************************************************************************/

/* Pnet flags */
#define PNET_ON (A)
#define PNET_PREFIX (B)
#define PNET_DEATHS (C)
#define PNET_BOUNTY (D)
#define PNET_LEVELS (E)
#define PNET_LOGINS (F)
#define PNET_LINKS (G)
#define PNET_NOTES (H)
#define PNET_MATOOK (I)
#define PNET_SHADEBOUNTY (J)

/* WIZnet flags */
#define WIZ_ON (A)
#define WIZ_TICKS (B)
#define WIZ_LOGINS (C)
#define WIZ_SITES (D)
#define WIZ_LINKS (E)
#define WIZ_DEATHS (F)
#define WIZ_RESETS (G)
#define WIZ_MOBDEATHS (H)
#define WIZ_FLAGS (I)
#define WIZ_PENALTIES (J)
#define WIZ_SACCING (K)
#define WIZ_LEVELS (L)
#define WIZ_SECURE (M)
#define WIZ_SWITCHES (N)
#define WIZ_SNOOPS (O)
#define WIZ_RESTORE (P)
#define WIZ_LOAD (Q)
#define WIZ_NEWBIE (R)
#define WIZ_PREFIX (S)
#define WIZ_SPAM (T)
#define WIZ_TRANSGRESSION (U)
#define WIZ_OLC (V)
#define PLR_RUFFIAN (W)
#define WIZ_NOTES (X)
#define WIZ_DEBUG (aa)
#define WIZ_ALLNOTES (bb)
#define WIZ_DEITYFAVOR (cc)
#define WIZ_SHADEBOUNTY (dd) // 30

// Difficulty descriptions for mob bounties
#define BOUNTY_EASY 1
#define BOUNTY_MEDIUM 2
#define BOUNTY_HARD 3
#define BOUNTY_VERYHARD 4
#define BOUNTY_INSANE 5
#define MAX_BOUNTY_LEVEL 5

/*
 * Liquids.
 */
#define LIQ_WATER 0

/*
 * Extra description data for a room or object.
 */
struct extra_descr_data {
    EXTRA_DESCR_DATA *next; /* Next in list                     */
    bool valid;
    char *keyword;     /* Keyword in look/examine          */
    char *description; /* What to see                      */
};

/*
 * Types of attacks.
 * Must be non-overlapping with spell/skill types,
 * but may be arbitrary beyond that.
 */
#define TYPE_DOT -3
#define TYPE_SECONDARY -2
#define TYPE_UNDEFINED -1
#define TYPE_HIT 1000

/*
 * Trap types
 */
#define TRAP_SNARE 0
#define TRAP_ALARM 1
#define TRAP_CLAW 2

/*
 * Apply Types
 */
#define APPLY_PRIMARY 0
#define APPLY_SECONDARY 1
#define APPLY_BOTH 2

/*
 *  Target types.
 */
#define TAR_IGNORE 0
#define TAR_CHAR_OFFENSIVE 1
#define TAR_CHAR_DEFENSIVE 2
#define TAR_CHAR_SELF 3
#define TAR_OBJ_INV 4
#define TAR_OBJ_CHAR_DEF 5
#define TAR_OBJ_CHAR_OFF 6

#define TARGET_CHAR 0
#define TARGET_OBJ 1
#define TARGET_ROOM 2
#define TARGET_NONE 3

/*
 * Utility macros.
 */
#define IS_VALID(data) ((data) != NULL && (data)->valid)
#define VALIDATE(data) ((data)->valid = true)
#define INVALIDATE(data) ((data)->valid = false)
#define UMIN(a, b) ((a) < (b) ? (a) : (b))
#define UMAX(a, b) ((a) > (b) ? (a) : (b))
#define URANGE(a, b, c) ((b) < (a) ? (a) : ((b) > (c) ? (c) : (b)))
#define LOWER(c) ((c) >= 'A' && (c) <= 'Z' ? (c) + 'a' - 'A' : (c))
#define UPPER(c) ((c) >= 'a' && (c) <= 'z' ? (c) + 'A' - 'a' : (c))
#define IS_SET(flag, bit) ((flag) & (bit))
#define SET_BIT(var, bit) ((var) |= (bit))
#define REMOVE_BIT(var, bit) ((var) &= ~(bit))
#define TOGGLE_BIT(var, bit) ((var) ^= (bit))

/*
 * Data files used by the server.
 *
 * AREA_LIST contains a list of areas to boot.
 * All files are read in completely at bootup.
 * Most output files (bug, idea, typo, shutdown) are append-only.
 *
 * The NULL_FILE is held open so that we have a stream handle in reserve,
 *   so players can go ahead and telnet to all the other descriptors.
 * Then we close it whenever we need to open a file (e.g. a save file).
 */

#define BASE_DIR "/mud/moosehead"
#define DATA_DIR BASE_DIR "/data"
#define PLAYER_DIR DATA_DIR "/player/"    /* Player files */
#define GOD_DIR DATA_DIR "/gods/"         /* list of gods */
#define COLL_DIR DATA_DIR "/collated/"    /* collated areas output */
#define CLAN_DIR DATA_DIR "/clan/"        /* clan stuff */
#define CLAN_BAK_DIR DATA_DIR "/clanbak/" /* clan stuff */
#define NEW_DIR DATA_DIR "/newareas/"     /* new areas */
#ifdef OLC_VERSION
#define TEMP_FILE DATA_DIR "/player/mhstmp"
#define TEMP_FILE2 DATA_DIR "/player/mhstmp2"
#else
#define TEMP_FILE DATA_DIR "/player/romtmp"
#define TEMP_FILE2 DATA_DIR "/player/mhstmp2"
#endif
#define NULL_FILE "/dev/null" /* To reserve one stream        */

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

#include <sys/time.h>
#include <stdio.h>
#include <stdbool.h>

typedef short int sh_int;

/*
 * Function types.
 */
#define args(list) list
typedef struct char_data CHAR_DATA;
typedef void DO_FUN(CHAR_DATA *ch, char *argument);
typedef bool SPEC_FUN(CHAR_DATA *ch);
typedef void SPELL_FUN(int sn, int level, CHAR_DATA *ch, void *vo, int target);

#define DECLARE_DO_FUN(fun) DO_FUN fun
#define DECLARE_SPELL_FUN(fun) SPELL_FUN fun

typedef struct plan_exit_data PLAN_EXIT_DATA;
typedef struct alliance_data ALLIANCE_DATA;
typedef struct clan_data CLAN_DATA;
typedef struct clan_char CLAN_CHAR;
typedef struct merit_tracker MERIT_TRACKER;
typedef struct plan_data PLAN_DATA;
typedef struct damage_data DAMAGE_DATA;
typedef struct affect_data AFFECT_DATA;
typedef struct area_data AREA_DATA;
typedef struct ban_data BAN_DATA;
typedef struct dns_data DNS_DATA;
typedef struct buf_type BUFFER;
typedef struct cstat_data CSTAT_DATA;
typedef struct descriptor_data DESCRIPTOR_DATA;
typedef struct exit_data EXIT_DATA;
typedef struct extra_descr_data EXTRA_DESCR_DATA;
typedef struct help_data HELP_DATA;
typedef struct help_tracker HELP_TRACKER;
typedef struct kill_data KILL_DATA;
typedef struct mob_index_data MOB_INDEX_DATA;
typedef struct note_data NOTE_DATA;
typedef struct trade_data TRADE_DATA;
typedef struct obj_data OBJ_DATA;
typedef struct obj_index_data OBJ_INDEX_DATA;
typedef struct pc_data PC_DATA;
typedef struct gen_data GEN_DATA;
typedef struct reset_data RESET_DATA;
typedef struct room_index_data ROOM_INDEX_DATA;
typedef struct shop_data SHOP_DATA;
typedef struct time_info_data TIME_INFO_DATA;
typedef struct weather_data WEATHER_DATA;
typedef struct edit_data EDIT_DATA;
typedef struct macro_data MACRO_DATA;
typedef struct line_data LINE_DATA;
typedef struct line_edit_data LINE_EDIT_DATA;
typedef struct vnum_range_data VNUM_RANGE_DATA;
typedef struct card_data CARD_DATA;
typedef struct recipe_data RECIPE_DATA;

/*
 * String and memory management parameters.
 */
#define MAX_KEY_HASH 1024
#define MAX_STRING_LENGTH 4608
#define MAX_INPUT_LENGTH 256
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
#define MAX_SKILL 450
#define MAX_GROUP 67
#define MAX_IN_GROUP 30
#define MAX_ALIAS 15
#define MAX_RANK 5
#define MAX_CLASS 15
#define MAX_GIFTS 16
#define MAX_GIFT 3
#define MAX_PC_RACE 18
#define MAX_CLAN 22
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
 * Descriptor (channel) structure.
 */
struct descriptor_data {
    DESCRIPTOR_DATA *next;
    DESCRIPTOR_DATA *snoop_by;
    CHAR_DATA *character;
    CHAR_DATA *original;
    bool valid;
    char *host;
    sh_int descriptor;
    sh_int connected;
    bool fcommand;
    char inbuf[4 * MAX_INPUT_LENGTH];
    char incomm[MAX_INPUT_LENGTH];
    char inlast[MAX_INPUT_LENGTH];
    bool input_received;
    int repeat;
    int port;
    int proxy_port;
    char *outbuf;
    char *name;
    int outsize;
    int outtop;
    char *showstr_head;
    char *showstr_point;
};

struct improve_type {
    sh_int cost;
};

/*
 * Attribute bonus structures.
 */
struct str_app_type {
    sh_int tohit;
    sh_int todam;
    sh_int carry;
    sh_int wield;
};

struct int_app_type {
    sh_int learn;
};

struct wis_app_type {
    sh_int practice;
};

struct dex_app_type {
    sh_int defensive;
};

struct con_app_type {
    sh_int hitp;
    sh_int shock;
};

struct agt_app_type {
    sh_int reflexive;
};

struct end_app_type {
    sh_int stamina;
};

struct soc_app_type {
    sh_int influence;
};

/*
 * TO types for act.
 */
#define TO_ROOM 0
#define TO_NOTVICT 1
#define TO_VICT 2
#define TO_CHAR 3
#define TO_ALL 4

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

/*
 * Clan Stat types.
 */
struct cstat_data {
    CSTAT_DATA *next;
    sh_int clan;
    sh_int kills;
};

// New help code
#define HELP_STAT_LEGACY 1
#define HELP_STAT_DRAFT 2
#define HELP_STAT_REVIEW 4
#define HELP_STAT_FINAL 8
#define HELP_STAT_BASICS 15 // For use before saving to strip out temp OLC flags
// Gap for use in future saved stats if needed
#define HELP_STAT_MODIFIED 64
#define HELP_STAT_EDITING 128
#define HELP_STAT_EXTRAS 192 // The ones not included in HELP_STAT_BASICS

/*
 * Help table types.
 */
struct help_data {
    HELP_DATA *next;
    sh_int level;
    char *keyword;
    char *text;
    char *related;
    int status;
    time_t modified;
    char *editor;
};

struct help_tracker {
    char *keyword;
    HELP_DATA *help;
    HELP_TRACKER *prev, *next;
};

/*
 * Shop types.
 */
#define MAX_TRADE 5

struct shop_data {
    SHOP_DATA *next;            /* Next shop in list            */
    sh_int keeper;              /* Vnum of shop keeper mob      */
    sh_int buy_type[MAX_TRADE]; /* Item types shop will buy     */
    sh_int profit_buy;          /* Cost multiplier for buying   */
    sh_int profit_sell;         /* Cost multiplier for selling  */
    sh_int open_hour;           /* First opening hour           */
    sh_int close_hour;          /* First closing hour           */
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

#define MAX_GUILD 2
#define MAX_STATS 8
#define MAX_SAVES 3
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

struct class_type {
    char *name;              /* the full name of the class */
    char who_name[4];        /* Three-letter name for 'who'  */
    sh_int attr_prime;       /* Prime attribute              */
    sh_int attr_second;      /* Secondary attribute 		*/
    sh_int weapon;           /* First weapon                 */
    sh_int guild[MAX_GUILD]; /* Vnum of guild rooms          */
    sh_int skill_adept;      /* Maximum skill level          */
    sh_int thac0_00;         /* Thac0 for level  0           */
    sh_int thac0_32;         /* Thac0 for level 32           */
    sh_int dam_mod;          /* Damage modifier              */
    sh_int hp_min;           /* Min hp gained on leveling    */
    sh_int hp_max;           /* Max hp gained on leveling    */
    sh_int fMana;            /* Class gains mana on level    */
    bool reclass;            /* Class only second time around*/
    sh_int allowed[2];       /* Permitted classes 		*/
    char *base_group;        /* base skills gained           */
    char *default_group;     /* default skills gained        */
};

struct deity_type {
    char *name;
    char *pname;
    char *gifts[MAX_GIFT];
    sh_int align;
    bool clan;
};

struct item_type {
    int type;
    char *name;
};

struct material_type {
    char *name;
    sh_int toughness;
    long flags;
};

struct weapon_type {
    char *name;
    sh_int vnum;
    sh_int type;
    sh_int *gsn;
};

struct wiznet_type {
    char *name;
    long flag;
    int level;
};

struct pnet_type {
    char *name;
    long flag;
    int level;
};

struct attack_type {
    char *name; /* name */
    char *noun; /* message */
    int damage; /* damage class */
};

struct race_type {
    char *name;   /* call name of the race */
    bool pc_race; /* can be chosen by pcs */
    long act;     /* act bits for the race */
    long aff;     /* aff bits for the race */
    long off;     /* off bits for the race */
    long imm;     /* imm bits for the race */
    long res;     /* res bits for the race */
    long vuln;    /* vuln bits for the race */
    long form;    /* default form flag for the race */
    long parts;   /* default parts for the race */
};

struct pc_race_type /* additional data for pc races */
{
    char *name; /* MUST be in race_type */
    char who_name[7];
    sh_int points;                /* cost in points of the race */
    sh_int starting_hmv[3];       /* starting Hp Mana moVe */
    sh_int class_mult[MAX_CLASS]; /* exp multiplier for class, * 100 */
    char *skills[5];              /* bonus skills for the race */
    sh_int stats[MAX_STATS];      /* starting stats */
    sh_int max_stats[MAX_STATS];  /* maximum stats */
    sh_int size;                  /* aff bits for the race */
};

/*
 * Damage dealt
 */
struct damage_data {
    DAMAGE_DATA *next;
    bool valid;
    sh_int duration;
    sh_int damage;
    sh_int type;
    /* Add maladiction tracking here eventually */
    char *source;
    CHAR_DATA *temp_target;
};

/*
 * An affect.
 */
struct affect_data {
    AFFECT_DATA *next;
    bool valid;
    sh_int where;
    sh_int type;
    sh_int level;
    sh_int duration;
    sh_int location;
    sh_int modifier;
    long bitvector;
    long caster_id;
};

/* where definitions */
#define TO_AFFECTS 0
#define TO_OBJECT 1
#define TO_IMMUNE 2
#define TO_RESIST 3
#define TO_VULN 4
#define TO_WEAPON 5
#define DAMAGE_OVER_TIME 6
#define TO_AFFECTS_EXT 7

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
 * Bits for 'affected_by_ext'.
 */
#define AFF_EXT_BLOODY (A)
#define AFF_EXT_ANNOINTMENT (B)
#define AFF_EXT_SHADED (N)

/*
 * Bits for 'affected_by'.
 * Used in #MOBILES.
 */
#define AFF_BLIND (A)
#define AFF_INVISIBLE (B)
#define AFF_DETECT_EVIL (C)
#define AFF_DETECT_GOOD (C)
#define AFF_DETECT_ALIGN (C)
#define AFF_DETECT_INVIS (D)
#define AFF_DETECT_MAGIC (E)
#define AFF_DETECT_HIDDEN (F)
#define AFF_FAERIE_FOG (G)
#define AFF_SANCTUARY (H)
#define AFF_FAERIE_FIRE (I)
#define AFF_INFRARED (J)
#define AFF_CURSE (K)
#define AFF_MORPH (L)
#define AFF_POISON (M)
#define AFF_PROTECT_EVIL (N)
#define AFF_PROTECT_GOOD (O)
#define AFF_SNEAK (P)
#define AFF_HIDE (Q)
#define AFF_SLEEP (R)
#define AFF_CHARM (S)
#define AFF_FLYING (T)
#define AFF_PASS_DOOR (U)
#define AFF_HASTE (V)
#define AFF_CALM (W)
#define AFF_PLAGUE (X)
#define AFF_WEAKEN (Y)
#define AFF_WEAPONRY (Z)
#define AFF_BERSERK (aa)
#define AFF_SWIM (bb)
#define AFF_REGENERATION (cc)
#define AFF_SLOW (dd)
#define AFF_WITHSTAND_DEATH (ee)

// Bits for room affects (Don't save over reboot)
#define RAFF_NATURE (A)
#define RAFF_SHADED (B)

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
#define QUEST_COUNT 3 /* NEVER DECREMENT THIS OR YOU WILL BREAK LOADING */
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

#define LINK_MAX 6
#define LINK_NORMAL 5

/*
 * Apply types (for affects).
 * Used in #OBJECTS.
 */
#define APPLY_NONE 0
#define APPLY_STR 1
#define APPLY_DEX 2
#define APPLY_INT 3
#define APPLY_WIS 4
#define APPLY_CON 5
#define APPLY_SEX 6
#define APPLY_CLASS 7
#define APPLY_LEVEL 8
#define APPLY_AGE 9
#define APPLY_HEIGHT 10
#define APPLY_WEIGHT 11
#define APPLY_MANA 12
#define APPLY_HIT 13
#define APPLY_MOVE 14
#define APPLY_GOLD 15
#define APPLY_EXP 16
#define APPLY_AC 17
#define APPLY_HITROLL 18
#define APPLY_DAMROLL 19
#define APPLY_SAVES 20
#define APPLY_SAVING_PARA 20
#define APPLY_SAVING_ROD 21
#define APPLY_SAVING_PETRI 22
#define APPLY_SAVING_BREATH 23
#define APPLY_SAVING_SPELL 24
#define APPLY_SPELL_AFFECT 25
#define APPLY_SIZE 26
#define APPLY_REFLEX_SAVE 27
#define APPLY_FORTITUDE_SAVE 28
#define APPLY_WILLPOWER_SAVE 29
#define APPLY_AGT 30
#define APPLY_END 31
#define APPLY_SOC 32

/***************************************************************************
 *                                                                         *
 *                   VALUES OF INTEREST TO AREA BUILDERS                   *
 *                   (End of this section ... stop here)                   *
 *                                                                         *
 ***************************************************************************/

/*
 * Conditions.
 */
#define COND_DRUNK 0
#define COND_FULL 1
#define COND_THIRST 2
#define COND_HUNGER 3

/*
 * Positions.
 */
#define POS_DEAD 0
#define POS_MORTAL 1
#define POS_INCAP 2
#define POS_STUNNED 3
#define POS_SLEEPING 4
#define POS_RESTING 5
#define POS_SITTING 6
#define POS_FIGHTING 7
#define POS_STANDING 8

/*
 * Race Colors
 */
#define RACE_GREY 1
#define RACE_LIGHT 1
#define RACE_DARK 0

/*
 * Display bits
 */
#define DISP_COMPACT (A)
#define DISP_BRIEF_DESCR (B)
#define DISP_BRIEF_COMBAT (C)
#define DISP_BRIEF_WHOLIST (D)
#define DISP_BRIEF_EQLIST (E)
#define DISP_PROMPT (F)
#define DISP_SHOW_AFFECTS (G)
#define DISP_DISP_VNUM (H)
#define DISP_COLOR (I)
#define DISP_COMBINE (J)
#define DISP_CODER (K)
#define DISP_BRIEF_SCAN (L)
#define DISP_BRIEF_CHAR_DESCR (M)
#define DISP_SURNAME (N)
#define DISP_NOTITLES (O)
#define DISP_DAMAGE (P)

/*
 * MHS bits 
 */
#define MHS_OLD_RECLASS (A)
#define MHS_MUTANT (B)
#define MHS_HIGHLANDER (C)
#define MHS_SAVANT (D)
/* Savant flag is for a Guerrand quest */
#define MHS_SHAPESHIFTED (E)
#define MHS_ADVISORY_BOARD (F)
#define MHS_ELEMENTAL (G)
#define MHS_FADE (H)
#define MHS_LISTEN (I)
#define MHS_MOUNT (J)
#define MHS_NOMOUNT (K)
#define MHS_SHAPEMORPHED (L)
#define MHS_PREFRESHED (M)
#define MHS_NORESCUE (N)
#define MHS_GLADIATOR (O)
#define MHS_BANISH (P)
/* added for call warhorse spell */
#define MHS_WARHORSE (Q)
#define MHS_KAETH_CLEAN (R)
#define MHS_WARLOCK_ENEMY (S)
#define MHS_ZEALOT_ENEMY (T)
#define MHS_POSSE_ENEMY (U)
#define MHS_HONOR_ENEMY (V)
/*2 lines added for necromancer kit by Boogums */
#define MHS_VAMPIRIC_TOUCH (W)
#define MHS_FULL_SAC (X)
#define MHS_OLC (Z)
//highest we can go is ee so doing noregen first
#define MHS_CURSE (aa)
#define MHS_MATOOK_COUNCIL (bb)

/*
 * Clan flags for clan leader command "sanction"
 */
#define CLAN_NO_HALL (A)
#define CLAN_NO_REGEN (B)
#define CLAN_NO_HEALER (C)
#define CLAN_NO_STORE (D)
#define CLAN_NO_CHANNEL (E)
#define CLAN_NO_SKILL_1 (F)
#define CLAN_NO_SKILL_2 (G)
#define CLAN_NO_PORTALS (H)
#define CLAN_ALLOW_SANC (I)
#define CLAN_PAB (J)
#define CLAN_BEEN_ZEALOT (K)
/* Fine grain control over clan hall building permissions */
#define CLAN_CAN_BUILD                                                         \
    (L) /* Set if any other permissions are set, or to just allow viewing */
#define CLAN_CAN_CREATE (M) /* Can only edit a planned item they just created */
#define CLAN_CAN_EDIT (N)   /* Can edit or delete existing planned items */
#define CLAN_CAN_PLACE (O)  /* Can place a planned item */
#define CLAN_CAN_REMOVE (P) /* Can remove a placed item */

/* Extra option bits */
#define OPT_NOGPROMPT (A)
#define OPT_REPLYLOCK (B)
#define OPT_CHANNELSTAMP (C)
#define OPT_NOSAFELINK (D)

/*
 * ACT bits for players.
 */
#define PLR_IS_NPC (A) /* Don't EVER set.      */

/* RT auto flags */
#define PLR_AUTOPEEK (B)
#define PLR_AUTOASSIST (C)
#define PLR_AUTOEXIT (D)
#define PLR_AUTOLOOT (E)
#define PLR_AUTOSAC (F)
#define PLR_AUTOGOLD (G)
#define PLR_AUTOSPLIT (H)

/* remort flags */
#define PLR_VAMP (I)
#define PLR_WERE (J)
#define PLR_MUMMY (O)

#define PLR_NOOUTOFRANGE (K)
#define PLR_WEAPONRY (L)

/* RT personal flags */
#define PLR_NOWAKE (M)
#define PLR_HOLYLIGHT (N)
#define PLR_CANLOOT (P)
#define PLR_NOSUMMON (Q)
#define PLR_NOFOLLOW (R)
#define PLR_NOCANCEL (S)
#define PLR_NOAUTORECALL (T)
#define PLR_RECLASS (cc)
#define PLR_CANCLAN (dd)
/* penalty flags */
#define PLR_PERMIT (U)
#define PLR_DWEEB (V)
#define PLR_LOG (W)
#define PLR_DENY (X)
#define PLR_FREEZE (Y)
#define PLR_THIEF (Z)
#define PLR_KILLER (aa)
#define PLR_THUG (bb)

/* RT comm flags -- may be used on both mobs and chars */
#define COMM_QUIET (A)
#define COMM_DEAF (B)
#define COMM_NOWIZ (C)
#define COMM_NOAUCTION (D)
#define COMM_NOGOSSIP (E)
#define COMM_NOQUESTION (F)
#define COMM_NOMUSIC (G)
#define COMM_NOCLAN (H)
#define COMM_NOQUOTE (I)
#define COMM_SILENCE (J)
#define COMM_NOOOC (cc)
#define COMM_NOGLADIATOR (L)

/* display flags */
#define COMM_true_TRUST (K)
#define COMM_TELNET_GA (P)
#define COMM_NOGRATS (R)
#define COMM_TELL_BEEP (S)
#define COMM_BRIEF_MENUS (aa)
#define COMM_NOBITCH (T)

/* penalties */
#define COMM_NOEMOTE (U)
#define COMM_NOSHOUT (V)
#define COMM_NOTELL (W)
#define COMM_NOCHANNELS (X)
#define COMM_NONOTES (dd)
#define COMM_SNOOP_PROOF (Y)
#define COMM_AFK (Z)
#define COMM_IN_OLC (bb)
#define COMM_NOTITLE (M)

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
 * Prototype for a mob.
 * This is the in-memory version of #MOBILES.
 */
struct mob_index_data {
    MOB_INDEX_DATA *next;
    SPEC_FUN *spec_fun;
    SHOP_DATA *pShop;
    AREA_DATA *area;
    sh_int vnum;
    sh_int group;
    bool new_format;
    sh_int count;
    sh_int killed;
    char *player_name;
    char *short_descr;
    char *long_descr;
    char *description;
    char *spec_words[3];
    char *label;
    long act;
    long affected_by;
    long affected_by_ext;
    int bounty_level;
    sh_int alignment;
    sh_int level;
    sh_int hitroll;
    sh_int hit[3];
    sh_int mana[3];
    sh_int damage[3];
    sh_int ac[4];
    sh_int dam_type;
    long off_flags;
    long imm_flags;
    long res_flags;
    long vuln_flags;
    sh_int start_pos;
    sh_int default_pos;
    sh_int sex;
    sh_int race;
    long wealth;
    sh_int gold;
    long form;
    long parts;
    sh_int size;
    char *material;
};

/* memory settings */
#define MEM_CUSTOMER A
#define MEM_SELLER B
#define MEM_HOSTILE C
#define MEM_AFRAID D

/* memory for mobs */

/*
 * One character (PC or NPC).
 */
struct char_data {
    CHAR_DATA *next;
    CHAR_DATA *next_in_room;
    CHAR_DATA *master;
    CHAR_DATA *leader;
    CHAR_DATA *fighting;
    CHAR_DATA *riding;
    CHAR_DATA *passenger;
    CHAR_DATA *reply;
    CHAR_DATA *pet;
    CHAR_DATA *ignoring;
    CHAR_DATA *grab_by;
    CHAR_DATA *grabbing;
    SPEC_FUN *spec_fun;
    MOB_INDEX_DATA *pIndexData;
    DESCRIPTOR_DATA *desc;
    AFFECT_DATA *affected;
    AFFECT_DATA *flash_affected;
    NOTE_DATA *pnote;
    OBJ_DATA *carrying;
    OBJ_DATA *on;
    ROOM_INDEX_DATA *in_room;
    ROOM_INDEX_DATA *was_in_room;
    AREA_DATA *zone;
    TRADE_DATA *trade;
    PC_DATA *pcdata;
    GEN_DATA *gen_data;
    /*
    int			redid;
    */
    bool valid;
    char *name;
    long id;
    sh_int version;
    char *short_descr;
    char *long_descr;
    char *description;
    char *prompt;
    sh_int group;
    sh_int icg;
    long icg_bits;
    CLAN_DATA *join;
    sh_int kit;
    sh_int species_enemy; /** ranger stuff */
    sh_int home_terrain;  /*** ranger stuff */
    sh_int sex;
    sh_int class;
    sh_int race;
    sh_int level;
    sh_int trust;
    int played;
    int lines; /* for the pager */
    time_t logon;
    sh_int timer;
    sh_int wait;
    sh_int daze;
    sh_int hit;
    sh_int max_hit;
    sh_int mana;
    sh_int max_mana;
    sh_int move;
    sh_int max_move;
    long gold;
    long silver;
    int in_bank;
    int exp;
    long act;
    long mhs;
    long display; /* BS display flags */
    long comm;    /* RT added to pad the vector */
    long wiznet;  /* wiz stuff */
    long pnet;    /* player info stuff */
    long imm_flags;
    long res_flags;
    long vuln_flags;
    sh_int invis_level;
    sh_int incog_level;
    long affected_by;
    long affected_by_ext;
    sh_int position;
    sh_int practice;
    sh_int train;
    sh_int skill_points;
    sh_int carry_weight;
    sh_int carry_number;
    sh_int saving_throw;
    sh_int alignment;
    sh_int hitroll;
    sh_int damroll;
    sh_int armor[4];
    sh_int wimpy;
    sh_int life_timer;
    sh_int trumps;
    sh_int clan;
    CARD_DATA *hand[4];
    /* stats */
    sh_int perm_stat[MAX_STATS];
    sh_int mod_stat[MAX_STATS];
    /* parts stuff */
    long form;
    long parts;
    sh_int size;
    char *material;
    /* mobile stuff */
    long off_flags;
    sh_int damage[3];
    sh_int dam_type;
    sh_int start_pos;
    sh_int default_pos;
    CHAR_DATA *lAb;
    /* Shapeshifter Stuff */
    sh_int save_stat[MAX_STATS];
    sh_int save_race;
    sh_int save_con_mod;
    sh_int saves[MAX_SAVES]; /* 0 = fort, 1 = reflex, 2 = willpower */
    int qnum; /* For saving script details - sometimes saving state is needed */
    int qnum2; /* Being in all NPCs allows far more complexity in quests */
    sh_int last_move;
    int alert;
    CHAR_DATA *qchar;
    CHAR_DATA *follower;
    CHAR_DATA *next_groupmate;
    DAMAGE_DATA *damaged;
};

#include "menu.h"

#define EDIT_DEFAULT_ROOM 1 /* Default to current or use old */
#define EDIT_DEFAULT_OBJ 2
#define EDIT_DEFAULT_MOB 4
#define EDIT_CREATE_NOTHING 8 /* How much to prompt when creating */
#define EDIT_CREATE_MINIMAL 16
#define EDIT_CREATE_ALL 32
#define EDIT_AUTO_CREATE 64  /* Create rooms as the char walks into walls */
#define EDIT_DOUBLE_DOOR 128 /* Make double sided doors */
#define EDIT_BRIEF_MENUS 256

struct edit_data {
    AREA_DATA *area;

    ROOM_INDEX_DATA *room;
    OBJ_INDEX_DATA *obj;
    MOB_INDEX_DATA *mob;
    sh_int exit;
    int per_flags;   /* personal flags */
    long *mod_flags; /* pointer to flags to be modified */
    char **flag_table;
    MENU_DATA *prev_menu;
    VNUM_RANGE_DATA *range;
};

struct macro_data {
    MACRO_DATA *next;
    char *name;
    char *text;
    sh_int mark;
};

/* One line in the editor */
struct line_data {
    LINE_DATA *next;
    char *text;
};

/* Main editor data structure */
struct line_edit_data {
    LINE_EDIT_DATA *next;
    int cur_line, mode, flags;
    LINE_DATA *line;
    MENU_DATA *prev_menu;
    DO_FUN *call_back;
};

/*
 * Data which only PC's have.
 */
struct pc_data {
    PC_DATA *next;
    BUFFER *buffer;
    DO_FUN *interp_fun;
    MENU_DATA *menu;
    EDIT_DATA edit;
    MACRO_DATA *macro;
    LINE_EDIT_DATA *line_edit;
    CHAR_DATA *req_trade;
    bool no_out;
    char *email;
    sh_int macro_count;
    sh_int node;
    sh_int capped;
    sh_int specialize;
    sh_int old_class;
    bool valid;
    char *pwd;
    char *bamfin;
    char *bamfout;
    char *title;
    char *who_name;
    char *last_kill;
    char *last_attacked_by;
    sh_int last_attacked_by_timer;
    char *last_killed_by;
    time_t last_note;
    time_t last_idea;
    time_t last_penalty;
    time_t last_news;
    time_t last_changes;
    time_t last_ooc;
    time_t last_bug;
    time_t last_cnote;
    time_t last_qnote;
    time_t last_immnote;
    sh_int perm_hit;
    sh_int perm_mana;
    /*  sh_int              perm_move; */
    long perm_move;
    sh_int true_sex;
    sh_int quit_time; /* time until quit for flee-quiters */
    sh_int barbarian; /* barbarian attack timer */
    sh_int mutant_timer;
    sh_int skill_point_timer;
    sh_int skill_point_tracker;
    sh_int logout_tracker;
    sh_int gladiator_attack_timer;
    sh_int gladiator_team;
    sh_int savant;
    int last_level;
    sh_int condition[4];
    sh_int old_learned[MAX_SKILL];
    sh_int learned[MAX_SKILL];
    sh_int last_learned[MAX_SKILL]; /* for color thing */
    bool group_known[MAX_GROUP];
    sh_int points;
    bool confirm_delete;
    bool confirm_loner;
    bool confirm_outcast;
    char *alias[MAX_ALIAS];
    char *alias_sub[MAX_ALIAS];
    sh_int deity;
    sh_int new_deity;
    int switched;
    sh_int sac;
    sh_int rank;
    sh_int debit_level;
    sh_int outcT;
    sh_int ruffT;
    sh_int matookT;
    char hostmask[80];
#ifdef NEVER_DEFINED
    long imc_deaf;     /* IMC deaf-to-channel flags */
    long imc_allow;    /* IMC channel allow overrides */
    long imc_deny;     /* IMC channel deny overrides */
    char *rreply;      /* IMC reply-to */
    char *rreply_name; /* IMC reply-to shown to char */
    char *ice_listen;  /* ICE listening-to-channels list */
#endif
    time_t created_date;
    char *last_host;
    sh_int second_hitroll;
    sh_int second_damroll;
    sh_int save_clan;
    long clan_flags;
    sh_int afk_counter;
    char *surname;
    int abolish_timer;
    int wraith_timer;
    int ambush_timer;
    int trap_timer;
    int deity_timer;
    long new_opt_flags;
    long bounty;
    /* used in pkill, no kr or stats change if death timer is not = 0 */
    sh_int last_death_timer;
    sh_int combats_since_last_login;
    time_t last_combat_date;
    sh_int logins_without_combat;
    time_t last_kill_date;
    sh_int logins_without_kill;
    time_t last_death_date;
    sh_int logins_without_death;
    bool died_today;
    bool killed_today;
    int killer_data[4];
    long steal_data[3];
    int merit_stolen;
    int gladiator_data[6];
    int highlander_data[2];
    CHAR_DATA *glad_bet_on;
    int glad_bet_amt;
    int glad_tot_bet;
    sh_int deity_favor;
    sh_int deity_favor_timer;
    sh_int deity_trial;
    sh_int deity_trial_timer;
    sh_int pref_stat;
    sh_int half_train;   // Half a train
    sh_int retrain;      // Converted trains that can be bought back
    sh_int half_retrain; // You don't lose converted trains by remorting
    sh_int trained_hit;  // For future use with stat balancing
    sh_int trained_mana; // For future use with stat balancing
    sh_int trained_move; // For future use with stat balancing
    sh_int fast_h;
    sh_int fast_m;
    OBJ_DATA *linked[LINK_MAX]; /* Set to NULL */
    long edit_flags;
    PLAN_DATA *edit_obj;
    CLAN_CHAR *clan_info;
    PLAN_DATA *rev_obj;
    int rev_type;
    CLAN_DATA *rev_clan;
    bool edits_made;
    int bank_gold;
    bool bypass_blind; /* Blind bypass code */
    int quest_wins[QUEST_COUNT];
    int quest_count; // Number of active quests
    sh_int edit_type;
    int edit_limit;
    int edit_len;   /* Index for end of string */
    int edit_count; /* Index for last line entered */
    char *edit_str;
    int timestamps;
    char *timestamp_color;
    int rlock_time;
    int pulse_timer;
    int pulse_type;
    void *pulse_target;
    bool weapon_too_heavy;
    int corpse_timer;
    sh_int old_join;
    int old_c_clan; /* Old clan recording in case of reworking bonus merit */
    int old_c_hours;
    int old_c_rank;
    int bank_eggs;
    int bank_bricks;

    /*start_time is to combat ppl using IMs to scout*/
    int start_time;
    /*convert_timer is used by the zealot convert skill*/
    int convert_timer;
};

/* Data for generating characters -- only used during generation */
struct gen_data {
    GEN_DATA *next;
    bool valid;
    bool skill_chosen[MAX_SKILL];
    bool group_chosen[MAX_GROUP];
    int points_chosen;
    int bonus_points;
};

struct merit_tracker {
    MERIT_TRACKER *next;
    bool valid;
    int amount;
    int expire;
};

/*
 * Liquids.
 */
#define LIQ_WATER 0

struct liq_type {
    char *liq_name;
    char *liq_color;
    sh_int liq_affect[5];
};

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
 * Kits 
 */
struct kit_type {
    char *name;
    sh_int cost;
    int min_stat[MAX_STATS];
    bool class[MAX_CLASS];
    bool race[MAX_PC_RACE];
    bool sex[3];
    long flags;
    char *skills[5];
};

/*
 * Exit data.
 */
struct exit_data {
    EXIT_DATA *next;

    union {
        ROOM_INDEX_DATA *to_room;
        sh_int vnum;
    } u1;
    long exit_info;
    sh_int key;
    char *keyword;
};

/*
 * Reset commands:
 *   '*': comment
 *   'M': read a mobile 
 *   'O': read an object
 *   'P': put object in object
 *   'G': give object to mobile
 *   'E': equip object to mobile
 *   'D': set state of door
 *   'R': randomize room exits
 *   'S': stop (end of list)
 */

/*
 * Area-reset definition.
 */
struct reset_data {
    RESET_DATA *next;
    char command;
    sh_int arg1;
    sh_int arg2;
    sh_int arg3;
    sh_int arg4;
};

/*
 * Area definition.
 */
struct area_data {
    AREA_DATA *next;
    RESET_DATA *reset_first;
    RESET_DATA *reset_last;
    char *file_name;
    char *name;
    char *credits;
    sh_int age;
    sh_int nplayer;
    sh_int low_range;
    sh_int high_range;
    bool empty;
    bool freeze;
    bool new_area;
    bool under_develop;
    bool no_transport; /* BS for obstacle courses */
    sh_int min_vnum_room;
    sh_int max_vnum_room;
    sh_int min_vnum_obj;
    sh_int max_vnum_obj;
    sh_int min_vnum_mob;
    sh_int max_vnum_mob;
};

/*
 * Room type.
 */
struct room_index_data {
    ROOM_INDEX_DATA *next;
    CHAR_DATA *people;
    OBJ_DATA *contents;
    EXTRA_DESCR_DATA *extra_descr;
    AREA_DATA *area;
    AFFECT_DATA *affected;
    EXIT_DATA *exit[6];
    sh_int obs_target;
    char *name;
    char *description;
    char *owner;
    sh_int vnum;
    long room_flags;
    sh_int light;
    sh_int sector_type;
    sh_int heal_rate;
    sh_int mana_rate;
    sh_int clan;
    char *label;
    long room_affects;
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
 * Skills include spells as a particular case.
 */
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
 * Character macros.
 */
#define HAS_KIT(ch, ikit) ((ch)->kit == (kit_lookup(ikit)))
#define IS_NPC(ch) (IS_SET((ch)->act, ACT_IS_NPC))
#define IS_IMMORTAL(ch) (get_trust(ch) >= LEVEL_IMMORTAL)
#define IS_TRUSTED(ch, level) (get_trust((ch)) >= (level))
#define IS_AFFECTED(ch, sn) (IS_SET((ch)->affected_by, (sn)))

#define IS_GOOD(ch) (ch->alignment >= 350)
#define IS_EVIL(ch) (ch->alignment <= -350)
#define IS_NEUTRAL(ch) (!IS_GOOD(ch) && !IS_EVIL(ch))

#define IS_AWAKE(ch) (ch->position > POS_SLEEPING)
#define GET_AC(ch, type)                                                       \
    ((ch)->armor[type] +                                                       \
     (IS_AWAKE(ch) ? dex_app[get_curr_stat(ch, STAT_DEX)].defensive : 0))
#define GET_HITROLL(ch)                                                        \
    ((ch)->hitroll + str_app[get_curr_stat(ch, STAT_STR)].tohit)
#define GET_DAMROLL(ch)                                                        \
    ((ch)->damroll + str_app[get_curr_stat(ch, STAT_STR)].todam)
#define GET_SECOND_HITROLL(ch)                                                 \
    ((ch)->pcdata->second_hitroll + str_app[get_curr_stat(ch, STAT_STR)].tohit)
#define GET_SECOND_DAMROLL(ch)                                                 \
    ((ch)->pcdata->second_damroll + str_app[get_curr_stat(ch, STAT_STR)].todam)

#define IS_OUTSIDE(ch) (!IS_SET((ch)->in_room->room_flags, ROOM_INDOORS))

#define WAIT_STATE wait_state
#define DAZE_STATE(ch, npulse) ((ch)->daze = UMAX((ch)->daze, (npulse)))
#define get_carry_weight(ch)                                                   \
    ((ch)->carry_weight + (ch)->silver / 10 + (ch)->gold * 2 / 5)

/*
 * Description macros.
 */
#define PERS(ch, looker, ooc)                                                  \
    (can_see(looker, ch, ooc) ? (IS_NPC(ch) ? ch->short_descr : ch->name)      \
                              : (IS_IMMORTAL(ch) ? "an Immortal" : "someone"))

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

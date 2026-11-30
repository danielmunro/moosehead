#pragma once

#include "util.h"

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

#include "bits.h"

#include "types.h"

#include "editor.h"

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

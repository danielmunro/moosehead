#pragma once

#include "types.h"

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

/*
 * TO types for act.
 */
#define TO_ROOM 0
#define TO_NOTVICT 1
#define TO_VICT 2
#define TO_CHAR 3
#define TO_ALL 4

/*
 * Connected state for a channel.
 */
#define CON_PLAYING 0
#define CON_GET_NAME 1
#define CON_GET_OLD_PASSWORD 2
#define CON_CONFIRM_NEW_NAME 3
#define CON_GET_NEW_PASSWORD 4
#define CON_CONFIRM_NEW_PASSWORD 5
#define CON_GET_NEW_RACE 6
#define CON_GET_NEW_SEX 7
#define CON_GET_NEW_CLASS 8
#define CON_GET_ALIGNMENT 9
#define CON_DEFAULT_CHOICE 10
#define CON_GEN_GROUPS 11
#define CON_PICK_WEAPON 12
#define CON_READ_IMOTD 13
#define CON_READ_MOTD 14
#define CON_BREAK_CONNECT 15
#define CON_EDITOR 16
#define CON_PICK_STATS 17
#define CON_PICK_DEITY 18
#define CON_GET_OLD_CLASS 19
#define CON_PREFRESH_CHAR 20
#define CON_TEMP_SMURF_PASSWORD 21
#define CON_GET_SURNAME 22
#define CON_PICK_STATS_DEFAULT 23

#define TIMESTAMP_MASK 63
#define TIMESTAMP_GLOBAL 64
#define TIMESTAMP_TELLS 128
#define TIMESTAMP_SHOW 256
#define TIMESTAMP_UPPERMASK 64 | 128 | 256

extern DESCRIPTOR_DATA *descriptor_list;
extern time_t current_time;
extern sh_int posse_kills;
extern sh_int honor_kills;
extern sh_int warlock_kills;
extern sh_int demise_kills;
extern sh_int avarice_kills;
extern sh_int zealot_kills;
extern sh_int honor_demise_kills;
extern sh_int posse_killer_kills;
extern sh_int posse_thief_kills;
extern sh_int posse_ruffian_kills;
extern sh_int posse_thug_kills;

extern const char *build_version;

int run(const int mud_port, const int http_port);
bool write_to_descriptor(int desc, char *str, int length, DESCRIPTOR_DATA *d);
bool check_parse_name(char *name);
void count_clanners(void);
bool check_parse_surname(char *name);
void close_socket(DESCRIPTOR_DATA *dclose);
void write_to_buffer(DESCRIPTOR_DATA *d, const char *txt, int length);
void send_to_char(const char *txt, CHAR_DATA *ch);
void send_to_room(const char *txt, ROOM_INDEX_DATA *room);
void page_to_char(const char *txt, CHAR_DATA *ch);
void act(const char *format, CHAR_DATA *ch, const void *arg1, const void *arg2,
         int type, bool ooc);
void act_new(const char *format, CHAR_DATA *ch, const void *arg1,
             const void *arg2, int type, int min_pos, bool ooc);

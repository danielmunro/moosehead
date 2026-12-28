/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku vMud improvments copyright (C) 1992, 1993 by Michael          *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  In order to use any part of this Merc Diku Mud, you must comply with   *
 *  both the original Diku license in 'license.doc' as well the Merc       *
 *  license in 'license.txt'.  In particular, you may not remove either of *
 *  these copyright notices.                                               *
 *                                                                         *
 *  Thanks to abaddon for proof-reading our comm.c and pointing out bugs.  *
 *  Any remaining bugs are, of course, our work, not his.  :)              *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefitting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

/*
 * The data flow for input is:
 *    Game_loop ---> Read_from_descriptor ---> Read
 *    Game_loop ---> Read_from_buffer
 *
 * The data flow for output is:
 *    Game_loop ---> Process_Output ---> Write_to_descriptor -> Write
 *
 * -- Furey  26 Jan 1993
 */

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/random.h>
#include <sys/time.h>
#include <sys/ipc.h>
#include <gc.h>
#include <unistd.h>
#include <signal.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <arpa/telnet.h>
#include <netdb.h>
#include <sys/resource.h>
#include <fcntl.h>

#include "birthsign.h"
#include "account.h"
#include "account_auth.h"
#include "account_mail.h"
#include "paths.h"
#include "types.h"
#include "color.h"
#include "util.h"
#include "character.h"
#include "area.h"
#include "affect.h"
#include "room.h"
#include "object.h"
#include "live_edit.h"
#include "act_info.h"
#include "act_comm.h"
#include "act_move.h"
#include "act_obj.h"
#include "act_wiz.h"
#include "alias.h"
#include "ban.h"
#include "clan.h"
#include "comm.h"
#include "const.h"
#include "db.h"
#include "dns.h"
#include "dump_obj_csv.h"
#include "gladiator.h"
#include "handler.h"
#include "handoff.h"
#include "editor.h"
#include "http.h"
#include "input.h"
#include "interp.h"
#include "log.h"
#include "lookup.h"
#include "macro.h"
#include "magic.h"
#include "mercenary.h"
#include "mag2.h"
#include "note.h"
#include "recycle.h"
#include "recreate.h"
#include "recreate_journal.h"
#include "save.h"
#include "skills.h"
#include "string_util.h"
#include "tables.h"
#include "update.h"

/*
 * Malloc debugging stuff.
 */

#if defined(MALLOC_DEBUG)
#include <malloc.h>
extern int malloc_debug(int);
extern int malloc_verify(void);
#endif
int clanner_count = 0;

extern char *help_greeting;

const char echo_off_str[] = {IAC, WILL, TELOPT_ECHO, '\0'};
const char echo_on_str[] = {IAC, WONT, TELOPT_ECHO, '\0'};
const char go_ahead_str[] = {IAC, GA, '\0'};

/*
 * Global variables.
 */
DESCRIPTOR_DATA *descriptor_list; /* All open descriptors         */
DESCRIPTOR_DATA *d_next;          /* Next descriptor in loop      */
bool god;                         /* All new chars are gods!      */
bool merc_down;                   /* Shutdown                     */
bool wizlock;                     /* Game is wizlocked            */
bool newlock;                     /* Game is newlocked            */
bool no_dns;
char str_boot_time[MAX_INPUT_LENGTH];
char greeting_message[MAX_STRING_LENGTH];
time_t current_time; /* time of this pulse */
sh_int avarice_kills;
sh_int demise_kills;
sh_int honor_kills;
sh_int posse_kills;
sh_int warlock_kills;
sh_int zealot_kills;
sh_int honor_demise_kills;
sh_int posse_killer_kills;
sh_int posse_thief_kills;
sh_int posse_thug_kills;
sh_int posse_ruffian_kills;
const char *build_version;

key_t msg_key;
int msg_id;

/* local functions */
void game_loop_unix(int control);
int init_socket(int port);
void init_descriptor(int control);
bool read_from_descriptor(DESCRIPTOR_DATA *d);
bool check_reconnect(DESCRIPTOR_DATA *d, char *name, bool fConn);
bool check_playing(DESCRIPTOR_DATA *d, char *name);
void nanny(DESCRIPTOR_DATA *d, char *argument);
int calc_stat_cost(CHAR_DATA *ch, int attr_type);
bool process_output(DESCRIPTOR_DATA *d, bool fPrompt);
void read_from_buffer(DESCRIPTOR_DATA *d);
void stop_idling(CHAR_DATA *ch);
void bust_a_prompt(CHAR_DATA *ch);
bool check_mob_name(char *name, bool old_char);
void creation_input(DESCRIPTOR_DATA *d, char *argument);
void creation_finalize(DESCRIPTOR_DATA *d, bool def);
void creation_message(DESCRIPTOR_DATA *d, bool forward);
static bool creation_needs_birthsign(DESCRIPTOR_DATA *d) { return !d->reclass_creation; }
int creation_step(DESCRIPTOR_DATA *d, bool forward, bool accept);
bool is_creation(DESCRIPTOR_DATA *d);
void show_string(struct descriptor_data *d, char *input);
static void discard_loaded_character(CHAR_DATA *ch);
static void abandon_verified_registration(DESCRIPTOR_DATA *d);

int run(const int mud_port, const int http_port) {
    struct timeval now_time;
    int control = -1;

    /*
     * Memory debugging if needed.
     */
#if defined(MALLOC_DEBUG)
    malloc_debug(2);
#endif

    /*
     * Init time.
     */
    gettimeofday(&now_time, NULL);
    current_time = (time_t)now_time.tv_sec;
    strcpy(str_boot_time, ctime(&current_time));

    /*
     * Run the game.
     */
    if (!recreate_journal_recover(DATA_DIR)) {
        log_error("Unable to recover an interrupted recreation; refusing to start.");
        return 1;
    }
    account_mail_init();
    accounts_ready = account_store_load(&accounts, ACCOUNT_DIR) && account_store_recover_pending(&accounts, PLAYER_DIR);
    if (!accounts_ready) {
        log_error("Could not load account files; account functionality is unavailable.");
    }
    control = init_socket(mud_port);
    boot_db();
    announce_deployment_notes();

    start_http_thread(http_port);

    /*
     * Get a fresh CSV dump of objects on every game startup.
     */
    dump_obj_csv();

    sprintf(greeting_message, help_greeting, build_version);

    sprintf(log_buf,
            "MHS is ready :: mud port %d, http port %d, build %-6.6s",
            mud_port,
            http_port,
            build_version);
    log_info(log_buf);

    game_loop_unix(control);

    close(control);
    close_http_socket();

    /*
     * That's all, folks.
     */
    log_info("Normal termination of game.");
    exit(0);
    return 0;
}

int init_socket(int port) {
    static struct sockaddr_in sa_zero;
    struct sockaddr_in sa;
    int x = 1;
    int fd;

    if ((fd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("Init_socket: socket");
        exit(1);
    }

    if (setsockopt(fd,
                   SOL_SOCKET,
                   SO_REUSEADDR, (char *)&x,
                   sizeof(x)) < 0) {
        perror("Init_socket: SO_REUSEADDR");
        shutdown(fd, 2);
        close(fd);
        exit(1);
    }

    struct linger ld;

    ld.l_onoff = 1;
    ld.l_linger = 0;

    if (setsockopt(fd,
                   SOL_SOCKET,
                   SO_LINGER, (char *)&ld,
                   sizeof(ld)) < 0) {
        perror("Init_socket: SO_LINGER");
        shutdown(fd, 2);
        close(fd);
        exit(1);
    }

    sa = sa_zero;
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);

    if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        perror("Init socket: bind");
        shutdown(fd, 2);
        close(fd);
        exit(1);
    }

    if (listen(fd, 3) < 0) {
        perror("Init socket: listen");
        shutdown(fd, 2);
        close(fd);
        exit(1);
    }

    return fd;
}

struct my_mesg_buf {
    long mtype;
    char text[1024];
};

void dummy() {
    char log_buf[MAX_STRING_LENGTH];
    sprintf(log_buf, "Alarm set off");
    log_info(log_buf);
    dns_site(NULL, dns_buf);
    return;
}

bool commit_reclass_creation(DESCRIPTOR_DATA *d) {
    if (!d->reclass_creation) {
        return true;
    }
    if (!save_char_obj(d->character)) {
        return false;
    }
    d->reclass_creation = false;
    return true;
}

bool should_save_disconnected_character(const DESCRIPTOR_DATA *d) {
    return d->character && (d->connected == CON_PLAYING || d->connected == CON_EDITOR);
}

void game_loop_unix(int control) {
    static struct timeval null_time;
    struct timeval last_time;

    signal(SIGALRM, dummy);

    signal(SIGPIPE, SIG_IGN);
    gettimeofday(&last_time, NULL);
    current_time = (time_t)last_time.tv_sec;

    /* Main loop */
    while (!merc_down) {
        lock_http_world();
        if (handoff_poll(PLAYER_DIR)) {
            unlock_http_world();
            usleep(100000);
            continue;
        }
        process_account_auth();
        fd_set in_set;
        fd_set out_set;
        fd_set exc_set;
        DESCRIPTOR_DATA *d;
        int maxdesc = -1;

#if defined(MALLOC_DEBUG)
        if (malloc_verify() != 1)
            abort();
#endif

        /*
   * Poll all active descriptors.
   */
        FD_ZERO(&in_set);
        FD_ZERO(&out_set);
        FD_ZERO(&exc_set);
        FD_SET(control, &in_set);
        if (control > maxdesc) {
            maxdesc = control;
        }
        for (d = descriptor_list; d; d = d->next) {
            maxdesc = UMAX(maxdesc, d->descriptor);
            FD_SET(d->descriptor, &in_set);
            FD_SET(d->descriptor, &out_set);
            FD_SET(d->descriptor, &exc_set);
        }

        if (select(maxdesc + 1,
                   &in_set,
                   &out_set,
                   &exc_set,
                   &null_time) < 0) {
            perror("Game_loop: select: poll");
            exit(1);
        }

        /*
   * New connection?
   */
        if (FD_ISSET(control, &in_set)) {
            init_descriptor(control);
        }

        /*
   * Kick out the freaky folks.
   */
        for (d = descriptor_list; d != NULL; d = d_next) {
            d_next = d->next;
            if (FD_ISSET(d->descriptor, &exc_set)) {
                FD_CLR(d->descriptor, &in_set);
                FD_CLR(d->descriptor, &out_set);
                if (should_save_disconnected_character(d))
                    save_char_obj(d->character);
                d->outtop = 0;
                close_socket(d);
            }
        }

        /*
   * Process input.
   */

        for (d = descriptor_list; d != NULL; d = d_next) {
            d_next = d->next;
            d->fcommand = false;

            if (FD_ISSET(d->descriptor, &in_set)) {
                if (d->character != NULL)
                    d->character->timer = 0;
                if (!read_from_descriptor(d)) {
                    FD_CLR(d->descriptor, &out_set);
                    if (should_save_disconnected_character(d))
                        save_char_obj(d->character);
                    d->outtop = 0;
                    close_socket(d);
                    continue;
                }
            }

            /* Now some commands can act through daze */
            read_from_buffer(d);
            /* Here we handle pulse-delayed actions like wraith form */
            if (d->character != NULL) {
                if (d->character->pcdata != NULL) {
                    if (d->character->pcdata->wraith_timer > 0) {
                        if (--d->character->pcdata->wraith_timer <= 0)
                            action_wraithform(d->character, "");
                        else if (d->character->pcdata->wraith_timer % 12 == 0)
                            act("Your form shimmers and fades...",
                                d->character,
                                NULL,
                                NULL,
                                TO_CHAR,
                                false);
                    }
                }
                tick_pulse_command(d->character);

                if (d->character->daze > 0)
                    --d->character->daze;

                if (d->character->wait > 0) {
                    --d->character->wait;
                    continue;
                }
            }

            if (d->incomm[0] != '\0') {
                d->fcommand = true;
                stop_idling(d->character);

                if (d->showstr_point) {
                    show_string(d, d->incomm);
                    if (!IS_VALID(d)) {
                        continue;
                    }
                } else if (d->connected == CON_PLAYING) {
                    if (!check_macro(d->character, d->incomm)) {
                        if (d->character->pcdata && d->character->pcdata->macro_count > 0) {
                            /* inside a macro, so show command */
                            send_to_char(d->incomm, d->character);
                            send_to_char("\n\r", d->character);
                        }
                        substitute_alias(d, d->incomm);
                    }
                } else {
                    if (d->connected == CON_EDITOR)
                        interpret(d->character, d->incomm);
                    else
                        nanny(d, d->incomm);
                }

                d->incomm[0] = '\0';
            }
        }

        /*
   * Autonomous game motion.
   */
        poll_deployment_note();
        update_handler();

        for (d = descriptor_list; d; d = d->next) {
            if (d->character != NULL && HAS_KIT(d->character, "nethermancer"))
                fade(d->character, "");
        }

        /*
   * Output.
   */

        for (d = descriptor_list; d != NULL; d = d_next) {
            d_next = d->next;

            if (((d->fcommand) || (d->outtop > 0)) && (FD_ISSET(d->descriptor, &out_set))) {
                if (!process_output(d, true)) {
                    if (should_save_disconnected_character(d))
                        save_char_obj(d->character);
                    d->outtop = 0;
                    close_socket(d);
                }
            }
        }

        unlock_http_world();

        /*
   * Synchronize to a clock.
   * Sleep( last_time + 1/PULSE_PER_SECOND - now ).
   * Careful here of signed versus unsigned arithmetic.
   */
        {
            struct timeval now_time;
            long secDelta;
            long usecDelta;

            gettimeofday(&now_time, NULL);
            usecDelta = ((int)last_time.tv_usec) - ((int)now_time.tv_usec) + 1000000 / PULSE_PER_SECOND;
            secDelta = ((int)last_time.tv_sec) - ((int)now_time.tv_sec);
            while (usecDelta < 0) {
                usecDelta += 1000000;
                secDelta -= 1;
            }

            while (usecDelta >= 1000000) {
                usecDelta -= 1000000;
                secDelta += 1;
            }

            if (secDelta > 0 || (secDelta == 0 && usecDelta > 0)) {
                struct timeval stall_time;

                stall_time.tv_usec = usecDelta;
                stall_time.tv_sec = secDelta;
                if (select(0,
                           NULL,
                           NULL,
                           NULL,
                           &stall_time) < 0) {
                    perror("Game_loop: select: stall");
                    exit(1);
                }
            }
        }

        gettimeofday(&last_time, NULL);
        current_time = (time_t)last_time.tv_sec;
    }

    signal(SIGSEGV, SIG_DFL);
    signal(SIGBUS, SIG_DFL);
    signal(SIGHUP, SIG_DFL);
    signal(SIGFPE, SIG_DFL);
    signal(SIGILL, SIG_DFL);
    signal(SIGIOT, SIG_DFL);
    signal(SIGKILL, SIG_DFL);
    signal(SIGTERM, SIG_DFL);

    return;
}

void count_clanners(void) {
    clanner_count = 0;
    DESCRIPTOR_DATA *d;
    for (d = descriptor_list; d != NULL; d = d->next)
        if (d->connected == CON_PLAYING && !IS_IMMORTAL(d->character)) {
            if (is_clan(d->character))
                clanner_count++;
        }
}

void init_descriptor(int control) {
    char buf[MAX_STRING_LENGTH];
    DESCRIPTOR_DATA *dnew;
    struct sockaddr_in sock;
    struct hostent *from = NULL;
    int desc;
    socklen_t addr_len = sizeof(sock);

    getsockname(control, (struct sockaddr *)&sock, &addr_len);

    if ((desc = accept(control, (struct sockaddr *)&sock, &addr_len)) < 0) {
        perror("New_descriptor: accept");
        return;
    }

#if !defined(FNDELAY)
#define FNDELAY O_NDELAY
#endif

    if (fcntl(desc, F_SETFL, FNDELAY) == -1) {
        perror("New_descriptor: fcntl: FNDELAY");
        return;
    }

    /*
     * Cons a new descriptor.
     */
    dnew = new_descriptor();

    dnew->descriptor = desc;
    dnew->connected = CON_GET_NAME;
    dnew->showstr_head = NULL;
    dnew->showstr_point = NULL;
    dnew->outsize = 2048;
    dnew->outbuf = GC_MALLOC(dnew->outsize);

    if (getpeername(desc, (struct sockaddr *)&sock, &addr_len) < 0) {
        perror("New_descriptor: getpeername");
        dnew->host = str_dup("(unknown)");
    } else {
        /*
         * Would be nice to use inet_ntoa here but it takes a struct arg,
         * which ain't very compatible between gcc and system libraries.
         */
        int addr;

        addr = ntohl(sock.sin_addr.s_addr);
        sprintf(buf,
                "%d.%d.%d.%d", (addr >> 24) & 0xFF, (addr >> 16) & 0xFF, (addr >> 8) & 0xFF, (addr) & 0xFF);
        dnew->port = ntohs(sock.sin_port);
        dnew->host = str_dup(from ? from->h_name : buf);
    }

    handoff_client_address(dnew);
    sprintf(log_buf, "Sock.sinaddr:  %s", dnew->host);
    log_info(log_buf);

    /*
     * Swiftest: I added the following to ban sites.  I don't
     * endorse banning of sites, but Copper has few descriptors now
     * and some people from certain sites keep abusing access by
     * using automated 'autodialers' and leaving connections hanging.
     *
     * Furey: added suffix check by request of Nickel of HiddenWorlds.
     */
    if (check_ban(dnew->host, BAN_ALL)) {
        sprintf(log_buf, "Ban denied %s.", dnew->host);
        log_info(log_buf);
        write_to_descriptor(desc, "Your site has been banned from this Sled.\n\r", 0, dnew);
        write_to_descriptor(desc,
                            "Bans are not given lightly.  You probobly earned "
                            "it.  Go away.\n\r",
                            0, dnew);
        write_to_descriptor(desc,
                            "If you are connecting from mudconnector.com, "
                            "please use a different IP to connect to our SLED "
                            "from.  Thank you The MHS Admin Team.\n\r",
                            0, dnew);
#if defined(GAME_VERSION)
        shutdown(desc, 2);
        close(desc);
        free_descriptor(dnew);
        return;
#endif
    }
    /*
     * Init descriptor data.
     */
    dnew->next = descriptor_list;
    descriptor_list = dnew;

    /*
     * Send the greeting.
     */
    write_to_buffer(dnew, greeting_message, 0);

    return;
}

void close_socket(DESCRIPTOR_DATA *dclose) {
    CHAR_DATA *ch;

    abandon_verified_registration(dclose);
    recreate_cancel(dclose);

    if (dclose->outtop > 0)
        process_output(dclose, false);

    if (dclose->snoop_by != NULL) {
        write_to_buffer(dclose->snoop_by, "Your victim has left the game.\n\r", 0);
    }

    {
        DESCRIPTOR_DATA *d;

        for (d = descriptor_list; d != NULL; d = d->next) {
            if (d->snoop_by == dclose)
                d->snoop_by = NULL;
        }
    }

    if ((ch = dclose->character) != NULL) {
        sprintf(log_buf, "Closing link to %s.", ch->name);
        log_info(log_buf);
        if ((dclose->connected == CON_PLAYING || dclose->connected == CON_EDITOR) && !merc_down) {
            if (dclose->connected == CON_EDITOR) {
                cancel_line_editor_on_disconnect(ch);
            }
            act("$n has lost $s link.",
                ch,
                NULL,
                NULL,
                TO_ROOM,
                false);
            wiznet("Net death has claimed $N.",
                   ch,
                   NULL,
                   WIZ_LINKS,
                   0,
                   0);
            ch->desc = NULL;
        } else {
            discard_loaded_character(dclose->original ? dclose->original : dclose->character);
        }
    }

    if (d_next == dclose)
        d_next = d_next->next;

    if (dclose == descriptor_list) {
        descriptor_list = descriptor_list->next;
    } else {
        DESCRIPTOR_DATA *d;

        for (d = descriptor_list; d && d->next != dclose; d = d->next)
            ;
        if (d != NULL)
            d->next = dclose->next;
        else
            bug("Close_socket: dclose not found.", 0);
    }
    shutdown(dclose->descriptor, 2);
    close(dclose->descriptor);
    free_descriptor(dclose);
    return;
}

bool read_from_descriptor(DESCRIPTOR_DATA *d) {
    int iStart;
    d->input_received = true;

    /* Check for overflow. */
    iStart = strlen(d->inbuf);
    if (iStart >= sizeof(d->inbuf) - 10) {
        sprintf(log_buf, "%s input overflow!", d->host);
        log_info(log_buf);
        write_to_descriptor(d->descriptor, "\n\r*** PUT A LID ON IT!!! ***\n\r", 0, d);
        return false;
    }

    for (;;) {
        int nRead;

        nRead = read(d->descriptor, d->inbuf + iStart, sizeof(d->inbuf) - 10 - iStart);
        if (nRead > 0) {
            iStart += nRead;
            if (d->inbuf[iStart - 1] == '\n' || d->inbuf[iStart - 1] == '\r')
                break;
        } else if (nRead == 0) {
            log_info("EOF encountered on read.");
            return false;
        } else if (errno == EWOULDBLOCK)
            break;
        else {
            sprintf(log_buf, "RFD: connection timed out on %s::%d", d->host, errno);
            wiznet(log_buf,
                   NULL,
                   NULL,
                   WIZ_DEBUG,
                   0,
                   0);
            perror("Read_from_descriptor");
            return false;
        }
    }

    d->inbuf[iStart] = '\0';
    return true;
}

/* Function for my need - a specialized str_prefix */
bool check_word_match(char *base, char *word, char *word2, int needed) {
    int i = 0;
    while (base[i] != '\0' && (base[i] == word[i] || base[i] == word2[i])) {
        i++;
    }
    if (i >= needed &&
        (base[i] == word[i] || base[i] == word2[i] || base[i] == ' ' || base[i] == '\n' || base[i] == '\r')) {
        return true;
    }
    // base == '\0' is a failure, they haven't hit enter yet
    return false;
}

/* Move out the current line, leave the rest alone - drop the first word */
bool move_line_from_buffer(char *base, char *transfer) {
    int i = 0, j = 0;
    /* Eat the first word */
    while (base[i] == ' ')
        i++; // Go past any spaces
    if (base[i] != ':' && base[i] != ';' && base[i] != ']' && base[i] != '.' && base[i] != '?') {
        while (base[i] != ' ' && base[i] != '\n' && base[i] != '\r' && base[i] != '\0')
            i++; // Eat the word itself
    } else
        i++;
    while (base[i] == ' ')
        i++; // Past any more spaces
    /* Now start copying */
    while (base[i] != '\n' && base[i] != '\r' && base[i] != '\0') {
        transfer[j] = base[i];
        i++;
        j++;
    }
    transfer[j] = '\0'; // Close off transfer
    while (base[i] == '\n' || base[i] == '\r')
        i++;                  // Past the CR
    while (base[i] != '\0') { //Overwrite this line
        *base = base[i];
        base++;
    }
    *base = '\0';
    return i; // How many were yanked
}

/* Transfer one ooc command out of buffer to input line */
bool read_ooc_from_buffer(DESCRIPTOR_DATA *d) {
    int i, j, k;
    //  bool newline = true;
    bool check_tilde = true;
    char buf[MAX_INPUT_LENGTH];

    if (!d->input_received)
        return false;

    // Replaced NULL with '\0', if there's a problem with input ending that may be it
    while (check_tilde) {
        check_tilde = false;
        for (i = 0; d->inbuf[i] != '\0'; i++) {
            if (d->inbuf[i] == '~') {
                /* Change of plan, now we only eat up to the ~ */
                check_tilde =
                    true; // Need to circle again, otherwise a second tilde could sneak in from one input blast
                j = 0;
                i++;
                for (; d->inbuf[i] != '\0'; i++) {
                    d->inbuf[j] = d->inbuf[i]; // Automatically ends itself
                    j++;
                }
                d->inbuf[j] = '\0';
                d->incomm[0] = '\n'; // Clear the input command as well - To restore input command, yank this
                d->incomm[1] = '\0';
                /* Still kill the macro */
                if (d->character && d->character->pcdata) {
                    d->character->pcdata->macro_count = 0;
                    clear_macro_marks(d->character);
                }
                if (d->inbuf[0] == '\0')
                    return false; // Don't return after unless it's done, more responsivei
                break;            // Done with the for this round
            }
        }
    }
    /* Input needs cleanup, not ready for live yet */
    if (1 || !d->character || !d->character->in_room)
        return false; // Nothing to be done, no need to check

    /* Current commands parsed for: (Unfortunately very hard coded)
   * answer
   * clan
   * cgossip                              
   * gtell / ;
   * grats   
   * gossip / .
   * music
   * ooc / ]
   * quest
   * question / ?
   * reply
   * tell 
   * immtalk :*/

    i = 0;
    while (d->inbuf[i] != '\0') {
        j = i;
        while (d->inbuf[j] == ' ')
            j++;
        k = j;
        while (d->inbuf[k] != '\n' && d->inbuf[k] != '\r' && d->inbuf[k] != '\0')
            k++;
        if (d->inbuf[k] == '\0')
            return false; // Nothing to do here
        switch (d->inbuf[j]) {
        case ':':
            if (IS_IMMORTAL(d->character)) {
                move_line_from_buffer(d->inbuf + i, buf);
                do_immtalk(d->character, buf);
                return true;
            }
            break;
        case ';':
            move_line_from_buffer(d->inbuf + i, buf);
            do_gtell(d->character, buf);
            return true;
        case '.':
            move_line_from_buffer(d->inbuf + i, buf);
            do_gossip(d->character, buf);
            return true;
        case ']':
            move_line_from_buffer(d->inbuf + i, buf);
            do_ooc(d->character, buf);
            return true;
        case '?':
            move_line_from_buffer(d->inbuf + i, buf);
            do_question(d->character, buf);
            return true;
        case 'a':
        case 'A':
            if (check_word_match(d->inbuf + j + 1, "nswer", "NSWER",
                                 1)) { //answer
                move_line_from_buffer(d->inbuf + i, buf);
                do_answer(d->character, buf);
                return true;
            }
            break;
        case 'c':
        case 'C':
            if (check_word_match(d->inbuf + j + 1, "lan", "LAN", 1)) { //clan
                move_line_from_buffer(d->inbuf + i, buf);
                do_clantalk(d->character, buf);
                return true;
            }
            if (check_word_match(d->inbuf + j + 1, "gossip", "GOSSIP",
                                 1)) { //cgossip
                move_line_from_buffer(d->inbuf + i, buf);
                do_auction(d->character, buf);
                return true;
            }
            break;
        case 'g':
        case 'G':
            if (check_word_match(d->inbuf + j + 1, "rats", "RATS", 2)) { //grats
                move_line_from_buffer(d->inbuf + i, buf);
                do_grats(d->character, buf);
                return true;
            }
            if (check_word_match(d->inbuf + j + 1, "tell", "TELL", 0)) { //gtell
                move_line_from_buffer(d->inbuf + i, buf);
                do_gtell(d->character, buf);
                return true;
            }
            if (check_word_match(d->inbuf + j + 1, "ossip", "OSSIP",
                                 2)) { //gossip
                move_line_from_buffer(d->inbuf + i, buf);
                do_gossip(d->character, buf);
                return true;
            }
            break;
        case 'i':
        case 'I':
            if (IS_IMMORTAL(d->character)) {
                move_line_from_buffer(d->inbuf + i, buf);
                do_immtalk(d->character, buf);
                return true;
            }
            break;
        case 'm':
        case 'M':
            if (check_word_match(d->inbuf + j + 1, "usic", "USIC", 1)) { //music
                move_line_from_buffer(d->inbuf + i, buf);
                do_music(d->character, buf);
                return true;
            }
            break;
        case 'o':
        case 'O':
            if (check_word_match(d->inbuf + j + 1, "oc", "OC", 1)) { //ooc
                move_line_from_buffer(d->inbuf + i, buf);
                do_ooc(d->character, buf);
                return true;
            }
            break;
        case 'q':
        case 'Q':
            if (check_word_match(d->inbuf + j + 1, "uest", "UEST", 0)) { //quest
                move_line_from_buffer(d->inbuf + i, buf);
                do_quest(d->character, buf);
                return true;
            }
            if (check_word_match(d->inbuf + j + 1, "uestion", "UESTION",
                                 5)) { //question
                move_line_from_buffer(d->inbuf + i, buf);
                do_question(d->character, buf);
                return true;
            }
            break;
        case 'r':
        case 'R':
            if (check_word_match(d->inbuf + j + 1, "eply", "EPLY", 3)) { //reply
                move_line_from_buffer(d->inbuf + i, buf);
                do_reply(d->character, buf);
                return true;
            }
            break;
        case 't':
        case 'T':
            if (check_word_match(d->inbuf + j + 1, "ell", "ELL", 3)) { //tell
                move_line_from_buffer(d->inbuf + i, buf);
                do_tell(d->character, buf);
                return true;
            }
            break;
        }
        i = k; // Advance to the newline
        while (d->inbuf[i] == '\n' || d->inbuf[i] == '\r')
            i++;
    }
    return false; // No new command found
}

/*
 * Transfer one line from input buffer to input line.
 */
void read_from_buffer(DESCRIPTOR_DATA *d) {
    int i, j, k, t;

    /*
     * Hold horses if pending command already.
     */
    const char *first = d->inbuf;
    while (*first == ' ') {
        first++;
    }
    bool account_input = (d->connected >= CON_RECOVERY_EMAIL && d->connected <= CON_RECOVERY_HASHING) ||
                         d->connected == CON_CREATE_NAME || d->connected == CON_CLAIM_NAME ||
                         d->connected == CON_CLAIM_PASSWORD ||
                         (d->connected >= CON_REGISTER_EMAIL && d->connected <= CON_REGISTER_CODE) ||
                         d->connected == CON_ACCOUNT_EMAIL || d->connected == CON_ACCOUNT_PASSWORD ||
                         d->connected == CON_ACCOUNT_AUTH_PENDING || d->connected == CON_ACCOUNT_MENU ||
                         (d->connected == CON_GET_NAME &&
                          ((strncasecmp(first, "@account", 8) == 0 && (first[8] == '\n' || first[8] == '\r')) ||
                           (strncasecmp(first, "@signup", 7) == 0 && (first[7] == '\n' || first[7] == '\r')) ||
                           (strncasecmp(first, "@recover", 8) == 0 && (first[8] == '\n' || first[8] == '\r'))));
    if (!account_input && (d->input_received = read_ooc_from_buffer(d)) == true) {
        return;
    }

    if (d->incomm[0] != '\0')
        return;

    /*
     * Look for at least one new line.
     */
    for (i = 0; d->inbuf[i] != '\n' && d->inbuf[i] != '\r'; i++) {
        if (d->inbuf[i] == 1) {                   /* signals end of macro */
            for (t = i; d->inbuf[t] != '\0'; t++) /* shift over inbuff */
                d->inbuf[t] = d->inbuf[t + 1];
            if (d->character && d->character->pcdata) {
                d->character->pcdata->macro_count--;
                if (d->character->pcdata->macro_count < 1) {
                    d->character->pcdata->macro_count = 0;
                    clear_macro_marks(d->character);
                }
            }
        }

        if (d->inbuf[i] == '\0') {
            if (d->character && d->character->pcdata) {
                if (d->character->pcdata->macro_count > 0) { /* fixes weird situations */
                    d->character->pcdata->macro_count = 0;
                    clear_macro_marks(d->character);
                }
            }
            return;
        }
    }

    /*
     * Canonical input processing.
     */
    for (i = 0, k = 0; d->inbuf[i] != '\n' && d->inbuf[i] != '\r'; i++) {
        if (k >= MAX_INPUT_LENGTH - 2) {
            write_to_descriptor(d->descriptor, "Input too long.\n\r", 0, d);

            /* skip the rest of the line */
            for (; d->inbuf[i] != '\0'; i++) {
                if (d->inbuf[i] == '\n' || d->inbuf[i] == '\r')
                    break;
            }
            d->inbuf[i] = '\n';
            d->inbuf[i + 1] = '\0';
            break;
        }

        if (d->inbuf[i] == '\b' && k > 0)
            --k;
        else if (isascii(d->inbuf[i]) && isprint(d->inbuf[i]))
            d->incomm[k++] = d->inbuf[i];
    }

    /*
     * Finish off the line.
     */
    if (k == 0)
        d->incomm[k++] = ' ';
    d->incomm[k] = '\0';

    /*
     * Deal with bozos with #repeat 1000 ...
     */

    const char *command_start = d->incomm;
    while (*command_start == ' ') {
        command_start++;
    }
    size_t command_length = strcspn(command_start, " ");
    bool password_command = d->connected == CON_PLAYING && command_length > 0 && command_length <= 8 &&
                            strncasecmp(command_start, "password", command_length) == 0;
    if (password_command || d->connected == CON_ACCOUNT_PASSWORD || d->connected == CON_ACCOUNT_AUTH_PENDING ||
        d->connected == CON_REGISTER_PASSWORD || d->connected == CON_REGISTER_HASHING ||
        d->connected == CON_REGISTER_CODE || d->connected == CON_CLAIM_PASSWORD || d->connected == CON_RECOVERY_CODE ||
        d->connected == CON_RECOVERY_PASSWORD || d->connected == CON_RECOVERY_HASHING) {
        d->inlast[0] = '\0';
        d->repeat = 0;
    } else {
        if (k > 1 || d->incomm[0] == '!') {
            if (d->incomm[0] != '!' && strcmp(d->incomm, d->inlast)) {
                d->repeat = 0;
            } else {
                if (++d->repeat >= 25 && d->character && d->connected == CON_PLAYING) {
                    sprintf(log_buf, "%s@%s input spamming!", d->character->name, d->host);
                    log_info(log_buf);
                    wiznet("Spam spam spam $N spam spam spam spam spam!",
                           d->character,
                           NULL,
                           WIZ_SPAM,
                           0,
                           get_trust(d->character));
                    if (d->incomm[0] == '!') {
                        wiznet(d->inlast,
                               d->character,
                               NULL,
                               WIZ_SPAM,
                               0,
                               get_trust(d->character));
                        sprintf(log_buf, "%s", d->inlast);
                        log_info(log_buf);
                    } else {
                        wiznet(d->incomm,
                               d->character,
                               NULL,
                               WIZ_SPAM,
                               0,
                               get_trust(d->character));
                        sprintf(log_buf, "%s", d->incomm);
                        log_info(log_buf);
                    }

                    d->repeat = 0;
                }
            }
        }

        /*
         * Do '!' substitution.
         */
        if (d->incomm[0] == '!')
            strcpy(d->incomm, d->inlast);
        else
            strcpy(d->inlast, d->incomm);
    }

    /*
     * Shift the input buffer.
     */
    while (d->inbuf[i] == '\n' || d->inbuf[i] == '\r')
        i++;
    for (j = 0; (d->inbuf[j] = d->inbuf[i + j]) != '\0'; j++)
        ;
    return;
}

/*
 * Low level output function.
 */
bool process_output(DESCRIPTOR_DATA *d, bool fPrompt) {
    extern bool merc_down;

    /*
     * Bust a prompt.
     */
    if (fPrompt && !merc_down && d->showstr_point)
        write_to_buffer(d, "[Hit Return to continue]\n\r", 0);
    else if ((fPrompt && !merc_down && d->connected == CON_PLAYING) &&
             ((d->character->pcdata && !d->character->pcdata->interp_fun) || IS_NPC(d->character))) {
        CHAR_DATA *ch;
        CHAR_DATA *victim;

        ch = d->character;

        /* battle prompt */
        if ((victim = ch->fighting) != NULL && can_see(ch, victim, false)) {
            int percent;
            char wound[100];
            char buf[MAX_STRING_LENGTH];

            if (victim->max_hit > 0)
                percent = victim->hit * 100 / victim->max_hit;
            else
                percent = -1;

            if (percent >= 100)
                sprintf(wound, "is in excellent condition.");
            else if (percent >= 90)
                sprintf(wound, "has a few scratches.");
            else if (percent >= 75)
                sprintf(wound, "has some small wounds and bruises.");
            else if (percent >= 50)
                sprintf(wound, "has quite a few wounds.");
            else if (percent >= 30)
                sprintf(wound, "has some big nasty wounds and scratches.");
            else if (percent >= 15)
                sprintf(wound, "looks pretty hurt.");
            else if (percent >= 0)
                sprintf(wound, "is in awful condition.");
            else
                sprintf(wound, "is bleeding to death.");

            if (IS_SET(victim->mhs, MHS_GLADIATOR) && gladiator_info.blind) {
                sprintf(buf, "%s %s \n\r", IS_NPC(victim) ? victim->short_descr : victim->long_descr, wound);
            } else {
                sprintf(buf, "%s %s \n\r", IS_NPC(victim) ? victim->short_descr : victim->name, wound);
            }
            buf[0] = UPPER(buf[0]);
            write_to_buffer(d, buf, 0);
        }

        ch = d->original ? d->original : d->character;
        if (!IS_SET(ch->display, DISP_COMPACT))
            write_to_buffer(d, "\n\r", 2);

        if (IS_SET(ch->display, DISP_PROMPT))
            bust_a_prompt(d->character);

        if (IS_SET(ch->comm, COMM_TELNET_GA))
            write_to_buffer(d, go_ahead_str, 0);
    }

    /*
     * Short-circuit if nothing to write.
     */
    if (d->outtop == 0)
        return true;

    /*
     * Snoop-o-rama.
     */
    if (d->snoop_by != NULL) {
        if (d->character != NULL)
            write_to_buffer(d->snoop_by, d->character->name, 0);
        write_to_buffer(d->snoop_by, "> ", 2);
        write_to_buffer(d->snoop_by, d->outbuf, d->outtop);
    }

    /*
     * OS-dependent output.
     */
    if (!write_to_descriptor(d->descriptor, d->outbuf, d->outtop, d)) {
        d->outtop = 0;
        return false;
    } else {
        d->outtop = 0;
        return true;
    }
}

/* Prompt generation command */
void bust_a_prompt(CHAR_DATA *ch) {
    char buf[MAX_STRING_LENGTH];
    char buf2[MAX_STRING_LENGTH];
    const char *str = "";
    const char *i = "";
    char *point;
    int j;
    char doors[MAX_INPUT_LENGTH];
    EXIT_DATA *pexit;
    bool found;
    const char *dir_name[] = {"N",
                              "E",
                              "S",
                              "W",
                              "U",
                              "D"};
    register int door;

    point = buf;
    if (!IS_NPC(ch)) {
        if (ch->pcdata->pulse_timer > 0)
            prompt_pulse_command(ch);

        if (IS_SET(ch->pcdata->edit_flags, (EDITMODE_HALL | EDITMODE_PERSONAL))) {
            if (ch->pcdata->edit_obj) {
                switch (ch->pcdata->edit_obj->type & PLAN_MASK_TYPE) {
                case PLAN_ROOM:
                    sprintf(buf, "<Editing room {W%s{x>\n\r", ch->pcdata->edit_obj->label);
                    break;
                case PLAN_ITEM:
                    sprintf(buf, "<Editing item {Y%s{x>\n\r", ch->pcdata->edit_obj->label);
                    break;
                case PLAN_MOB:
                    sprintf(buf, "<Editing mob {B%s{x>\n\r", ch->pcdata->edit_obj->label);
                    break;
                case PLAN_EXIT:
                    sprintf(buf, "<Editing exit {G%s{x>\n\r", ch->pcdata->edit_obj->label);
                    break;
                }
                send_to_char(buf, ch);
            } else if (IS_SET(ch->pcdata->edit_flags, EDITMODE_RULES))
                send_to_char("<Editing clan rules>\n\r", ch);
            else if (IS_SET(ch->pcdata->edit_flags, EDITMODE_CHARTER))
                send_to_char("<Editing clan charter>\n\r", ch);
            else if (IS_SET(ch->pcdata->edit_flags, EDITMODE_HALL))
                send_to_char("<Editing clan hall>\n\r", ch);
            else
                send_to_char("<Editing personal rooms>\n\r", ch);
        }
    }

    if (IS_SET(ch->comm, COMM_AFK)) {
        if (!IS_NPC(ch)) {
            sprintf(buf, "{x<{CAFK{x - %d> ", ch->pcdata->afk_counter);
        } else {
            strcpy(buf, "{x<{CAFK{x> ");
        }
        send_to_char(buf, ch);
        return;
    } else if (!IS_NPC(ch) && ch->pcdata->wraith_timer > 0) {
        send_to_char(" < .. Fading to Wraithform .. > ", ch);
        return;
    }

    if (!IS_NPC(ch) && !IS_SET(ch->pcdata->new_opt_flags, OPT_NOGPROMPT) &&
        (ch->leader || ch->follower)) { /* They've got a group.  List up to 8 other members of it */
        CHAR_DATA *group;
        if (ch->leader)
            group = ch->leader;
        else
            group = ch;
        if (group->follower) { // This check is just paranoia
            char transfer[50];
            int hit_perc;
            char hit_color;
            int count = 0;
            bool first = true;
            buf[0] = '>';
            buf[1] = '\0';
            while (group) {
                count++;
                if (count > 9)
                    break;         // Only a row across, for now at least.
                if (group != ch) { // Everyone except this player
                    hit_perc = group->hit * 100 / (group->max_hit == 0 ? 1 : group->max_hit);
                    if (hit_perc > 75)
                        hit_color = 'W';
                    else if (hit_perc > 50)
                        hit_color = 'Y';
                    else if (hit_perc > 25)
                        hit_color = 'R';
                    else
                        hit_color = 'r';
                    /* First four of their name, then their % hp */
                    if (IS_NPC(group)) {
                        int offset = 0;
                        if (group->short_descr[0] == 'a') {
                            if (group->short_descr[1] == ' ')
                                offset = 2;
                            else if (group->short_descr[1] == 'n' && group->short_descr[2] == ' ')
                                offset = 3;
                        } else if (group->short_descr[0] == 't' && group->short_descr[1] == 'h' &&
                                   group->short_descr[2] == 'e' && group->short_descr[3] == ' ')
                            offset = 4;
                        sprintf(transfer,
                                "%.4s:{%c%3d%%{x ",
                                PERS(group, ch, true) + offset,
                                hit_color,
                                hit_perc);
                    } else // Only apply capitalization to player names
                        sprintf(transfer,
                                "%.4s:{%c%3d%%{x ",
                                capitalize(PERS(group, ch, true)),
                                hit_color,
                                hit_perc);
                    strcat(buf, transfer);
                }
                if (first) {
                    group = group->follower;
                    first = false;
                } else
                    group = group->next_groupmate;
            }
            buf[strlen(buf) - 1] = '\0'; // Chop off the last space
            strcat(buf, "\n\r");
            send_to_char(buf, ch);
        }
    }

    str = ch->prompt;
    if (str == NULL || str[0] == '\0') {
        sprintf(buf,
                "{x<%dhp %dm %dmv> ",
                ch->hit,
                ch->mana,
                ch->move);
        send_to_char(buf, ch);
        return;
    }

    while (*str != '\0') {
        if (*str != '%') {
            *point++ = *str++;
            continue;
        }
        ++str;
        switch (*str) {
        default:
            i = " ";
            break;
        case 'e':
            found = false;
            doors[0] = '\0';
            if (IS_AFFECTED(ch, AFF_BLIND))
                strcat(doors, "(blinded)");
            else
                for (door = 0; door < 6; door++) {
                    if ((pexit = ch->in_room->exit[door]) != NULL && pexit->u1.to_room != NULL &&
                        (can_see_room(ch, pexit->u1.to_room) ||
                         (IS_AFFECTED(ch, AFF_INFRARED) && !IS_AFFECTED(ch, AFF_BLIND))) &&
                        !IS_SET(pexit->exit_info, EX_CLOSED)) {
                        found = true;
                        strcat(doors, dir_name[door]);
                    }
                }
            if (!found)
                strcat(buf, "none");
            sprintf(buf2, "%s", doors);
            i = buf2;
            break;
        case 'b':
            if (is_affected(ch, gsn_rage)) {
                sprintf(buf2, "???");
                i = buf2;
                break;
            } else {
                sprintf(buf2, "[HP:");
                if (ch->max_hit <= 0) {
                    i = buf2;
                    break; // Don't even try
                }
                if (ch->hit * 100 / ch->max_hit > 75)
                    strcat(buf2, "{W");
                else if (ch->hit * 100 / ch->max_hit > 50)
                    strcat(buf2, "{Y");
                else if (ch->hit * 100 / ch->max_hit > 25)
                    strcat(buf2, "{R");
                else
                    strcat(buf2, "{r");
                for (j = 0; j < (ch->hit * 100 / ch->max_hit) / 5; j++)
                    strcat(buf2, "*");
                strcat(buf2, "{x");
                for (j = 0; j < 20 - (ch->hit * 100 / ch->max_hit) / 5; j++)
                    strcat(buf2, "-");
                strcat(buf2, "]");
            }
            i = buf2;
            break;
        case 'B':
            sprintf(buf2, "[M:");
            if (ch->max_mana <= 0)
                break; // Don't even try
            if (ch->mana * 100 / ch->max_mana > 75)
                strcat(buf2, "{W");
            else if (ch->mana * 100 / ch->max_mana > 50)
                strcat(buf2, "{Y");
            else if (ch->mana * 100 / ch->max_mana > 25)
                strcat(buf2, "{R");
            else
                strcat(buf2, "{r");
            for (j = 0; j < (ch->mana * 100 / ch->max_mana) / 5; j++)
                strcat(buf2, "*");
            strcat(buf2, "{x");
            for (j = 0; j < 20 - (ch->mana * 100 / ch->max_mana) / 5; j++)
                strcat(buf2, "-");
            strcat(buf2, "]");
            i = buf2;
            break;
        case 'c':
            sprintf(buf2, "%s", "\n\r");
            i = buf2;
            break;
        case 'p':
            if (is_affected(ch, gsn_rage)) {
                sprintf(buf2, "???");
                i = buf2;
                break;
            } else if (ch->max_hit <= 0) {
                sprintf(buf2, "{R%d%%{x", ch->max_hit);
                i = buf2;
                break;
            }
            sprintf(buf2, "{%s%d%%{x",
                    ch->hit < ch->max_hit / 2       ? "R"
                    : ch->hit < ch->max_hit * 3 / 4 ? "Y"
                                                    : "W",
                    (ch->hit * 100) / ch->max_hit);
            i = buf2;
            break;
        case 'h':
            if (is_affected(ch, gsn_rage))
                sprintf(buf2, "???");
            else {
                if (ch->max_hit > 0) {
                    if (ch->hit * 100 / ch->max_hit > 75)
                        strcpy(buf2, "{W");
                    else if (ch->hit * 100 / ch->max_hit > 50)
                        strcpy(buf2, "{Y");
                    else if (ch->hit * 100 / ch->max_hit > 25)
                        strcpy(buf2, "{R");
                    else
                        strcpy(buf2, "{r");
                    sprintf(buf2 + 2, "%d{x", ch->hit);
                } else
                    sprintf(buf2, "%d{x", ch->hit);
            }
            i = buf2;
            break;
        case 'H':
            if (is_affected(ch, gsn_rage))
                sprintf(buf2, "???{x");
            else
                sprintf(buf2, "{W%d{x", ch->max_hit);
            i = buf2;
            break;
        case 'P':
            if (ch->max_mana <= 0)
                break;
            sprintf(buf2, "{%s%d%%{x",
                    ch->mana < ch->max_mana / 2       ? "R"
                    : ch->mana < ch->max_mana * 3 / 4 ? "Y"
                                                      : "W",
                    (ch->mana * 100) / ch->max_mana);
            i = buf2;
            break;
        case 'm':
            if (ch->max_mana <= 0) {
                sprintf(buf2, "%d", ch->mana);
                i = buf2;
                break;
            }
            if (ch->mana * 100 / ch->max_mana > 75)
                strcpy(buf2, "{W");
            else if (ch->mana * 100 / ch->max_mana > 50)
                strcpy(buf2, "{Y");
            else if (ch->mana * 100 / ch->max_mana > 25)
                strcpy(buf2, "{R");
            else
                strcpy(buf2, "{r");
            sprintf(buf2 + 2, "%d{x", ch->mana);
            i = buf2;
            break;
        case 'M':
            sprintf(buf2, "{W%d{x", ch->max_mana);
            i = buf2;
            break;
        case 'v':
            if (ch->max_move < 1) {
                bug("bad max_move", 0);
            } else if (ch->move * 100 / ch->max_move > 75)
                strcpy(buf2, "{W");
            else if (ch->move * 100 / ch->max_move > 50)
                strcpy(buf2, "{Y");
            else if (ch->move * 100 / ch->max_move > 25)
                strcpy(buf2, "{R");
            else
                strcpy(buf2, "{r");
            sprintf(buf2 + 2, "%d{x", ch->move);
            i = buf2;
            break;
        case 'w':
            sprintf(buf2, "{W%ld{x", get_carry_weight(ch) / 10);
            i = buf2;
            break;
        case 'W':
            sprintf(buf2, "{W%d{x", can_carry_w(ch) / 10);
            i = buf2;
            break;
        case 'V':
            if (ch->max_move <= 0)
                break;
            sprintf(buf2, "{W%d{x", ch->max_move);
            i = buf2;
            break;
        case 'n':
            sprintf(buf2, "%d.%d", ch->carry_number / 10, ch->carry_number % 10);
            i = buf2;
            break;
        case 'N':
            sprintf(buf2, "%d", can_carry_n(ch) / 10);
            i = buf2;
            break;
        case 't':
            sprintf(buf2, "%d", time_info.hour);
            i = buf2;
            break;
        case 'T':
            if (ch->pcdata && ch->pcdata->clan_info) {
                if (ch->pcdata->clan_info->delay_merit) {
                    int second_merit = 0;
                    MERIT_TRACKER *mtrack = ch->pcdata->clan_info->delay_merit;
                    while (mtrack) {
                        second_merit += mtrack->amount;
                        mtrack = mtrack->next;
                    }
                    sprintf(buf2, "%d(%d)", ch->pcdata->clan_info->merit, second_merit);
                } else
                    sprintf(buf2, "%d", ch->pcdata->clan_info->merit);
            } else
                strcpy(buf2, "NA");
            i = buf2;
            break;
        case 'x':
            sprintf(buf2, "%d", ch->exp);
            i = buf2;
            break;
        case 'X':
            sprintf(buf2, "%d", IS_NPC(ch) ? 0 : (ch->level + 1) * exp_per_level(ch, ch->pcdata->points) - ch->exp);
            i = buf2;
            break;
        case 'g':
            sprintf(buf2, "%ld", ch->gold);
            i = buf2;
            break;
        case 's':
            sprintf(buf2, "%ld", ch->silver);
            i = buf2;
            break;
        case 'a':
            sprintf(buf2, "%s", IS_GOOD(ch) ? "good" : IS_EVIL(ch) ? "evil" : "neutral");
            i = buf2;
            break;
        case 'r':
            if (ch->in_room != NULL)
                sprintf(buf2, "%s",
                        ((!IS_NPC(ch) && IS_SET(ch->act, PLR_HOLYLIGHT)) ||
                         (!IS_AFFECTED(ch, AFF_BLIND) && !room_is_dark(ch->in_room)))
                            ? ch->in_room->name
                            : "darkness");
            else
                sprintf(buf2, " ");
            i = buf2;
            break;
        case 'R':
            if (IS_IMMORTAL(ch) && ch->in_room != NULL)
                sprintf(buf2, "%d", ch->in_room->vnum);
            else
                sprintf(buf2, " ");
            i = buf2;
            break;
        case 'z':
            if (IS_IMMORTAL(ch) && ch->in_room != NULL)
                sprintf(buf2, "%s", ch->in_room->area->name);
            else
                sprintf(buf2, " ");
            i = buf2;
            break;
        case 'S':
            sprintf(buf2, "{W%d{x", IS_NPC(ch) ? 0 : ch->pcdata->sac);
            i = buf2;
            break;
        case 'y':
            if (IS_IMMORTAL(ch) && ch->invis_level > 0)
                sprintf(buf2, " ({WWizi{x@{W%d{x)", ch->invis_level);
            else
                buf2[0] = '\0';
            i = buf2;
            break;
        case 'Y':
            if (IS_IMMORTAL(ch) && ch->invis_level > 0)
                sprintf(buf2, "%d", ch->invis_level);
            else
                buf2[0] = '\0';
            i = buf2;
            break;
        case 'i':
            if (IS_IMMORTAL(ch) && ch->incog_level > 0)
                sprintf(buf2, " ({WIncog{x@{W%d{x)", ch->incog_level);
            else
                buf2[0] = '\0';
            i = buf2;
            break;
        case 'I':
            if (IS_IMMORTAL(ch) && ch->incog_level > 0)
                sprintf(buf2, "%d", ch->incog_level);
            else
                buf2[0] = '\0';
            i = buf2;
            break;
        case '%':
            sprintf(buf2, "%%");
            i = buf2;
            break;
        }
        ++str;
        while ((*point = *i) != '\0')
            ++point, ++i;
    }
    buf2[0] = '\0';
    i = buf2;
    while ((*point = *i) != '\0')
        ++point, ++i;

    point = &buf[0];

    send_to_char("{x", ch);
    write_to_buffer(ch->desc, point, 0);

    return;
}

/*
 * Append onto an output buffer.
 */
void write_to_buffer(DESCRIPTOR_DATA *d, const char *txt, int length) {
    if (!d)
        return;
    /*
     * Find length in case caller didn't.
     */
    if (length <= 0)
        length = strlen(txt);
    /*
     * Initial \n\r if needed.
     */
    if (d->outtop == 0 && !d->fcommand) {
        d->outbuf[0] = '\n';
        d->outbuf[1] = '\r';
        d->outtop = 2;
    }

    /*
     * Expand the buffer as needed.
     */
    while (d->outtop + length >= d->outsize) {
        char *outbuf;

        if (d->outsize >= 32000) {
            bug("Buffer overflow. Closing.\n\r", 0);
            close_socket(d);
            return;
        }
        outbuf = GC_MALLOC(2 * d->outsize);
        strncpy(outbuf, d->outbuf, d->outtop);
        GC_FREE(d->outbuf);
        d->outbuf = outbuf;
        d->outsize *= 2;
    }

    /*
     * Copy.
     */
    strcpy(d->outbuf + d->outtop, txt);
    d->outtop += length;
    return;
}

#if defined(GAME_VERSION)
/* Color compliant version */
bool write_to_descriptor(int desc, char *str, int length, DESCRIPTOR_DATA *d) {
    int iStart;
    int nWrite;
    int nBlock;
    BUFFER *txt;
    char *point;
    char buf[2];
    char buf2[MAX_STRING_LENGTH];

    if (d->character == NULL || !IS_SET(d->character->mhs, MHS_OLC)) {
        txt = new_buf();
        buf[1] = '\0';
        for (point = str; *point; point++) {
            if (*point == '{') {
                ++point;
                if ((d->character != NULL && IS_SET(d->character->display, DISP_COLOR)) || *point == '!') {
                    switch (*point) {
                    default: /* fixed to accout for terminals */
                        sprintf(buf2, C_WHITE CLEAR);
                        break;
                    case 'x':
                        sprintf(buf2, C_WHITE CLEAR);
                        break;
                    case 'b':
                        sprintf(buf2, C_BLUE);
                        break;
                    case 'c':
                        sprintf(buf2, C_CYAN);
                        break;
                    case 'g':
                        sprintf(buf2, C_GREEN);
                        break;
                    case 'm':
                        sprintf(buf2, C_MAGENTA);
                        break;
                    case 'r':
                        sprintf(buf2, C_RED);
                        break;
                    case 'w':
                        sprintf(buf2, C_WHITE);
                        break;
                    case 'y':
                        sprintf(buf2, C_YELLOW);
                        break;
                    case 'B':
                        sprintf(buf2, C_B_BLUE);
                        break;
                    case 'C':
                        sprintf(buf2, C_B_CYAN);
                        break;
                    case 'G':
                        sprintf(buf2, C_B_GREEN);
                        break;
                    case 'M':
                        sprintf(buf2, C_B_MAGENTA);
                        break;
                    case 'R':
                        sprintf(buf2, C_B_RED);
                        break;
                    case 'W':
                        sprintf(buf2, C_B_WHITE);
                        break;
                    case 'Y':
                        sprintf(buf2, C_B_YELLOW);
                        break;
                    case 'D':
                        sprintf(buf2, C_D_GREY);
                        break;
                    case '!':
                        if (d->character != NULL && IS_IMMORTAL(d->character)) {
                            sprintf(buf2, "%c", '\a');
                        } else
                            buf2[0] = '\0';
                        break;
                    case '{':
                        sprintf(buf2, "%c", '{');
                        break;
                    case '\n':
                        sprintf(buf2, "\n");
                        break;
                    }
                    add_buf(txt, buf2);
                    continue;
                } else if (*point == '\n' || *point == '{') {
                    sprintf(buf2, "%c", *point);
                    add_buf(txt, buf2);
                }

                continue;
            }
            buf[0] = *point;
            add_buf(txt, buf);
        }
        /*   if ( strlen(buf_string(txt)) != length )*/
        length = strlen(buf_string(txt));
    } else {
        if (length <= 0)
            length = strlen(str);
        txt = new_buf();
        add_buf(txt, str);
    }

    for (iStart = 0; iStart < length; iStart += nWrite) {
        nBlock = UMIN(length - iStart, 4096);
        if ((nWrite = write(desc, buf_string(txt) + iStart, nBlock)) < 0) {
            perror("Write_to_descriptor");
            return false;
        }
    }
    clear_buf(txt);
    free_buf(txt);
    return true;
}
#endif

/*
 * Lowest level output function.
 * Write a block of text to the file descriptor.
 * If this gives errors on very long blocks (like 'ofind all'),
 *   try lowering the max block size.
*
 * Replaced with color-compliant version *
 */

#if defined(OLC_VERSION)
bool write_to_descriptor(int desc, char *txt, int length, DESCRIPTOR_DATA *d) {
    int iStart;
    int nWrite;
    int nBlock;

    if (length <= 0)
        length = strlen(txt);

    for (iStart = 0; iStart < length; iStart += nWrite) {
        nBlock = UMIN(length - iStart, 4096);
        if ((nWrite = write(desc, txt + iStart, nBlock)) < 0) {
            perror("Write_to_descriptor");
            return false;
        }
    }

    return true;
}
#endif

/* Let's do this here - character creation management */
/* To add a new step: Add it to is_creation, add it to which steps lead to it
	 in creation_step and which it leads back to, add its message to creation_message
	 and add its processing to creation_input */
bool is_creation(DESCRIPTOR_DATA *d) {
    switch (d->connected) {
    case CON_GET_SURNAME:
    case CON_GET_NEW_RACE:
    case CON_GET_NEW_SEX:
    case CON_ASK_BIRTHSIGN:
    case CON_GET_BIRTHSIGN:
    case CON_GET_NEW_CLASS:
    case CON_DEFAULT_CHOICE:
    case CON_GET_OLD_CLASS:
    case CON_GET_ALIGNMENT:
    case CON_GEN_GROUPS:
    case CON_PICK_WEAPON:
    case CON_PICK_STATS:
    case CON_PICK_DEITY:
    case CON_PICK_STATS_DEFAULT:
        return true;
    }
    return false;
}

int creation_step(DESCRIPTOR_DATA *d, bool forward,
                  bool accept) { // accept is optional - only relevant for certain steps
    CHAR_DATA *ch = d->character;
    if (forward) {
        switch (d->connected) {
        case CON_GET_SURNAME:
            return CON_GET_NEW_RACE;
        case CON_GET_NEW_RACE:
            return CON_GET_NEW_SEX;
        case CON_GET_NEW_SEX:
            return CON_GET_NEW_CLASS;
        case CON_ASK_BIRTHSIGN:
            return accept ? CON_GET_BIRTHSIGN
                          : (d->birthsign_default_creation ? CON_PICK_STATS_DEFAULT : CON_PICK_STATS);
        case CON_GET_BIRTHSIGN:
            return d->birthsign_default_creation ? CON_PICK_STATS_DEFAULT : CON_PICK_STATS;
        case CON_GET_NEW_CLASS:
            return CON_DEFAULT_CHOICE;
        case CON_DEFAULT_CHOICE:
            if (accept) {      // Accept means you want to customize
                int count = 0; // This is just for information - The oldclass must be set elsewhere
                int i = 0;
                for (i = 0; i < MAX_CLASS; i++) {
                    if (class_table[i].reclass)
                        continue;

                    if (class_table[ch->class].allowed[0] == i || class_table[ch->class].allowed[1] == i)
                        count++;
                }

                if (count > 1 && !IS_SET(ch->act, PLR_RECLASS))
                    return CON_GET_OLD_CLASS;
                else
                    return CON_GET_ALIGNMENT;
            } else
                return creation_needs_birthsign(d) ? CON_ASK_BIRTHSIGN : CON_PICK_STATS_DEFAULT;
        case CON_GET_OLD_CLASS:
            return CON_GET_ALIGNMENT;
        case CON_GET_ALIGNMENT:
            return CON_GEN_GROUPS;
        case CON_GEN_GROUPS:
            return CON_PICK_WEAPON;
        case CON_PICK_WEAPON:
            return creation_needs_birthsign(d) ? CON_ASK_BIRTHSIGN : CON_PICK_STATS;
        case CON_PICK_STATS:
            return CON_PICK_DEITY;
        case CON_PICK_DEITY:
            creation_finalize(d, false);
            return d->recreate_creation ? CON_RECREATE_CONFIRM : CON_READ_MOTD;
        case CON_PICK_STATS_DEFAULT:
            creation_finalize(d, true);
            return d->recreate_creation ? CON_RECREATE_CONFIRM : CON_READ_MOTD;
        default:
            return CON_GET_SURNAME; // Something went wrong, restart - safer than ending it
        }
    } else { // Unfortunately, no great way to avoid having a separate list -- at least it adds flexibility
        switch (d->connected) {
        case CON_GET_NEW_RACE:
            return CON_GET_SURNAME;
        case CON_GET_NEW_CLASS:
            return CON_GET_NEW_SEX;
        case CON_GET_BIRTHSIGN:
            return CON_ASK_BIRTHSIGN;
        case CON_ASK_BIRTHSIGN:
            return d->birthsign_default_creation ? CON_DEFAULT_CHOICE : CON_PICK_WEAPON;
        case CON_GET_NEW_SEX:
            return CON_GET_NEW_RACE;
        case CON_DEFAULT_CHOICE:
            if (IS_SET(ch->act, PLR_RECLASS))
                return d->connected; // Can't back up past here
            else
                return CON_GET_NEW_CLASS;
        case CON_GET_ALIGNMENT:
            if (class_table[ch->class].reclass && !IS_SET(ch->act, PLR_RECLASS)) {
                int count = 0; // This is just for information - The oldclass must be set elsewhere
                int i = 0;
                for (i = 0; i < MAX_CLASS; i++) {
                    if (class_table[i].reclass)
                        continue;

                    if (class_table[ch->class].allowed[0] == i || class_table[ch->class].allowed[1] == i)
                        count++;
                }

                if (count > 1)
                    return CON_GET_OLD_CLASS;
            }
            return CON_DEFAULT_CHOICE;
        case CON_GET_OLD_CLASS:
            return CON_DEFAULT_CHOICE;
        case CON_GEN_GROUPS:
            return CON_GET_ALIGNMENT;
        case CON_PICK_WEAPON:
            return CON_GEN_GROUPS;
        case CON_PICK_STATS:
            return creation_needs_birthsign(d) ? (d->birthsign_choose_now ? CON_GET_BIRTHSIGN : CON_ASK_BIRTHSIGN)
                                               : CON_PICK_WEAPON;
        case CON_PICK_DEITY:
            return CON_PICK_STATS;
        case CON_PICK_STATS_DEFAULT:
            return creation_needs_birthsign(d) ? (d->birthsign_choose_now ? CON_GET_BIRTHSIGN : CON_ASK_BIRTHSIGN)
                                               : CON_DEFAULT_CHOICE;
        default:
            return d->connected; // Don't go anywhere back if it's not a handled step - can't back all the way out
        }
    }
}

void creation_message(DESCRIPTOR_DATA *d,
                      bool forward) { // Forward will sometimes show more details than backwards, reduces spam
    char buf[256];
    CHAR_DATA *ch = d->character;
    int i = 0;
    switch (d->connected) {
    case CON_GET_SURNAME:
        if (forward)
            sprintf(buf,
                    "\n\rNew character. Enter back to redo a previous step during "
                    "creation.\n\rChoose a surname for %s (Leave blank for none): ",
                    ch->name);
        else
            sprintf(buf, "\n\rChoose a surname for %s (Leave blank for none): ", ch->name);
        write_to_buffer(d, buf, 0);
        break;
    case CON_GET_NEW_RACE:
        write_to_buffer(d, "\n\rThe following races are available:\n\r", 0);
        for (i = 1; race_table[i].name != NULL; i++) {
            if (!race_table[i].pc_race)
                break;
            write_to_buffer(d, "  * ", 0);
            write_to_buffer(d, race_table[i].name, 0);
            write_to_buffer(d, "\n\r", 0);
        }

        write_to_buffer(d, "\n\r", 0);
        write_to_buffer(d, "What is your race (help for more information)? ", 0);
        break;
    case CON_GET_NEW_SEX:
        write_to_buffer(d, "\n\rWhat is your sex (M/F)? ", 0);
        break;
    case CON_ASK_BIRTHSIGN:
        write_to_buffer(d, "Choose a birthsign now? You can choose later with the birthsign command (Y/N): ", 0);
        break;
    case CON_GET_BIRTHSIGN:
        birthsign_show(ch);
        write_to_buffer(d, "Choose your birth month by name or number (fixed until recreation): ", 0);
        break;
    case CON_GET_NEW_CLASS:
        strcpy(buf, "\n\rSelect a class (Help <class> for more information)\n\r [");
        for (i = 0; i < MAX_CLASS; i++) {
            if (i > 0)
                strcat(buf, " ");
            strcat(buf, class_table[i].name);
        }
        strcat(buf, "]: ");
        write_to_buffer(d, buf, 0);
        break;
    case CON_DEFAULT_CHOICE:
        write_to_buffer(d, "\n\rDo you wish to customize this character?\n\r", 0);
        write_to_buffer(d,
                        "Customization takes time, but allows a wider range of "
                        "skills and abilities.\n\r",
                        0);
        write_to_buffer(d,
                        "\n\rIf you are new to the game, it is suggested you "
                        "do not customize now.\n\r\n\r",
                        0);
        write_to_buffer(d, "Customize (Y/N)? ", 0);
        break;
    case CON_GET_OLD_CLASS:
        strcpy(buf, "\n\rSelect an old class [");
        for (i = 0; i < MAX_CLASS; i++) {
            if (i > 0)
                strcat(buf, " ");

            if (class_table[i].reclass)
                continue;

            if (class_table[ch->class].allowed[0] == i || class_table[ch->class].allowed[1] == i)
                strcat(buf, class_table[i].name);
        }
        strcat(buf, "]: ");
        write_to_buffer(d, buf, 0);
        break;
    case CON_GET_ALIGNMENT:
        write_to_buffer(d, "\n\rYou may be good, neutral, or evil.\n\r", 0);
        write_to_buffer(d, "Which alignment (G/N/E)? ", 0);
        break;
    case CON_GEN_GROUPS:
        write_to_buffer(d, "\n\r", 0);
        do_help(ch, "group header");
        list_group_costs(ch);
        write_to_buffer(d, "You already have the following skills:\n\r", 0);
        do_skills(ch, "");
        send_to_char("\n\r", ch);
        do_help(ch, "menu choice");
        break;
    case CON_PICK_WEAPON:
        write_to_buffer(d, "\n\rPlease pick a weapon from the following choices:\n\r", 0);
        buf[0] = '\0';
        for (i = 0; weapon_table[i].name != NULL; i++)
            if (ch->pcdata->learned[*weapon_table[i].gsn] > 0) {
                strcat(buf, weapon_table[i].name);
                strcat(buf, " ");
            }
        strcat(buf, "\n\rYour choice? ");
        write_to_buffer(d, buf, 0);
        break;
    case CON_PICK_DEITY:
        write_to_buffer(d, "\n\r", 0);
        write_to_buffer(d, "Please pick a Deity (help deity for more information)\n\r", 0);
        write_to_buffer(d, "Your choice? ", 0);
        break;
    case CON_PICK_STATS:
    case CON_PICK_STATS_DEFAULT:
        write_to_buffer(d, "\n\rHow do you identify yourself? (help for more information)\n\r", 0);
        write_to_buffer(d, "Strength (Str) - I am strong in combat.\n\r", 0);
        write_to_buffer(d, "Dexterity (Dex) - I am good with precise actions.\n\r", 0);
        write_to_buffer(d, "Intelligence (Int) - I am a quick learner.\n\r", 0);
        write_to_buffer(d, "Wisdom (Wis) - I have many insights into the world.\n\r", 0);
        write_to_buffer(d, "Constitution (Con) - I am tough and fit.\n\r", 0);
        write_to_buffer(d, "Charisma (Cha) - I can convince people to do what I want.\n\r", 0);
        break;
    default:
        write_to_buffer(d, "Please answer (Y/N)? ", 0);
        return;
    }
}

static void recreate_bank_failure(CHAR_DATA *ch) {
    if (ch->gold < 0 || ch->silver < 0 || ch->vault_gold < 0 || ch->vault_silver < 0 ||
        ch->gold > INT_MAX - ch->vault_gold || ch->silver > INT_MAX - ch->vault_silver) {
        send_to_char("Your coins cannot be transferred safely to your vault. Please contact an immortal.\n\r", ch);
        return;
    }
    int count = vault_item_count(ch->vault);
    if (count > VAULT_CAPACITY) {
        send_to_char("Your vault is over its item limit. Remove some items before recreating.\n\r", ch);
        return;
    }
    for (OBJ_DATA *obj = ch->carrying; obj; obj = obj->next_content) {
        if (!vault_item_allowed(ch, obj, 0)) {
            char message[MAX_STRING_LENGTH];
            snprintf(message, sizeof(message),
                     "Your vault cannot safely store %s or something inside it. "
                     "Remove it from your inventory before recreating.\n\r",
                     obj->short_descr ? obj->short_descr : "an item you carry");
            send_to_char(message, ch);
            return;
        }
        count += 1 + vault_item_count(obj->contains);
        if (count > VAULT_CAPACITY) {
            send_to_char("Your vault does not have enough room for all your belongings. Remove some items "
                         "from your vault or inventory before recreating.\n\r",
                         ch);
            return;
        }
    }
    send_to_char("Your belongings could not be prepared for the vault. Please contact an immortal.\n\r", ch);
}

bool recreate_begin(CHAR_DATA *original) {
    if (recreate_eligibility(original) != RECREATE_READY) {
        return false;
    }
    if (original->pcdata->macro_count > 0) {
        send_to_char("Wait for your macro to finish before recreating.\n\r", original);
        return false;
    }
    BANK_SNAPSHOT possessions;
    if (!bank_prepare_recreate(&possessions, original)) {
        recreate_bank_failure(original);
        return false;
    }
    bank_snapshot_free(&possessions);
    if (original->pet) {
        for (OBJ_DATA *item = original->pet->carrying; item; item = item->next_content) {
            if (!vault_item_allowed(original, item, 0)) {
                char message[MAX_STRING_LENGTH];
                snprintf(message, sizeof(message),
                         "Your pet is carrying %s or something inside it that "
                         "cannot be saved safely. Remove it before recreating.\n\r",
                         item->short_descr ? item->short_descr : "an item");
                send_to_char(message, original);
                return false;
            }
        }
    }
    CLAN_CHAR *member = original->pcdata->clan_info;
    if (member) {
        CLAN_DATA clan;
        if (member->personal || member->pers_plan || !clan_prepare_recreation(&clan, member->clan, member)) {
            send_to_char("Your clan or personal room needs an immortal's attention before you can recreate.\n\r",
                         original);
            return false;
        }
        clan_free_recreation(&clan);
    }
    if (!recreate_suspend(original)) {
        send_to_char("You cannot recreate while grouped, trading, riding, resting on furniture, writing a note, "
                     "or interacting with another character. End those activities and try again.\n\r",
                     original);
        return false;
    }
    if (!save_recreation_baseline(original)) {
        recreate_resume(original);
        send_to_char("Your character could not be saved. Please contact an immortal.\n\r", original);
        return false;
    }
    CHAR_DATA *draft = recreate_new_draft(original);
    if (!draft) {
        recreate_resume(original);
        send_to_char("Your recreation draft could not be created. Please contact an immortal.\n\r", original);
        return false;
    }
    DESCRIPTOR_DATA *d = original->desc;
    d->inbuf[0] = '\0';
    d->recreate_original = original;
    d->recreate_creation = true;
    d->character = draft;
    d->connected = CON_GET_SURNAME;
    draft->desc = d;
    write_to_buffer(d, "You may type CANCEL at any time to keep your current character.\n\r", 0);
    creation_message(d, true);
    return true;
}

static bool recreate_finish_session(DESCRIPTOR_DATA *d) {
    CHAR_DATA *original = d->recreate_original;
    CHAR_DATA *draft = d->character;
    if (!original || !draft || !IS_VALID(original) || !original->pcdata) {
        return false;
    }
    CLAN_CHAR *member = original->pcdata->clan_info;
    if ((member && find_char_clan(original->name) != member) || recreate_eligibility(original) != RECREATE_READY) {
        return false;
    }
    char name[MAX_INPUT_LENGTH], player_path[1024], clan_path[1024], messages_path[1024];
    if (snprintf(name, sizeof(name), "%s", original->name) >= (int)sizeof(name) ||
        snprintf(player_path,
                 sizeof(player_path),
                 "%s%s",
                 PLAYER_DIR,
                 capitalize(original->name)) >= (int)sizeof(player_path)) {
        return false;
    }
    if (member && (snprintf(clan_path,
                            sizeof(clan_path),
                            "%s%s.clan",
                            CLAN_DIR,
                            capitalize(member->clan->name)) >= (int)sizeof(clan_path) ||
                   snprintf(messages_path,
                            sizeof(messages_path),
                            "%s%s.msgs",
                            CLAN_DIR,
                            capitalize(member->clan->name)) >= (int)sizeof(messages_path))) {
        return false;
    }
    RECREATE_SAVE_RESULT saved = recreate_commit_files(original,
                                                       draft,
                                                       DATA_DIR,
                                                       player_path,
                                                       member ? clan_path : NULL,
                                                       member ? messages_path : NULL);
    if (saved == RECREATE_SAVE_RECOVERY_REQUIRED) {
        log_error("Recreation recovery failed; stopping to protect player and clan files.");
        abort();
    }
    if (saved != RECREATE_SAVE_OK) {
        return false;
    }
    if (member && !clan_apply_recreation(member->clan, member)) {
        log_error("Unable to apply committed clan departure; restarting to reload saved data.");
        abort();
    }
    recreate_resume(original);
    for (CHAR_DATA *other = char_list; other; other = other->next) {
        if (other->lAb == original || (original->pet && other->lAb == original->pet)) {
            other->lAb = NULL;
        }
    }
    /* The old player and pet are being discarded, not moving through the room. */
    original->recreation_cleanup = true;
    if (original->pet) {
        original->pet->recreation_cleanup = true;
    }
    original->desc = NULL;
    d->recreate_original = NULL;
    d->recreate_creation = false;
    extract_char(original, true);
    draft->desc = NULL;
    d->character = NULL;
    free_char(draft);
    if (!load_char_obj(d, name)) {
        write_to_buffer(d, "Your recreated character was saved but could not be loaded. Please reconnect.\n\r", 0);
        close_socket(d);
        return true;
    }
    d->connected = CON_READ_MOTD;
    write_to_buffer(d, "Your recreation is complete.\n\r", 0);
    char empty[] = "";
    nanny(d, empty);
    return true;
}

void clear_picked_groups(DESCRIPTOR_DATA *d) {
    int i;
    CHAR_DATA *ch = d->character;
    if (ch->gen_data == NULL) {
        ch->gen_data = new_gen_data(); // Do this once here
        ch->gen_data->bonus_points = 50;
        bug("Bad gen data - None present.", 0);
    }
    /* Default, drop everything in case they customized then backed out */
    for (i = 0; i < MAX_GROUP; i++) {
        if (group_table[i].name == NULL)
            break;
        ch->gen_data->group_chosen[i] = false;
        gn_remove(ch, i);
    }
    for (i = 0; i < MAX_SKILL; i++) {
        if (skill_table[i].name == NULL)
            break;

        ch->gen_data->skill_chosen[i] = false;
        ch->pcdata->learned[i] = 0;
    }

    for (i = 0; i < 5; i++) {
        if (pc_race_table[ch->race].skills[i] == NULL)
            break;
        group_add(ch, pc_race_table[ch->race].skills[i], false);
    }
    /* add cost */
    ch->pcdata->points = pc_race_table[ch->race].points;

    group_add(ch, "rom basics", false);
    group_add(ch, class_table[ch->class].base_group, false);
    ch->pcdata->learned[gsn_recall] = 50;
    ch->pcdata->learned[gsn_scan] = 50;
    ch->pcdata->learned[gsn_swim] = 50;

    ch->gen_data->points_chosen = ch->pcdata->points;
}

static const char *creation_default_group(const CHAR_DATA *ch) {
    static const struct {
        const char *class_name;
        int origin;
        const char *group;
    } alternatives[] = {
        {"monk", CLASS_CLERIC, "clericmonk default"},
        {"paladin", CLASS_WARRIOR, "warriorpaladin default"},
        {"berzerker", CLASS_WARRIOR, "warriorberzerker default"},
        {"druid", CLASS_CLERIC, "clericdruid default"},
        {"assassin", CLASS_MAGE, "mageassassin default"},
        {"samurai", CLASS_MAGE, "magesamurai default"},
    };

    for (size_t i = 0; i < sizeof(alternatives) / sizeof(alternatives[0]); i++) {
        if (ch->class == class_lookup(alternatives[i].class_name) && ch->pcdata->old_class == alternatives[i].origin) {
            return alternatives[i].group;
        }
    }
    return class_table[ch->class].default_group;
}

void creation_finalize(DESCRIPTOR_DATA *d,
                       bool def) { // Fill in everything else
    int i;
    CHAR_DATA *ch = d->character;
    int count = 0;
    int oldClass = 0;
    bool reclassing = IS_SET(ch->act, PLR_RECLASS);
    if (!d->recreate_creation && !reclassing) {
        sprintf(log_buf, "%s@%s new player.", ch->name, d->host);
        log_info(log_buf);
        wiznet("Newbie alert!  $N sighted.",
               ch,
               NULL,
               WIZ_NEWBIE,
               0,
               0);
        wiznet(log_buf,
               NULL,
               NULL,
               WIZ_SITES,
               0,
               get_trust(ch));

        SET_BIT(ch->comm, COMM_NOBITCH);
        SET_BIT(ch->comm, COMM_NOAUCTION);
        SET_BIT(ch->comm, COMM_NOMUSIC);
        SET_BIT(ch->act, PLR_NOOUTOFRANGE);

        /* Stamp Time of Creation */
        ch->pcdata->created_date = current_time;

        /* Set all new characters as Newbies */
        ch->clan = nonclan_lookup("newbie");
    }
    if (reclassing) {
        REMOVE_BIT(ch->act, PLR_RECLASS);
    }
    if (def) {
        if (!reclassing && ch->pcdata->old_class == 0) { // Hasn't been set yet, set now
            /* Safety check - check auto-set if it got missed somehow */
            if (!class_table[ch->class].reclass)
                ch->pcdata->old_class = ch->class;
            else {
                for (i = 0; i < MAX_CLASS; i++) {
                    if (class_table[i].reclass)
                        continue;

                    if (class_table[ch->class].allowed[0] == i || class_table[ch->class].allowed[1] == i) {
                        oldClass = i;
                        count++;
                    }
                }
                if (count == 1)
                    ch->pcdata->old_class = oldClass;
                else {                                // Needs setting based on attribute
                    int stat = ch->pcdata->pref_stat; // Saving code space
                    if (ch->class == class_lookup("monk")) {
                        if (stat == STAT_STR || stat == STAT_DEX || stat == STAT_CON)
                            ch->pcdata->old_class = class_lookup("thief");
                        else // int, wis, cha -> cleric
                            ch->pcdata->old_class = class_lookup("cleric");
                    } else if (ch->class == class_lookup("paladin")) {
                        if (stat == STAT_STR || stat == STAT_DEX || stat == STAT_CON)
                            ch->pcdata->old_class = class_lookup("warrior");
                        else // int, wis, cha -> cleric
                            ch->pcdata->old_class = class_lookup("cleric");
                    } else if (ch->class == class_lookup("berzerker")) {
                        if (stat == STAT_STR || stat == STAT_WIS || stat == STAT_CON)
                            ch->pcdata->old_class = class_lookup("warrior");
                        else // dex, int, cha -> thief
                            ch->pcdata->old_class = class_lookup("thief");
                    } else if (ch->class == class_lookup("druid")) {
                        if (stat == STAT_STR || stat == STAT_WIS || stat == STAT_CON)
                            ch->pcdata->old_class = class_lookup("cleric");
                        else // dex, int, cha -> mage
                            ch->pcdata->old_class = class_lookup("mage");
                    } else if (ch->class == class_lookup("assassin")) {
                        if (stat == STAT_STR || stat == STAT_DEX || stat == STAT_CON)
                            ch->pcdata->old_class = class_lookup("thief");
                        else // int, wis, cha -> mage
                            ch->pcdata->old_class = class_lookup("mage");
                    } else if (ch->class == class_lookup("samurai")) {
                        if (stat == STAT_STR || stat == STAT_DEX || stat == STAT_CON)
                            ch->pcdata->old_class = class_lookup("warrior");
                        else // int, wis, cha -> mage
                            ch->pcdata->old_class = class_lookup("mage");
                    } else
                        ch->pcdata->old_class = ch->class;
                }
            }
        }
        /* Give them some skills, clear in case they backed out after customizing */
        clear_picked_groups(d);
        group_add(ch, creation_default_group(ch), true);

        /* With an oldclass and skills set, let's give them a weapon */
        count = 0;

        for (i = 0; weapon_table[i].name != NULL; i++)
            if (ch->pcdata->learned[*weapon_table[i].gsn] > 0) {
                ch->pcdata->learned[*weapon_table[i].gsn] = 1; // Reset this in case it got set up somehow
                count++;
            }
        if (!count) { // This is bad, no weapon available - just bug it, it shouldn't happen but can be corrected by an imm after
            bug("No weapon found after creation.", 0);
        } else {
            count = number_range(1, count);
            for (i = 0; weapon_table[i].name != NULL; i++)
                if (ch->pcdata->learned[*weapon_table[i].gsn] > 0) {
                    count--;
                    if (!count) {
                        ch->pcdata->learned[*weapon_table[i].gsn] = 80;
                        break;
                    }
                }
        }
        ch->alignment = 0; // Set in case they set it then backed out
    }

    /* initialize stats */
    for (i = 0; i < MAX_STATS; i++) {
        if (i == STAT_AGT || i == STAT_END) {
            ch->perm_stat[i] = pc_race_table[ch->race].stats[i];
            continue; // Removed
        }
        ch->perm_stat[i] = pc_race_table[ch->race].stats[i] + 3; // Simulate even distribution
    }
    ch->perm_stat[class_table[ch->pcdata->old_class].attr_prime] += 3;
    ch->perm_stat[class_table[ch->pcdata->old_class].attr_second] += 2;
    ch->perm_stat[ch->pcdata->pref_stat]++; // How you view your character sets your first train spent

    ch->affected_by = ch->affected_by | race_table[ch->race].aff;
    ch->imm_flags = ch->imm_flags | race_table[ch->race].imm;
    ch->res_flags = ch->res_flags | race_table[ch->race].res;
    ch->vuln_flags = ch->vuln_flags | race_table[ch->race].vuln;
    ch->form = race_table[ch->race].form;
    ch->parts = race_table[ch->race].parts;
    ch->hit = 20;
    ch->max_hit = 20;
    ch->pcdata->perm_hit = 20;
    ch->mana = 100;
    ch->max_mana = 100;
    ch->pcdata->perm_mana = 100;
    ch->move = 100;
    ch->max_move = 100;
    ch->pcdata->perm_move = 100;
    SET_BIT(ch->mhs, MHS_KAETH_CLEAN); // No old kaethan gear

    /* add racial skills back on incase they got dropped in customizing*/
    for (i = 0; i < MAX_SKILL; i++) {
        if (pc_race_table[ch->race].skills[i] == NULL)
            break;
        group_add(ch, pc_race_table[ch->race].skills[i], false);
    }

    ch->level = 0;
    ch->train = 1; // Four trains initially, 3 are added later
}

void creation_input(DESCRIPTOR_DATA *d, char *argument) {
    char arg[256];
    int i = 0, race = 0;
    char buf[256];
    CHAR_DATA *ch = d->character;
    one_argument(argument, arg);
    if (d->connected != CON_GET_SURNAME && !strcmp(arg, "back")) {
        d->connected = creation_step(d, false, false);
        creation_message(d, false);
        return;
    }
    switch (d->connected) {
    case CON_GET_SURNAME:
        if (strlen(arg) > 0) // They entered a surname
            do_surname(ch, argument);
        break; //End CON_GET_SURNAME
    case CON_GET_NEW_RACE:
        one_argument(argument, arg);

        if (!strcmp(arg, "help")) {
            argument = one_argument(argument, arg);
            if (argument[0] == '\0')
                do_help(ch, "race help");
            else
                do_help(ch, argument);
            write_to_buffer(d, "What is your race (help for more information)? ", 0);
            return;
        }

        race = race_lookup(argument);

        if (race == 0 || !race_table[race].pc_race || race == race_lookup("mutant") || race == race_lookup("smurf")) {
            if (race == race_lookup("mutant")) {
                write_to_buffer(d, "Sorry Mutants are Out of Order, Pick Again.\n\r", 0);
                write_to_buffer(d, "\n\r", 0);
            }

            if (race == race_lookup("smurf")) {
                write_to_buffer(d,
                                "Blue and two apples tall?  You wouldn't last "
                                "two minutes.  Pick again please.\n\r",
                                0);
                write_to_buffer(d, "\n\r", 0);
            }

            write_to_buffer(d, "That is not a valid race.\n\r", 0);
            creation_message(d, false);
            return; // Error message sent, ask them to choose a race
        }

        ch->race = race;

        if (race == race_lookup("mutant")) {
            SET_BIT(ch->mhs, MHS_MUTANT);
            ch->pcdata->mutant_timer = 500;
        }

        /* add skills */
        for (i = 0; i < 5; i++) {
            if (pc_race_table[race].skills[i] == NULL)
                break;
            group_add(ch, pc_race_table[race].skills[i], false);
        }
        /* add cost */
        ch->pcdata->points = pc_race_table[race].points;
        ch->size = pc_race_table[race].size;

        break; // End CON_GET_NEW_RACE
    case CON_GET_NEW_SEX:
        switch (argument[0]) {
        case 'm':
        case 'M':
            ch->sex = SEX_MALE;
            ch->pcdata->true_sex = SEX_MALE;
            break;
        case 'f':
        case 'F':
            ch->sex = SEX_FEMALE;
            ch->pcdata->true_sex = SEX_FEMALE;
            break;
        default:
            write_to_buffer(d, "That's not a sex.\n\rWhat IS your sex (M/F)? ", 0);
            return;
        }
        break;
    case CON_ASK_BIRTHSIGN:
        if (str_cmp(arg, "yes") || str_cmp(arg, "y")) {
            d->birthsign_choose_now = true;
            d->connected = creation_step(d, true, true);
        } else if (str_cmp(arg, "no") || str_cmp(arg, "n")) {
            d->birthsign_choose_now = false;
            ch->pcdata->birthsign = BIRTHSIGN_NONE;
            d->connected = creation_step(d, true, false);
        } else {
            write_to_buffer(d, "Please answer Y or N: ", 0);
            return;
        }
        creation_message(d, true);
        return;
    case CON_GET_BIRTHSIGN:
        i = birthsign_lookup(argument);
        if (!i) {
            write_to_buffer(d, "That is not a valid birth month. Choose a name or number: ", 0);
            return;
        }
        ch->pcdata->birthsign = i;
        break;
    case CON_GET_NEW_CLASS:
        one_argument(argument, arg);

        if (!strcmp(arg, "help")) {
            argument = one_argument(argument, arg);
            if (argument[0] == '\0')
                do_help(ch, "class help");
            else
                do_help(ch, argument);
            creation_message(d, false);
            return;
        }

        i = class_lookup(argument);

        if (i == -1) {
            write_to_buffer(d, "That's not a class.\n\rWhat IS your class? ", 0);
            return;
        }

        ch->class = i;

        if (!class_table[i].reclass)
            ch->pcdata->old_class = i;
        else {
            int count = 0; // Set oldclass now if they have no options
            int oldClass = 0;
            for (i = 0; i < MAX_CLASS; i++) {
                if (class_table[i].reclass)
                    continue;

                if (class_table[ch->class].allowed[0] == i || class_table[ch->class].allowed[1] == i) {
                    oldClass = i;
                    count++;
                }
            }
            if (count == 1)
                ch->pcdata->old_class = oldClass;
            else
                ch->pcdata->old_class = 0; // Set later
        }
        break;
    case CON_DEFAULT_CHOICE:
        switch (argument[0]) {
        case 'y':
        case 'Y':
            clear_picked_groups(d);
            d->connected = creation_step(d, true, true);
            creation_message(d, true);
            break;
        case 'n':
        case 'N':
            d->birthsign_default_creation = true;
            d->connected = creation_step(d, true, false);
            creation_message(d, true);
            break;
        default:
            write_to_buffer(d, "Please answer (Y/N)? ", 0);
            break;
        }
        /* Special cases - clarifies if accept is true or false */
        return; // end CON_DEFAULT_CHOICE
    case CON_GET_OLD_CLASS:
        i = class_lookup(argument);

        if (i == -1 || class_table[i].reclass ||
            (class_table[ch->class].allowed[0] != i && class_table[ch->class].allowed[1] != i)) {
            write_to_buffer(d, "That's not a valid old class.\n\rWhat IS your old class? ", 0);
            return;
        }

        ch->pcdata->old_class = i;
        break;
    case CON_GET_ALIGNMENT:
        switch (argument[0]) {
        case 'g':
        case 'G':
            ch->alignment = 750;
            break;
        case 'n':
        case 'N':
            ch->alignment = 0;
            break;
        case 'e':
        case 'E':
            ch->alignment = -750;
            break;
        default:
            write_to_buffer(d, "That's not a valid alignment.\n\r", 0);
            write_to_buffer(d, "Which alignment (G/N/E)? ", 0);
            return;
        }
        break;
    case CON_GEN_GROUPS:
        if (str_cmp(argument, "done")) {
            char buf[256];
            /* Check for no weapons on finishing, else they get stuck */
            bool weapon_found = false;
            for (i = 0; weapon_table[i].name != NULL; i++) {
                if (ch->pcdata->learned[*weapon_table[i].gsn] > 0)
                    weapon_found = true;
            }
            if (!weapon_found) {
                write_to_buffer(d, "\n\rYou have no weapons to choose from. Please add one. ", 0);
                return;
            }

            sprintf(buf, "Creation points: %d\n\r", ch->pcdata->points);
            send_to_char(buf, ch);
            sprintf(buf, "Experience per level: %d\n\r", exp_per_level(ch, ch->gen_data->points_chosen));
            send_to_char(buf, ch);

            break;
        }

        if (!parse_gen_groups(ch, argument))
            send_to_char("Choices are: list,learned,premise,add,drop,info,help, and "
                         "done.\n\r",
                         ch);

        send_to_char("\n\r", ch);
        do_help(ch, "menu choice");
        return;
    case CON_PICK_WEAPON: {
        int weapon = weapon_lookup(argument);
        if (weapon == -1 || ch->pcdata->learned[*weapon_table[weapon].gsn] <= 0) {
            write_to_buffer(d, "That's not a valid selection. Choices are:\n\r", 0);
            buf[0] = '\0';
            for (i = 0; weapon_table[i].name != NULL; i++)
                if (ch->pcdata->learned[*weapon_table[i].gsn] > 0) {
                    strcat(buf, weapon_table[i].name);
                    strcat(buf, " ");
                }
            strcat(buf, "\n\rYour choice? ");
            write_to_buffer(d, buf, 0);
            return;
        }
        for (i = 0; weapon_table[i].name != NULL;
             i++) { // Reset all weapons to 1 so you can't get multiple at 80 by going back
            if (ch->pcdata->learned[*weapon_table[i].gsn] > 0) {
                ch->pcdata->learned[*weapon_table[i].gsn] = 1;
            }
        }
        ch->pcdata->learned[*weapon_table[weapon].gsn] = 80;
        d->birthsign_default_creation = false;
    } break;
    case CON_PICK_DEITY: {
        int deity = 0;
        one_argument(argument, arg);
        write_to_buffer(d, "\n\r", 2);
        if (!strcmp(arg, "help")) {
            argument = one_argument(argument, arg);
            if (argument[0] == '\0')
                do_help(ch, "deity");
            else
                do_help(ch, argument);
            write_to_buffer(d, "Please pick a Deity (help deity for more information)\n\r", 0);
            write_to_buffer(d, "Your choice? ", 0);
            return;
        }

        deity = deity_lookup(argument);

        if (deity == -1) {
            write_to_buffer(d, "Not an existing Deity.\n\r", 0);
            write_to_buffer(d, "Please pick a Deity (help deity for more information)\n\r", 0);
            write_to_buffer(d, "Your choice? ", 0);
            return;
        }

        /* smurfs can pick clanned deitied at creation */
        if (ch->race != race_lookup("smurf")) {
            if (deity_table[deity].clan && !is_clan(ch)) {
                write_to_buffer(d, "Don't get ahead of yourself, you arent Clanned yet.\n\r", 0);
                write_to_buffer(d,
                                "Please pick a Non-Clan-Deity (help deity for "
                                "more information):\n\r",
                                0);
                write_to_buffer(d, "Your choice?\n\r", 0);
                return;
            }
        }

        ch->pcdata->deity = deity;
        ch->pcdata->new_deity = deity;
        ch->pcdata->sac = 0;
    } break;
    case CON_PICK_STATS:
    case CON_PICK_STATS_DEFAULT:
        one_argument(argument, arg);
        write_to_buffer(d, "\n\r", 2);
        if (!strcmp(arg, "help")) {
            do_help(ch, "pickstats");
            creation_message(d, false);
            write_to_buffer(d, "Your choice -> ", 0);
        }
        if (str_cmp(argument, "str")) {
            ch->pcdata->pref_stat = STAT_STR;
            break;
        }
        if (str_cmp(argument, "dex")) {
            ch->pcdata->pref_stat = STAT_DEX;
            break;
        }
        if (str_cmp(argument, "int")) {
            ch->pcdata->pref_stat = STAT_INT;
            break;
        }
        if (str_cmp(argument, "wis")) {
            ch->pcdata->pref_stat = STAT_WIS;
            break;
        }
        if (str_cmp(argument, "con")) {
            ch->pcdata->pref_stat = STAT_CON;
            break;
        }
        if (str_cmp(argument, "cha")) {
            ch->pcdata->pref_stat = STAT_SOC;
            break;
        }
        write_to_buffer(d, "That is not an attribute. How do you identify yourself?\n\r", 0);
        return;
    } // END SWITCH
    /* Generic next step - return from switch instead of break if this isn't appropriate */
    d->connected = creation_step(d, true, false);
    if (is_creation(d))
        creation_message(d, true);
}

void refund_skill(CHAR_DATA *ch, char *skill) {
    char buf[256];
    int sn = skill_lookup(skill);
    if (sn < 0) {
        sprintf(buf, "Skill not found to refund: %s", skill);
        bug(skill, 0);
        return;
    }

    if (ch->pcdata->learned[sn] > 0) {
        int refund = 0, prac_amount;
        if (ch->pcdata->learned[sn] > 75) { /* 1 practice per 10% */
            refund += (ch->pcdata->learned[sn] - 65) / 10;
            ch->pcdata->learned[sn] = 75;
        }
        prac_amount = UMAX(1, abs(skill_table[sn].rating[ch->class]));
        prac_amount = UMAX(1, int_app[get_max_train(ch, STAT_INT)].learn / prac_amount);
        refund += (ch->pcdata->learned[sn] + prac_amount - 1) / prac_amount;
        sprintf(buf, "You are refunded %d pracs for the removal of %s.\n\r", refund, skill);
        send_to_char(buf, ch);
        ch->practice += refund;
        ch->pcdata->learned[sn] = 0;
    }
}

void do_version_up(CHAR_DATA *ch) {
    char buf[256];
    int i;
    if (ch->version < 32) {
        if (ch->perm_stat[STAT_END] != pc_race_table[ch->race].stats[STAT_END]) {
            int refund = ch->perm_stat[STAT_END] - pc_race_table[ch->race].stats[STAT_END];
            if (refund > 0) {
                sprintf(buf, "$N is removing endurance. Old value: %d, refund: %d", ch->perm_stat[STAT_END], refund);
                wiznet(buf,
                       ch,
                       NULL,
                       WIZ_NOTES,
                       WIZ_SECURE,
                       get_trust(ch));
                ch->train += refund;
                sprintf(buf,
                        "\n\r{W*** Endurance has been removed. You are "
                        "refunded %d train%s. ***{x",
                        refund, refund == 1 ? "" : "s");
                if (ch->perm_stat[STAT_AGT] == pc_race_table[ch->race].stats[STAT_AGT])
                    strcat(buf, "\n\r"); // Get nice spacing
                send_to_char(buf, ch);
            }
            ch->perm_stat[STAT_END] = pc_race_table[ch->race].stats[STAT_END];
        }

        if (ch->perm_stat[STAT_AGT] != pc_race_table[ch->race].stats[STAT_AGT]) {
            int refund = ch->perm_stat[STAT_AGT] - pc_race_table[ch->race].stats[STAT_AGT];
            if (refund > 0) {
                sprintf(buf, "$N is removing agility. Old value: %d, refund: %d", ch->perm_stat[STAT_AGT], refund);
                wiznet(buf,
                       ch,
                       NULL,
                       WIZ_NOTES,
                       WIZ_SECURE,
                       get_trust(ch));
                ch->train += refund;
                sprintf(buf,
                        "\n\r{W*** Agility has been removed. You are refunded "
                        "%d train%s. ***{x\n\r\n\r",
                        refund, refund == 1 ? "" : "s");
                send_to_char(buf, ch);
            }
            ch->perm_stat[STAT_AGT] = pc_race_table[ch->race].stats[STAT_AGT];
        }
    } /* End version 32 */
    if (ch->version < 33) {
        /* Remove cone of silence and snatch, and swap slice for bump on thieves */
        if (ch->class == class_lookup("thief")) {
            int sn = skill_lookup("slice");
            i = skill_lookup("bump");
            if (sn >= 0 && i >= 0 && ch->pcdata->learned[sn] > 0) {
                send_to_char("Slice has been replaced with Bump.\n\r", ch);
                ch->pcdata->learned[i] = ch->pcdata->learned[sn];
                ch->pcdata->learned[sn] = 0;
            }
        }
        refund_skill(ch, "snatch");
        refund_skill(ch, "cone of silence");
        if (ch->pcdata->clan_info && ch->pcdata->clan_info->award_merit > 0) {
            int previous = ch->pcdata->clan_info->award_merit;
            ch->pcdata->clan_info->award_merit = calculate_bonus_merit(ch, false);
            if (ch->pcdata->clan_info->award_merit > previous && ch->pcdata->clan_info->award_merit > 100) {
                sprintf(buf,
                        "Your starter tribute has been increased to %d from "
                        "%d.\n\r",
                        ch->pcdata->clan_info->award_merit / 100, previous / 100);
                send_to_char(buf, ch);
            }
            if (!ch->pcdata->clan_info->clan->default_clan)
                calculate_award_tribute(ch->pcdata->clan_info->clan);
        }
        if (IS_SET(ch->act, PLR_DENY)) {
            sprintf(buf, "Removing deny on %s", ch->name);
            log_info(buf);
            REMOVE_BIT(ch->act, PLR_DENY);
        }
        REMOVE_BIT(ch->act, PLR_FREEZE);
    }
}
/*
 * Deal with sockets that haven't logged in yet.
 */
typedef struct account_menu_entry {
    char name[13];
    time_t last_save;
    int level;
    int race;
    int class_id;
    int clan;
    int clan_rank;
} ACCOUNT_MENU_ENTRY;

/* Read just the player section; loading the whole character would create live objects. */
static void account_menu_details(ACCOUNT_MENU_ENTRY *entry) {
    char path[4096], line[4096], race_name[128];
    entry->level = entry->race = entry->class_id = -1;
    entry->clan = 0;
    entry->clan_rank = 0;
    if (snprintf(path,
                 sizeof(path),
                 "%s%s",
                 PLAYER_DIR,
                 entry->name) >= (int)sizeof(path)) {
        return;
    }
    FILE *fp = fopen(path, "r");
    if (!fp) {
        return;
    }
    bool in_text = false;
    while (fgets(line, sizeof(line), fp)) {
        if (in_text) {
            if (strchr(line, '~')) {
                in_text = false;
            }
            continue;
        }
        char *p = line;
        while (*p == '\r' || *p == '\n') {
            p++;
        }
        if (strncmp(p, "End", 3) == 0 && isspace((unsigned char)p[3])) {
            break;
        }
        if ((strncmp(p, "Desc ", 5) == 0 || strncmp(p, "ShD ", 4) == 0 || strncmp(p, "LnD ", 4) == 0 ||
             strncmp(p, "Prom ", 5) == 0) &&
            !strchr(p, '~')) {
            in_text = true;
            continue;
        }
        long stamp;
        int value;
        if (sscanf(p, "LogO %ld", &stamp) == 1 && stamp > 0) {
            entry->last_save = (time_t)stamp;
        } else if (sscanf(p, "Levl %d", &value) == 1 && value >= 0 && value <= MAX_LEVEL) {
            entry->level = value;
        } else if (sscanf(p, "Cla %d", &value) == 1 && value >= 0 && value < MAX_CLASS) {
            entry->class_id = value;
        } else if (sscanf(p, "Rank %d", &value) == 1) {
            entry->clan_rank = value;
        } else if (sscanf(p, "Clan %127[^~]", race_name) == 1) {
            entry->clan = nonclan_lookup(race_name);
            if (entry->clan == 0) {
                entry->clan = nonclan_lookup("loner");
            }
        } else if (sscanf(p, "Race %127[^~]", race_name) == 1) {
            int race = race_lookup(race_name);
            if (race > 0 && race < MAX_PC_RACE && race_table[race].pc_race) {
                entry->race = race;
            }
        }
    }
    fclose(fp);
    for (CHAR_DATA *ch = char_list; ch; ch = ch->next) {
        if (!IS_NPC(ch) && strcasecmp(ch->name, entry->name) == 0) {
            entry->level = ch->level;
            entry->class_id = ch->class;
            entry->clan = ch->clan;
            entry->clan_rank = ch->pcdata->rank;
            entry->race = IS_SET(ch->mhs, MHS_SHAPESHIFTED) ? ch->save_race : ch->race;
            break;
        }
    }
}

static void account_menu_clan(char *buffer, size_t size, ACCOUNT_MENU_ENTRY *entry) {
    CLAN_CHAR *member = find_char_clan(entry->name);
    buffer[0] = '\0';
    if (!member || !member->clan) {
        if (entry->clan > 0 && entry->clan < MAX_CLAN) {
            const struct clan_type *clan = &clan_table[entry->clan];
            size_t used = 0;
            for (const char *p = clan->who_name; *p && used + 1 < size; p++) {
                if (*p == '{' && p[1]) {
                    p++;
                } else {
                    buffer[used++] = *p;
                }
            }
            buffer[used] = '\0';
            if (clan->true_clan && !clan->independent) {
                snprintf(buffer + used, size - used, "/%d] ", entry->clan_rank);
            } else if (clan->true_clan) {
                snprintf(buffer + used, size - used, "] ");
            } else {
                snprintf(buffer + used, size - used, " ");
            }
        }
        return;
    }
    if (member->clan->default_clan == CLAN_LONER) {
        snprintf(buffer, size, "< Loner > ");
    } else if (member->clan->default_clan == CLAN_OUTCAST) {
        snprintf(buffer, size, "<Outcast> ");
    } else {
        snprintf(buffer,
                 size,
                 "<%s /%d> ",
                 member->clan->name,
                 member->rank);
    }
}

static int compare_account_menu_entries(const void *left, const void *right) {
    const ACCOUNT_MENU_ENTRY *a = left, *b = right;
    if (a->last_save != b->last_save) {
        return a->last_save > b->last_save ? -1 : 1;
    }
    return strcasecmp(a->name, b->name);
}

void show_account_menu(DESCRIPTOR_DATA *d) {
    const ACCOUNT *account = account_find_id(&accounts, d->account_id);
    if (!accounts_ready || !account || !account->verified) {
        d->account_id[0] = '\0';
        d->connected = CON_GET_NAME;
        write_to_buffer(d, "Account is unavailable. Name: ", 0);
        return;
    }
    if (d->account_menu_names) {
        GC_FREE(d->account_menu_names);
        d->account_menu_names = NULL;
    }
    d->account_menu_count = 0;
    ACCOUNT_MENU_ENTRY *entries = NULL;
    if (account->character_count) {
        entries = GC_MALLOC(account->character_count * sizeof(*entries));
        d->account_menu_names = GC_MALLOC(account->character_count * sizeof(*d->account_menu_names));
    }
    int number_width = 1;
    for (size_t count = account->character_count; count >= 10; count /= 10) {
        number_width++;
    }
    if (number_width > 32) {
        number_width = 32;
    }
    write_to_buffer(d, "\n\rCharacters:\n\r", 0);
    if (entries && d->account_menu_names) {
        for (size_t i = 0; i < account->character_count; i++) {
            memset(&entries[i], 0, sizeof(entries[i]));
            snprintf(entries[i].name, sizeof(entries[i].name), "%s", account->characters[i]);
            account_menu_details(&entries[i]);
        }
        qsort(entries, account->character_count, sizeof(*entries), compare_account_menu_entries);
        for (size_t i = 0; i < account->character_count; i++) {
            char line[512], clan[256];
            ACCOUNT_MENU_ENTRY *entry = &entries[i];
            account_menu_clan(clan, sizeof(clan), entry);
            snprintf(d->account_menu_names[i], sizeof(d->account_menu_names[i]), "%s", entry->name);
            if (entry->level >= 0 && entry->race > 0 && entry->race < MAX_PC_RACE && entry->class_id >= 0 &&
                entry->class_id < MAX_CLASS) {
                snprintf(line,
                         sizeof(line),
                         "%*zu. [%2d %6s %s] %s%s\n\r",
                         number_width,
                         i + 1,
                         entry->level,
                         pc_race_table[entry->race].who_name,
                         class_table[entry->class_id].who_name,
                         clan,
                         entry->name);
            } else {
                snprintf(line,
                         sizeof(line),
                         "%*zu. [details unavailable] %s%s\n\r",
                         number_width,
                         i + 1,
                         clan,
                         entry->name);
            }
            write_to_buffer(d, line, 0);
        }
        d->account_menu_count = account->character_count;
    } else if (account->character_count) {
        if (d->account_menu_names) {
            GC_FREE(d->account_menu_names);
            d->account_menu_names = NULL;
        }
        for (size_t i = 0; i < account->character_count; i++) {
            char line[512], clan[256];
            ACCOUNT_MENU_ENTRY entry = {0};
            snprintf(entry.name, sizeof(entry.name), "%s", account->characters[i]);
            account_menu_details(&entry);
            account_menu_clan(clan, sizeof(clan), &entry);
            snprintf(line,
                     sizeof(line),
                     "%*zu. [details unavailable] %s%s\n\r",
                     number_width,
                     i + 1,
                     clan,
                     account->characters[i]);
            write_to_buffer(d, line, 0);
        }
    }
    if (entries) {
        GC_FREE(entries);
    }
    write_to_buffer(d, "Enter a character name or number, N for a new character, C to claim, or Q to quit: ", 0);
    d->connected = CON_ACCOUNT_MENU;
}

#define REGISTRATION_LIMIT 128
#define REGISTRATION_LIFETIME 900

typedef struct pending_registration {
    char id[33];
    char email[255];
    char code[9];
    time_t expires;
    time_t last_send;
    unsigned attempts;
    uint64_t grant;
    uint64_t hash_request;
    uint64_t mail_request;
} PENDING_REGISTRATION;

static PENDING_REGISTRATION registrations[REGISTRATION_LIMIT];

static PENDING_REGISTRATION *registration_by_id(const char *id) {
    for (size_t i = 0; i < REGISTRATION_LIMIT; i++) {
        if (registrations[i].id[0] && strcmp(registrations[i].id, id) == 0) {
            return &registrations[i];
        }
    }
    return NULL;
}

static void abandon_verified_registration(DESCRIPTOR_DATA *d) {
    if (d->connected != CON_REGISTER_PASSWORD && d->connected != CON_REGISTER_HASHING) {
        return;
    }
    PENDING_REGISTRATION *registration = registration_by_id(d->account_candidate);
    if (registration && ((d->connected == CON_REGISTER_PASSWORD && registration->grant == d->account_request) ||
                         (d->connected == CON_REGISTER_HASHING && registration->hash_request == d->account_request))) {
        memset(registration, 0, sizeof(*registration));
    }
}

static PENDING_REGISTRATION *registration_by_email(const char *email) {
    time_t now = time(NULL);
    for (size_t i = 0; i < REGISTRATION_LIMIT; i++) {
        PENDING_REGISTRATION *r = &registrations[i];
        if (r->id[0] && now >= r->expires && !r->hash_request) {
            memset(r, 0, sizeof(*r));
        }
        if (r->id[0] && strcasecmp(r->email, email) == 0) {
            return r;
        }
    }
    return NULL;
}

static bool registration_email_valid(const char *email) {
    size_t n = strlen(email);
    const char *at = strchr(email, '@');
    if (!at || at == email || !at[1] || strchr(at + 1, '@') || n > 254 || !strchr(at + 1, '.')) {
        return false;
    }
    for (const unsigned char *c = (const unsigned char *)email; *c; c++) {
        if (*c <= 32 || *c >= 127 || *c == '~') {
            return false;
        }
    }
    return true;
}

static bool registration_random(PENDING_REGISTRATION *r) {
    unsigned char bytes[24];
    static const char hex[] = "0123456789abcdef";
    if (getrandom(bytes, sizeof(bytes), 0) != sizeof(bytes)) {
        return false;
    }
    for (int i = 0; i < 16; i++) {
        r->id[i * 2] = hex[bytes[i] >> 4];
        r->id[i * 2 + 1] = hex[bytes[i] & 15];
    }
    r->id[32] = '\0';
    for (int i = 0; i < 8; i++) {
        r->code[i] = hex[bytes[16 + i] & 15];
    }
    r->code[8] = '\0';
    memset(bytes, 0, sizeof(bytes));
    return true;
}

#define RECOVERY_LIMIT 128

typedef struct pending_recovery {
    char id[33];
    char email[255];
    char account_id[33];
    char original_hash[256];
    char code[9];
    time_t expires;
    time_t last_send;
    unsigned attempts;
    uint64_t grant;
    uint64_t hash_request;
    uint64_t mail_request;
} PENDING_RECOVERY;

static PENDING_RECOVERY recoveries[RECOVERY_LIMIT];

static PENDING_RECOVERY *recovery_by_id(const char *id) {
    for (size_t i = 0; i < RECOVERY_LIMIT; i++) {
        if (recoveries[i].id[0] && strcmp(recoveries[i].id, id) == 0) {
            return &recoveries[i];
        }
    }
    return NULL;
}

static PENDING_RECOVERY *recovery_by_email(const char *email) {
    time_t now = time(NULL);
    for (size_t i = 0; i < RECOVERY_LIMIT; i++) {
        PENDING_RECOVERY *r = &recoveries[i];
        if (r->id[0] && now >= r->expires && !r->hash_request) {
            memset(r, 0, sizeof(*r));
        }
        if (r->id[0] && strcasecmp(r->email, email) == 0) {
            return r;
        }
    }
    return NULL;
}

static bool recovery_code_random(PENDING_RECOVERY *r) {
    PENDING_REGISTRATION random = {0};
    if (!registration_random(&random)) {
        return false;
    }
    memcpy(r->id, random.id, sizeof(r->id));
    memcpy(r->code, random.code, sizeof(r->code));
    memset(&random, 0, sizeof(random));
    return true;
}

static void recovery_send(PENDING_RECOVERY *r) {
    time_t now = time(NULL);
    if (!r->code[0] || r->mail_request || (r->last_send && (now < r->last_send || now - r->last_send < 60))) {
        return;
    }
    /* Use the same visible response and throttle for unknown addresses. */
    r->last_send = now;
    if (r->account_id[0]) {
        r->mail_request = account_mail_recovery_submit(r->email, r->code);
    }
}

static void registration_send(PENDING_REGISTRATION *r) {
    time_t now = time(NULL);
    if (r->mail_request || (r->last_send && now - r->last_send < 60)) {
        return;
    }
    r->mail_request = account_mail_submit(r->email, r->code);
    if (r->mail_request) {
        r->last_send = now;
    }
}

static void process_registration_mail(void) {
    uint64_t request;
    bool sent;
    while (account_mail_poll(&request, &sent)) {
        for (size_t i = 0; i < RECOVERY_LIMIT; i++) {
            if (recoveries[i].id[0] && recoveries[i].mail_request == request) {
                recoveries[i].mail_request = 0;
                break;
            }
        }
        for (size_t i = 0; i < REGISTRATION_LIMIT; i++) {
            PENDING_REGISTRATION *r = &registrations[i];
            if (r->mail_request != request || !r->id[0]) {
                continue;
            }
            r->mail_request = 0;
            for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) {
                if (d->connected == CON_REGISTER_CODE && strcmp(d->account_candidate, r->id) == 0) {
                    write_to_buffer(d,
                                    sent ? "Verification email sent. Code: "
                                         : "Could not send email. Type resend to try again later. Code: ",
                                    0);
                }
            }
            break;
        }
    }
}

static void disconnect_account_sessions(const char *account_id, DESCRIPTOR_DATA *except) {
    for (;;) {
        DESCRIPTOR_DATA *d = descriptor_list;
        while (d && (d == except || strcmp(d->account_id, account_id) != 0)) {
            d = d->next;
        }
        if (!d) {
            return;
        }
        if (d->original && d->character) {
            return_switched_character(d);
        }
        if (should_save_disconnected_character(d) && !save_char_obj(d->character)) {
            log_error("Could not save a character while disconnecting account sessions after a password reset.");
        }
        write_to_buffer(d, "\n\rYour account password was changed. Please sign in again.\n\r", 0);
        if (IS_VALID(d)) {
            close_socket(d);
        }
    }
}

void process_account_auth(void) {
    uint64_t request;
    char id[33], hash[256];
    bool valid;
    process_registration_mail();
    while (account_auth_poll(&request, id, hash, &valid)) {
        DESCRIPTOR_DATA *changing = NULL;
        for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) {
            if (d->password_change_request == request) {
                changing = d;
                break;
            }
        }
        if (changing) {
            changing->password_change_request = 0;
            const ACCOUNT *account = accounts_ready ? account_find_id(&accounts, id) : NULL;
            bool saved = false;
            if (valid && account && account->verified && strcmp(changing->account_id, id) == 0 &&
                strcmp(account->password_hash, changing->password_change_hash) == 0) {
                ACCOUNT updated = *account;
                updated.password_hash = hash;
                saved = account_store_save(&accounts, &updated);
            }
            memset(changing->password_change_hash, 0, sizeof(changing->password_change_hash));
            if (saved) {
                disconnect_account_sessions(id, changing);
            }
            write_to_buffer(changing,
                            saved ? "Account password changed.\n\r"
                                  : "Account password change failed. Check your password and try again.\n\r",
                            0);
            continue;
        }
        PENDING_RECOVERY *recovery = recovery_by_id(id);
        if (recovery && recovery->hash_request == request) {
            DESCRIPTOR_DATA *recipient = NULL;
            for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) {
                if (d->connected == CON_RECOVERY_HASHING && d->account_request == request &&
                    strcmp(d->account_candidate, recovery->id) == 0) {
                    recipient = d;
                    break;
                }
            }
            const ACCOUNT *account = accounts_ready ? account_find_id(&accounts, recovery->account_id) : NULL;
            bool saved = false;
            if (recipient && valid && time(NULL) < recovery->expires && account && account->verified &&
                strcmp(account->password_hash, recovery->original_hash) == 0 &&
                strcasecmp(account->email, recovery->email) == 0) {
                ACCOUNT updated = *account;
                updated.password_hash = hash;
                saved = account_store_save(&accounts, &updated);
            }
            if (saved) {
                disconnect_account_sessions(recovery->account_id, recipient);
            }
            memset(recovery, 0, sizeof(*recovery));
            if (recipient) {
                recipient->account_request = 0;
                recipient->account_candidate[0] = '\0';
                recipient->connected = CON_GET_NAME;
                write_to_buffer(recipient,
                                saved ? "Password reset. Use @account to sign in.\n\rName: "
                                      : "Password reset failed. Start again with @recover.\n\rName: ",
                                0);
            }
            continue;
        }
        PENDING_REGISTRATION *registration = registration_by_id(id);
        if (registration && registration->hash_request == request) {
            DESCRIPTOR_DATA *recipient = NULL;
            for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) {
                if (d->connected == CON_REGISTER_HASHING && d->account_request == request &&
                    strcmp(d->account_candidate, registration->id) == 0) {
                    recipient = d;
                    break;
                }
            }
            bool saved = false;
            if (recipient && valid && time(NULL) < registration->expires && accounts_ready) {
                ACCOUNT account = {
                    .id = registration->id, .email = registration->email, .password_hash = hash, .verified = true};
                saved = account_store_save(&accounts, &account);
            }
            if (saved) {
                memcpy(recipient->account_id, registration->id, sizeof(recipient->account_id));
            }
            memset(registration, 0, sizeof(*registration));
            if (recipient) {
                recipient->account_request = 0;
                recipient->account_candidate[0] = '\0';
                if (saved) {
                    show_account_menu(recipient);
                } else {
                    recipient->connected = CON_GET_NAME;
                    write_to_buffer(recipient, "Registration failed. Start again with @signup. Name: ", 0);
                }
            }
            continue;
        }
        for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) {
            if (d->connected != CON_ACCOUNT_AUTH_PENDING || d->account_request != request) {
                continue;
            }
            d->account_request = 0;
            const ACCOUNT *account = accounts_ready ? account_find_id(&accounts, id) : NULL;
            if (!valid || !account || !account->verified || strcmp(account->password_hash, hash) != 0) {
                d->account_candidate[0] = '\0';
                d->connected = CON_ACCOUNT_EMAIL;
                write_to_buffer(d, "Invalid account credentials or account not verified.\n\rEmail: ", 0);
            } else {
                memcpy(d->account_id, account->id, sizeof(d->account_id));
                d->account_candidate[0] = '\0';
                show_account_menu(d);
            }
            break;
        }
    }
}

static bool claim_character_online(const char *name) {
    for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) {
        CHAR_DATA *ch = d->original ? d->original : d->character;
        if (ch && !IS_NPC(ch) && ch->name && str_cmp(ch->name, name)) {
            return true;
        }
    }
    for (CHAR_DATA *ch = char_list; ch; ch = ch->next) {
        if (!IS_NPC(ch) && ch->name && str_cmp(ch->name, name)) {
            return true;
        }
    }
    return false;
}

static bool claim_name_valid(const char *name) {
    size_t length = strlen(name);
    if (length < 2 || length > 12) {
        return false;
    }
    for (const unsigned char *p = (const unsigned char *)name; *p; p++) {
        if (!isascii(*p) || !isalpha(*p)) {
            return false;
        }
    }
    return true;
}

static void discard_loaded_character(CHAR_DATA *ch) {
    if (!ch) {
        return;
    }
    ch->desc = NULL;
    if (ch->pet) {
        CHAR_DATA *pet = ch->pet;
        remove_from_group(pet);
        pet->master = NULL;
        ch->pet = NULL;
        ROOM_INDEX_DATA cleanup_room = {0};
        char_to_room(pet, &cleanup_room);
        extract_char(pet, true);
    }
    free_char(ch);
}

static bool claim_password_valid(char *name, const char *password) {
    DESCRIPTOR_DATA temporary = {0};
    bool found = load_char_obj(&temporary, name);
    CHAR_DATA *ch = temporary.character;
    bool valid = false;
    if (found && ch && ch->pcdata && ch->pcdata->pwd && ch->pcdata->pwd[0]) {
        const char *hash = crypt(password, ch->pcdata->pwd);
        valid = hash && strcmp(hash, ch->pcdata->pwd) == 0;
    }
    discard_loaded_character(ch);
    return valid;
}

static bool initialize_account_character(CHAR_DATA *ch) {
    unsigned char random[16];
    char password[33];
    const char hex[] = "0123456789abcdef";
    if (getrandom(random, sizeof(random), 0) != sizeof(random)) {
        return false;
    }
    for (size_t i = 0; i < sizeof(random); i++) {
        password[i * 2] = hex[random[i] >> 4];
        password[i * 2 + 1] = hex[random[i] & 15];
    }
    password[32] = '\0';
    memset(random, 0, sizeof(random));
    char *hash = crypt(password, "$6$moosehead$");
    memset(password, 0, sizeof(password));
    if (!hash || hash[0] == '*') {
        return false;
    }
    str_free(ch->pcdata->pwd);
    ch->pcdata->pwd = str_dup(hash);
    if (!ch->pcdata->email) {
        ch->pcdata->email = str_dup("");
    }
    ch->gen_data = new_gen_data();
    ch->gen_data->bonus_points = 50;
    return true;
}

bool commit_account_character(DESCRIPTOR_DATA *d) {
    const ACCOUNT *account = accounts_ready ? account_find_id(&accounts, d->account_id) : NULL;
    if (!account || !account->verified || account->pending_character || account->pending_delete ||
        account_find_owner(&accounts, d->character->name)) {
        return false;
    }
    ACCOUNT pending = *account;
    pending.pending_character = d->character->name;
    if (!account_store_save(&accounts, &pending)) {
        return false;
    }
    bool player_saved = save_char_obj(d->character);
    if (!account_store_recover_pending(&accounts, PLAYER_DIR)) {
        accounts_ready = false;
        log_error("Cannot recover account character creation; account login is unavailable.");
        return false;
    }
    const ACCOUNT *owner = account_find_owner(&accounts, d->character->name);
    return player_saved && owner && strcmp(owner->id, d->account_id) == 0;
}

void nanny(DESCRIPTOR_DATA *d, char *argument) {
    DESCRIPTOR_DATA *d_old, *d_next;
    char buf[MAX_STRING_LENGTH];
    CHAR_DATA *ch;
    char *pwdnew;
    char *p;
    int i;
    bool fOld;
    OBJ_DATA *obj;
    OBJ_DATA *obj2;
    OBJ_DATA *obj_next;
    OBJ_DATA *obj_next2;

    if (d->connected != CON_ACCOUNT_PASSWORD && d->connected != CON_REGISTER_PASSWORD &&
        d->connected != CON_RECOVERY_PASSWORD) {
        while (isspace((unsigned char)*argument)) {
            argument++;
        }
    }

    ch = d->character;

    if (d->recreate_original && str_cmp(argument, "cancel")) {
        recreate_cancel(d);
        send_to_char("Recreation cancelled. Your character is unchanged.\n\r", d->character);
        return;
    }

    if (is_creation(d)) { // Intercept, the creation steps don't go in the main loop any more
        creation_input(d, argument);
        if (d->connected == CON_RECREATE_CONFIRM && d->recreate_original) {
            d->inbuf[0] = '\0';
            char preview[MAX_STRING_LENGTH];
            if (recreate_preview(preview, sizeof(preview), d->recreate_original, d->character)) {
                write_to_buffer(d, preview, 0);
            } else {
                write_to_buffer(d, "Unable to prepare recreation. Type CANCEL to return to your character.\n\r", 0);
            }
            return;
        }
        if (is_creation(d) || d->connected == CON_RECREATE_CONFIRM) {
            return;
        }
    }

    switch (d->connected) {

    case CON_RECREATE_CONFIRM:
        if (d->recreate_original && str_cmp(argument, "yes")) {
            if (!recreate_finish_session(d)) {
                write_to_buffer(d,
                                "Recreation could not be completed. Your character is unchanged; "
                                "type YES to retry or CANCEL to return.\n\r",
                                0);
            }
        } else {
            write_to_buffer(d, "Type YES to confirm, or CANCEL to return to your character: ", 0);
        }
        return;

    default:
        bug("Nanny: bad d->connected %d.", d->connected);
        close_socket(d);
        return;
    case CON_RECOVERY_EMAIL: {
        if (!registration_email_valid(argument)) {
            write_to_buffer(d, "Please enter a valid email address: ", 0);
            return;
        }
        if (!account_auth_allow_attempt(d->host, time(NULL))) {
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Recovery is busy or rate-limited. Please try later. Name: ", 0);
            return;
        }
        PENDING_RECOVERY *r = recovery_by_email(argument);
        time_t now = time(NULL);
        if (r && !r->code[0] &&
            (r->hash_request || (r->last_send && (now < r->last_send || now - r->last_send < 60)))) {
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Recovery is busy or rate-limited. Please try later. Name: ", 0);
            return;
        }
        if (r && !r->code[0] && !r->hash_request &&
            (!r->last_send || (now >= r->last_send && now - r->last_send >= 60))) {
            time_t previous_send = r->last_send;
            uint64_t previous_mail = r->mail_request;
            memset(r, 0, sizeof(*r));
            r->last_send = previous_send;
            r->mail_request = previous_mail;
        }
        if (!r) {
            for (size_t i = 0; i < RECOVERY_LIMIT; i++) {
                if (!recoveries[i].id[0]) {
                    r = &recoveries[i];
                    break;
                }
            }
        }
        if (!r || (!r->id[0] && !recovery_code_random(r))) {
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Recovery is unavailable. Please try later. Name: ", 0);
            return;
        }
        if (!r->email[0]) {
            snprintf(r->email, sizeof(r->email), "%s", argument);
            r->expires = time(NULL) + REGISTRATION_LIFETIME;
            const ACCOUNT *account = accounts_ready ? account_find_email(&accounts, argument) : NULL;
            if (account && account->verified) {
                snprintf(r->account_id, sizeof(r->account_id), "%s", account->id);
                snprintf(r->original_hash, sizeof(r->original_hash), "%s", account->password_hash);
            }
        }
        recovery_send(r);
        memcpy(d->account_candidate, r->id, sizeof(d->account_candidate));
        d->connected = CON_RECOVERY_CODE;
        write_to_buffer(d, "If the account exists, a reset code will be emailed. Enter the code or type resend: ", 0);
        return;
    }
    case CON_RECOVERY_CODE: {
        PENDING_RECOVERY *r = recovery_by_id(d->account_candidate);
        if (!r || time(NULL) >= r->expires) {
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Recovery expired. Start again with @recover. Name: ", 0);
            return;
        }
        if (strcasecmp(argument, "resend") == 0) {
            if (r->code[0]) {
                recovery_send(r);
            }
            write_to_buffer(d, "If the account exists, a reset code will be emailed. Code: ", 0);
            return;
        }
        bool matches = r->code[0] && r->account_id[0] && strcmp(argument, r->code) == 0;
        memset(argument, 0, strlen(argument));
        if (++r->attempts > 5 || !matches) {
            if (r->attempts >= 5) {
                memset(r->code, 0, sizeof(r->code));
                r->grant = 0;
                d->connected = CON_GET_NAME;
                write_to_buffer(d, "Too many attempts. Wait a minute, then start again with @recover. Name: ", 0);
            } else {
                write_to_buffer(d, "Incorrect code. Try again: ", 0);
            }
            return;
        }
        uint64_t grant;
        if (getrandom(&grant, sizeof(grant), 0) != sizeof(grant) || !grant) {
            memset(r, 0, sizeof(*r));
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Recovery failed. Start again with @recover. Name: ", 0);
            return;
        }
        memset(r->code, 0, sizeof(r->code));
        r->grant = grant;
        d->account_request = grant;
        d->connected = CON_RECOVERY_PASSWORD;
        snprintf(buf,
                 sizeof(buf),
                 "Choose a new account password (%d to %d characters): ",
                 ACCOUNT_PASSWORD_MIN_LENGTH,
                 ACCOUNT_PASSWORD_MAX_LENGTH);
        write_to_buffer(d, buf, 0);
        write_to_buffer(d, echo_off_str, 0);
        return;
    }
    case CON_RECOVERY_PASSWORD: {
        PENDING_RECOVERY *r = recovery_by_id(d->account_candidate);
        size_t length = strlen(argument);
        if (!r || time(NULL) >= r->expires || !r->grant || r->grant != d->account_request ||
            length < ACCOUNT_PASSWORD_MIN_LENGTH || length > ACCOUNT_PASSWORD_MAX_LENGTH) {
            memset(argument, 0, length);
            write_to_buffer(d, echo_on_str, 0);
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Recovery expired or password length was invalid. Start again with @recover. Name: ", 0);
            return;
        }
        r->grant = 0;
        r->hash_request = account_auth_hash_submit(r->id, argument);
        memset(argument, 0, length);
        write_to_buffer(d, echo_on_str, 0);
        if (!r->hash_request) {
            memset(r, 0, sizeof(*r));
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Recovery is busy. Start again with @recover. Name: ", 0);
        } else {
            d->account_request = r->hash_request;
            d->connected = CON_RECOVERY_HASHING;
            write_to_buffer(d, "Updating password...\n\r", 0);
        }
        return;
    }
    case CON_RECOVERY_HASHING:
        write_to_buffer(d, "Updating password; please wait.\n\r", 0);
        return;
    case CON_REGISTER_EMAIL: {
        if (!registration_email_valid(argument)) {
            write_to_buffer(d, "Please enter a valid email address: ", 0);
            return;
        }
        if (account_find_email(&accounts, argument)) {
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "That email already has an account. Use @account to log in. Name: ", 0);
            return;
        }
        PENDING_REGISTRATION *r = registration_by_email(argument);
        if (r && (r->grant || r->hash_request)) {
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "That registration is being completed. Please try later. Name: ", 0);
            return;
        }
        if (!r) {
            for (size_t i = 0; i < REGISTRATION_LIMIT; i++) {
                if (!registrations[i].id[0]) {
                    r = &registrations[i];
                    break;
                }
            }
            if (!r || !account_auth_allow_attempt(d->host, time(NULL)) || !registration_random(r)) {
                d->connected = CON_GET_NAME;
                write_to_buffer(d, "Registration is unavailable. Please try again later. Name: ", 0);
                return;
            }
            snprintf(r->email, sizeof(r->email), "%s", argument);
            r->expires = time(NULL) + REGISTRATION_LIFETIME;
            registration_send(r);
        }
        memcpy(d->account_candidate, r->id, sizeof(d->account_candidate));
        d->connected = CON_REGISTER_CODE;
        write_to_buffer(d, "Enter the verification code sent to your email, or type resend: ", 0);
        return;
    }
    case CON_REGISTER_CODE: {
        PENDING_REGISTRATION *r = registration_by_id(d->account_candidate);
        if (!r || time(NULL) >= r->expires || !r->code[0]) {
            d->connected = CON_GET_NAME;
            write_to_buffer(d,
                            "Registration expired or the code was already used. Start again with @signup. Name: ", 0);
            return;
        }
        if (strcasecmp(argument, "resend") == 0) {
            registration_send(r);
            write_to_buffer(d, "If available, another email will be sent. Code: ", 0);
            return;
        }
        bool matches = strcmp(argument, r->code) == 0;
        memset(argument, 0, strlen(argument));
        if (++r->attempts > 5 || !matches) {
            if (r->attempts >= 5) {
                memset(r, 0, sizeof(*r));
                d->connected = CON_GET_NAME;
                write_to_buffer(d, "Too many attempts. Start again with @signup. Name: ", 0);
            } else {
                write_to_buffer(d, "Incorrect code. Try again: ", 0);
            }
            return;
        }
        uint64_t grant;
        if (getrandom(&grant, sizeof(grant), 0) != sizeof(grant) || !grant) {
            memset(r, 0, sizeof(*r));
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Registration failed. Start again with @signup. Name: ", 0);
            return;
        }
        memset(r->code, 0, sizeof(r->code));
        r->grant = grant;
        d->account_request = grant;
        d->connected = CON_REGISTER_PASSWORD;
        snprintf(buf,
                 sizeof(buf),
                 "Choose an account password (%d to %d characters): ",
                 ACCOUNT_PASSWORD_MIN_LENGTH,
                 ACCOUNT_PASSWORD_MAX_LENGTH);
        write_to_buffer(d, buf, 0);
        write_to_buffer(d, echo_off_str, 0);
        return;
    }
    case CON_REGISTER_PASSWORD: {
        PENDING_REGISTRATION *r = registration_by_id(d->account_candidate);
        size_t length = strlen(argument);
        bool authorized = r && time(NULL) < r->expires && r->grant && r->grant == d->account_request;
        if (!authorized) {
            memset(argument, 0, length);
            write_to_buffer(d, echo_on_str, 0);
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Registration expired. Start again with @signup. Name: ", 0);
            return;
        }
        if (length < ACCOUNT_PASSWORD_MIN_LENGTH || length > ACCOUNT_PASSWORD_MAX_LENGTH) {
            memset(argument, 0, length);
            snprintf(buf,
                     sizeof(buf),
                     "Password must be %d to %d characters. Try again: ",
                     ACCOUNT_PASSWORD_MIN_LENGTH,
                     ACCOUNT_PASSWORD_MAX_LENGTH);
            write_to_buffer(d, buf, 0);
            return;
        }
        r->hash_request = account_auth_hash_submit(r->id, argument);
        memset(argument, 0, length);
        write_to_buffer(d, echo_on_str, 0);
        if (!r->hash_request) {
            memset(r, 0, sizeof(*r));
            d->connected = CON_GET_NAME;
            write_to_buffer(d, "Registration is busy. Start again with @signup. Name: ", 0);
        } else {
            r->grant = 0;
            d->account_request = r->hash_request;
            d->connected = CON_REGISTER_HASHING;
            write_to_buffer(d, "Preparing registration...\n\r", 0);
        }
        return;
    }
    case CON_REGISTER_HASHING:
        write_to_buffer(d, "Preparing registration; please wait.\n\r", 0);
        return;
    case CON_ACCOUNT_EMAIL: {
        const ACCOUNT *account = accounts_ready ? account_find_email(&accounts, argument) : NULL;
        d->account_candidate[0] = '\0';
        if (account) {
            memcpy(d->account_candidate, account->id, sizeof(d->account_candidate));
        }
        write_to_buffer(d, "Password: ", 0);
        write_to_buffer(d, echo_off_str, 0);
        d->connected = CON_ACCOUNT_PASSWORD;
        return;
    }
    case CON_ACCOUNT_PASSWORD: {
        const ACCOUNT *account = accounts_ready ? account_find_id(&accounts, d->account_candidate) : NULL;
        uint64_t request = 0;
        if (account_auth_allow_attempt(d->host, time(NULL))) {
            request = account_auth_submit(account ? account->id : "", account ? account->password_hash : "", argument);
        }
        memset(argument, 0, strlen(argument));
        write_to_buffer(d, echo_on_str, 0);
        if (!request) {
            d->account_candidate[0] = '\0';
            d->connected = CON_ACCOUNT_EMAIL;
            write_to_buffer(d, "Account login is busy or rate-limited. Please try again later.\n\rEmail: ", 0);
        } else {
            d->account_request = request;
            d->connected = CON_ACCOUNT_AUTH_PENDING;
            write_to_buffer(d, "Checking account...\n\r", 0);
        }
        return;
    }
    case CON_ACCOUNT_AUTH_PENDING:
        write_to_buffer(d, "Checking account; please wait.\n\r", 0);
        return;
    case CON_CREATE_NAME: {
        if (str_cmp(argument, "q")) {
            d->account_creation = false;
            show_account_menu(d);
            return;
        }
        if (!claim_name_valid(argument)) {
            write_to_buffer(d, "Please enter a valid character name, or Q to cancel: ", 0);
            return;
        }
        char name[13], path[4096];
        snprintf(name, sizeof(name), "%s", capitalize(argument));
        if (account_find_owner(&accounts, name) || claim_character_online(name) ||
            snprintf(path,
                     sizeof(path),
                     "%s%s",
                     PLAYER_DIR,
                     name) >= (int)sizeof(path)) {
            write_to_buffer(d, "That name is unavailable. Choose another: ", 0);
            return;
        }
        struct stat info;
        if (stat(path, &info) == 0 || errno != ENOENT) {
            write_to_buffer(d, "That name is unavailable. Choose another: ", 0);
            return;
        }
        d->connected = CON_GET_NAME;
        nanny(d, name);
        return;
    }
    case CON_CLAIM_NAME:
        if (!claim_name_valid(argument)) {
            write_to_buffer(d, "Please enter a valid character name: ", 0);
            return;
        }
        if (account_find_owner(&accounts, argument) || claim_character_online(argument)) {
            write_to_buffer(d, "That character is already claimed or currently connected.\n\r", 0);
            show_account_menu(d);
            return;
        }
        snprintf(d->claim_name, sizeof(d->claim_name), "%s", capitalize(argument));
        d->connected = CON_CLAIM_PASSWORD;
        write_to_buffer(d, "Character password: ", 0);
        write_to_buffer(d, echo_off_str, 0);
        return;
    case CON_CLAIM_PASSWORD: {
        const ACCOUNT *account = accounts_ready ? account_find_id(&accounts, d->account_id) : NULL;
        bool allowed = account && account->verified && !account_find_owner(&accounts, d->claim_name) &&
                       !claim_character_online(d->claim_name) && account_auth_allow_attempt(d->host, time(NULL));
        bool valid = allowed && claim_password_valid(d->claim_name, argument);
        memset(argument, 0, strlen(argument));
        write_to_buffer(d, echo_on_str, 0);
        if (!valid) {
            write_to_buffer(d, "Unable to claim that character. Check the name and password and try again.\n\r", 0);
            d->claim_name[0] = '\0';
            show_account_menu(d);
            return;
        }
        char **characters = calloc(account->character_count + 1, sizeof(*characters));
        if (!characters) {
            write_to_buffer(d, "Unable to save the claim. Please try again.\n\r", 0);
        } else {
            for (size_t i = 0; i < account->character_count; i++) {
                characters[i] = account->characters[i];
            }
            characters[account->character_count] = d->claim_name;
            ACCOUNT updated = *account;
            updated.characters = characters;
            updated.character_count++;
            bool saved = account_store_save(&accounts, &updated);
            free(characters);
            write_to_buffer(
                d, saved ? "Character claimed successfully.\n\r" : "Unable to save the claim. Please try again.\n\r",
                0);
        }
        d->claim_name[0] = '\0';
        show_account_menu(d);
        return;
    }
    case CON_ACCOUNT_MENU: {
        if (str_cmp(argument, "n")) {
            const ACCOUNT *account = accounts_ready ? account_find_id(&accounts, d->account_id) : NULL;
            if (!account || !account->verified) {
                show_account_menu(d);
                return;
            }
            d->account_creation = true;
            d->connected = CON_CREATE_NAME;
            write_to_buffer(d, "Choose a new character name, or Q to cancel: ", 0);
            return;
        }
        if (str_cmp(argument, "c")) {
            d->connected = CON_CLAIM_NAME;
            write_to_buffer(d, "Character name to claim: ", 0);
            return;
        }
        if (str_cmp(argument, "q")) {
            close_socket(d);
            return;
        }
        const ACCOUNT *account = accounts_ready ? account_find_id(&accounts, d->account_id) : NULL;
        if (!account || !account->verified) {
            show_account_menu(d);
            return;
        }
        const char *selected = NULL;
        char *end;
        long choice = strtol(argument, &end, 10);
        while (isspace((unsigned char)*end)) {
            end++;
        }
        if (end != argument && *end == '\0' && choice > 0 &&
            (size_t)choice <= (d->account_menu_names ? d->account_menu_count : account->character_count)) {
            const char *name =
                d->account_menu_names ? d->account_menu_names[choice - 1] : account->characters[choice - 1];
            const ACCOUNT *owner = account_find_owner(&accounts, name);
            if (owner && strcmp(owner->id, account->id) == 0) {
                selected = name;
            }
        } else {
            size_t length = strlen(argument);
            while (length && isspace((unsigned char)argument[length - 1])) {
                length--;
            }
            for (size_t i = 0; i < account->character_count; i++) {
                if (strlen(account->characters[i]) == length &&
                    strncasecmp(account->characters[i], argument, length) == 0) {
                    selected = account->characters[i];
                    break;
                }
            }
        }
        if (!selected) {
            write_to_buffer(d, "Please select a character by name or number.\n\r", 0);
            show_account_menu(d);
            return;
        }
        char name[65];
        snprintf(name, sizeof(name), "%s", selected);
        d->connected = CON_GET_NAME;
        nanny(d, name);
        return;
    }
    case CON_GET_NAME:
        if (!accounts_ready) {
            write_to_buffer(d, "Account service is unavailable. Please try again later.\n\r", 0);
            close_socket(d);
            return;
        }
        if (str_cmp(argument, "@recover")) {
            if (!account_mail_available()) {
                write_to_buffer(d, "Account recovery is currently unavailable. Name: ", 0);
                return;
            }
            d->connected = CON_RECOVERY_EMAIL;
            write_to_buffer(d, "Account email: ", 0);
            return;
        }
        if (str_cmp(argument, "@signup")) {
            if (!account_mail_available()) {
                write_to_buffer(d, "Account registration is currently unavailable. Name: ", 0);
                return;
            }
            d->connected = CON_REGISTER_EMAIL;
            write_to_buffer(d, "Registration email: ", 0);
            return;
        }
        if (str_cmp(argument, "@account")) {
            d->connected = CON_ACCOUNT_EMAIL;
            write_to_buffer(d, "Account email: ", 0);
            return;
        }
        if (!strncmp(argument, "@mhs-restore:", 13)) {
            const char *token = argument + 13;
            if (handoff_restore(d, token)) {
                char marker[80];
                d->connected = CON_READ_MOTD;
                nanny(d, "");
                snprintf(marker, sizeof(marker), "\n\r@MHS-RESTORED:%s\n\r", token);
                write_to_buffer(d, marker, 0);
            } else {
                write_to_buffer(d, "Unable to restore your session. Name: ", 0);
            }
            return;
        }
        if (argument[0] == '\0') {
            close_socket(d);
            return;
        }

        const ACCOUNT *owner = account_find_owner(&accounts, argument);
        if ((owner && strcmp(owner->id, d->account_id) != 0) || (d->account_id[0] && !owner && !d->account_creation)) {
            write_to_buffer(d, "Please use the owning account to select that character.\n\rName: ", 0);
            return;
        }
        if (d->account_id[0]) {
            const ACCOUNT *account = account_find_id(&accounts, d->account_id);
            if (!account || !account->verified) {
                show_account_menu(d);
                return;
            }
        }
        argument[0] = UPPER(argument[0]);
        if (!check_parse_name(argument)) {
            if (d->account_creation) {
                d->connected = CON_CREATE_NAME;
            }
            write_to_buffer(d, "Illegal name, try another.\n\rName: ", 0);
            return;
        }

        fOld = load_char_obj(d, argument);
        if (d->account_id[0] && !fOld && !d->account_creation) {
            free_char(d->character);
            d->character = NULL;
            write_to_buffer(d, "That character file is unavailable.\n\r", 0);
            show_account_menu(d);
            return;
        }

        if (d->account_creation && fOld) {
            discard_loaded_character(d->character);
            d->character = NULL;
            d->connected = CON_CREATE_NAME;
            write_to_buffer(d, "That name is unavailable. Choose another: ", 0);
            return;
        }
        if (!check_mob_name(argument, fOld) && !fOld) {
            if (d->account_creation) {
                free_char(d->character);
                d->character = NULL;
                d->connected = CON_CREATE_NAME;
            }
            write_to_buffer(d, "Illegal name, try another.\n\rName: ", 0);
            return;
        }

        ch = d->character;

        if (IS_SET(ch->act, PLR_DENY) && (ch->version > 32 || IS_IMMORTAL(ch))) {
            sprintf(log_buf, "Denying access to %s@%s.", argument, d->host);
            log_info(log_buf);
            write_to_buffer(d, "You are denied access.\n\r", 0);
            close_socket(d);
            return;
        }
        //COREY BAN CHEKC GOES HERE
        if (check_ban(d->host, BAN_PERMIT) && !IS_SET(ch->act, PLR_PERMIT)) {
            sprintf(log_buf, "Permit ban, denied %s@%s.", argument, d->host);
            log_info(log_buf);
            write_to_buffer(d, "Your site has been banned from this Sled.\n\r", 0);
            close_socket(d);
            return;
        }

        if (check_reconnect(d, argument, false)) {
            fOld = true;
        } else {
#ifdef OLC_VERSION
            if (!IS_SET(ch->act, PLR_FREEZE) && !ch->pcdata->recreate_required && !IS_IMMORTAL(ch))
#else /*game version*/
            if (wizlock && !IS_IMMORTAL(ch))
#endif
            {
                write_to_buffer(d, "The game is wizlocked.\n\r", 0);
                close_socket(d);
                return;
            }
        }

        if (fOld) {
            /* Old player */

            /* not sure if you want them left in or not, Rusty */

            if (ch->pcdata->hostmask[0] != '\0')
                ch->desc->host = str_dup(ch->pcdata->hostmask);
            if (d->account_id[0]) {
                goto authenticated_character;
            }
            write_to_buffer(d, "Password: ", 0);
            write_to_buffer(d, echo_off_str, 0);
            d->connected = CON_GET_OLD_PASSWORD;
            return;
        } else {
            /* New player */
            if (newlock) {
                write_to_buffer(d, "The game is newlocked.\n\r", 0);
                close_socket(d);
                return;
            }

            if (check_ban(d->host, BAN_NEWBIES)) {
                write_to_buffer(d, "New players are not allowed from your site.\n\r", 0);
                close_socket(d);
                return;
            }

            write_to_buffer(d,
                            "Note that some names are unacceptable.  We are "
                            "fairly lenient on names\n\r",
                            0);
            write_to_buffer(d,
                            "but nevertheless, some people manage to think of "
                            "things that even the\n\r",
                            0);
            write_to_buffer(d,
                            "hardy MHS Imm staff cannot stomach.  You'll be "
                            "made to delete if you\n\r",
                            0);
            write_to_buffer(d,
                            "manage to come up with something that falls into "
                            "that category.\n\r",
                            0);
            sprintf(buf, "Are you sure that %s is reasonable? (Y/N) ", argument);
            write_to_buffer(d, buf, 0);
            d->connected = CON_CONFIRM_NEW_NAME;
            return;
        }
        break;

    case CON_GET_OLD_PASSWORD:
#if defined(unix)
        write_to_buffer(d, "\n\r", 2);
#endif

        if (strcmp(crypt(argument, ch->pcdata->pwd), ch->pcdata->pwd)) {
            write_to_buffer(d, "Wrong password.\n\r", 0);

            if (d->character->pet) {
                CHAR_DATA *pet = d->character->pet;

                char_to_room(pet, get_room_index(ROOM_VNUM_LIMBO));
                stop_follower(pet);
                extract_char(pet, true);
            }
            close_socket(d);
            return;
        }

        write_to_buffer(d, echo_on_str, 0);

    authenticated_character:
        if (check_playing(d, ch->name))
            return;

        if (check_reconnect(d, ch->name, true))
            return;

        sprintf(log_buf, "%s@%s has connected.", ch->name, d->host);
        log_info(log_buf);
        wiznet(log_buf,
               NULL,
               NULL,
               WIZ_SITES,
               0,
               get_trust(ch));

        if (!ch->pcdata->recreate_required && ch->kit == kit_lookup("buffy")) {
            for (i = 0; i < 5; i++)
                if (kit_table[ch->kit].skills[i] == NULL)
                    break;
                else
                    group_remove(ch, kit_table[ch->kit].skills[i]);

            sprintf(log_buf, "Taking buffy kit from %s and giving them 100 pracs .", ch->name);
            log_info(log_buf);

            ch->kit = 0;
            ch->practice += 100;
        }

        /*remove shapeshifterkit*/
        if (!ch->pcdata->recreate_required && ch->kit == kit_lookup("shapeshifter")) {
            ch->practice += 100;
            ch->kit = 0;
        }

        /*BEGIN THE REMOVAL OF RESEARCH SKILL*/
        if (!ch->pcdata->recreate_required && ch->pcdata->learned[skill_lookup("research")] > 1) {
            ch->pcdata->learned[skill_lookup("research")] = 0;
            ch->practice += 10;
        }
        if (!ch->pcdata->recreate_required && ch->pcdata->learned[skill_lookup("research")] == 1) {
            ch->pcdata->learned[skill_lookup("research")] = 0;
        }

        /* COREY put the kaethan check here*/
        if (!ch->pcdata->recreate_required && !IS_SET(ch->mhs, MHS_KAETH_CLEAN) &&
            !IS_IMMORTAL(ch)) { /*BEGIN KAETH CHECK*/
            /* Remove all EQ Worn just for good measure */
            remove_all_objs(ch, true);

            /* Remove all ITEM_IMM_LOAD and empty out the container
  if its a container */

            /*having it loop thru a few more times to get containers within containers*/
            for (obj = ch->carrying; obj != NULL; obj = obj_next) {
                obj_next = obj->next_content;

                if (obj->item_type == ITEM_CONTAINER) {
                    for (obj2 = obj->contains; obj2 != NULL; obj2 = obj_next2) {
                        obj_next2 = obj2->next_content;

                        /*putting this in*/
                        if (obj2->pIndexData->vnum == 12046 || obj2->pIndexData->vnum == 12047 ||
                            obj2->pIndexData->vnum == 12048 || obj2->pIndexData->vnum == 12049 ||
                            obj2->pIndexData->vnum == 12050 || obj2->pIndexData->vnum == 12051 ||
                            obj2->pIndexData->vnum == 12055 || obj2->pIndexData->vnum == 12056 ||
                            obj2->pIndexData->vnum == 12057 || obj2->pIndexData->vnum == 12058

                        ) {
                            log_buf[0] = '\0';
                            sprintf(log_buf, "Taking %d from %s .", obj2->pIndexData->vnum, ch->name);
                            log_info(log_buf);
                            extract_obj(obj2);
                        }
                    }
                }
            }

            for (obj = ch->carrying; obj != NULL; obj = obj_next) {
                obj_next = obj->next_content;
                if (obj->pIndexData->vnum == 12046 || obj->pIndexData->vnum == 12047 ||
                    obj->pIndexData->vnum == 12048 || obj->pIndexData->vnum == 12049 ||
                    obj->pIndexData->vnum == 12050 || obj->pIndexData->vnum == 12051 ||
                    obj->pIndexData->vnum == 12055 || obj->pIndexData->vnum == 12056 ||
                    obj->pIndexData->vnum == 12057 || obj->pIndexData->vnum == 12058

                ) {
                    log_buf[0] = '\0';
                    sprintf(log_buf, "Taking %d from %s and giving them two shards.", obj->pIndexData->vnum, ch->name);
                    log_info(log_buf);
                    extract_obj(obj);
                    obj_to_char(create_object(get_obj_index(OBJ_VNUM_SHARD), 0, false), ch);
                    obj_to_char(create_object(get_obj_index(OBJ_VNUM_SHARD), 0, false), ch);
                }
            }

            SET_BIT(ch->mhs, MHS_KAETH_CLEAN);
        } /*end of KAETH CHECK */
        /* Poquah temp remove come back to this later */

        if (is_clan(ch) && !IS_IMMORTAL(ch)) {
            ch->pcdata->start_time = 3;
        }

        if (IS_SET(ch->act, PLR_RECLASS)) {
            d->reclass_creation = true;
            ch->gen_data = new_gen_data();
            ch->gen_data->bonus_points = 50;

            write_to_buffer(d, "Beginning reclass.\n\r", 0);
            d->connected = CON_DEFAULT_CHOICE;
            creation_message(d, true);
            break;
        }

        if (IS_IMMORTAL(ch)) {
            do_help(ch, "imotd");
            d->connected = CON_READ_IMOTD;
        } else {
            do_help(ch, "motd");
            d->connected = CON_READ_MOTD;
        }
        break;

        /* RT code for breaking link */

    case CON_BREAK_CONNECT:
        switch (*argument) {
        case 'y':
        case 'Y':
        default:
            for (d_old = descriptor_list; d_old != NULL; d_old = d_next) {
                d_next = d_old->next;
                if (d_old == d || d_old->character == NULL)
                    continue;

                if (!str_cmp(ch->name, d_old->original ? d_old->original->name : d_old->character->name))
                    continue;

                close_socket(d_old);
            }
            if (check_reconnect(d, ch->name, true))
                return;
            write_to_buffer(d, "Reconnect attempt failed.\n\rName: ", 0);
            if (d->character != NULL) {
                free_char(d->character);
                d->character = NULL;
            }
            d->connected = CON_GET_NAME;
            break;
        }
        break;

    case CON_CONFIRM_NEW_NAME:
        switch (*argument) {
        case 'y':
        case 'Y':
            if (d->account_creation) {
                if (!initialize_account_character(ch)) {
                    write_to_buffer(d, "Unable to start creation. Please try again.\n\r", 0);
                    free_char(d->character);
                    d->character = NULL;
                    d->account_creation = false;
                    show_account_menu(d);
                    return;
                }
                d->connected = CON_GET_SURNAME;
                creation_message(d, true);
                return;
            }
            sprintf(buf, "Please choose a password: %s", echo_off_str);
            write_to_buffer(d, buf, 0);
            d->connected = CON_GET_NEW_PASSWORD;
            break;

        case 'n':
        case 'N':
            write_to_buffer(d, "Ok, what IS it, then? ", 0);
            free_char(d->character);
            d->character = NULL;
            d->connected = d->account_creation ? CON_CREATE_NAME : CON_GET_NAME;
            break;

        default:
            write_to_buffer(d, "Please type Yes or No? ", 0);
            break;
        }
        break;

    case CON_GET_NEW_PASSWORD:
        write_to_buffer(d, "\n\r", 2);

        if (strlen(argument) < 5) {
            write_to_buffer(d, "Password must be at least five characters long.\n\rPassword: ", 0);
            return;
        }

        pwdnew = crypt(argument, ch->name);
        for (p = pwdnew; *p != '\0'; p++) {
            if (*p == '~') {
                write_to_buffer(d, "New password not acceptable, try again.\n\rPassword: ", 0);
                return;
            }
        }

        str_free(ch->pcdata->pwd);
        ch->pcdata->pwd = str_dup(pwdnew);
        write_to_buffer(d, "Please retype password: ", 0);
        d->connected = CON_CONFIRM_NEW_PASSWORD;
        break;

    case CON_CONFIRM_NEW_PASSWORD:
        write_to_buffer(d, "\n\r", 2);

        if (strcmp(crypt(argument, ch->pcdata->pwd), ch->pcdata->pwd)) {
            write_to_buffer(d, "Passwords don't match.\n\rRetype password: ", 0);
            d->connected = CON_GET_NEW_PASSWORD;
            return;
        }

        ch->gen_data = new_gen_data(); // Do this once here
        ch->gen_data->bonus_points = 50;

        write_to_buffer(d, echo_on_str, 0);
        d->connected = CON_GET_SURNAME;
        creation_message(d, true);
        break;

    case CON_READ_IMOTD:
        write_to_buffer(d, "\n\r", 2);
        do_help(ch, "motd");
        d->connected = CON_READ_MOTD;
        break;

    case CON_READ_MOTD:
        if (d->account_creation) {
            if (!commit_account_character(d)) {
                write_to_buffer(d, "Unable to save your new character. Please try again later.\n\r", 0);
                close_socket(d);
                return;
            }
            d->account_creation = false;
        }
        if (ch->pcdata == NULL || ch->pcdata->pwd[0] == '\0') {
            write_to_buffer(d, "Warning! Null password!\n\r", 0);
            write_to_buffer(d, "Please report old password with bug.\n\r", 0);
            write_to_buffer(d, "Type 'password null <new password>' to fix.\n\r", 0);
        }

        write_to_buffer(d, "\n\rWelcome to MooseHead Sled.  Please do not feed the mobiles.\n\r", 0);
        if (d->account_id[0]) {
            write_to_buffer(d, "Type 'camp' to return to your account's character menu.\n\r", 0);
        }
        ch->next = char_list;
        char_list = ch;
        d->connected = CON_PLAYING;
        reset_char(ch);
        ch->pcdata->clan_info = find_char_clan(ch->name);
        if (is_clan(ch) && !IS_IMMORTAL(ch)) {
            ch->pcdata->start_time = 3;
            if (ch->pcdata->clan_info && ch->pcdata->clan_info->clan->type == CLAN_TYPE_FAITH &&
                ch->pcdata->deity != ch->pcdata->clan_info->clan->enemy) {
                ch->pcdata->deity = ch->pcdata->clan_info->clan->enemy;
                ch->pcdata->deity_timer = 0;
                sprintf(buf,
                        "To follow your clan's declared faith, you are now a "
                        "follower of %s.\n\r",
                        deity_table[ch->pcdata->deity].pname);
                send_to_char(buf, ch);
            }
            set_clan_skills(ch);
        }

        if (ch->pcdata->last_level == 0)
            ch->pcdata->last_level = 1; /* Fixes symbol bugs */
        if (ch->level == 0) {

            ch->level = 1;
            birthsign_refresh_resources(ch);
            ch->train += 3;
            ch->practice = 5;

            ch->hit = ch->max_hit;
            ch->mana = ch->max_mana;
            ch->move = ch->max_move;
            ch->exp = exp_per_level(ch, ch->pcdata->points);
            set_title(ch, "the confused");

            ch->gold = number_range(20, 40);
            ch->silver = number_range(300, 600);
            sprintf(buf, "SMURF: %s outfit", ch->name);
            log_info(buf);
            do_outfit(ch, "");
            sprintf(buf, "SMURF: %s after outfit", ch->name);
            log_info(buf);
            obj_to_char(create_object(get_obj_index(OBJ_VNUM_MAP), 0, false), ch);
            obj_to_char(create_object(get_obj_index(OBJ_VNUM_MAP_BOINGA), 0, false), ch);

#ifdef OLC_VERSION
            char_to_room(ch, get_room_index(ROOM_VNUM_DEAD));
#else /*game version*/
            char_to_room(ch, get_room_index(ROOM_VNUM_SCHOOL));
#endif

            send_to_char("\n\r", ch);
            do_help(ch, "NEWBIE INFO");
            send_to_char("\n\r", ch);
        } else if (ch->in_room != NULL) {
            char_to_room(ch, ch->in_room);
        } else if (IS_IMMORTAL(ch)) {
            char_to_room(ch, get_room_index(ROOM_VNUM_CHAT));
        } else {
            char_to_room(ch, get_room_index(ROOM_VNUM_TEMPLE));
        }
        if (ch->in_room->vnum < 0 && ch->pcdata->clan_info && !ch->pcdata->clan_info->clan->default_clan &&
            (ch->pcdata->clan_info->clan->vnum_min < abs(ch->in_room->vnum) ||
             ch->pcdata->clan_info->clan->vnum_max >
                 abs(ch->in_room->vnum))) { /* Send them elsewhere, this is not their hall */
            char_from_room(ch);
            if (!ch->pcdata->clan_info->clan->hall || !ch->pcdata->clan_info->clan->hall->to_place)
                char_to_room(ch, get_room_index(ROOM_VNUM_MATOOK));
            else
                char_to_room(ch, (ROOM_INDEX_DATA *)ch->pcdata->clan_info->clan->hall->to_place);
        }

        act("$n has entered the game.",
            ch,
            NULL,
            NULL,
            TO_ROOM,
            false);

        do_look(ch, "auto");

        wiznet("$N has left real life behind.",
               ch,
               NULL,
               WIZ_LOGINS,
               WIZ_SITES,
               get_trust(ch));
        if ((!IS_IMMORTAL(ch) || (ch->incog_level == 0 && ch->invis_level == 0)) && ch->desc != NULL) {
            pnet("$N has entered Boinga.",
                 ch,
                 NULL,
                 PNET_LOGINS,
                 0,
                 IS_IMMORTAL(ch) ? get_trust(ch) : 1);
        }
        do_version_up(ch);

        /* All Highlanders(with certain kills) feel a Highlander enter */
        if (IS_SET(ch->mhs, MHS_HIGHLANDER)) {
            sprintf(buf, "You feel the presence of a Highlander entering Boinga.\n\r");

            for (d = descriptor_list; d != NULL; d = d->next) {
                CHAR_DATA *victm;

                victm = d->original ? d->original : d->character;

                if (d->connected == CON_PLAYING && d->character != ch && IS_SET(victm->mhs, MHS_HIGHLANDER) &&
                    (victm->pcdata->highlander_data[ALL_KILLS] >= 6))
                    send_to_char(buf, victm);
            }
        }

        count_clanners();

        ch->logon = current_time;

        if (ch->pet != NULL) {
            char_to_room(ch->pet, ch->in_room);
            act("$n has entered the game.",
                ch->pet,
                NULL,
                NULL,
                TO_ROOM,
                false);
        }
        if (!commit_reclass_creation(d)) {
            send_to_char("Unable to save your completed reclass. Reconnect to try again.\n\r", ch);
            d->connected = CON_READ_MOTD;
            extract_char(ch, true);
            close_socket(d);
            return;
        }

#ifdef GAME_VERSION
        do_unread(ch, "");
        do_count(ch, "");
#endif
        if (!IS_NPC(ch) && ch->pcdata->start_time > 0) {
            sprintf(buf, "\n\r{WYou may not attack other players for %d ticks.{x\n\r", ch->pcdata->start_time);
            send_to_char(buf, ch);
        }
        if (ch->pcdata->recreate_required) {
            send_to_char("Your character predates the current creation system. "
                         "Please recreate your character; your experience and belongings will be preserved.\n\r",
                         ch);
            if (recreate_begin(ch)) {
                return;
            }
            send_to_char("Recreation cannot start yet. Spend any available debit levels, make room in your vault, "
                         "and leave combat or active groups first.\n\r",
                         ch);
        }

        mercenary_restore(ch);
        break;
    }

    return;
}

bool check_parse_surname(char *name) {
    int clan;

    /*
     * Reserved words.
     */
    if (is_name(name, "all auto immortal self someone something the you "
                      "outcast loner on off"))
        return false;

    /* check clans */
    for (clan = 0; clan < MAX_CLAN; clan++) {
        if (LOWER(name[0]) == LOWER(clan_table[clan].name[0]) && str_cmp(name, clan_table[clan].name))
            return false;
    }

    if (!str_cmp(capitalize(name), "Rusty") && (str_prefix("rusty", name) || str_suffix("rusty", name)))
        return false;

    /*
     * Length restrictions.
     */

    if (strlen(name) < 2)
        return false;

    if (strlen(name) > 12)
        return false;

    /*
     * Alphanumerics only.
     * Lock out IllIll twits.
     */
    {
        char *pc;
        bool fIll, adjcaps = false, cleancaps = false;
        int total_caps = 0;

        fIll = true;
        for (pc = name; *pc != '\0'; pc++) {
            if (!isalpha(*pc) && *pc != 0x27)
                return false;

            if (isupper(*pc)) /* ugly anti-caps hack */
            {
                if (adjcaps)
                    cleancaps = true;
                total_caps++;
                adjcaps = true;
            } else
                adjcaps = false;

            if (LOWER(*pc) != 'i' && LOWER(*pc) != 'l')
                fIll = false;
        }
        if (fIll)
            return false;

        if (cleancaps || (total_caps > (strlen(name)) / 2 && strlen(name) < 3))
            return false;
    }

    return true;
}

/*
 * Parse a name for acceptability.
 */
bool check_parse_name(char *name) {
    int clan, count;
    DESCRIPTOR_DATA *d, *dnext;

    /*
     * Reserved words.
     */
    if (is_name(name, "all auto immortal self someone something the you "
                      "outcast loner on off"))
        return false;

    /*
     * check names of people playing. Yes, this is necessary for multiple
     * newbies with the same name
     */
    if (descriptor_list) {
        count = 0;
        for (d = descriptor_list; d != NULL; d = dnext) {
            dnext = d->next;
            if (!d->recreate_original && d->connected != CON_PLAYING && d->character && d->character->name &&
                d->character->name[0] && str_cmp(d->character->name, name)) {
                count++;
                close_socket(d);
            }
        }
        if (count) {
            sprintf(log_buf, "Double newbie alert (%s)", name);
            wiznet(log_buf,
                   NULL,
                   NULL,
                   WIZ_LOGINS,
                   0,
                   0);

            return false;
        }
    }

    if (str_cmp(capitalize(name), "Matook"))
        return true;

    /* check clans */
    for (clan = 0; clan < MAX_CLAN; clan++) {
        if (LOWER(name[0]) == LOWER(clan_table[clan].name[0]) && str_cmp(name, clan_table[clan].name))
            return false;
    }

    if (!str_cmp(capitalize(name), "Rusty") && (str_prefix("rusty", name) || str_suffix("rusty", name)))
        return false;

    /*
     * Length restrictions.
     */

    if (strlen(name) < 2)
        return false;

    if (strlen(name) > 12)
        return false;

    /*
     * Alphanumerics only.
     * Lock out IllIll twits.
     */
    {
        char *pc;
        bool fIll, adjcaps = false, cleancaps = false;
        int total_caps = 0;

        fIll = true;
        for (pc = name; *pc != '\0'; pc++) {
            if (!isalpha(*pc))
                return false;

            if (isupper(*pc)) /* ugly anti-caps hack */
            {
                if (adjcaps)
                    cleancaps = true;
                total_caps++;
                adjcaps = true;
            } else
                adjcaps = false;

            if (LOWER(*pc) != 'i' && LOWER(*pc) != 'l')
                fIll = false;
        }
        if (fIll)
            return false;

        if (cleancaps || (total_caps > (strlen(name)) / 2 && strlen(name) < 3))
            return false;
    }

    return true;
}

/* in comm.c.. after check_parse_name */

bool check_mob_name(char *name, bool old_char) {
    extern MOB_INDEX_DATA *mob_index_hash[MAX_KEY_HASH];
    MOB_INDEX_DATA *pMobIndex;
    int iHash;

    for (iHash = 0; iHash < MAX_KEY_HASH; iHash++) {
        for (pMobIndex = mob_index_hash[iHash]; pMobIndex != NULL; pMobIndex = pMobIndex->next) {
            if (is_name(name, pMobIndex->player_name)) {
                if (old_char) {
                    char buf[MAX_STRING_LENGTH];

                    sprintf(buf, "Warning:  name conflict for name '%s'", name);
                    log_info(buf);
                }
                return false;
            }
        }
    }

    return true;
}

/*
 * Look for link-dead player to reconnect.
 */
bool check_reconnect(DESCRIPTOR_DATA *d, char *name, bool fConn) {
    CHAR_DATA *ch;
    bool found = false;

    for (ch = char_list; ch != NULL; ch = ch->next) {
        if (!IS_NPC(ch) && (!fConn || ch->desc == NULL) && str_cmp(d->character->name, ch->name)) {
            if (fConn == false) {
                str_free(d->character->pcdata->pwd);
                d->character->pcdata->pwd = str_dup(ch->pcdata->pwd);
            } else {
                if (d->character->pet) {
                    CHAR_DATA *pet = d->character->pet;

                    char_to_room(pet, get_room_index(ROOM_VNUM_LIMBO));
                    stop_follower(pet);
                    extract_char(pet, true);
                }
                free_char(d->character);
                d->character = ch;
                ch->desc = d;
                ch->timer = 0;
                ch->pcdata->interp_fun = NULL;
                for (ch = char_list; ch != NULL; ch = ch->next) {
                    if (ch == d->character) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    sprintf(log_buf, "%s not found in char_list on reconnect", d->character->name);
                    log_info(log_buf);
                    d->character->next = char_list;
                    char_list = d->character;
                }
                send_to_char("Reconnecting. Type replay to see missed tells.\n\r", ch);
                act("$n has reconnected.",
                    ch,
                    NULL,
                    NULL,
                    TO_ROOM,
                    false);
                sprintf(log_buf, "%s@%s reconnected.", ch->name, d->host);
                log_info(log_buf);
                wiznet("$N groks the fullness of $S link.",
                       ch,
                       NULL,
                       WIZ_LINKS,
                       0,
                       get_trust(ch));
                if (!IS_IMMORTAL(ch))
                    pnet("$N groks the fullness of $S link.",
                         ch,
                         NULL,
                         PNET_LINKS,
                         0,
                         1);
                d->connected = CON_PLAYING;
            }
            return true;
        }
    }

    return false;
}

/*
 * Check if already playing.
 */
bool check_playing(DESCRIPTOR_DATA *d, char *name) {
    DESCRIPTOR_DATA *dold;

    for (dold = descriptor_list; dold; dold = dold->next) {
        if (dold != d && dold->character != NULL && dold->connected != CON_GET_NAME &&
            dold->connected != CON_GET_OLD_PASSWORD &&
            str_cmp(name, dold->original ? dold->original->name : dold->character->name)) {
            if (dold->recreate_original) {
                write_to_buffer(d, "That character is currently being recreated. Please try again later.\n\r", 0);
                close_socket(d);
                return true;
            }
            write_to_buffer(d, "That character is already playing.\n\r", 0);
            strcpy(d->incomm, "\n");
            for (dold = descriptor_list; dold != NULL; dold = d_next) {
                d_next = dold->next;
                if (dold == d || dold->character == NULL)
                    continue;

                if (!str_cmp(d->character->name, dold->original ? dold->original->name : dold->character->name))
                    continue;

                close_socket(dold);
            }
            if (check_reconnect(d, d->character->name, true))
                return true;

            d->connected = CON_PLAYING;
            return true;
        }
    }

    return false;
}

void stop_idling(CHAR_DATA *ch) {
    if (ch == NULL || ch->desc == NULL || ch->desc->connected != CON_PLAYING || ch->was_in_room == NULL ||
        ch->in_room != get_room_index(ROOM_VNUM_LIMBO))
        return;

    ch->timer = 0;
    char_from_room(ch);
    char_to_room(ch, ch->was_in_room);
    if (is_mounted(ch)) {
        char_from_room(ch->riding);
        char_to_room(ch->riding, ch->was_in_room);
    }
    ch->was_in_room = NULL;
    act("$n has returned from the void.",
        ch,
        NULL,
        NULL,
        TO_ROOM,
        false);
    return;
}

int calc_stat_cost(CHAR_DATA *ch, int attr_type) {

    /*    *** new code
      go to the race table and compare stats to current stats
      the difference between the two cost is the cost to increase
      that stat , add one since cost is
	always one more than the difference. example:
	str is currently 10, original is 10. difference is 0
	cost is 1 to increase str to 11 .  another mod for
	primary and secondary attrs -3 and -2 respectively
*/

    int cost;
    cost = ch->perm_stat[attr_type] - pc_race_table[ch->race].stats[attr_type];
    cost += 1; /*  mod because of difference */

    /*  check to see if this attr type is a primary or secondary stat
      always check based on old class , since bonus is based on old class */
    if (class_table[ch->pcdata->old_class].attr_prime == attr_type) {
        /*  it is the primary stat, decrease cost by 3 */
        cost -= 3;
    }
    if (class_table[ch->pcdata->old_class].attr_second == attr_type) {
        /*  it is a secondary stat, decrease cost by 2 */
        cost -= 2;
    }

    return cost;
}

/*
 * Write something to a given room
 * Hybred between stc and act, only works if awake
 */
void send_to_room(const char *txt, ROOM_INDEX_DATA *room) {
    CHAR_DATA *ch;

    for (ch = room->people; ch != NULL; ch = ch->next_in_room) {
        if (!IS_AWAKE(ch))
            continue;

        send_to_char(txt, ch);
    }

    return;
}

/*
 * Write to one char.
 */
void send_to_char(const char *txt, CHAR_DATA *ch) {

    if ((txt != NULL) && (ch->desc != NULL))
        write_to_buffer(ch->desc, txt, strlen(txt));
    return;
}

/*
 * Send a page to one char.
 */
void page_to_char(const char *txt, CHAR_DATA *ch) {
    if ((txt == NULL) || (ch->desc == NULL))
        return;

    if (ch->lines == 0) {
        send_to_char(txt, ch);
        return;
    }

    if (ch->desc->showstr_head && (strlen(txt) + strlen(ch->desc->showstr_head) + 1) < 32000) {
        char *temp = GC_MALLOC(strlen(txt) + strlen(ch->desc->showstr_head) + 1);
        strcpy(temp, ch->desc->showstr_head);
        strcat(temp, txt);
        ch->desc->showstr_point = temp + (ch->desc->showstr_point - ch->desc->showstr_head);
        GC_FREE(ch->desc->showstr_head);
        ch->desc->showstr_head = temp;
    } else {
        if (ch->desc->showstr_head)
            GC_FREE(ch->desc->showstr_head);
        ch->desc->showstr_head = GC_MALLOC(strlen(txt) + 1);
        strcpy(ch->desc->showstr_head, txt);
        ch->desc->showstr_point = ch->desc->showstr_head;
        show_string(ch->desc, "");
    }
    return;
}

/* string pager */
void show_string(struct descriptor_data *d, char *input) {
    char buffer[4 * MAX_STRING_LENGTH];
    char buf[MAX_INPUT_LENGTH];
    char *scan = buffer;
    char *chk;
    int lines = 0, toggle = 1;
    int show_lines = d->character ? d->character->lines : 0;
    bool full = false;

    one_argument(input, buf);
    if (buf[0] != '\0') {
        if (d->showstr_head) {
            GC_FREE(d->showstr_head);
            d->showstr_head = NULL;
        }
        d->showstr_point = NULL;
        return;
    }

    for (;;) {
        if (scan == buffer + sizeof(buffer) - 1) {
            full = true;
            break;
        }
        char c = *d->showstr_point;
        if ((c == '\n' || c == '\r') && (toggle = -toggle) < 0) {
            lines++;
        } else if (!c || (show_lines > 0 && lines >= show_lines)) {
            break;
        }
        *scan++ = c;
        d->showstr_point++;
    }

    if (full) {
        /* Keep color codes and UTF-8 characters together across pages. */
        size_t rewind = 0;
        while (scan > buffer && rewind < 3 && ((unsigned char)*d->showstr_point & 0xc0) == 0x80) {
            scan--;
            d->showstr_point--;
            rewind++;
        }
        if (((unsigned char)*d->showstr_point & 0xc0) == 0x80) {
            scan += rewind;
            d->showstr_point += rewind;
        }
        if (scan > buffer && scan[-1] == '{' && *d->showstr_point) {
            scan--;
            d->showstr_point--;
        }
    }
    *scan = '\0';

    chk = d->showstr_point;
    if (!full) {
        while (isspace((unsigned char)*chk)) {
            chk++;
        }
    }
    if (!*chk) {
        if (d->showstr_head) {
            GC_FREE(d->showstr_head);
            d->showstr_head = NULL;
        }
        d->showstr_point = NULL;
    }

    /* This can close and recycle d if its output buffer is full. */
    write_to_buffer(d, buffer, (int)(scan - buffer));
}

/* quick sex fixer */
void fix_sex(CHAR_DATA *ch) {
    if (ch->sex < 0 || ch->sex > 2)
        ch->sex = IS_NPC(ch) ? 0 : ch->pcdata->true_sex;
}

void act(const char *format, CHAR_DATA *ch, const void *arg1, const void *arg2, int type, bool ooc) {
    /* to be compatible with older code */
    act_new(format,
            ch,
            arg1,
            arg2,
            type,
            POS_RESTING,
            ooc);
}

void act_new(const char *format, CHAR_DATA *ch, const void *arg1, const void *arg2, int type, int min_pos, bool ooc) {
    static char *const he_she[] = {"it", "he", "she"};
    static char *const him_her[] = {"it", "him", "her"};
    static char *const his_her[] = {"its", "his", "her"};

    char buf[2 * MAX_STRING_LENGTH];
    char fname[MAX_INPUT_LENGTH];
    CHAR_DATA *to;
    CHAR_DATA *vch = (CHAR_DATA *)arg2;
    OBJ_DATA *obj1 = (OBJ_DATA *)arg1;
    OBJ_DATA *obj2 = (OBJ_DATA *)arg2;
    const char *str;
    const char *i = '\0';
    char *point;

    /*
     * Discard null and zero-length messages.
     */
    if (format == NULL || format[0] == '\0')
        return;

    /* discard null rooms and chars */
    if (ch == NULL || ch->in_room == NULL)
        return;

    to = ch->in_room->people;
    if (type == TO_VICT) {
        if (vch == NULL) {
            bug("Act: null vch with TO_VICT.", 0);
            return;
        }

        if (vch->in_room == NULL)
            return;

        to = vch->in_room->people;
    }

    for (; to != NULL; to = to->next_in_room) {
        if ((to->desc == NULL) || (to->position < min_pos))
            continue;

        if ((type == TO_CHAR) && to != ch)
            continue;
        if (type == TO_VICT && (to != vch || to == ch))
            continue;
        if (type == TO_ROOM && to == ch)
            continue;
        if (type == TO_NOTVICT && (to == ch || to == vch))
            continue;

        point = buf;
        str = format;
        while (*str != '\0') {
            if (*str != '$') {
                *point++ = *str++;
                continue;
            }
            ++str;

            if (arg2 == NULL && *str >= 'A' && *str <= 'Z') {
                bug("Act: missing arg2 for code %d.", *str);
                i = " <@@@> ";
            } else {
                switch (*str) {
                default:
                    bug("Act: bad code %d.", *str);
                    i = " <@@@> ";
                    break;
                /* Thx alex for 't' idea */
                case 't':
                    if (arg1)
                        i = (char *)arg1;
                    break;
                case 'T':
                    if (arg2)
                        i = (char *)arg2;
                    break;
                case 'l':
                case 'n':
                    if (ch) {
                        if (IS_SET(ch->mhs, MHS_GLADIATOR) && gladiator_info.blind == true) {
                            i = (!IS_NPC(to) && IS_SET(to->act, PLR_HOLYLIGHT)) ? PERS(ch, to, ooc) : ch->long_descr;
                        } else {
                            i = PERS(ch, to, ooc);
                        }
                    }
                    break;
                case 'L':
                case 'N':
                    if (vch) {
                        if (IS_SET(vch->mhs, MHS_GLADIATOR) && gladiator_info.blind == true) {
                            i = (!IS_NPC(to) && IS_SET(to->act, PLR_HOLYLIGHT)) ? PERS(vch, to, ooc) : vch->long_descr;
                        } else {
                            i = PERS(vch, to, ooc);
                        }
                    }
                    break;
                case 'e':
                    if (ch)
                        i = he_she[URANGE(0, ch->sex, 2)];
                    break;
                case 'E':
                    if (vch)
                        i = he_she[URANGE(0, vch->sex, 2)];
                    break;
                case 'm':
                    if (ch)
                        i = him_her[URANGE(0, ch->sex, 2)];
                    break;
                case 'M':
                    if (vch)
                        i = him_her[URANGE(0, vch->sex, 2)];
                    break;
                case 's':
                    if (ch)
                        i = his_her[URANGE(0, ch->sex, 2)];
                    break;
                case 'S':
                    if (vch)
                        i = his_her[URANGE(0, vch->sex, 2)];
                    break;

                case 'r':
                    if (arg2)
                        i = (char *)arg2;
                    break;

                case 'p':
                    if (obj1)
                        i = can_see_obj(to, obj1) ? obj1->short_descr : "something";
                    break;

                case 'P':
                    if (obj2)
                        i = can_see_obj(to, obj2) ? obj2->short_descr : "something";
                    break;

                case 'd':
                    if (arg2 == NULL || ((char *)arg2)[0] == '\0') {
                        i = "door";
                    } else {
                        one_argument((char *)arg2, fname);
                        i = fname;
                    }
                    break;
                }
            }

            ++str;
            while ((*point = *i) != '\0')
                ++point, ++i;
        }

        *point++ = '\n';
        *point++ = '\r';
        *point = '\0';
        buf[0] = UPPER(buf[0]);
        write_to_buffer(to->desc, buf, point - buf);
    }

    return;
}

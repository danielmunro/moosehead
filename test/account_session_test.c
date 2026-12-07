#include <fcntl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../src/account.h"
#include "../src/account_auth.h"
#include "../src/area.h"
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/editor.h"
#include "../src/recycle.h"
#include "../src/room.h"

static bool session_list_contains(const DESCRIPTOR_DATA *target) {
    for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) {
        if (d == target) {
            return true;
        }
    }
    return false;
}

static int reset_session_case(int mode) {
    const char *id = "0123456789abcdef0123456789abcdef";
    const char *other_id = "fedcba9876543210fedcba9876543210";
    const char *old_password = "old account password";
    char accounts_dir[] = "/tmp/mhs-reset-sessions-XXXXXX", players_dir[] = "/tmp/mhs-reset-players-XXXXXX";
    char hash[256], path[1024], missing[1024];
    const char *salt = "fixed-test-salt!";
    if (!mkdtemp(accounts_dir) || !mkdtemp(players_dir) ||
        argon2id_hash_encoded(2,
                              19456,
                              1,
                              old_password,
                              strlen(old_password),
                              salt,
                              strlen(salt),
                              32,
                              hash,
                              sizeof(hash)) != ARGON2_OK ||
        !account_store_load(&accounts, accounts_dir)) {
        return 0;
    }
    char *characters[] = {"Rauen"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "player@example.com",
                       .password_hash = hash,
                       .verified = true,
                       .characters = characters,
                       .character_count = 1};
    if (!account_store_save(&accounts, &account)) {
        return 0;
    }
    accounts_ready = true;
    creation_commit_test_active = true;
    creation_commit_test_save_failure = mode == 6;
    snprintf(creation_commit_test_players, sizeof(creation_commit_test_players), "%s", players_dir);
    recovery_test_mail_count = 0;
    recovery_test_code[0] = '\0';

    DESCRIPTOR_DATA *reset = new_descriptor();
    reset->host = str_dup("192.0.2.40");
    reset->connected = CON_GET_NAME;
    reset->outsize = 2048;
    reset->outbuf = GC_MALLOC(reset->outsize);
    descriptor_list = reset;
    char command[] = "@recover", email[] = "player@example.com";
    nanny(reset, command);
    nanny(reset, email);
    char code[33];
    snprintf(code, sizeof(code), "%s", recovery_test_code);
    nanny(reset, code);
    if (reset->connected != CON_RECOVERY_PASSWORD) {
        return 0;
    }
    char password[] = "a replacement password";
    nanny(reset, password);
    if (reset->connected != CON_RECOVERY_HASHING) {
        return 0;
    }

    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
        return 0;
    }
    DESCRIPTOR_DATA *target = new_descriptor();
    target->host = str_dup("192.0.2.41");
    target->descriptor = sockets[0];
    target->connected = CON_ACCOUNT_MENU;
    target->outsize = mode == 8 ? 32768 : 2048;
    target->outbuf = GC_MALLOC(target->outsize);
    if (mode == 8) {
        target->outtop = 32760;
        memset(target->outbuf, 'x', target->outtop);
        target->outbuf[target->outtop] = '\0';
    }
    snprintf(target->account_id, sizeof(target->account_id), "%s", id);
    DESCRIPTOR_DATA *unrelated = new_descriptor();
    unrelated->host = str_dup("192.0.2.42");
    unrelated->connected = CON_ACCOUNT_MENU;
    unrelated->outsize = 2048;
    unrelated->outbuf = GC_MALLOC(unrelated->outsize);
    snprintf(unrelated->account_id, sizeof(unrelated->account_id), "%s", other_id);
    unrelated->next = target;
    target->next = reset;
    DESCRIPTOR_DATA *extra = NULL;
    int extra_sockets[2] = {-1, -1};
    if (mode == 9) {
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, extra_sockets) != 0) {
            return 0;
        }
        extra = new_descriptor();
        extra->host = str_dup("192.0.2.43");
        extra->descriptor = extra_sockets[0];
        extra->connected = CON_ACCOUNT_MENU;
        extra->outsize = 2048;
        extra->outbuf = GC_MALLOC(extra->outsize);
        snprintf(extra->account_id, sizeof(extra->account_id), "%s", id);
        extra->next = target;
        unrelated->next = extra;
    }
    descriptor_list = unrelated;

    AREA_DATA area = {.nplayer = 1};
    ROOM_INDEX_DATA room = {.area = &area};
    CHAR_DATA *ch = NULL, *switched = NULL;
    char_list = NULL;
    if (mode == 1 || mode == 2 || mode == 3 || mode == 6 || mode == 7) {
        ch = new_char();
        ch->pcdata = new_pcdata();
        ch->name = str_dup("Rauen");
        ch->level = mode == 3 ? 0 : 10;
        ch->desc = target;
        target->character = ch;
        if (mode == 2) {
            target->connected = CON_EDITOR;
            ch->was_in_room = &room;
            ch->pcdata->line_edit = new_edit();
            memset(ch->pcdata->line_edit, 0, sizeof(*ch->pcdata->line_edit));
            ch->pcdata->no_out = true;
        } else if (mode == 3) {
            target->connected = CON_GET_SURNAME;
            target->account_creation = true;
            ch->gen_data = new_gen_data();
        } else {
            target->connected = CON_PLAYING;
            ch->in_room = &room;
            room.people = ch;
            char_list = ch;
            if (mode == 7) {
                switched = new_char();
                switched->act = ACT_IS_NPC;
                switched->short_descr = str_dup("a test mob");
                switched->desc = target;
                switched->in_room = &room;
                target->original = ch;
                target->character = switched;
                ch->desc = NULL;
            }
        }
    } else if (mode == 5) {
        target->connected = CON_ACCOUNT_AUTH_PENDING;
        target->account_id[0] = '\0';
        snprintf(target->account_candidate, sizeof(target->account_candidate), "%s", id);
        target->account_request = account_auth_submit(id, hash, old_password);
        if (!target->account_request) {
            return 0;
        }
    }

    char *original_directory = accounts.directory;
    if (mode == 4) {
        snprintf(missing, sizeof(missing), "%s/missing", accounts_dir);
        accounts.directory = missing;
    }
    for (int i = 0; i < 500; i++) {
        struct timespec delay = {.tv_nsec = 10000000};
        nanosleep(&delay, NULL);
        process_account_auth();
        if (reset->connected != CON_RECOVERY_HASHING &&
            (mode != 5 || !session_list_contains(target) || target->connected != CON_ACCOUNT_AUTH_PENDING)) {
            break;
        }
    }
    if (mode == 4) {
        accounts.directory = original_directory;
    }
    const ACCOUNT *result = account_find_id(&accounts, id);
    bool old_password_works =
        result && argon2id_verify(result->password_hash, old_password, strlen(old_password)) == ARGON2_OK;
    bool target_present = session_list_contains(target);
    bool success = session_list_contains(reset) && session_list_contains(unrelated) &&
                   reset->connected == CON_GET_NAME &&
                   (mode == 4   ? target_present && old_password_works
                    : mode == 5 ? (!target_present || target->connected == CON_ACCOUNT_EMAIL) && !old_password_works
                                : !target_present && !old_password_works);
    snprintf(path, sizeof(path), "%s/Rauen", players_dir);
    if (mode == 1 || mode == 2 || mode == 7) {
        success = success && ch->desc == NULL && access(path, F_OK) == 0;
    }
    if (mode == 2) {
        success = success && ch->in_room == &room && ch->pcdata->line_edit == NULL && !ch->pcdata->no_out;
    }
    if (mode == 3) {
        success = success && !IS_VALID(ch) && access(path, F_OK) != 0;
    }
    if (mode == 6) {
        success = success && ch->desc == NULL && access(path, F_OK) != 0;
    }
    if (mode == 7) {
        success = success && switched->desc == NULL;
    }
    if (mode == 9) {
        success = success && extra && !session_list_contains(extra);
        if (session_list_contains(extra)) {
            close(extra_sockets[0]);
        }
        close(extra_sockets[1]);
    }
    close(sockets[1]);
    if (target_present) {
        close(sockets[0]);
    }
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             accounts_dir,
             id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(players_dir);
    rmdir(accounts_dir);
    return success;
}

static int run_reset_session_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        int null_fd = open("/dev/null", O_WRONLY);
        if (null_fd < 0 || dup2(null_fd, STDOUT_FILENO) < 0 || dup2(null_fd, STDERR_FILENO) < 0) {
            _exit(2);
        }
        close(null_fd);
        _exit(reset_session_case(mode) ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void run_account_session_tests(void) {
    ok(run_reset_session_case(0) == 0, "a password reset disconnects other sessions for that account");
    ok(run_reset_session_case(1) == 0, "a password reset saves and disconnects an active character");
    ok(run_reset_session_case(2) == 0, "a password reset saves and safely disconnects an editor session");
    ok(run_reset_session_case(3) == 0, "a password reset discards another session's unfinished character creation");
    ok(run_reset_session_case(4) == 0, "a failed password reset leaves existing sessions connected");
    ok(run_reset_session_case(5) == 0, "an old password check cannot sign in after a reset");
    ok(run_reset_session_case(6) == 0, "a failed character save does not leave a reset account session authenticated");
    ok(run_reset_session_case(7) == 0, "a password reset safely disconnects a switched character");
    ok(run_reset_session_case(8) == 0, "a full output buffer cannot prevent session invalidation");
    ok(run_reset_session_case(9) == 0, "a password reset disconnects all other sessions for the account");
}

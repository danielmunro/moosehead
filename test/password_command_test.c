#include <argon2.h>
#include <crypt.h>
#include <fcntl.h>
#include <gc.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../src/account.h"
#include "../src/act_info.h"
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/interp.h"
#include "../src/recycle.h"
#include "../src/string_util.h"

static int password_command_case(int mode) {
    const char *id = "0123456789abcdef0123456789abcdef";
    const char *old = "old account password";
    const char *new = "new account password";
    char directory[] = "/tmp/mhs-password-test-XXXXXX", hash[256];
    if (!mkdtemp(directory) ||
        argon2id_hash_encoded(2,
                              19456,
                              1,
                              old,
                              strlen(old),
                              "fixed-test-salt!",
                              16,
                              32,
                              hash,
                              sizeof(hash)) != ARGON2_OK ||
        !account_store_load(&accounts, directory)) {
        return 1;
    }
    char *characters[] = {"Hero"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "player@example.com",
                       .password_hash = hash,
                       .verified = true,
                       .characters = characters,
                       .character_count = mode == 4 ? 0 : 1};
    if (!account_store_save(&accounts, &account)) {
        return 1;
    }
    accounts_ready = true;
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
        return 1;
    }
    DESCRIPTOR_DATA *d = new_descriptor();
    d->descriptor = sockets[0];
    d->connected = CON_PLAYING;
    d->host = str_dup("192.0.2.50");
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    d->outbuf[0] = '\0';
    if (mode != 4) {
        snprintf(d->account_id, sizeof(d->account_id), "%s", id);
    }
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Hero");
    ch->pcdata->pwd = str_dup(crypt("legacy-old", "$6$fixture$"));
    ch->position = POS_STANDING;
    ch->level = 10;
    ch->desc = d;
    d->character = ch;
    descriptor_list = d;
    DESCRIPTOR_DATA *other = NULL;
    if (mode == 5 || mode == 6) {
        int other_sockets[2];
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, other_sockets) != 0) {
            return 1;
        }
        other = new_descriptor();
        other->descriptor = other_sockets[0];
        other->connected = CON_ACCOUNT_MENU;
        other->host = str_dup("192.0.2.51");
        other->outsize = 2048;
        other->outbuf = GC_MALLOC(other->outsize);
        other->outbuf[0] = '\0';
        snprintf(other->account_id, sizeof(other->account_id), "%s", id);
        other->next = d;
        descriptor_list = other;
        if (mode == 6) {
            d->snoop_by = other;
            char command[] = "password old-secret";
            interpret(ch, command);
            return strstr(other->outbuf, "old-secret") == NULL && strstr(other->outbuf, "<private command>") != NULL
                       ? 0
                       : 1;
        }
    }
    if (mode == 7) {
        FILE *capture = tmpfile();
        int previous_stdout = dup(STDOUT_FILENO);
        if (!capture || previous_stdout < 0 || dup2(fileno(capture), STDOUT_FILENO) < 0) {
            return 1;
        }
        fLogAll = true;
        char command[] = "password old-secret new-secret-long";
        interpret(ch, command);
        fflush(stdout);
        dup2(previous_stdout, STDOUT_FILENO);
        close(previous_stdout);
        rewind(capture);
        char logs[4096] = {0};
        size_t length = fread(logs, 1, sizeof(logs) - 1, capture);
        fclose(capture);
        return length && strstr(logs, "old-secret") == NULL && strstr(logs, "new-secret-long") == NULL &&
                       strstr(logs, "<private command>") != NULL
                   ? 0
                   : 1;
    }
    char args[128];
    snprintf(args,
             sizeof(args),
             mode == 4   ? "legacy-old legacy-new"
             : mode == 1 ? "'wrong password' '%s'"
                         : "'%s' '%s'",
             mode == 1 ? new : old,
             new);
    creation_commit_test_active = true;
    snprintf(creation_commit_test_players, sizeof(creation_commit_test_players), "%s", directory);
    do_password(ch, args);
    if (mode == 2) {
        const ACCOUNT *current = account_find_id(&accounts, id);
        ACCOUNT updated = *current;
        updated.password_hash = "$changed";
        if (!account_store_save(&accounts, &updated)) {
            return 1;
        }
    }
    char *original_directory = accounts.directory;
    if (mode == 3) {
        accounts.directory = "/nonexistent-mhs-password-directory";
    }
    for (int i = 0; i < 500 && d->password_change_request; i++) {
        struct timespec delay = {.tv_nsec = 10000000};
        nanosleep(&delay, NULL);
        process_account_auth();
    }
    accounts.directory = original_directory;
    const ACCOUNT *result = account_find_id(&accounts, id);
    if (!result || d->password_change_request) {
        return 1;
    }
    if (mode == 4) {
        return strcmp(crypt("legacy-new", ch->pcdata->pwd), ch->pcdata->pwd) == 0 ? 0 : 1;
    }
    if (mode == 5) {
        return !IS_VALID(other) && descriptor_list == d ? 0 : 1;
    }
    if (mode == 2) {
        return strcmp(result->password_hash, "$changed") == 0 ? 0 : 1;
    }
    return argon2id_verify(result->password_hash, mode == 0 ? new : old, strlen(mode == 0 ? new : old)) == ARGON2_OK
               ? 0
               : 1;
}

static int run_password_command_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        int null_fd = open("/dev/null", O_WRONLY);
        if (null_fd >= 0) {
            dup2(null_fd, STDOUT_FILENO);
            dup2(null_fd, STDERR_FILENO);
            close(null_fd);
        }
        _exit(password_command_case(mode));
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void test_password_not_in_history(void) {
    DESCRIPTOR_DATA *d = new_descriptor();
    d->connected = CON_PLAYING;
    snprintf(d->inlast, sizeof(d->inlast), "look");
    snprintf(d->inbuf, sizeof(d->inbuf), "  password old-secret new-secret\n");
    read_from_buffer(d);
    ok(d->inlast[0] == '\0', "password commands are excluded from input history");
    free_descriptor(d);
}

static void run_password_command_tests(void) {
    test_password_not_in_history();
    ok(run_password_command_case(0) == 0, "password changes an account password");
    ok(run_password_command_case(1) == 0, "password rejects an incorrect account password");
    ok(run_password_command_case(2) == 0, "password does not overwrite a concurrent account password change");
    ok(run_password_command_case(3) == 0, "password retains the old account password when saving fails");
    ok(run_password_command_case(4) == 0, "password still changes an unclaimed character password");
    ok(run_password_command_case(5) == 0, "an account password change disconnects other sessions");
    ok(run_password_command_case(6) == 0, "password arguments are hidden from snoopers");
    ok(run_password_command_case(7) == 0, "password arguments are hidden when command logging is enabled");
}

#include <sys/stat.h>
#include <sys/socket.h>
#include <stdio.h>
#include "../src/character.h"
#include "../src/comm.h"
#include <sys/wait.h>
#include <unistd.h>
#include "../src/handoff.h"
#include "../src/db.h"
#include "../src/account.h"
#include "../src/area.h"
#include "../src/room.h"
#include "../src/editor.h"
#include "../src/handler.h"
#include "../src/recreate.h"

static int handoff_test_case(int mode) {
    bool fail_save = mode == 1 || mode == 2;
    char dir[] = "/tmp/mhs-handoff-XXXXXX", request[128], result[128], line[128] = {0};
    if (!mkdtemp(dir) || setenv("MHS_HANDOFF_DIR", dir, 1) != 0)
        return 2;
    snprintf(request, sizeof(request), "%s/request", dir);
    FILE *fp = fopen(request, "w");
    if (!fp)
        return 2;
    fclose(fp);
    DESCRIPTOR_DATA descriptor = {0};
    CHAR_DATA invalid_character = {0};
    descriptor.port = 12345;
    descriptor.proxy_port = mode == 3 ? 0 : 12345;
    static const int account_states[] = {CON_ACCOUNT_EMAIL,
                                         CON_ACCOUNT_PASSWORD,
                                         CON_ACCOUNT_AUTH_PENDING,
                                         CON_REGISTER_EMAIL,
                                         CON_REGISTER_PASSWORD,
                                         CON_REGISTER_HASHING,
                                         CON_REGISTER_CODE,
                                         CON_RECOVERY_EMAIL,
                                         CON_RECOVERY_CODE,
                                         CON_RECOVERY_PASSWORD,
                                         CON_RECOVERY_HASHING,
                                         CON_CLAIM_NAME,
                                         CON_CLAIM_PASSWORD,
                                         CON_CREATE_NAME,
                                         CON_GET_SURNAME,
                                         CON_READ_MOTD};
    descriptor.connected = mode == 1   ? CON_PLAYING
                           : mode == 4 ? CON_ACCOUNT_MENU
                           : mode >= 5 ? account_states[mode - 5]
                                       : CON_GET_NAME;
    descriptor.character = mode == 1 ? &invalid_character : NULL;
    descriptor_list = &descriptor;
    char_list = NULL;
    object_list = NULL;
    char missing[160];
    snprintf(missing, sizeof(missing), "%s/missing", dir);
    bool frozen = handoff_poll(mode == 2 ? missing : dir);
    snprintf(result,
             sizeof(result),
             "%s/%s",
             dir,
             fail_save ? "failed" : "sessions");
    fp = fopen(result, "r");
    bool exists = fp != NULL;
    if (fp) {
        if (!fail_save && !fgets(line, sizeof(line), fp))
            line[0] = '\0';
        fclose(fp);
    }
    bool ok = fail_save ? !frozen && exists : frozen && exists && (mode == 3 ? !*line : !strcmp(line, "12345 - -\n"));
    unlink(request);
    unlink(result);
    char owners[128];
    snprintf(owners, sizeof(owners), "%s/owners", dir);
    unlink(owners);
    char pits[128];
    snprintf(pits, sizeof(pits), "%s/pits.save", dir);
    unlink(pits);
    rmdir(dir);
    return ok ? 0 : 1;
}

static int run_handoff_case(int mode) {
    fflush(stdout);
    fflush(stderr);
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        if (!freopen("/dev/null", "w", stderr))
            _exit(3);
        _exit(handoff_test_case(mode));
    }
    int status;
    if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}

static int client_address_case(void) {
    char dir[] = "/tmp/mhs-peer-XXXXXX", peers[128], record[192];
    if (!mkdtemp(dir) || setenv("MHS_HANDOFF_DIR", dir, 1) != 0)
        return 2;
    snprintf(peers, sizeof(peers), "%s/peers", dir);
    if (mkdir(peers, 0700) != 0)
        return 2;
    snprintf(record, sizeof(record), "%s/192.0.2.2_12345", peers);
    FILE *fp = fopen(record, "w");
    if (!fp)
        return 2;
    fputs("198.51.100.12 54321\n", fp);
    fclose(fp);
    DESCRIPTOR_DATA d = {0};
    d.host = str_dup("192.0.2.2");
    d.port = 12345;
    handoff_client_address(&d);
    bool ok = !strcmp(d.host, "198.51.100.12") && d.port == 54321 && d.proxy_port == 12345 && access(record, F_OK) != 0;
    str_free(d.host);
    rmdir(peers);
    rmdir(dir);
    return ok ? 0 : 1;
}

static int run_client_address_case(void) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0)
        _exit(client_address_case());
    int status;
    if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}

static int handoff_restore_account_case(int mode) {
    const char *id = "0123456789abcdef0123456789abcdef";
    const char *other_id = "fedcba9876543210fedcba9876543210";
    const char *token = "00112233445566778899aabbccddeeff";
    char dir[] = "/tmp/mhs-restore-XXXXXX", accounts_dir[] = "/tmp/mhs-restore-account-XXXXXX", path[512];
    if (!mkdtemp(dir) || !mkdtemp(accounts_dir) || setenv("MHS_HANDOFF_DIR", dir, 1) != 0 ||
        !account_store_load(&accounts, accounts_dir)) {
        return 2;
    }
    bool owned = mode != 3 && mode != 4 && mode != 9;
    char *characters[] = {"Existing"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "one@example.com",
                       .password_hash = "$hash",
                       .verified = mode != 8,
                       .characters = characters,
                       .character_count = owned ? 1 : 0};
    if (!account_store_save(&accounts, &account)) {
        return 2;
    }
    snprintf(path, sizeof(path), "%s/sessions", dir);
    FILE *fp = fopen(path, "w");
    if (!fp) {
        return 2;
    }
    fprintf(fp, "12345 %s Existing\n", token);
    fclose(fp);
    if (mode != 4 && mode != 5) {
        snprintf(path, sizeof(path), "%s/owners", dir);
        fp = fopen(path, "w");
        if (!fp) {
            return 2;
        }
        fprintf(fp, "%s %s\n", token, mode == 1 ? other_id : mode == 2 || mode == 3 ? "-" : id);
        fclose(fp);
    }
    accounts_ready = mode != 10;
    claim_test_active = true;
    DESCRIPTOR_DATA d = {0};
    bool restored = handoff_restore(&d, token);
    bool expected = mode == 0 || mode == 3 || mode == 4 || mode == 7;
    bool success = restored == expected && (mode != 0 || strcmp(d.account_id, id) == 0);
    if (restored && d.character) {
        free_char(d.character);
        d.character = NULL;
    }
    if (mode == 7) {
        success = success && !handoff_restore(&d, token);
    }
    snprintf(path, sizeof(path), "%s/sessions", dir);
    unlink(path);
    snprintf(path, sizeof(path), "%s/owners", dir);
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             accounts_dir,
             id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(accounts_dir);
    rmdir(dir);
    return success ? 0 : 1;
}

static int run_handoff_restore_account_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(handoff_restore_account_case(mode));
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int handoff_snapshot_account_case(int mode) {
    const char *id = "0123456789abcdef0123456789abcdef";
    char dir[] = "/tmp/mhs-snapshot-XXXXXX", accounts_dir[] = "/tmp/mhs-snapshot-account-XXXXXX", path[512];
    if (!mkdtemp(dir) || !mkdtemp(accounts_dir) || setenv("MHS_HANDOFF_DIR", dir, 1) != 0 ||
        !account_store_load(&accounts, accounts_dir)) {
        return 2;
    }
    char *characters[] = {"Existing"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "one@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = characters,
                       .character_count = mode == 2 ? 0 : 1};
    if (!account_store_save(&accounts, &account)) {
        return 2;
    }
    accounts_ready = mode != 3;
    creation_commit_test_active = true;
    snprintf(creation_commit_test_players, sizeof(creation_commit_test_players), "%s", dir);
    CHAR_DATA *ch = new_char();
    ch->name = str_dup("Existing");
    DESCRIPTOR_DATA d = {.connected = CON_PLAYING, .character = ch, .proxy_port = 12345};
    ch->desc = &d;
    if (mode != 2) {
        snprintf(d.account_id, sizeof(d.account_id), "%s", mode == 1 ? "fedcba9876543210fedcba9876543210" : id);
    }
    descriptor_list = &d;
    char_list = NULL;
    object_list = NULL;
    snprintf(path, sizeof(path), "%s/request", dir);
    FILE *fp = fopen(path, "w");
    if (!fp || fclose(fp) != 0 || !handoff_poll(dir)) {
        return 2;
    }
    snprintf(path, sizeof(path), "%s/sessions", dir);
    fp = fopen(path, "r");
    int port = 0;
    char token[33] = {0}, name[256] = {0};
    bool parsed = fp && fscanf(fp,
                               "%d %32s %255s",
                               &port,
                               token,
                               name) == 3;
    if (fp) {
        fclose(fp);
    }
    bool expected_fallback = mode == 1 || mode == 3;
    bool success = parsed && port == 12345 &&
                   (expected_fallback ? strcmp(token, "-") == 0 : strcmp(name, "Existing") == 0 && strlen(token) == 32);
    snprintf(path, sizeof(path), "%s/owners", dir);
    fp = fopen(path, "r");
    if (!expected_fallback) {
        char saved_token[33] = {0}, saved_owner[33] = {0};
        success = success && fp && fscanf(fp, "%32s %32s", saved_token, saved_owner) == 2 &&
                  strcmp(saved_token, token) == 0 && strcmp(saved_owner, mode == 2 ? "-" : id) == 0;
    }
    if (fp) {
        fclose(fp);
    }
    descriptor_list = NULL;
    free_char(ch);
    snprintf(path, sizeof(path), "%s/sessions", dir);
    unlink(path);
    snprintf(path, sizeof(path), "%s/owners", dir);
    unlink(path);
    snprintf(path, sizeof(path), "%s/pits.save", dir);
    unlink(path);
    snprintf(path, sizeof(path), "%s/Existing", dir);
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             accounts_dir,
             id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(accounts_dir);
    rmdir(dir);
    return success ? 0 : 1;
}

static int run_handoff_snapshot_account_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(handoff_snapshot_account_case(mode));
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int disconnect_cleanup_case(int mode) {
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
        return 2;
    }
    claim_test_active = true;
    claim_test_pet = mode == 0;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.99");
    d->descriptor = sockets[0];
    d->connected = CON_GET_OLD_PASSWORD;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    char name[] = "Existing";
    if (!load_char_obj(d, name)) {
        return 2;
    }
    GEN_DATA *generation = NULL;
    if (mode == 1) {
        generation = new_gen_data();
        d->character->gen_data = generation;
    }
    descriptor_list = d;
    close_socket(d);
    close(sockets[1]);
    if (mode == 0) {
        return char_list == NULL && claim_test_pet_index.count == 0 ? 0 : 1;
    }
    GEN_DATA *reused = new_gen_data();
    bool cleaned = reused == generation;
    free_gen_data(reused);
    return cleaned ? 0 : 1;
}

static int run_disconnect_cleanup_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(disconnect_cleanup_case(mode));
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int editor_disconnect_case(void) {
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
        return 2;
    }
    claim_test_active = true;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.98");
    d->descriptor = sockets[0];
    d->connected = CON_EDITOR;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    char name[] = "Existing";
    if (!load_char_obj(d, name)) {
        return 2;
    }
    CHAR_DATA *ch = d->character;
    AREA_DATA area = {0};
    ROOM_INDEX_DATA room = {.area = &area, .vnum = 4321};
    ch->was_in_room = &room;
    ch->pcdata->line_edit = new_edit();
    memset(ch->pcdata->line_edit, 0, sizeof(*ch->pcdata->line_edit));
    ch->pcdata->no_out = true;
    descriptor_list = d;
    char_list = NULL;
    close_socket(d);
    close(sockets[1]);
    bool success = char_list == ch && ch->desc == NULL && ch->in_room == &room && ch->pcdata->line_edit == NULL &&
                   !ch->pcdata->no_out;
    if (ch->in_room) {
        char_from_room(ch);
    }
    char_list = NULL;
    free_char(ch);
    return success ? 0 : 1;
}

static int run_editor_disconnect_case(void) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(editor_disconnect_case());
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void test_disconnect_save_states(void) {
    CHAR_DATA ch = {.level = 10};
    DESCRIPTOR_DATA d = {.character = &ch};
    int prelogin_states[] = {CON_GET_OLD_PASSWORD, CON_BREAK_CONNECT, CON_READ_MOTD, CON_GET_NEW_RACE};
    bool protected = true;
    for (size_t i = 0; i < sizeof(prelogin_states) / sizeof(prelogin_states[0]); i++) {
        d.connected = prelogin_states[i];
        if (should_save_disconnected_character(&d)) {
            protected = false;
        }
    }
    ok(protected, "disconnects before authentication do not save player files");
}

static void test_disconnect_save_playing(void) {
    CHAR_DATA ch = {.level = 10};
    DESCRIPTOR_DATA d = {.character = &ch, .connected = CON_PLAYING};
    ok(should_save_disconnected_character(&d), "disconnects save established playing characters");
}

static void test_disconnect_save_new_player(void) {
    CHAR_DATA ch = {.level = 1};
    DESCRIPTOR_DATA d = {.character = &ch, .connected = CON_PLAYING};
    ok(should_save_disconnected_character(&d), "disconnects save level-one characters who entered the game");
}

static void test_disconnect_save_editor(void) {
    CHAR_DATA ch = {.level = 10};
    DESCRIPTOR_DATA d = {.character = &ch, .connected = CON_EDITOR};
    ok(should_save_disconnected_character(&d), "disconnects save established characters in the editor");
}

static int reclass_creation_handoff_case(void) {
    char directory[] = "/tmp/mhs-reclass-handoff-XXXXXX", path[512], line[128];
    if (!mkdtemp(directory) || setenv("MHS_HANDOFF_DIR", directory, 1) != 0) {
        return 1;
    }
    snprintf(path, sizeof(path), "%s/request", directory);
    FILE *file = fopen(path, "w");
    if (!file || fclose(file) != 0) {
        return 1;
    }
    CHAR_DATA character = {0};
    DESCRIPTOR_DATA descriptor = {
        .connected = CON_DEFAULT_CHOICE, .character = &character, .reclass_creation = true, .proxy_port = 12345};
    descriptor_list = &descriptor;
    char_list = NULL;
    object_list = NULL;
    bank_save_test_active = true;
    bank_save_test_calls = 0;
    bool frozen = handoff_poll(directory);
    snprintf(path, sizeof(path), "%s/sessions", directory);
    file = fopen(path, "r");
    bool success = frozen && bank_save_test_calls == 0 && file && fgets(line, sizeof(line), file) &&
                   strcmp(line, "12345 - -\n") == 0;
    if (file) {
        fclose(file);
    }
    unlink(path);
    snprintf(path, sizeof(path), "%s/owners", directory);
    unlink(path);
    snprintf(path, sizeof(path), "%s/pits.save", directory);
    unlink(path);
    rmdir(directory);
    return success ? 0 : 1;
}

static bool reclass_creation_handoff_test(void) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(reclass_creation_handoff_case());
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool recreate_handoff_case(void) {
    char directory[] = "/tmp/mhs-recreate-handoff-XXXXXX", path[512];
    if (!mkdtemp(directory) || setenv("MHS_HANDOFF_DIR", directory, 1) != 0) {
        return false;
    }
    snprintf(path, sizeof(path), "%s/request", directory);
    FILE *file = fopen(path, "w");
    if (!file || fclose(file) != 0) {
        return false;
    }
    CHAR_DATA *original = new_char();
    original->pcdata = new_pcdata();
    original->name = str_dup("Handofffixture");
    original->level = 50;
    AREA_DATA area = {0};
    ROOM_INDEX_DATA room = {0};
    area.nplayer = 1;
    room.area = &area;
    room.people = original;
    original->in_room = &room;
    char_list = original;
    object_list = NULL;
    if (!recreate_suspend(original)) {
        return false;
    }
    CHAR_DATA *draft = recreate_new_draft(original);
    DESCRIPTOR_DATA descriptor = {0};
    descriptor.character = draft;
    descriptor.recreate_original = original;
    descriptor.recreate_creation = true;
    descriptor.connected = CON_GET_NEW_RACE;
    original->desc = &descriptor;
    draft->desc = &descriptor;
    descriptor_list = &descriptor;
    bank_save_test_active = true;
    bank_save_test_success = true;
    bank_save_test_real = false;
    bank_save_test_calls = 0;
    bool frozen = handoff_poll(directory);
    bool success = frozen && bank_save_test_calls == 1 && descriptor.character == original &&
                   descriptor.connected == CON_PLAYING && !descriptor.recreate_original &&
                   !original->recreation_suspended && char_list == original && room.people == original;
    snprintf(path, sizeof(path), "%s/sessions", directory);
    unlink(path);
    snprintf(path, sizeof(path), "%s/owners", directory);
    unlink(path);
    snprintf(path, sizeof(path), "%s/pits.save", directory);
    unlink(path);
    rmdir(directory);
    return success;
}

static bool recreate_handoff_test(void) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(recreate_handoff_case() ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

void run_handoff_tests(void) {
    ok(recreate_handoff_test(), "copyover cancels a draft and saves the restored original character");
    ok(reclass_creation_handoff_test(), "copyover leaves pending reclass creation for a fresh login");
    test_disconnect_save_states();
    test_disconnect_save_playing();
    test_disconnect_save_new_player();
    test_disconnect_save_editor();
    ok(run_handoff_snapshot_account_case(0) == 0, "copyover snapshots the active account identity");
    ok(run_handoff_snapshot_account_case(1) == 0, "copyover falls back to login for mismatched ownership");
    ok(run_handoff_snapshot_account_case(2) == 0, "copyover records unclaimed character sessions");
    ok(run_handoff_snapshot_account_case(3) == 0, "copyover falls back to login when account storage is unavailable");
    ok(run_editor_disconnect_case() == 0, "disconnecting in the editor restores the link-dead character to their room");
    ok(run_disconnect_cleanup_case(0) == 0, "disconnecting during login cleans up a loaded pet");
    ok(run_disconnect_cleanup_case(1) == 0, "disconnecting during creation frees generation data");
    ok(run_handoff_restore_account_case(0) == 0, "copyover restores a character to its original account");
    ok(run_handoff_restore_account_case(1) == 0, "copyover rejects a character whose account changed");
    ok(run_handoff_restore_account_case(2) == 0, "copyover rejects a character claimed after an unowned session");
    ok(run_handoff_restore_account_case(3) == 0, "copyover restores an unclaimed character");
    ok(run_handoff_restore_account_case(4) == 0, "legacy copyover restores an unclaimed character");
    ok(run_handoff_restore_account_case(5) == 0, "legacy copyover cannot bypass account ownership");
    ok(run_handoff_restore_account_case(7) == 0, "copyover tokens cannot be reused");
    ok(run_handoff_restore_account_case(8) == 0, "copyover rejects unverified account ownership");
    ok(run_handoff_restore_account_case(9) == 0, "copyover rejects a character whose ownership was removed");
    ok(run_handoff_restore_account_case(10) == 0, "copyover fails closed when account storage is unavailable");
    bool account_states_restart = true;
    for (int mode = 5; mode < 21; mode++) {
        if (run_handoff_case(mode) != 0) {
            account_states_restart = false;
        }
    }
    ok(account_states_restart, "copyover returns interrupted account and creation states to login");
    ok(run_client_address_case() == 0, "proxy connections retain the player address for site rules");
    ok(run_handoff_case(0) == 0, "handoff restarts a character-creation session at login");
    ok(run_handoff_case(1) == 0, "handoff does not freeze the game when a player save fails");
    ok(run_handoff_case(2) == 0, "handoff does not freeze the game when storage cannot be saved");
    ok(run_handoff_case(3) == 0, "direct connections cannot be confused with proxy sessions");
    ok(run_handoff_case(4) == 0, "handoff restarts account-menu sessions at login");
}

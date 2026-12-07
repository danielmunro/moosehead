#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/account.h"

static const char *account_test_id1 = "0123456789abcdef0123456789abcdef";
static const char *account_test_id2 = "fedcba9876543210fedcba9876543210";

static void account_test_cleanup(ACCOUNT_STORE *store, const char *directory) {
    char path[512];
    account_store_clear(store);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             directory,
             account_test_id1);
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             directory,
             account_test_id2);
    unlink(path);
    rmdir(directory);
}

static void test_account_round_trip(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX";
    ACCOUNT_STORE store = {0};
    char *characters[] = {"Rauen", "Faedrim"};
    ACCOUNT input = {.id = (char *)account_test_id1,
                     .email = "Player@Example.com",
                     .password_hash = "$hash",
                     .verified = true,
                     .characters = characters,
                     .character_count = 2};
    bool ok_setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &input) &&
                    account_store_load(&store, dir);
    const ACCOUNT *loaded = ok_setup ? account_find_email(&store, "player@example.COM") : NULL;
    ok(loaded && strcmp(loaded->id, input.id) == 0 && strcmp(loaded->email, input.email) == 0 &&
           strcmp(loaded->password_hash, input.password_hash) == 0 && loaded->verified &&
           loaded->character_count == 2 && strcmp(loaded->characters[0], "Rauen") == 0 &&
           strcmp(loaded->characters[1], "Faedrim") == 0,
       "account files preserve account fields and character lists");
    account_test_cleanup(&store, dir);
}

static void test_account_file_format(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX", path[512], data[1024] = {0};
    ACCOUNT_STORE store = {0};
    ACCOUNT input = {.id = (char *)account_test_id1, .email = "one@example.com", .password_hash = "$hash"};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &input);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             dir,
             account_test_id1);
    FILE *fp = setup ? fopen(path, "r") : NULL;
    if (fp) {
        size_t length = fread(data, 1, sizeof(data) - 1, fp);
        data[length] = '\0';
        setup = fclose(fp) == 0;
    } else {
        setup = false;
    }
    ok(setup && strcmp(data, "#ACCOUNT\nId 0123456789abcdef0123456789abcdef~\nEmail "
                             "one@example.com~\nPassword $hash~\nVerified 0\nEnd\n") == 0,
       "accounts use the documented player-style file format");
    account_test_cleanup(&store, dir);
}

static void test_account_owner_lookup(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX";
    ACCOUNT_STORE store = {0};
    char *characters[] = {"Rauen"};
    ACCOUNT input = {.id = (char *)account_test_id1,
                     .email = "one@example.com",
                     .password_hash = "$hash",
                     .characters = characters,
                     .character_count = 1};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &input);
    const ACCOUNT *owner = setup ? account_find_owner(&store, "rauen") : NULL;
    ok(owner && strcmp(owner->id, account_test_id1) == 0, "character ownership is found case-insensitively");
    account_test_cleanup(&store, dir);
}

static void test_account_duplicate_email(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX";
    ACCOUNT_STORE store = {0};
    ACCOUNT a = {.id = (char *)account_test_id1, .email = "one@example.com", .password_hash = "$hash"};
    ACCOUNT b = {.id = (char *)account_test_id2, .email = "ONE@example.com", .password_hash = "$hash"};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &a);
    ok(setup && !account_store_save(&store, &b), "accounts cannot share an email address");
    account_test_cleanup(&store, dir);
}

static void test_account_duplicate_character(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX";
    ACCOUNT_STORE store = {0};
    char *first[] = {"Rauen"};
    char *second[] = {"rauen"};
    ACCOUNT a = {.id = (char *)account_test_id1,
                 .email = "one@example.com",
                 .password_hash = "$hash",
                 .characters = first,
                 .character_count = 1};
    ACCOUNT b = {.id = (char *)account_test_id2,
                 .email = "two@example.com",
                 .password_hash = "$hash",
                 .characters = second,
                 .character_count = 1};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &a);
    ok(setup && !account_store_save(&store, &b), "a character cannot belong to two accounts");
    account_test_cleanup(&store, dir);
}

static void test_account_email_update(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX";
    ACCOUNT_STORE store = {0};
    ACCOUNT input = {.id = (char *)account_test_id1, .email = "old@example.com", .password_hash = "$hash"};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &input);
    input.email = "new@example.com";
    setup = setup && account_store_save(&store, &input);
    ok(setup && !account_find_email(&store, "old@example.com") && account_find_email(&store, "NEW@example.com"),
       "updating an account updates the email lookup");
    account_test_cleanup(&store, dir);
}

static void test_account_load_rejects_conflicting_files(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX", path[512];
    ACCOUNT_STORE store = {0};
    ACCOUNT input = {.id = (char *)account_test_id1, .email = "one@example.com", .password_hash = "$hash"};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &input);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             dir,
             account_test_id2);
    FILE *fp = setup ? fopen(path, "w") : NULL;
    if (fp) {
        fprintf(fp,
                "#ACCOUNT\nId %s~\nEmail ONE@example.com~\nPassword "
                "$hash~\nVerified 0\nEnd\n",
                account_test_id2);
        setup = fclose(fp) == 0;
    } else {
        setup = false;
    }
    int saved_stderr = dup(STDERR_FILENO);
    int null_fd = open("/dev/null", O_WRONLY);
    bool quiet = saved_stderr >= 0 && null_fd >= 0 && dup2(null_fd, STDERR_FILENO) >= 0;
    bool rejected = setup && quiet && !account_store_load(&store, dir);
    if (quiet) {
        fflush(stderr);
        dup2(saved_stderr, STDERR_FILENO);
    }
    if (saved_stderr >= 0) {
        close(saved_stderr);
    }
    if (null_fd >= 0) {
        close(null_fd);
    }
    ok(rejected, "loading rejects conflicting account files");
    account_test_cleanup(&store, dir);
}

static void test_account_failed_save_preserves_lookup(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX";
    ACCOUNT_STORE store = {0};
    ACCOUNT input = {.id = (char *)account_test_id1, .email = "one@example.com", .password_hash = "$hash"};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &input);
    input.email = "bad~email";
    bool rejected = setup && !account_store_save(&store, &input);
    ok(rejected && account_find_email(&store, "one@example.com"),
       "a rejected account save leaves the previous lookup intact");
    account_test_cleanup(&store, dir);
}

static void test_account_write_failure_preserves_lookup(void) {
    char dir[] = "/tmp/mhs-account-XXXXXX", missing[512];
    ACCOUNT_STORE store = {0};
    ACCOUNT input = {.id = (char *)account_test_id1, .email = "one@example.com", .password_hash = "$hash"};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &input);
    char *original_directory = store.directory;
    snprintf(missing, sizeof(missing), "%s/missing", dir);
    store.directory = missing;
    input.email = "new@example.com";
    bool rejected = setup && !account_store_save(&store, &input);
    store.directory = original_directory;
    ok(rejected && account_find_email(&store, "one@example.com") && !account_find_email(&store, "new@example.com"),
       "a failed account file write leaves the previous lookup intact");
    account_test_cleanup(&store, dir);
}

static int account_creation_recovery_case(bool player_exists) {
    char accounts_dir[] = "/tmp/mhs-accounts-XXXXXX", players_dir[] = "/tmp/mhs-players-XXXXXX", path[512];
    ACCOUNT_STORE store = {0};
    ACCOUNT input = {.id = (char *)account_test_id1,
                     .email = "one@example.com",
                     .password_hash = "$hash",
                     .verified = true,
                     .pending_character = "Newhero"};
    if (!mkdtemp(accounts_dir) || !mkdtemp(players_dir) || !account_store_load(&store, accounts_dir) ||
        !account_store_save(&store, &input) || !account_store_load(&store, accounts_dir)) {
        return 0;
    }
    snprintf(path, sizeof(path), "%s/Newhero", players_dir);
    if (player_exists) {
        FILE *fp = fopen(path, "w");
        if (!fp || fclose(fp) != 0) {
            return 0;
        }
    }
    bool recovered = account_store_recover_pending(&store, players_dir);
    const ACCOUNT *account = account_find_id(&store, account_test_id1);
    bool result = recovered && account && !account->pending_character &&
                  (player_exists ? account->character_count == 1 && strcmp(account->characters[0], "Newhero") == 0
                                 : account->character_count == 0 && !account_find_owner(&store, "Newhero"));
    unlink(path);
    rmdir(players_dir);
    account_test_cleanup(&store, accounts_dir);
    return result;
}

static void test_account_creation_missing_player_directory(void) {
    char dir[] = "/tmp/mhs-pending-XXXXXX";
    ACCOUNT_STORE store = {0};
    ACCOUNT input = {.id = (char *)account_test_id1,
                     .email = "one@example.com",
                     .password_hash = "$hash",
                     .pending_character = "Newhero"};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &input);
    bool rejected = setup && !account_store_recover_pending(&store, "/nonexistent-mhs-player-directory");
    const ACCOUNT *owner = account_find_owner(&store, "Newhero");
    ok(rejected && owner && owner->pending_character,
       "recovery preserves a pending creation if player storage is unavailable");
    account_test_cleanup(&store, dir);
}

static int account_rename_recovery_case(int mode) {
    char accounts_dir[] = "/tmp/mhs-rename-accounts-XXXXXX", players_dir[] = "/tmp/mhs-rename-players-XXXXXX";
    char old_path[512], new_path[512], missing[512];
    char *characters[] = {"Oldhero", "Another"};
    ACCOUNT_STORE store = {0};
    ACCOUNT account = {.id = (char *)account_test_id1,
                       .email = "one@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = characters,
                       .character_count = 2};
    if (!mkdtemp(accounts_dir) || !mkdtemp(players_dir) || !account_store_load(&store, accounts_dir) ||
        !account_store_save(&store, &account)) {
        return 0;
    }
    snprintf(old_path, sizeof(old_path), "%s/Oldhero", players_dir);
    snprintf(new_path, sizeof(new_path), "%s/Newhero", players_dir);
    FILE *old = fopen(old_path, "w");
    if (!old || fclose(old) != 0 || !account_store_begin_rename(&store, "Oldhero", "Newhero") ||
        !account_store_load(&store, accounts_dir)) {
        return 0;
    }
    const ACCOUNT *old_owner = account_find_owner(&store, "Oldhero");
    const ACCOUNT *new_owner = account_find_owner(&store, "Newhero");
    bool pending = old_owner && new_owner && old_owner == new_owner && old_owner->pending_rename_from &&
                   strcmp(old_owner->pending_rename_from, "Oldhero") == 0;
    if (mode != 0) {
        FILE *new_file = fopen(new_path, "w");
        if (!new_file || fclose(new_file) != 0) {
            return 0;
        }
    }
    if (mode == 2) {
        unlink(old_path);
    }
    char *original_directory = store.directory;
    if (mode == 3) {
        snprintf(missing, sizeof(missing), "%s/missing", accounts_dir);
        store.directory = missing;
    }
    bool recovered = account_store_recover_pending(&store, players_dir);
    if (mode == 3) {
        store.directory = original_directory;
        recovered = !recovered && account_store_load(&store, accounts_dir) &&
                    account_store_recover_pending(&store, players_dir);
    }
    old_owner = account_find_owner(&store, "Oldhero");
    new_owner = account_find_owner(&store, "Newhero");
    bool result = pending && recovered &&
                  (mode == 0 ? old_owner && !new_owner && access(old_path, F_OK) == 0
                             : !old_owner && new_owner && new_owner->character_count == 2 &&
                                   strcmp(new_owner->characters[0], "Newhero") == 0 &&
                                   strcmp(new_owner->characters[1], "Another") == 0 && access(old_path, F_OK) != 0 &&
                                   access(new_path, F_OK) == 0);
    unlink(old_path);
    unlink(new_path);
    rmdir(players_dir);
    account_test_cleanup(&store, accounts_dir);
    return result;
}

static void test_account_rename_conflict(void) {
    char dir[] = "/tmp/mhs-rename-conflict-XXXXXX";
    ACCOUNT_STORE store = {0};
    char *first[] = {"Oldhero"}, *second[] = {"Newhero"};
    ACCOUNT a = {.id = (char *)account_test_id1,
                 .email = "one@example.com",
                 .password_hash = "$hash",
                 .characters = first,
                 .character_count = 1};
    ACCOUNT b = {.id = (char *)account_test_id2,
                 .email = "two@example.com",
                 .password_hash = "$hash",
                 .characters = second,
                 .character_count = 1};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &a) &&
                 account_store_save(&store, &b);
    bool rejected = setup && !account_store_begin_rename(&store, "Oldhero", "newhero");
    const ACCOUNT *owner = account_find_owner(&store, "Oldhero");
    ok(rejected && owner && !owner->pending_character, "a rename cannot claim another account's character name");
    account_test_cleanup(&store, dir);
}

static int account_delete_recovery_case(int mode) {
    char accounts_dir[] = "/tmp/mhs-delete-accounts-XXXXXX", players_dir[] = "/tmp/mhs-delete-players-XXXXXX";
    char old_path[512], missing[512];
    char *characters[] = {"Oldhero", "Another"};
    ACCOUNT_STORE store = {0};
    ACCOUNT account = {.id = (char *)account_test_id1,
                       .email = "one@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = characters,
                       .character_count = 2};
    if (!mkdtemp(accounts_dir) || !mkdtemp(players_dir) || !account_store_load(&store, accounts_dir) ||
        !account_store_save(&store, &account)) {
        return 0;
    }
    snprintf(old_path, sizeof(old_path), "%s/Oldhero", players_dir);
    if (mode == 3) {
        if (mkdir(old_path, 0700) != 0) {
            return 0;
        }
    } else if (mode != 1) {
        FILE *fp = fopen(old_path, "w");
        if (!fp || fclose(fp) != 0) {
            return 0;
        }
    }
    if (!account_store_begin_delete(&store, "oldhero") || !account_store_load(&store, accounts_dir)) {
        return 0;
    }
    const ACCOUNT *owner = account_find_owner(&store, "Oldhero");
    bool pending = owner && owner->pending_delete && strcasecmp(owner->pending_delete, "Oldhero") == 0;
    char *original_directory = store.directory;
    if (mode == 2) {
        snprintf(missing, sizeof(missing), "%s/missing", accounts_dir);
        store.directory = missing;
    }
    bool recovered = account_store_recover_pending(&store, players_dir);
    if (mode == 2) {
        store.directory = original_directory;
        recovered = !recovered && account_store_load(&store, accounts_dir) &&
                    account_store_recover_pending(&store, players_dir);
    }
    owner = account_find_owner(&store, "Oldhero");
    const ACCOUNT *other = account_find_owner(&store, "Another");
    bool result = pending && (mode == 3 ? !recovered && owner && owner->pending_delete
                                        : recovered && !owner && other && !other->pending_delete &&
                                              other->character_count == 1 && access(old_path, F_OK) != 0);
    if (mode == 3) {
        rmdir(old_path);
    } else {
        unlink(old_path);
    }
    rmdir(players_dir);
    account_test_cleanup(&store, accounts_dir);
    return result;
}

static void test_account_delete_requires_owned_character(void) {
    char dir[] = "/tmp/mhs-delete-owner-XXXXXX";
    ACCOUNT_STORE store = {0};
    char *characters[] = {"Oldhero"};
    ACCOUNT account = {.id = (char *)account_test_id1,
                       .email = "one@example.com",
                       .password_hash = "$hash",
                       .characters = characters,
                       .character_count = 1};
    bool setup = mkdtemp(dir) && account_store_load(&store, dir) && account_store_save(&store, &account);
    ok(setup && !account_store_begin_delete(&store, "Another"), "deletion cannot be started for an unowned character");
    account_test_cleanup(&store, dir);
}

static void run_account_tests(void) {
    ok(account_delete_recovery_case(0), "deleting a character removes its file and account association");
    ok(account_delete_recovery_case(1), "deletion recovery handles an already removed player file");
    ok(account_delete_recovery_case(2), "deletion recovery finishes after an account save failure");
    ok(account_delete_recovery_case(3), "a player-file deletion failure preserves account ownership");
    test_account_delete_requires_owned_character();
    ok(account_rename_recovery_case(0), "an interrupted rename without a new player file retains the old name");
    ok(account_rename_recovery_case(1), "a saved rename transfers ownership and removes the old file");
    ok(account_rename_recovery_case(2), "rename recovery handles an already removed old player file");
    ok(account_rename_recovery_case(3), "rename recovery completes after an account save failure");
    test_account_rename_conflict();
    test_account_creation_missing_player_directory();
    ok(account_creation_recovery_case(true), "recovery attaches a saved pending character");
    ok(account_creation_recovery_case(false), "recovery releases an unsaved pending character name");
    test_account_round_trip();
    test_account_file_format();
    test_account_owner_lookup();
    test_account_duplicate_email();
    test_account_duplicate_character();
    test_account_email_update();
    test_account_load_rejects_conflicting_files();
    test_account_failed_save_preserves_lookup();
    test_account_write_failure_preserves_lookup();
}

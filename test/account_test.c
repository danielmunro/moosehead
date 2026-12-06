#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

static void run_account_tests(void) {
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

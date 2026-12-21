#include "../src/recreate_journal.h"

static bool journal_write_file(const char *path, const char *text) {
    FILE *file = fopen(path, "w");
    if (!file) {
        return false;
    }
    bool success = fputs(text, file) >= 0;
    return fclose(file) == 0 && success;
}

static bool journal_file_is(const char *path, const char *text) {
    FILE *file = fopen(path, "r");
    if (!file) {
        return false;
    }
    char buffer[128];
    bool success = fgets(buffer, sizeof(buffer), file) && strcmp(buffer, text) == 0;
    fclose(file);
    return success;
}

static bool recreate_journal_case(int mode) {
    char directory[] = "/tmp/mhs-recreate-journal-XXXXXX";
    if (!mkdtemp(directory)) {
        return false;
    }
    char player[512], clan[512], missing[512], marker[512], backup[512];
    snprintf(player, sizeof(player), "%s/player", directory);
    snprintf(clan, sizeof(clan), "%s/clan", directory);
    snprintf(missing, sizeof(missing), "%s/hall", directory);
    snprintf(marker, sizeof(marker), "%s/.recreate-journal", directory);
    snprintf(backup, sizeof(backup), "%s/.recreate-backup-0", directory);
    const char *paths[] = {player, clan, missing};
    bool success = journal_write_file(player, "old player") && journal_write_file(clan, "old clan") &&
                   recreate_journal_begin(directory, paths, 3) == RECREATE_JOURNAL_STARTED &&
                   journal_write_file(player, "new player") && journal_write_file(clan, "new clan") &&
                   journal_write_file(missing, "new hall");
    if (mode == 0) {
        success = success && recreate_journal_recover(directory) && journal_file_is(player, "old player") &&
                  journal_file_is(clan, "old clan") && access(missing, F_OK) != 0 && access(marker, F_OK) != 0;
    } else if (mode == 1) {
        success = success && recreate_journal_finish(directory) && recreate_journal_recover(directory) &&
                  journal_file_is(player, "new player") && journal_file_is(clan, "new clan") &&
                  journal_file_is(missing, "new hall");
    } else if (mode == 2) {
        success = success && recreate_journal_begin(directory, paths, 3) == RECREATE_JOURNAL_RECOVERY_REQUIRED &&
                  recreate_journal_recover(directory) && journal_file_is(player, "old player");
    } else {
        success = success && unlink(backup) == 0 && !recreate_journal_recover(directory) && access(marker, F_OK) == 0;
    }
    unlink(player);
    unlink(clan);
    unlink(missing);
    unlink(marker);
    for (size_t i = 0; i < 8; i++) {
        snprintf(backup,
                 sizeof(backup),
                 "%s/.recreate-backup-%zu",
                 directory,
                 i);
        unlink(backup);
    }
    rmdir(directory);
    return success;
}

static bool journal_sync_failure_case(void) {
    char directory[] = "/tmp/mhs-recreate-sync-XXXXXX";
    if (!mkdtemp(directory)) {
        return false;
    }
    char player[512], marker[512];
    snprintf(player, sizeof(player), "%s/player", directory);
    snprintf(marker, sizeof(marker), "%s/.recreate-journal", directory);
    const char *paths[] = {player};
    bool success = journal_write_file(player, "old player");
    fail_directory_fsync_after = 2;
    RECREATE_JOURNAL_RESULT result = recreate_journal_begin(directory, paths, 1);
    fail_directory_fsync_after = 0;
    success = success && result == RECREATE_JOURNAL_RECOVERY_REQUIRED && access(marker, F_OK) == 0 &&
              recreate_journal_recover(directory) && journal_file_is(player, "old player");
    unlink(player);
    rmdir(directory);
    return success;
}

static void run_recreate_journal_tests(void) {
    ok(recreate_journal_case(0), "recreation recovery restores every original file and removes newly created files");
    ok(recreate_journal_case(1), "a completed recreation keeps the committed files across recovery");
    ok(recreate_journal_case(2), "an existing recreation journal cannot be overwritten");
    ok(recreate_journal_case(3), "failed recreation recovery retains its journal for retry");
    ok(journal_sync_failure_case(), "journal sync failure after rename requires recovery");
}

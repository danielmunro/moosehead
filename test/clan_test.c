#include "../src/live_edit.h"

static bool clan_checked_save_case(bool fail_rename) {
    char directory[] = "/tmp/mhs-clan-save-XXXXXX";
    if (!mkdtemp(directory)) {
        return false;
    }
    snprintf(bank_test_directory, sizeof(bank_test_directory), "%s", directory);
    bank_test_paths = true;
    clan_test_paths = true;
    CLAN_DATA clan = {0};
    CLAN_CHAR member = {0};
    clan.name = "Fixture";
    clan.members = &member;
    member.name = "Member";
    member.rank = 1;
    bool success = do_save_clan(&clan);
    if (success && fail_rename) {
        member.rank = 4;
        clan_test_fail_rename = true;
        success = !do_save_clan(&clan);
        clan_test_fail_rename = false;
    }
    char path[1024];
    snprintf(path, sizeof(path), "%s/Fixture.clan", directory);
    FILE *file = fopen(path, "r");
    char data[4096] = {0};
    if (!file) {
        success = false;
    } else {
        size_t length = fread(data, 1, sizeof(data) - 1, file);
        data[length] = '\0';
        fclose(file);
        success = success && strstr(data, "Rank 1\n") != NULL && strstr(data, "Rank 4\n") == NULL;
    }
    unlink(path);
    rmdir(directory);
    clan_test_paths = false;
    bank_test_paths = false;
    return success;
}

static bool clan_recreation_snapshot_case(int mode) {
    CLAN_DATA clan = {0};
    CLAN_CHAR departing = {0};
    CLAN_CHAR remaining = {0};
    clan.members = &departing;
    clan.tribute = 3000000;
    clan.max_tribute = 3000000;
    clan.awarded_tribute = 2000100;
    if (mode == 5) {
        clan.default_clan = CLAN_LONER;
    }
    departing.clan = &clan;
    departing.rank = mode == 2 ? MAX_RANK : 1;
    departing.award_merit = 100;
    departing.next = mode == 3 || mode == 5 ? NULL : &remaining;
    remaining.clan = &clan;
    remaining.award_merit = 200;
    CLAN_DATA snapshot = {0};
    bool prepared = clan_prepare_recreation(&snapshot, &clan, &departing);
    if (mode == 2 || mode == 3) {
        return !prepared;
    }
    if (!prepared) {
        return false;
    }
    bool success;
    if (mode == 0) {
        success = snapshot.members && !snapshot.members->next && snapshot.members != &remaining &&
                  snapshot.members->award_merit == 200 && snapshot.awarded_tribute == 2000200 &&
                  snapshot.tribute == 3000100 && snapshot.max_tribute == 3000100;
    } else {
        success = clan.members == &departing && departing.next == &remaining && departing.award_merit == 100 &&
                  remaining.award_merit == 200 && clan.tribute == 3000000 && clan.awarded_tribute == 2000100;
    }
    if (mode == 5) {
        success = !snapshot.members && clan_apply_recreation(&clan, &departing) && !clan.members;
    }
    if (mode == 4) {
        success = clan_apply_recreation(&clan, &departing) && clan.members == &remaining &&
                  clan.tribute == snapshot.tribute && clan.awarded_tribute == snapshot.awarded_tribute;
    }
    clan_free_recreation(&snapshot);
    return success;
}

static void run_clan_tests(void) {
    ok(clan_recreation_snapshot_case(0), "recreation clan snapshot recalculates tribute without the departing member");
    ok(clan_recreation_snapshot_case(1), "recreation clan snapshot leaves the live clan unchanged");
    ok(clan_recreation_snapshot_case(2), "recreation clan snapshot rejects a leader");
    ok(clan_recreation_snapshot_case(3), "recreation clan snapshot rejects the last clan member");
    ok(clan_recreation_snapshot_case(4), "applying clan departure matches the saved snapshot");
    ok(clan_recreation_snapshot_case(5), "the last loner can leave the default clan during recreation");
    ok(clan_checked_save_case(false), "clan save writes the member list");
    ok(clan_checked_save_case(true), "clan save reports rename failure and preserves the previous file");
}

static bool recreate_crash_during_clan_save(void) {
    char directory[] = "/tmp/mhs-recreate-crash-XXXXXX";
    if (!mkdtemp(directory)) {
        return false;
    }
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        snprintf(bank_test_directory, sizeof(bank_test_directory), "%s", directory);
        bank_test_paths = true;
        clan_test_paths = true;
        bank_save_test_active = true;
        bank_save_test_real = true;
        string_space = GC_MALLOC(4500000);
        top_string = string_space;
        fBootDb = false;
        DESCRIPTOR_DATA descriptor = {0};
        descriptor.host = "127.0.0.1";
        descriptor.connected = CON_PLAYING;
        char name[] = "Crashfixture";
        if (__real_load_char_obj(&descriptor, name)) {
            _exit(1);
        }
        CHAR_DATA *ch = descriptor.character;
        ch->pcdata->email = str_dup("");
        ch->race = race_lookup("human");
        ch->class = class_lookup("warrior");
        ch->level = 50;
        ch->exp = 51000;
        ch->pcdata->points = 40;
        ROOM_INDEX_DATA room = {0};
        ch->in_room = &room;
        CLAN_DATA clan = {0};
        CLAN_CHAR member = {0}, other = {0};
        clan.name = "Fixture";
        clan.members = &member;
        member.name = name;
        member.clan = &clan;
        member.rank = 1;
        member.next = &other;
        other.name = "Other";
        other.clan = &clan;
        ch->pcdata->clan_info = &member;
        if (!do_save_clan(&clan)) {
            _exit(1);
        }
        CHAR_DATA draft = {0};
        PC_DATA draft_pc = {0};
        draft.pcdata = &draft_pc;
        draft.race = race_lookup("elf");
        draft.class = class_lookup("mage");
        draft_pc.old_class = draft.class;
        draft_pc.points = 40;
        char player[1024], clan_file[1024], messages[1024];
        snprintf(player,
                 sizeof(player),
                 "%s/%s",
                 directory,
                 name);
        snprintf(clan_file, sizeof(clan_file), "%s/Fixture.clan", directory);
        snprintf(messages, sizeof(messages), "%s/Fixture.msgs", directory);
        clan_test_crash_rename = true;
        recreate_commit_files(ch,
                              &draft,
                              directory,
                              player,
                              clan_file,
                              messages);
        _exit(1);
    }
    int status;
    bool success = child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 77;
    success = success && recreate_journal_recover(directory);
    char player[1024], clan_file[1024], contents[4096] = {0};
    snprintf(player, sizeof(player), "%s/Crashfixture", directory);
    snprintf(clan_file, sizeof(clan_file), "%s/Fixture.clan", directory);
    FILE *file = fopen(player, "r");
    if (!file) {
        success = false;
    } else {
        size_t length = fread(contents, 1, sizeof(contents) - 1, file);
        contents[length] = '\0';
        fclose(file);
        success = success && strstr(contents, "Levl 50\n") && strstr(contents, "Exp  51000\n");
    }
    memset(contents, 0, sizeof(contents));
    file = fopen(clan_file, "r");
    if (!file) {
        success = false;
    } else {
        size_t length = fread(contents, 1, sizeof(contents) - 1, file);
        contents[length] = '\0';
        fclose(file);
        success = success && strstr(contents, "Member Crashfixture\n") && strstr(contents, "Member Other\n");
    }
    unlink(player);
    unlink(clan_file);
    char temporary[1024];
    snprintf(temporary, sizeof(temporary), "%s/mhstmp2", directory);
    unlink(temporary);
    rmdir(directory);
    return success;
}

static bool recreate_commit_sync_failure(void) {
    char directory[] = "/tmp/mhs-recreate-sync-commit-XXXXXX";
    if (!mkdtemp(directory)) {
        return false;
    }
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        snprintf(bank_test_directory, sizeof(bank_test_directory), "%s", directory);
        bank_test_paths = true;
        bank_save_test_active = true;
        bank_save_test_real = true;
        string_space = GC_MALLOC(4500000);
        top_string = string_space;
        fBootDb = false;
        DESCRIPTOR_DATA descriptor = {0};
        descriptor.host = "127.0.0.1";
        descriptor.connected = CON_PLAYING;
        char name[] = "Syncfixture";
        if (__real_load_char_obj(&descriptor, name)) {
            _exit(1);
        }
        CHAR_DATA *ch = descriptor.character;
        ch->pcdata->email = str_dup("");
        ch->race = race_lookup("human");
        ch->class = class_lookup("warrior");
        ch->level = 50;
        ch->exp = 51000;
        ch->pcdata->points = 40;
        ROOM_INDEX_DATA room = {0};
        ch->in_room = &room;
        CHAR_DATA draft = {0};
        PC_DATA draft_pc = {0};
        draft.pcdata = &draft_pc;
        draft.race = race_lookup("elf");
        draft.class = class_lookup("mage");
        draft_pc.old_class = draft.class;
        draft_pc.points = 40;
        char player[1024];
        snprintf(player,
                 sizeof(player),
                 "%s/%s",
                 directory,
                 name);
        fail_directory_fsync_after = 2;
        RECREATE_SAVE_RESULT result = recreate_commit_files(ch,
                                                            &draft,
                                                            directory,
                                                            player,
                                                            NULL,
                                                            NULL);
        _exit(result == RECREATE_SAVE_RECOVERY_REQUIRED ? 0 : 1);
    }
    int status;
    bool success = child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    success = success && recreate_journal_recover(directory);
    char player[1024];
    snprintf(player, sizeof(player), "%s/Syncfixture", directory);
    unlink(player);
    rmdir(directory);
    return success;
}

static void run_recreate_crash_tests(void) {
    ok(recreate_crash_during_clan_save(), "restart recovers player and clan after a crash between their saves");
    ok(recreate_commit_sync_failure(), "uncertain journal creation makes the recreation commit require recovery");
}

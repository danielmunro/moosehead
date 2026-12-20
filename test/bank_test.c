#include <limits.h>
#include "../src/bank.h"
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/interp.h"
#include "../src/reclass.h"
#include "../src/recycle.h"
#include "../src/save.h"
#include "../src/room.h"
#include "../src/object.h"
#include "../src/db.h"
#include "../src/handler.h"
#include <sys/wait.h>
#include <unistd.h>

static int coin_transaction_case(int mode) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->level = 50;
    ch->race = race_lookup("human");
    ch->gold = 5000;
    ch->silver = 1000;
    ch->vault_gold = 20;
    ch->vault_silver = 700;
    ROOM_INDEX_DATA room = {0};
    CHAR_DATA banker = {0};
    banker.act = ACT_IS_NPC | ACT_IS_CHANGER;
    room.people = &banker;
    ch->in_room = &room;
    OBJ_INDEX_DATA unsaveable_index = {0};
    OBJ_DATA unsaveable = {0};
    if (mode == 7) {
        unsaveable.pIndexData = &unsaveable_index;
        unsaveable.level = 60;
        unsaveable.wear_loc = WEAR_NONE;
        ch->carrying = &unsaveable;
    }
    bank_save_test_active = true;
    bank_save_test_success = mode != 3;
    bank_save_test_calls = 0;
    if (mode == 0) {
        char argument[] = "1000 gold";
        do_deposit(ch, argument);
    } else if (mode == 1) {
        char argument[] = "500*silver";
        do_withdraw(ch, argument);
    } else if (mode == 2) {
        char argument[] = "2147483648 gold";
        do_deposit(ch, argument);
    } else if (mode == 3) {
        char argument[] = "1000*gold";
        do_deposit(ch, argument);
    } else if (mode == 4) {
        room.people = NULL;
        char argument[] = "1000 gold";
        do_deposit(ch, argument);
    } else if (mode == 5) {
        char argument[] = "1000 gold";
        do_withdraw(ch, argument);
    } else if (mode == 6) {
        ch->vault_gold = INT_MAX;
        char argument[] = "1 gold";
        do_deposit(ch, argument);
    } else if (mode == 7) {
        char argument[] = "1 gold";
        do_deposit(ch, argument);
    }
    bool success;
    if (mode == 0) {
        success = ch->gold == 4000 && ch->vault_gold == 1020 && bank_save_test_calls == 1 &&
                  bank_save_test_candidate.gold == 4000 && bank_save_test_candidate.vault_gold == 1020;
    } else if (mode == 1) {
        success = ch->silver == 1500 && ch->vault_silver == 200 && bank_save_test_calls == 1 &&
                  bank_save_test_candidate.silver == 1500 && bank_save_test_candidate.vault_silver == 200;
    } else {
        success = ch->gold == 5000 && ch->silver == 1000 && ch->vault_gold == (mode == 6 ? INT_MAX : 20) &&
                  ch->vault_silver == 700 && bank_save_test_calls == (mode == 3 ? 1 : 0);
    }
    bank_save_test_active = false;
    if (mode == 7) {
        ch->carrying = NULL;
    }
    ch->in_room = NULL;
    free_char(ch);
    return success;
}

static int vault_command_child(int mode) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Bankfixture");
    ch->level = 50;
    ch->race = race_lookup("human");
    ROOM_INDEX_DATA room = {0};
    CHAR_DATA banker = {0};
    banker.act = ACT_IS_NPC | ACT_IS_CHANGER;
    room.people = &banker;
    ch->in_room = &room;
    OBJ_INDEX_DATA index = {0};
    index.vnum = 2222;
    index.new_format = true;
    index.item_type = ITEM_JEWELRY;
    index.name = "ring";
    index.short_descr = "a ring";
    index.description = "A ring lies here.";
    index.material = "gold";
    index.wear_flags = ITEM_TAKE;
    OBJ_DATA *obj = create_object(&index, -1, false);
    if (mode == 2 || mode == 4 || mode == 6) {
        obj->vault_owner = ch;
        ch->vault = obj;
    } else {
        obj_to_char(obj, ch);
    }
    if (mode == 3) {
        SET_BIT(obj->extra_flags, ITEM_NODROP);
    } else if (mode == 5) {
        obj->timer = 5;
    } else if (mode == 6) {
        obj->level = 60;
    } else if (mode == 7) {
        OBJ_DATA *nested = create_object(&index, -1, false);
        SET_BIT(nested->extra_flags, ITEM_NODROP);
        obj_to_obj(nested, obj);
    } else if (mode == 9 || mode == 10) {
        obj->link_name = str_dup(mode == 9 ? "Bankfixture" : "Someoneelse");
    } else if (mode == 11) {
        obj->material = str_dup("silver");
    } else if (mode == 12 || mode == 13) {
        obj->item_type = mode == 12 ? ITEM_CORPSE_PC : ITEM_CORPSE_NPC;
    } else if (mode == 14) {
        OBJ_DATA *corpse = create_object(&index, -1, false);
        corpse->item_type = ITEM_CORPSE_NPC;
        obj_to_obj(corpse, obj);
    }
    if (mode == 8) {
        for (int i = 0; i < 50; i++) {
            OBJ_DATA *stored = create_object(&index, -1, false);
            stored->vault_owner = ch;
            stored->next_content = ch->vault;
            ch->vault = stored;
        }
    }
    bank_save_test_active = true;
    bank_save_test_success = mode != 1 && mode != 4;
    bank_save_test_calls = 0;
    char store[] = "store ring", retrieve[] = "retrieve ring";
    do_vault(ch, mode == 2 || mode == 4 || mode == 6 ? retrieve : store);
    bool success;
    if (mode == 0 || mode == 3 || mode == 5 || mode == 7 || mode == 9 || mode == 11) {
        success = ch->vault == obj && !ch->carrying && obj->vault_owner == ch && bank_save_test_calls == 1 &&
                  bank_save_test_vault_objects == 1 && bank_save_test_carried_objects == 0;
    } else if (mode == 1) {
        success = ch->carrying == obj && !ch->vault && obj->carried_by == ch && bank_save_test_calls == 1;
    } else if (mode == 2) {
        success = ch->carrying == obj && !ch->vault && obj->carried_by == ch && bank_save_test_calls == 1 &&
                  bank_save_test_vault_objects == 0 && bank_save_test_carried_objects == 1;
    } else if (mode == 4 || mode == 6) {
        success =
            ch->vault == obj && !ch->carrying && obj->vault_owner == ch && bank_save_test_calls == (mode == 4 ? 1 : 0);
    } else if (mode == 8) {
        success = ch->carrying == obj && ch->vault && bank_save_test_calls == 0;
    } else {
        success = ch->carrying == obj && !ch->vault && bank_save_test_calls == 0;
    }
    bank_save_test_active = false;
    ch->in_room = NULL;
    free_char(ch);
    return success ? 0 : 1;
}

static bool vault_command_case(int mode) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(vault_command_child(mode));
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static int commodity_command_child(int mode) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->level = 50;
    ch->race = race_lookup("human");
    SET_BIT(ch->act, PLR_HOLYLIGHT);
    ROOM_INDEX_DATA room = {0};
    CHAR_DATA banker = {0};
    banker.act = ACT_IS_NPC | ACT_IS_CHANGER;
    room.people = &banker;
    ch->in_room = &room;
    OBJ_INDEX_DATA index = {0};
    index.vnum = OBJ_VNUM_EGG;
    index.new_format = true;
    index.item_type = ITEM_GEM;
    index.name = "jeweled egg";
    index.short_descr = "a jeweled egg";
    index.description = "An egg lies here.";
    index.material = "gem";
    index.wear_flags = ITEM_TAKE;
    index.weight = 1;
    index.cost = 100;
    int hash = index.vnum % MAX_KEY_HASH;
    OBJ_INDEX_DATA *old_index = obj_index_hash[hash];
    index.next = old_index;
    obj_index_hash[hash] = &index;
    OBJ_DATA *egg = NULL;
    if (mode <= 2 || mode == 5) {
        egg = create_object(&index, 0, false);
        obj_to_char(egg, ch);
    } else {
        ch->pcdata->bank_eggs = 2;
    }
    if (mode == 5) {
        egg->cost++;
    }
    bank_save_test_active = true;
    bank_save_test_success = mode != 1 && mode != 4;
    bank_save_test_calls = 0;
    char old_deposit[] = "eggs 1", new_deposit[] = "1*egg", withdrawal[] = "all.egg";
    if (mode <= 2 || mode == 5) {
        do_deposit(ch, mode == 2 ? new_deposit : old_deposit);
    } else {
        do_withdraw(ch, withdrawal);
    }
    bool success;
    if (mode == 0 || mode == 2) {
        success = ch->pcdata->bank_eggs == 1 && !ch->carrying && bank_save_test_calls == 1 &&
                  bank_save_test_eggs == 1 && bank_save_test_carried_objects == 0;
    } else if (mode == 1) {
        success = ch->pcdata->bank_eggs == 0 && ch->carrying == egg && bank_save_test_calls == 1;
    } else if (mode == 3) {
        success = ch->pcdata->bank_eggs == 0 && ch->carrying && ch->carrying->next_content &&
                  bank_save_test_calls == 1 && bank_save_test_eggs == 0 && bank_save_test_carried_objects == 2;
    } else if (mode == 4) {
        success = ch->pcdata->bank_eggs == 2 && !ch->carrying && bank_save_test_calls == 1;
    } else {
        success = ch->pcdata->bank_eggs == 0 && ch->carrying == egg && bank_save_test_calls == 0;
    }
    bank_save_test_active = false;
    ch->in_room = NULL;
    free_char(ch);
    obj_index_hash[hash] = old_index;
    return success ? 0 : 1;
}

static bool commodity_command_case(int mode) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(commodity_command_child(mode));
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static int brick_command_child(int mode) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->level = 50;
    ch->race = race_lookup("human");
    SET_BIT(ch->act, PLR_HOLYLIGHT);
    ROOM_INDEX_DATA room = {0};
    CHAR_DATA banker = {0};
    banker.act = ACT_IS_NPC | ACT_IS_CHANGER;
    room.people = &banker;
    ch->in_room = &room;
    OBJ_INDEX_DATA index = {0};
    index.vnum = OBJ_VNUM_BRICK;
    index.new_format = true;
    index.item_type = ITEM_GEM;
    index.name = "platinum brick";
    index.short_descr = "a platinum brick";
    index.description = "A brick lies here.";
    index.material = "platinum";
    index.wear_flags = ITEM_TAKE;
    index.weight = 5;
    index.cost = 100;
    int hash = index.vnum % MAX_KEY_HASH;
    index.next = obj_index_hash[hash];
    obj_index_hash[hash] = &index;
    if (mode == 0) {
        obj_to_char(create_object(&index, 0, false), ch);
    } else {
        ch->pcdata->bank_bricks = 2;
    }
    if (mode == 3) {
        ch->carry_weight = can_carry_w(ch);
    }
    bank_save_test_active = true;
    bank_save_test_success = mode != 2;
    bank_save_test_calls = 0;
    if (mode == 0) {
        char argument[] = "1*brick";
        do_deposit(ch, argument);
    } else {
        char argument[] = "all.brick";
        do_withdraw(ch, argument);
    }
    bool success;
    if (mode == 0) {
        success =
            ch->pcdata->bank_bricks == 1 && !ch->carrying && bank_save_test_calls == 1 && bank_save_test_bricks == 1;
    } else if (mode == 1) {
        success = ch->pcdata->bank_bricks == 0 && ch->carrying && ch->carrying->next_content &&
                  bank_save_test_calls == 1 && bank_save_test_bricks == 0;
    } else {
        success = ch->pcdata->bank_bricks == 2 && !ch->carrying && bank_save_test_calls == (mode == 2 ? 1 : 0);
    }
    return success ? 0 : 1;
}

static bool brick_command_case(int mode) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(brick_command_child(mode));
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static int money_change_child(bool silver) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Customer");
    ch->level = 10;
    ch->race = race_lookup("human");
    ROOM_INDEX_DATA room = {0};
    room.light = 1;
    CHAR_DATA *banker = new_char();
    banker->act = ACT_IS_NPC | ACT_IS_CHANGER;
    banker->name = str_dup("otho");
    banker->short_descr = str_dup("Otho");
    banker->level = 25;
    banker->in_room = &room;
    ch->in_room = &room;
    room.people = ch;
    ch->next_in_room = banker;
    char silver_command[] = "250 silver otho", gold_command[] = "1 gold otho";
    ch->silver = silver ? 250 : 0;
    ch->gold = silver ? 0 : 1;
    do_give(ch, silver ? silver_command : gold_command);
    bool success = silver ? ch->gold == 2 && ch->silver == 37 : ch->gold == 0 && ch->silver == 95;
    return success ? 0 : 1;
}

static bool money_change_case(bool silver) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(money_change_child(silver));
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

extern char *string_space;
extern char *top_string;

static int bank_persist_child(int mode) {
    char directory[] = "/tmp/mhs-bank-persist-XXXXXX";
    if (!mkdtemp(directory)) {
        return 1;
    }
    snprintf(bank_test_directory, sizeof(bank_test_directory), "%s", directory);
    bank_test_paths = true;
    bank_save_test_active = true;
    bank_save_test_real = true;
    string_space = GC_MALLOC(4500000);
    top_string = string_space;
    fBootDb = false;
    DESCRIPTOR_DATA descriptor = {0};
    descriptor.connected = CON_PLAYING;
    descriptor.host = "127.0.0.1";
    descriptor.outsize = 2048;
    descriptor.outbuf = GC_MALLOC(descriptor.outsize);
    char name[] = "Bankfixture";
    if (__real_load_char_obj(&descriptor, name)) {
        return 1;
    }
    CHAR_DATA *ch = descriptor.character;
    ch->pcdata->email = str_dup("");
    ch->level = 50;
    ch->gold = 1000;
    ch->played = 123456;
    if (mode == 9 || mode == 10 || mode == 11 || mode == 12) {
        ch->pcdata->pwd = str_dup(crypt("test-password", "ab"));
    }
    SET_BIT(ch->act, PLR_HOLYLIGHT);
    ROOM_INDEX_DATA room = {0};
    CHAR_DATA banker = {0};
    banker.act = ACT_IS_NPC | ACT_IS_CHANGER;
    room.people = &banker;
    room.light = 1;
    ch->in_room = &room;
    MOB_INDEX_DATA pet_index = {0};
    CHAR_DATA pet = {0};
    if (mode == 13) {
        pet.pIndexData = &pet_index;
        pet.name = "test pet";
        pet.position = POS_SLEEPING;
        pet.in_room = &room;
        ch->pet = &pet;
        bank_test_fail_rename = true;
        if (!freopen("/dev/null", "w", stderr)) {
            return 1;
        }
        BANK_SNAPSHOT snapshot;
        if (!reclass_prepare(&snapshot, ch, class_lookup("druid"))) {
            return 1;
        }
        bool saved = save_char_obj(&snapshot.character);
        bank_snapshot_free(&snapshot);
        bank_test_fail_rename = false;
        rmdir(directory);
        return !saved && pet.position == POS_SLEEPING ? 0 : 1;
    }
    OBJ_INDEX_DATA index = {0};
    index.vnum = (mode == 2 || mode == 5 || mode == 6) ? OBJ_VNUM_EGG : 2222;
    index.new_format = true;
    index.item_type = (mode == 2 || mode == 5 || mode == 6) ? ITEM_GEM : ITEM_JEWELRY;
    index.name = (mode == 2 || mode == 5 || mode == 6) ? "egg" : "ring";
    index.short_descr = (mode == 2 || mode == 5 || mode == 6) ? "an egg" : "a ring";
    index.description = "An item lies here.";
    index.material = "gold";
    index.wear_flags = ITEM_TAKE;
    index.weight = 1;
    index.cost = 100;
    int hash = index.vnum % MAX_KEY_HASH;
    index.next = obj_index_hash[hash];
    obj_index_hash[hash] = &index;
    if (mode == 1 || mode == 2 || mode == 3 || mode == 7 || mode == 8 || mode == 9 || mode == 10 || mode == 11 ||
        mode == 12) {
        OBJ_DATA *obj = create_object(&index, -1, false);
        obj_to_char(obj, ch);
    }
    if (mode == 5 || mode == 6) {
        ch->pcdata->bank_eggs = 2;
    }
    if (mode == 3 || mode == 4 || mode == 6 || mode == 8) {
        if (!__real_save_char_obj(ch) || !freopen("/dev/null", "w", stderr)) {
            return 1;
        }
        bank_test_fail_rename = true;
    }
    if (mode == 0 || mode == 4) {
        char argument[] = "500 gold";
        do_deposit(ch, argument);
    } else if (mode == 1 || mode == 3) {
        char argument[] = "store ring";
        do_vault(ch, argument);
    } else if (mode == 2) {
        char argument[] = "1*egg";
        do_deposit(ch, argument);
    } else if (mode == 5 || mode == 6) {
        char argument[] = "all.egg";
        do_withdraw(ch, argument);
    } else {
        BANK_SNAPSHOT snapshot;
        if (!reclass_prepare(&snapshot, ch, class_lookup("druid"))) {
            return 1;
        }
        bool saved = save_char_obj(&snapshot.character);
        bank_snapshot_free(&snapshot);
        if (saved != (mode != 8)) {
            return 1;
        }
    }
    bank_test_fail_rename = false;
    DESCRIPTOR_DATA restored = {0};
    restored.host = "127.0.0.1";
    bool found = __real_load_char_obj(&restored, name);
    CHAR_DATA *loaded = restored.character;
    bool success;
    if (mode == 9 || mode == 10 || mode == 11 || mode == 12) {
        restored.connected = CON_GET_OLD_PASSWORD;
        restored.outsize = 4096;
        restored.outbuf = GC_MALLOC(restored.outsize);
        restored.outbuf[0] = '\0';
        loaded->desc = &restored;
        descriptor_list = &restored;
        char_list = NULL;
        if (mode == 12) {
            char *characters[] = {name};
            ACCOUNT account = {.id = "0123456789abcdef0123456789abcdef",
                               .email = "fixture@example.com",
                               .password_hash = "hash",
                               .verified = true,
                               .characters = characters,
                               .character_count = 1};
            if (!account_store_load(&accounts, directory) || !account_store_save(&accounts, &account)) {
                return 1;
            }
            accounts_ready = true;
            snprintf(restored.account_id, sizeof(restored.account_id), "%s", account.id);
            restored.character = NULL;
            restored.connected = CON_GET_NAME;
            char select_name[] = "Bankfixture";
            nanny(&restored, select_name);
            loaded = restored.character;
        } else {
            char password[] = "test-password";
            nanny(&restored, password);
        }
        success = restored.connected == CON_DEFAULT_CHOICE && restored.reclass_creation;
        if (success && mode != 10) {
            char defaults[] = "n", stat[] = "wis";
            creation_input(&restored, defaults);
            creation_input(&restored, stat);
            if (mode == 11) {
                if (!freopen("/dev/null", "w", stderr)) {
                    return 1;
                }
                bank_test_fail_rename = true;
            }
            bool committed = commit_reclass_creation(&restored);
            bank_test_fail_rename = false;
            success = restored.connected == CON_READ_MOTD && loaded->pcdata->old_class == CLASS_MAGE &&
                      committed == (mode != 11) && restored.reclass_creation == (mode == 11);
        }
        DESCRIPTOR_DATA reread = {0};
        reread.host = "127.0.0.1";
        success = success && __real_load_char_obj(&reread, name) && reread.character->vault &&
                  reread.character->vault_gold == 1000 &&
                  (!!IS_SET(reread.character->act, PLR_RECLASS) == (mode == 10 || mode == 11));
        descriptor_list = NULL;
    } else if (mode == 0) {
        success = found && loaded->gold == 500 && loaded->vault_gold == 500;
    } else if (mode == 1) {
        success = found && loaded->vault && loaded->vault->pIndexData == &index && !loaded->carrying;
    } else if (mode == 2) {
        success = found && loaded->pcdata->bank_eggs == 1 && !loaded->carrying;
    } else if (mode == 3) {
        success = found && loaded->carrying && !loaded->vault && ch->carrying && !ch->vault;
    } else if (mode == 4) {
        success = found && loaded->gold == 1000 && loaded->vault_gold == 0 && ch->gold == 1000 && ch->vault_gold == 0;
    } else if (mode == 5) {
        success = found && loaded->pcdata->bank_eggs == 0 && loaded->carrying && loaded->carrying->next_content &&
                  !loaded->carrying->next_content->next_content;
    } else if (mode == 6) {
        success =
            found && loaded->pcdata->bank_eggs == 2 && !loaded->carrying && ch->pcdata->bank_eggs == 2 && !ch->carrying;
    } else if (mode == 7) {
        success = found && loaded->vault && !loaded->carrying && loaded->vault_gold == 1000 && loaded->gold == 0 &&
                  IS_SET(loaded->act, PLR_RECLASS) && loaded->class == class_lookup("druid") &&
                  loaded->played >= 123456 && ch->carrying && ch->gold == 1000;
    } else {
        success = found && loaded->carrying && !loaded->vault && loaded->gold == 1000 && loaded->vault_gold == 0 &&
                  ch->carrying && ch->gold == 1000;
    }
    char path[1024];
    snprintf(path,
             sizeof(path),
             "%s/%s",
             directory,
             name);
    unlink(path);
    if (mode == 12) {
        snprintf(path, sizeof(path), "%s/0123456789abcdef0123456789abcdef.acct", directory);
        unlink(path);
        account_store_clear(&accounts);
    }
    rmdir(directory);
    return success ? 0 : 1;
}

static bool bank_persist_case(int mode) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(bank_persist_child(mode));
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool reclass_bank_case(int mode) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    OBJ_INDEX_DATA index = {0};
    OBJ_DATA carried = {0}, nested = {0}, existing[49] = {0};
    ch.pcdata = &pc;
    ch.level = 50;
    ch.name = "Bankfixture";
    ch.gold = 123;
    ch.silver = 456;
    ch.vault_gold = 10;
    ch.vault_silver = 20;
    ch.carrying = &carried;
    carried.pIndexData = &index;
    carried.carried_by = &ch;
    carried.wear_loc = WEAR_BODY;
    carried.contains = &nested;
    nested.pIndexData = &index;
    nested.wear_loc = WEAR_NONE;
    if (mode == 1) {
        SET_BIT(nested.extra_flags, ITEM_MELT_DROP);
    } else if (mode == 2) {
        ch.vault_gold = INT_MAX;
    } else if (mode == 4) {
        SET_BIT(carried.extra_flags, ITEM_NOREMOVE);
    } else if (mode == 3) {
        ch.vault = &existing[0];
        for (int i = 0; i < 48; i++) {
            existing[i].next_content = &existing[i + 1];
        }
    }
    BANK_SNAPSHOT snapshot;
    bool prepared = bank_prepare_reclass(&snapshot, &ch);
    if (mode != 0) {
        return !prepared && ch.carrying == &carried && ch.gold == 123;
    }
    bool correct = prepared && !snapshot.character.carrying && snapshot.character.vault &&
                   snapshot.character.vault->wear_loc == WEAR_NONE && snapshot.character.vault->contains == &nested &&
                   snapshot.character.vault_gold == 133 && snapshot.character.vault_silver == 476 &&
                   snapshot.character.gold == 0 && snapshot.character.silver == 0 && ch.carrying == &carried &&
                   carried.wear_loc == WEAR_BODY && ch.gold == 123 && ch.vault_gold == 10;
    if (prepared) {
        bank_snapshot_free(&snapshot);
    }
    return correct;
}

static bool reclass_reset_case(int mode) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    ch.pcdata = &pc;
    ch.name = "Reclassfixture";
    ch.race = race_lookup("human");
    ch.class = CLASS_MAGE;
    ch.level = 51;
    ch.played = 123456;
    ch.gold = 100;
    ch.practice = 80;
    ch.exp = 500000;
    pc.learned[0] = 90;
    pc.old_learned[0] = 95;
    BANK_SNAPSHOT snapshot;
    int new_class = class_lookup("druid");
    bool prepared = reclass_prepare(&snapshot, &ch, new_class);
    if (!prepared) {
        return false;
    }
    bool success;
    if (mode == 0) {
        success = snapshot.character.class == new_class && snapshot.pcdata.old_class == CLASS_MAGE &&
                  IS_SET(snapshot.character.act, PLR_RECLASS) && snapshot.character.level == 1;
    } else if (mode == 1) {
        success = snapshot.character.played == 123456 && ch.played == 123456;
    } else if (mode == 2) {
        success = snapshot.character.gold == 0 && snapshot.character.vault_gold == 100;
    } else if (mode == 4) {
        success = snapshot.pcdata.old_learned[0] == 0;
    } else {
        success = ch.class == CLASS_MAGE && ch.level == 51 && ch.exp == 500000 && ch.practice == 80 && ch.gold == 100 &&
                  pc.learned[0] == 90;
    }
    bank_snapshot_free(&snapshot);
    return success;
}

static bool reclass_completion_case(bool save_succeeds) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    DESCRIPTOR_DATA descriptor = {0};
    ch.pcdata = &pc;
    descriptor.character = &ch;
    descriptor.reclass_creation = true;
    bank_save_test_active = true;
    bank_save_test_success = save_succeeds;
    bank_save_test_real = false;
    bank_save_test_calls = 0;
    bool result = commit_reclass_creation(&descriptor);
    bank_save_test_active = false;
    return result == save_succeeds && descriptor.reclass_creation != save_succeeds && bank_save_test_calls == 1;
}

void reclass(CHAR_DATA *ch, int class, bool fPenalty);

static bool reclass_handoff_case(bool save_succeeds) {
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
        return false;
    }
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Reclassfixture");
    ch->race = race_lookup("human");
    ch->class = CLASS_MAGE;
    ch->level = 51;
    ch->gold = 100;
    AREA_DATA area = {.nplayer = 1};
    ROOM_INDEX_DATA room = {.area = &area};
    ch->in_room = &room;
    room.people = ch;
    DESCRIPTOR_DATA *descriptor = new_descriptor();
    descriptor->descriptor = sockets[0];
    descriptor->host = str_dup("localhost");
    descriptor->connected = CON_PLAYING;
    descriptor->character = ch;
    descriptor->outsize = 2048;
    descriptor->outbuf = GC_MALLOC(descriptor->outsize);
    descriptor->outbuf[0] = '\0';
    ch->desc = descriptor;
    descriptor_list = descriptor;
    char_list = ch;
    bank_save_test_active = true;
    bank_save_test_success = save_succeeds;
    bank_save_test_real = false;
    bank_save_test_calls = 0;
    char argument[] = "druid";
    do_reclass(ch, argument);
    bool success = bank_save_test_calls == 1 &&
                   (save_succeeds ? char_list == NULL && descriptor_list == NULL &&
                                        IS_SET(bank_save_test_candidate.act, PLR_RECLASS) &&
                                        bank_save_test_candidate.vault_gold == 100
                                  : char_list == ch && descriptor_list == descriptor && ch->level == 51 &&
                                        ch->class == CLASS_MAGE && ch->gold == 100);
    close(sockets[1]);
    return success;
}

static bool reclass_handoff_test(bool save_succeeds) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(reclass_handoff_case(save_succeeds) ? 0 : 1);
    }
    int status;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool reclass_eligibility_case(int mode) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Reclassfixture");
    ch->race = race_lookup("human");
    ch->class = mode == 1 ? class_lookup("warrior") : CLASS_MAGE;
    ch->level = mode == 0 ? 25 : 51;
    ROOM_INDEX_DATA room = {0};
    ch->in_room = &room;
    DESCRIPTOR_DATA *descriptor = new_descriptor();
    descriptor->host = str_dup("localhost");
    descriptor->connected = CON_PLAYING;
    descriptor->character = ch;
    descriptor->outsize = 2048;
    descriptor->outbuf = GC_MALLOC(descriptor->outsize);
    descriptor->outbuf[0] = '\0';
    ch->desc = descriptor;
    CHAR_DATA pet = {0};
    OBJ_DATA equipment = {0};
    if (mode == 2) {
        ch->fighting = &pet;
    } else if (mode == 3) {
        ch->pet = &pet;
        pet.in_room = ch->in_room;
        pet.carrying = &equipment;
    } else if (mode == 4) {
        ch->pcdata->quit_time = 4;
    } else if (mode == 5) {
        ch->pcdata->corpse_timer = 3;
    }
    bank_save_test_active = true;
    bank_save_test_calls = 0;
    char argument[] = "druid";
    do_reclass(ch, argument);
    bank_save_test_active = false;
    return bank_save_test_calls == 0 && ch->level == (mode == 0 ? 25 : 51) && ch->desc == descriptor;
}

static void run_bank_tests(void) {
    ok(reclass_eligibility_case(0), "reclass rejects characters below the minimum level");
    ok(reclass_eligibility_case(1), "reclass rejects a class incompatible with its origin");
    ok(reclass_eligibility_case(2), "reclass rejects characters in combat");
    ok(reclass_eligibility_case(3), "reclass rejects pets carrying equipment");
    ok(reclass_eligibility_case(4), "reclass respects the combat logout timer");
    ok(reclass_eligibility_case(5), "reclass waits for a returning corpse");
    ok(reclass_handoff_test(true), "successful reclass saves the pending state before disconnecting");
    ok(reclass_handoff_test(false), "failed reclass save leaves the live character connected and unchanged");
    ok(reclass_completion_case(true), "completed reclass is saved before its recovery state is cleared");
    ok(reclass_completion_case(false), "failed completion retains the reclass recovery state");
    ok(reclass_reset_case(0), "reclass candidate records the pending class and origin");
    ok(reclass_reset_case(1), "reclass candidate preserves accumulated playtime");
    ok(reclass_reset_case(2), "reclass candidate banks carried currency");
    ok(reclass_reset_case(3), "reclass candidate leaves live progression unchanged");
    ok(reclass_reset_case(4), "reclass clears pre-prefresh skill history");
    ok(reclass_bank_case(0), "reclass bank candidate preserves worn and nested items and live state");
    ok(reclass_bank_case(1), "reclass bank candidate rejects a restricted nested item");
    ok(reclass_bank_case(2), "reclass bank candidate rejects currency overflow");
    ok(reclass_bank_case(3), "reclass bank candidate rejects insufficient vault capacity");
    ok(reclass_bank_case(4), "reclass bank candidate rejects worn non-removable equipment");
    ok(coin_transaction_case(0), "gold deposit saves the candidate balance before applying it");
    ok(coin_transaction_case(1), "silver withdrawal accepts quantity syntax and saves the candidate balance");
    ok(coin_transaction_case(2), "oversized currency amounts are rejected");
    ok(coin_transaction_case(3), "failed currency save leaves the live balances unchanged");
    ok(coin_transaction_case(4), "currency transactions require a banker");
    ok(coin_transaction_case(5), "currency withdrawal rejects an insufficient balance");
    ok(coin_transaction_case(6), "currency deposit rejects balance overflow");
    ok(coin_transaction_case(7), "bank transaction rejects inventory that would be omitted from the save");
    ok(vault_command_case(0), "vault store moves an item after saving");
    ok(vault_command_case(1), "failed vault store leaves the item in inventory");
    ok(vault_command_case(2), "vault retrieve moves an item after saving");
    ok(vault_command_case(3), "vault stores no-drop items");
    ok(vault_command_case(4), "failed vault retrieval leaves the item stored");
    ok(vault_command_case(5), "vault stores items with active expiration timers");
    ok(vault_command_case(6), "vault preserves items that inventory saving would omit");
    ok(vault_command_case(7), "vault stores containers containing no-drop items");
    ok(vault_command_case(8), "vault refuses items when all 50 slots are occupied");
    ok(vault_command_case(9), "vault stores items linked to its owner");
    ok(vault_command_case(10), "vault refuses items linked to someone else");
    ok(vault_command_case(11), "vault stores items with modified materials");
    ok(vault_command_case(12), "vault refuses player corpses");
    ok(vault_command_case(13), "vault refuses mob corpses");
    ok(vault_command_case(14), "vault refuses containers holding corpses");
    ok(commodity_command_case(0), "legacy egg deposit saves before consuming the item");
    ok(commodity_command_case(1), "failed egg deposit preserves item and balance");
    ok(commodity_command_case(2), "egg deposit accepts quantity syntax");
    ok(commodity_command_case(3), "egg withdrawal accepts all syntax and saves before transfer");
    ok(commodity_command_case(4), "failed egg withdrawal preserves the balance");
    ok(commodity_command_case(5), "egg deposit refuses modified items");
    ok(brick_command_case(0), "brick deposit accepts quantity syntax");
    ok(brick_command_case(1), "brick withdrawal accepts all syntax");
    ok(brick_command_case(2), "failed brick withdrawal preserves its balance");
    ok(brick_command_case(3), "brick withdrawal respects carry weight");
    ok(money_change_case(true), "money changers exchange silver for gold and silver remainder");
    ok(money_change_case(false), "money changers exchange gold for silver");
    ok(bank_persist_case(0), "gold deposits survive a player-file save and reload");
    ok(bank_persist_case(1), "vault deposits survive a player-file save and reload");
    ok(bank_persist_case(2), "egg deposits survive a player-file save and reload");
    ok(bank_persist_case(3), "failed vault save preserves both live and saved inventory");
    ok(bank_persist_case(4), "failed currency save preserves both live and saved balances");
    ok(bank_persist_case(5), "egg withdrawals survive a player-file save and reload");
    ok(bank_persist_case(6), "failed egg withdrawal preserves live and saved balances");
    ok(bank_persist_case(7), "reclass bank candidate persists possessions without modifying the live character");
    ok(bank_persist_case(8), "failed reclass candidate save preserves live and saved possessions");
    ok(bank_persist_case(9), "pending reclass resumes through login and saves completed creation");
    ok(bank_persist_case(10), "interrupted reclass creation retains the pending player file");
    ok(bank_persist_case(11), "failed completed-creation save retains the pending player file");
    ok(bank_persist_case(12), "account-owned pending reclass resumes and completes creation");
    ok(bank_persist_case(13), "failed reclass save leaves the pet's position unchanged");
}

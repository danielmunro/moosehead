#include <limits.h>
#include "../src/affect.h"
#include "../src/bank.h"
#include "../src/birthsign.h"
#include "../src/character.h"
#include "../src/comm.h"
#include "../src/interp.h"
#include "../src/reclass.h"
#include "../src/recreate.h"
#include "../src/live_edit.h"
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
    if (mode == 0 || mode == 3) {
        success = ch->gold == 4000 && ch->vault_gold == 1020;
    } else if (mode == 1) {
        success = ch->silver == 1500 && ch->vault_silver == 200;
    } else if (mode == 7) {
        success = ch->gold == 4999 && ch->vault_gold == 21;
    } else {
        success = ch->gold == 5000 && ch->silver == 1000 && ch->vault_gold == (mode == 6 ? INT_MAX : 20) &&
                  ch->vault_silver == 700;
    }
    success = success && bank_save_test_calls == 0;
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
    if (mode == 2 || mode == 4 || mode == 6 || mode == 17) {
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
    } else if (mode == 15) {
        SET_BIT(obj->extra_flags, ITEM_MELT_DROP);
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
    char store[] = "put ring", retrieve[] = "get ring";
    char old_store[] = "store ring", old_retrieve[] = "retrieve ring";
    if (mode == 16 || mode == 17) {
        do_vault(ch, mode == 16 ? old_store : old_retrieve);
    } else {
        do_vault(ch, mode == 2 || mode == 4 || mode == 6 ? retrieve : store);
    }
    bool success;
    if (mode == 15) {
        bool stored = ch->vault == obj && IS_OBJ_STAT(obj, ITEM_MELT_DROP);
        do_vault(ch, retrieve);
        success = stored && ch->carrying == obj && !ch->vault && IS_OBJ_STAT(obj, ITEM_MELT_DROP);
    } else if (mode == 0 || mode == 1 || mode == 3 || mode == 5 || mode == 7 || mode == 9 || mode == 11) {
        success = ch->vault == obj && !ch->carrying && obj->vault_owner == ch;
    } else if (mode == 2 || mode == 4) {
        success = ch->carrying == obj && !ch->vault && obj->carried_by == ch;
    } else if (mode == 6 || mode == 17) {
        success = ch->vault == obj && !ch->carrying && obj->vault_owner == ch;
    } else if (mode == 8) {
        success = ch->carrying == obj && ch->vault;
    } else {
        success = ch->carrying == obj && !ch->vault;
    }
    success = success && bank_save_test_calls == 0;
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
    if (mode <= 2) {
        success = ch->pcdata->bank_eggs == 1 && !ch->carrying;
    } else if (mode == 3 || mode == 4) {
        success = ch->pcdata->bank_eggs == 0 && ch->carrying && ch->carrying->next_content;
    } else {
        success = ch->pcdata->bank_eggs == 0 && ch->carrying == egg;
    }
    success = success && bank_save_test_calls == 0;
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
        success = ch->pcdata->bank_bricks == 1 && !ch->carrying;
    } else if (mode == 1 || mode == 2) {
        success = ch->pcdata->bank_bricks == 0 && ch->carrying && ch->carrying->next_content;
    } else {
        success = ch->pcdata->bank_bricks == 2 && !ch->carrying;
    }
    success = success && bank_save_test_calls == 0;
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

static int shard_command_child(int mode) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Shardtest");
    ch->level = 50;
    ch->race = race_lookup("human");
    SET_BIT(ch->act, PLR_HOLYLIGHT);
    ROOM_INDEX_DATA room = {0};
    CHAR_DATA banker = {0};
    banker.act = ACT_IS_NPC | ACT_IS_CHANGER;
    room.people = &banker;
    ch->in_room = &room;
    OBJ_INDEX_DATA indexes[3] = {0};
    const int vnums[] = {OBJ_VNUM_SHARD, OBJ_VNUM_EGG, OBJ_VNUM_BRICK};
    const char *names[] = {"jewelled shard", "jewelled egg", "platinum brick"};
    for (int i = 0; i < 3; i++) {
        indexes[i].vnum = vnums[i];
        indexes[i].new_format = true;
        indexes[i].item_type = ITEM_GEM;
        indexes[i].name = (char *)names[i];
        indexes[i].short_descr = (char *)names[i];
        indexes[i].description = (char *)names[i];
        indexes[i].material = "diamond";
        indexes[i].wear_flags = ITEM_TAKE;
        indexes[i].weight = 5;
        indexes[i].cost = 100000;
        if (i == 0) {
            indexes[i].extra_flags = ITEM_NONMETAL | ITEM_NOLOCATE | ITEM_SELL_EXTRACT | ITEM_BURN_PROOF;
        }
        int hash = indexes[i].vnum % MAX_KEY_HASH;
        indexes[i].next = obj_index_hash[hash];
        obj_index_hash[hash] = &indexes[i];
    }
    bool depositing = mode <= 4 || mode == 9 || mode == 10 || mode == 12 || mode == 13;
    if (depositing) {
        for (int i = 0; i < 3; i++) {
            obj_to_char(create_object(&indexes[0], 0, false), ch);
        }
        if (mode == 3) {
            ch->carrying->timer = 2;
        } else if (mode == 4) {
            ch->pcdata->bank_shards = INT_MAX;
        } else if (mode == 9) {
            room.people = NULL;
        } else if (mode == 10 || mode == 12) {
            obj_to_char(create_object(&indexes[1], 0, false), ch);
            obj_to_char(create_object(&indexes[2], 0, false), ch);
            if (mode == 12) {
                ch->carrying->cost++;
            }
        }
    } else {
        ch->pcdata->bank_shards = 3;
        if (mode == 8) {
            ch->carry_weight = can_carry_w(ch);
        } else if (mode == 11) {
            ch->pcdata->bank_eggs = 1;
            ch->pcdata->bank_bricks = 1;
        }
    }
    bank_save_test_active = true;
    bank_save_test_calls = 0;
    char two[] = "2*shard", all_shards[] = "all.shard", old[] = "shards 2", too_many[] = "4*shard", all[] = "all";
    if (depositing) {
        do_deposit(ch, mode == 1 ? all_shards : mode == 2 ? old : mode == 10 || mode == 12 || mode == 13 ? all : two);
    } else {
        do_withdraw(ch, mode == 6 ? all_shards : mode == 7 ? too_many : mode == 11 || mode == 14 ? all : two);
    }
    int carried = 0;
    for (OBJ_DATA *obj = ch->carrying; obj; obj = obj->next_content) {
        carried++;
    }
    bool success = bank_save_test_calls == 0;
    if (mode == 0 || mode == 2) {
        success = success && ch->pcdata->bank_shards == 2 && carried == 1;
    } else if (mode == 1 || mode == 13) {
        success = success && ch->pcdata->bank_shards == 3 && carried == 0;
    } else if (mode == 3 || mode == 9) {
        success = success && ch->pcdata->bank_shards == 0 && carried == 3;
    } else if (mode == 4) {
        success = success && ch->pcdata->bank_shards == INT_MAX && carried == 3;
    } else if (mode == 5) {
        success = success && ch->pcdata->bank_shards == 1 && carried == 2;
    } else if (mode == 6 || mode == 14) {
        success = success && ch->pcdata->bank_shards == 0 && carried == 3;
    } else if (mode == 7 || mode == 8) {
        success = success && ch->pcdata->bank_shards == 3 && carried == 0;
    } else if (mode == 10) {
        success = success && ch->pcdata->bank_shards == 3 && ch->pcdata->bank_eggs == 1 &&
                  ch->pcdata->bank_bricks == 1 && carried == 0;
    } else if (mode == 11) {
        success = success && ch->pcdata->bank_shards == 0 && ch->pcdata->bank_eggs == 0 &&
                  ch->pcdata->bank_bricks == 0 && carried == 5;
    } else if (mode == 12) {
        success = success && ch->pcdata->bank_shards == 0 && ch->pcdata->bank_eggs == 0 &&
                  ch->pcdata->bank_bricks == 0 && carried == 5;
    }
    return success ? 0 : 1;
}

static bool shard_command_case(int mode) {
    fflush(NULL);
    pid_t child = fork();
    if (child == 0) {
        _exit(shard_command_child(mode));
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
    if (mode == 7 || mode == 14) {
        ch->pcdata->bank_shards = 5;
    }
    if (mode == 40 || mode == 41) {
        ch->pcdata->bank_shards = mode == 40 ? 42 : 0;
        if (!__real_save_char_obj(ch)) {
            return 1;
        }
        DESCRIPTOR_DATA reread = {0};
        reread.host = "127.0.0.1";
        bool success =
            __real_load_char_obj(&reread, name) && reread.character->pcdata->bank_shards == (mode == 40 ? 42 : 0);
        char path[1024];
        snprintf(path,
                 sizeof(path),
                 "%s/%s",
                 directory,
                 name);
        unlink(path);
        rmdir(directory);
        return success ? 0 : 1;
    }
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
    CLAN_DATA clan_fixture = {0};
    CLAN_CHAR clan_member = {0}, clan_other = {0};
    if (mode == 20 || mode == 21 || mode == 25 || mode == 28) {
        clan_test_paths = true;
        clan_fixture.name = "Fixture";
        clan_fixture.members = &clan_member;
        clan_member.name = name;
        clan_member.clan = &clan_fixture;
        clan_member.rank = 1;
        clan_member.next = mode == 28 ? NULL : &clan_other;
        clan_fixture.default_clan = mode == 28 ? CLAN_LONER : 0;
        clan_other.name = "Other";
        clan_other.clan = &clan_fixture;
        clan_other.rank = 1;
        ch->pcdata->clan_info = &clan_member;
        if (!do_save_clan(&clan_fixture)) {
            return 1;
        }
    }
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
    if (mode == 32) {
        char gods[1024], god_file[1024], player_path[1024];
        snprintf(gods, sizeof(gods), "%s/gods", directory);
        snprintf(god_file,
                 sizeof(god_file),
                 "%s/gods/%s",
                 directory,
                 name);
        snprintf(player_path,
                 sizeof(player_path),
                 "%s/%s",
                 directory,
                 name);
        if (mkdir(gods, 0700) != 0) {
            return 1;
        }
        FILE *file = fopen(god_file, "w");
        if (!file || fputs("old immortal listing\n", file) < 0 || fclose(file) != 0) {
            return 1;
        }
        ch->level = 60;
        ch->trust = 60;
        ch->exp = 51000;
        ch->pcdata->points = 40;
        CHAR_DATA draft = {0};
        PC_DATA draft_pc = {0};
        draft.pcdata = &draft_pc;
        draft.race = race_lookup("human");
        draft.class = class_lookup("warrior");
        draft_pc.old_class = draft.class;
        draft_pc.points = 40;
        RECREATE_SAVE_RESULT result = recreate_commit_files(ch,
                                                            &draft,
                                                            directory,
                                                            player_path,
                                                            NULL,
                                                            NULL);
        DESCRIPTOR_DATA restored = {0};
        restored.host = "127.0.0.1";
        bool success = result == RECREATE_SAVE_OK && access(god_file, F_OK) != 0 &&
                       __real_load_char_obj(&restored, name) && restored.character->level == 1 &&
                       restored.character->trust == 0 && ch->level == 60 && ch->trust == 60;
        unlink(player_path);
        unlink(god_file);
        rmdir(gods);
        rmdir(directory);
        return success ? 0 : 1;
    }
    if (mode == 30 || mode == 31) {
        const char *race_name = mode == 30 ? "mutant" : "smurf";
        ch->race = race_lookup(race_name);
        if (!__real_save_char_obj(ch)) {
            return 1;
        }
        DESCRIPTOR_DATA restored = {0};
        restored.host = "127.0.0.1";
        bool success = __real_load_char_obj(&restored, name) && restored.character->race == race_lookup(race_name);
        char path[1024];
        snprintf(path,
                 sizeof(path),
                 "%s/%s",
                 directory,
                 name);
        unlink(path);
        rmdir(directory);
        return success ? 0 : 1;
    }
    if (mode == 26) {
        OBJ_DATA *item = create_object(&index, -1, false);
        item->level = 5;
        item->condition = 80;
        SET_BIT(item->extra_flags, ITEM_NODROP);
        obj_to_char(item, ch);
        ch->exp = 51000;
        if (!__real_save_char_obj(ch)) {
            return 1;
        }
        char path[1024], data[32768];
        snprintf(path,
                 sizeof(path),
                 "%s/%s",
                 directory,
                 name);
        FILE *file = fopen(path, "r");
        if (!file) {
            return 1;
        }
        size_t length = fread(data, 1, sizeof(data) - 1, file);
        data[length] = '\0';
        fclose(file);
        char *version = strstr(data, "Vers 33\n");
        if (!version) {
            return 1;
        }
        version[5] = '1';
        version[6] = '9';
        const char *newer_fields[] = {"\nKill ", "\nSteal ", "\nAttr ", "\nAMod "};
        for (size_t i = 0; i < sizeof(newer_fields) / sizeof(newer_fields[0]); i++) {
            char *field = strstr(data, newer_fields[i]);
            if (field) {
                char *end = strchr(field + 1, '\n');
                if (end) {
                    memmove(field, end, strlen(end) + 1);
                }
            }
        }
        file = fopen(path, "w");
        if (!file || fputs(data, file) < 0 || fclose(file) != 0) {
            return 1;
        }
        DESCRIPTOR_DATA restored = {0};
        restored.host = "127.0.0.1";
        bool found = __real_load_char_obj(&restored, name);
        CHAR_DATA *loaded = restored.character;
        bool success = found && loaded->pcdata->recreate_required && !IS_SET(loaded->mhs, MHS_PREFRESHED) &&
                       loaded->exp == 51000 && loaded->carrying && loaded->carrying->level == 5 &&
                       loaded->carrying->condition == 80 && IS_OBJ_STAT(loaded->carrying, ITEM_NODROP);
        if (success) {
            success = __real_save_char_obj(loaded);
        }
        if (success) {
            DESCRIPTOR_DATA reread = {0};
            reread.host = "127.0.0.1";
            success = __real_load_char_obj(&reread, name) && reread.character->pcdata->recreate_required &&
                      reread.character->exp == 51000 && reread.character->carrying &&
                      reread.character->carrying->condition == 80;
        }
        unlink(path);
        rmdir(directory);
        return success ? 0 : 1;
    }
    if (mode == 16 || mode == 17) {
        index.item_type = ITEM_CONTAINER;
        pet_index.vnum = 9876;
        pet_index.new_format = true;
        pet_index.act = ACT_IS_NPC;
        pet_index.player_name = "fixturepet";
        pet_index.short_descr = "a pet";
        pet_index.long_descr = "A pet is here.";
        pet_index.description = "A pet.";
        pet_index.race = race_lookup("human");
        int pet_hash = pet_index.vnum % MAX_KEY_HASH;
        pet_index.next = mob_index_hash[pet_hash];
        mob_index_hash[pet_hash] = &pet_index;
        pet.pIndexData = &pet_index;
        pet.name = pet_index.player_name;
        pet.short_descr = pet_index.short_descr;
        pet.long_descr = pet_index.long_descr;
        pet.description = pet_index.description;
        pet.act = ACT_IS_NPC;
        pet.race = pet_index.race;
        ROOM_INDEX_DATA remote_room = {0};
        pet.in_room = mode == 17 ? &remote_room : &room;
        ch->pet = &pet;
        OBJ_DATA *outer = create_object(&index, -1, false);
        OBJ_DATA *inner = create_object(&index, -1, false);
        inner->link_name = str_dup(name);
        pet.carrying = outer;
        outer->carried_by = &pet;
        obj_to_obj(inner, outer);
        if (mode == 17) {
            OBJ_DATA *carried = create_object(&index, -1, false);
            carried->item_type = ITEM_JEWELRY;
            carried->level = 100;
            obj_to_char(carried, ch);
        }
        if (!(mode == 17 ? save_recreation_baseline(ch) : __real_save_char_obj(ch))) {
            return 1;
        }
        DESCRIPTOR_DATA restored = {0};
        restored.host = "127.0.0.1";
        bool loaded = __real_load_char_obj(&restored, name);
        bool success = loaded && restored.character->pet && restored.character->pet->carrying &&
                       restored.character->pet->carrying->contains &&
                       restored.character->pet->carrying->contains->link_name &&
                       strcmp(restored.character->pet->carrying->contains->link_name, name) == 0 &&
                       (mode == 17 ? restored.character->carrying && restored.character->carrying->level == 100 &&
                                         pet.in_room == &remote_room && ch->carrying
                                   : !restored.character->carrying);
        char path[1024];
        snprintf(path,
                 sizeof(path),
                 "%s/%s",
                 directory,
                 name);
        unlink(path);
        rmdir(directory);
        return success ? 0 : 1;
    }
    if (mode == 1 || mode == 2 || mode == 3 || mode == 7 || mode == 8 || mode == 9 || mode == 10 || mode == 11 ||
        mode == 12 || mode == 14 || mode == 15 || mode == 18 || mode == 19 || mode == 20 || mode == 21 || mode == 22 ||
        mode == 23 || mode == 24 || mode == 25 || mode == 27 || mode == 28 || mode == 29 || mode == 33 || mode == 34 ||
        mode == 35 || mode == 36 || mode == 37 || mode == 38 || mode == 39) {
        OBJ_DATA *obj = create_object(&index, -1, false);
        if (mode == 36) {
            SET_BIT(obj->extra_flags, ITEM_MELT_DROP);
        }
        obj_to_char(obj, ch);
    }
    if (mode == 27) {
        AREA_DATA area = {0};
        area.name = "Test area";
        room.area = &area;
        room.name = "Test room";
        room.description = "A quiet test room.";
        room.vnum = ROOM_VNUM_TEMPLE;
        room.people = NULL;
        room.next = room_index_hash[room.vnum % MAX_KEY_HASH];
        room_index_hash[room.vnum % MAX_KEY_HASH] = &room;
        ch->next = NULL;
        ch->pcdata->recreate_required = true;
        ch->pcdata->points = 40;
        ch->exp = 51000;
        char_list = NULL;
        descriptor_list = &descriptor;
        descriptor.connected = CON_READ_MOTD;
        char enter[] = "";
        nanny(&descriptor, enter);
        bool success = descriptor.connected == CON_GET_SURNAME && descriptor.recreate_original == ch &&
                       ch->recreation_suspended && ch->pcdata->recreate_required;
        if (success) {
            char cancel[] = "cancel";
            nanny(&descriptor, cancel);
            success = descriptor.character == ch && descriptor.connected == CON_PLAYING &&
                      ch->pcdata->recreate_required && !ch->recreation_suspended;
        }
        char path[1024];
        snprintf(path,
                 sizeof(path),
                 "%s/%s",
                 directory,
                 name);
        unlink(path);
        rmdir(directory);
        return success ? 0 : 1;
    }
    if (mode == 24 || mode == 25 || mode == 29 || mode == 37 || mode == 38 || mode == 39) {
        if (mode == 38 || mode == 39) {
            for (int sn = 0; sn < MAX_SKILL && skill_table[sn].name; sn++) {
                if (skill_table[sn].pgsn) {
                    *skill_table[sn].pgsn = sn;
                }
            }
        }
        AREA_DATA area = {0};
        AFFECT_DATA wall = {0};
        if (mode == 37) {
            wall.type = gsn_wall_fire;
            room.affected = &wall;
            ch->hit = 1;
        }
        area.name = "Test area";
        area.nplayer = 1;
        room.area = &area;
        room.name = "Test room";
        room.description = "A quiet test room.";
        room.vnum = ROOM_VNUM_TEMPLE;
        room.people = ch;
        room.next = room_index_hash[room.vnum % MAX_KEY_HASH];
        room_index_hash[room.vnum % MAX_KEY_HASH] = &room;
        ROOM_INDEX_DATA clan_room = {0};
        if (mode == 25) {
            clan_room.area = &area;
            clan_room.vnum = -12345;
            clan_room.people = ch;
            room.people = NULL;
            ch->in_room = &clan_room;
        }
        ch->next = NULL;
        ch->exp = 51000;
        ch->pcdata->points = 40;
        char_list = ch;
        descriptor_list = &descriptor;
        if (mode == 25) {
            clan_first = &clan_fixture;
        }
        recreate_commit_test_paths = true;
        strcpy(descriptor.inbuf, "unintended input\n");
        char command[] = "recreate";
        interpret(ch, command);
        bool success = descriptor.recreate_original == ch && descriptor.inbuf[0] == '\0';
        char surname[] = "Newname", race[] = "human", sex[] = "male", class_name[] = "warrior";
        char defaults[] = "n", stat[] = "str", yes[] = "yes";
        if (success) {
            nanny(&descriptor, surname);
            nanny(&descriptor, race);
            nanny(&descriptor, sex);
            char birthsign[] = "dragon";
            nanny(&descriptor, class_name);
            if (mode == 29 || mode == 38 || mode == 39) {
                char customize[] = "y", alignment[] = "good", done[] = "done", weapon[] = "sword", deity[] = "mojo";
                nanny(&descriptor, customize);
                nanny(&descriptor, alignment);
                nanny(&descriptor, done);
                nanny(&descriptor, weapon);
                nanny(&descriptor, yes);
                nanny(&descriptor, birthsign);
                nanny(&descriptor, stat);
                nanny(&descriptor, deity);
            } else {
                nanny(&descriptor, defaults);
                nanny(&descriptor, yes);
                nanny(&descriptor, birthsign);
                strcpy(descriptor.inbuf, "yes\n");
                nanny(&descriptor, stat);
            }
            success = descriptor.connected == CON_RECREATE_CONFIRM && descriptor.inbuf[0] == '\0';
        }
        if (success) {
            nanny(&descriptor, yes);
            success = descriptor.connected == CON_PLAYING && descriptor.character && descriptor.character->level == 1 &&
                      descriptor.character->exp == 51000 && descriptor.character->vault &&
                      descriptor.character->carrying && descriptor.character->vault_gold == 1000 &&
                      !descriptor.recreate_original &&
                      (mode != 25 || (clan_fixture.members == &clan_other && !descriptor.character->pcdata->clan_info &&
                                      descriptor.character->in_room == &room)) &&
                      (mode != 29 || descriptor.character->alignment == 750);
            if (success && mode == 38) {
                CHAR_DATA *created = descriptor.character;
                success = get_eq_char(created, WEAR_LIGHT) && get_eq_char(created, WEAR_BODY) &&
                          get_eq_char(created, WEAR_WIELD) && get_eq_char(created, WEAR_SHIELD) &&
                          get_eq_char(created, WEAR_WIELD)->pIndexData->vnum == OBJ_VNUM_SCHOOL_SWORD;
            } else if (success && mode == 39) {
                success = descriptor.character->pcdata->learned[gsn_sword] == 80;
            }
        }
        recreate_commit_test_paths = false;
        if (mode == 25) {
            char clan_path[1024];
            snprintf(clan_path, sizeof(clan_path), "%s/Fixture.clan", directory);
            unlink(clan_path);
            clan_test_paths = false;
        }
        char path[1024];
        snprintf(path,
                 sizeof(path),
                 "%s/%s",
                 directory,
                 name);
        unlink(path);
        rmdir(directory);
        return success ? 0 : 1;
    }
    if (mode == 22 || mode == 23 || mode == 33 || mode == 34 || mode == 35) {
        AREA_DATA area = {0};
        area.nplayer = 1;
        room.area = &area;
        room.people = ch;
        ch->next = NULL;
        char_list = ch;
        OBJ_DATA *pet_item = NULL;
        if (mode == 33) {
            pet_index.vnum = 9876;
            pet_index.player_name = "fixturepet";
            pet_index.short_descr = "a pet";
            pet_index.long_descr = "A pet is here.";
            pet_index.description = "A pet.";
            pet.pIndexData = &pet_index;
            pet.name = pet_index.player_name;
            pet.short_descr = pet_index.short_descr;
            pet.long_descr = pet_index.long_descr;
            pet.description = pet_index.description;
            pet.act = ACT_IS_NPC;
            pet.master = ch;
            pet.in_room = &room;
            pet_item = create_object(&index, -1, false);
            pet.carrying = pet_item;
            pet_item->carried_by = &pet;
            ch->pet = &pet;
            ch->next = &pet;
            ch->next_in_room = &pet;
        }
        OBJ_DATA vault_items[VAULT_CAPACITY] = {0};
        if (mode == 34) {
            for (int i = 0; i < VAULT_CAPACITY - 1; i++) {
                vault_items[i].next_content = &vault_items[i + 1];
            }
            ch->vault = vault_items;
        } else if (mode == 35) {
            ch->carrying->item_type = ITEM_CORPSE_NPC;
        }
        descriptor.outtop = 0;
        descriptor.outbuf[0] = '\0';
        bank_test_fail_rename = mode == 23;
        if (mode == 23 && !freopen("/dev/null", "w", stderr)) {
            return 1;
        }
        bool started = recreate_begin(ch);
        bank_test_fail_rename = false;
        bool success;
        if (mode == 22 && started) {
            success = descriptor.recreate_original == ch && descriptor.character != ch &&
                      descriptor.connected == CON_GET_SURNAME && ch->recreation_suspended && !char_list;
            char cancel[] = "cancel";
            nanny(&descriptor, cancel);
            success = success && descriptor.character == ch && descriptor.connected == CON_PLAYING &&
                      !ch->recreation_suspended && char_list == ch && room.people == ch && ch->carrying;
        } else if (mode == 33 && started) {
            descriptor_list = &descriptor;
            descriptor.outtop = 0;
            descriptor.descriptor = -1;
            close_socket(&descriptor);
            success = !ch->desc && !ch->recreation_suspended && !pet.recreation_suspended && char_list == &pet &&
                      pet.next == ch && room.people == &pet && pet.next_in_room == ch && ch->pet == &pet &&
                      pet.carrying == pet_item && ch->carrying;
        } else if (mode == 34 || mode == 35) {
            success = !started && strstr(descriptor.outbuf, mode == 34 ? "does not have enough room" : "a ring") &&
                      descriptor.character == ch && ch->carrying;
        } else {
            success = mode == 23 && !started && descriptor.character == ch && descriptor.connected == CON_PLAYING &&
                      !ch->recreation_suspended && char_list == ch && room.people == ch && ch->carrying &&
                      strstr(descriptor.outbuf, "could not be saved");
        }
        char path[1024];
        snprintf(path,
                 sizeof(path),
                 "%s/%s",
                 directory,
                 name);
        unlink(path);
        rmdir(directory);
        return success ? 0 : 1;
    }
    if (mode == 5 || mode == 6) {
        ch->pcdata->bank_eggs = 2;
    }
    if (mode == 14 || mode == 15 || mode == 18 || mode == 19 || mode == 20 || mode == 21 || mode == 28) {
        ch->exp = 51000;
        ch->pcdata->points = 40;
        ch->pcdata->learned[0] = 90;
        ch->pcdata->old_learned[0] = 80;
    }
    if (mode == 3 || mode == 4 || mode == 6 || mode == 8 || mode == 15) {
        if (!__real_save_char_obj(ch) || !freopen("/dev/null", "w", stderr)) {
            return 1;
        }
        bank_test_fail_rename = true;
    }
    if (mode == 18 || mode == 19 || mode == 20 || mode == 21 || mode == 28) {
        CHAR_DATA draft = {0};
        PC_DATA draft_pc = {0};
        draft.pcdata = &draft_pc;
        draft.race = race_lookup("elf");
        draft.class = class_lookup("mage");
        draft_pc.old_class = draft.class;
        draft_pc.points = 40;
        draft_pc.surname = "Newname";
        char player_path[1024];
        snprintf(player_path,
                 sizeof(player_path),
                 "%s/%s",
                 directory,
                 name);
        char clan_path[1024], messages_path[1024];
        snprintf(clan_path, sizeof(clan_path), "%s/Fixture.clan", directory);
        snprintf(messages_path, sizeof(messages_path), "%s/Fixture.msgs", directory);
        bank_test_fail_rename_at = mode == 19 ? 2 : 0;
        clan_test_fail_rename = mode == 21;
        RECREATE_SAVE_RESULT result = recreate_commit_files(ch,
                                                            &draft,
                                                            directory,
                                                            player_path,
                                                            mode >= 20 ? clan_path : NULL,
                                                            mode >= 20 ? messages_path : NULL);
        bank_test_fail_rename_at = 0;
        clan_test_fail_rename = false;
        if (result != ((mode == 18 || mode == 20 || mode == 28) ? RECREATE_SAVE_OK : RECREATE_SAVE_FAILED)) {
            return 1;
        }
    } else if (mode == 0 || mode == 4) {
        char argument[] = "500 gold";
        do_deposit(ch, argument);
    } else if (mode == 1 || mode == 3 || mode == 36) {
        char argument[] = "put ring";
        do_vault(ch, argument);
    } else if (mode == 2) {
        char argument[] = "1*egg";
        do_deposit(ch, argument);
    } else if (mode == 5 || mode == 6) {
        char argument[] = "all.egg";
        do_withdraw(ch, argument);
    } else if (mode == 14 || mode == 15) {
        CHAR_DATA draft = {0};
        PC_DATA draft_pc = {0};
        draft.pcdata = &draft_pc;
        draft.race = race_lookup("elf");
        draft.class = class_lookup("mage");
        draft_pc.old_class = draft.class;
        draft_pc.points = 40;
        draft_pc.surname = "Newname";
        draft_pc.learned[0] = 1;
        BANK_SNAPSHOT snapshot;
        if (!recreate_prepare(&snapshot, ch, &draft)) {
            return 1;
        }
        bool saved = save_char_obj(&snapshot.character);
        bank_snapshot_free(&snapshot);
        if (saved != (mode == 14)) {
            return 1;
        }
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
    if ((mode == 0 || mode == 1 || mode == 2 || mode == 5 || mode == 36) && !__real_save_char_obj(ch)) {
        return 1;
    }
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
    } else if (mode == 36) {
        success = found && loaded->vault && IS_OBJ_STAT(loaded->vault, ITEM_MELT_DROP) && !loaded->carrying;
    } else if (mode == 2) {
        success = found && loaded->pcdata->bank_eggs == 1 && !loaded->carrying;
    } else if (mode == 3) {
        success = found && loaded->carrying && !loaded->vault && !ch->carrying && ch->vault;
    } else if (mode == 4) {
        success = found && loaded->gold == 1000 && loaded->vault_gold == 0 && ch->gold == 500 && ch->vault_gold == 500;
    } else if (mode == 5) {
        success = found && loaded->pcdata->bank_eggs == 0 && loaded->carrying && loaded->carrying->next_content &&
                  !loaded->carrying->next_content->next_content;
    } else if (mode == 6) {
        success =
            found && loaded->pcdata->bank_eggs == 2 && !loaded->carrying && ch->pcdata->bank_eggs == 0 && ch->carrying;
    } else if (mode == 28) {
        char clan_path[1024], contents[4096] = {0};
        snprintf(clan_path, sizeof(clan_path), "%s/Fixture.clan", directory);
        FILE *clan_file = fopen(clan_path, "r");
        size_t length = clan_file ? fread(contents, 1, sizeof(contents) - 1, clan_file) : 0;
        if (clan_file) {
            fclose(clan_file);
        }
        contents[length] = '\0';
        success = found && loaded->level == 1 && clan_file && !strstr(contents, "Member Bankfixture") &&
                  clan_fixture.members == &clan_member;
        unlink(clan_path);
        clan_test_paths = false;
    } else if (mode == 20 || mode == 21) {
        char clan_path[1024], contents[4096] = {0};
        snprintf(clan_path, sizeof(clan_path), "%s/Fixture.clan", directory);
        FILE *clan_file = fopen(clan_path, "r");
        size_t length = clan_file ? fread(contents, 1, sizeof(contents) - 1, clan_file) : 0;
        if (clan_file) {
            fclose(clan_file);
        }
        contents[length] = '\0';
        success = found && clan_file && clan_fixture.members == &clan_member && clan_member.next == &clan_other &&
                  (mode == 20 ? loaded->level == 1 && loaded->vault && !strstr(contents, "Member Bankfixture") &&
                                    strstr(contents, "Member Other")
                              : loaded->level == 50 && loaded->carrying && strstr(contents, "Member Bankfixture"));
        unlink(clan_path);
        clan_test_paths = false;
    } else if (mode == 18) {
        success = found && loaded->level == 1 && loaded->race == race_lookup("elf") && loaded->exp == 51000 &&
                  loaded->vault && loaded->carrying && loaded->vault_gold == 1000 && ch->carrying && ch->gold == 1000;
    } else if (mode == 19) {
        success = found && loaded->level == 50 && loaded->carrying && !loaded->vault && loaded->gold == 1000 &&
                  ch->level == 50 && ch->carrying && ch->gold == 1000;
    } else if (mode == 14) {
        success = found && loaded->level == 1 && loaded->race == race_lookup("elf") && loaded->exp == 51000 &&
                  loaded->pcdata->bank_shards == 5 && loaded->vault && !loaded->carrying &&
                  loaded->vault_gold == 1000 && loaded->gold == 0 && loaded->pcdata->old_learned[0] == 0 &&
                  ch->carrying && ch->gold == 1000;
    } else if (mode == 15) {
        success = found && loaded->level == 50 && loaded->carrying && !loaded->vault && loaded->gold == 1000 &&
                  ch->level == 50 && ch->carrying && ch->gold == 1000;
    } else if (mode == 7) {
        success = found && loaded->vault && !loaded->carrying && loaded->vault_gold == 1000 && loaded->gold == 0 &&
                  loaded->pcdata->bank_shards == 5 && IS_SET(loaded->act, PLR_RECLASS) &&
                  loaded->class == class_lookup("druid") && loaded->played >= 123456 && ch->carrying &&
                  ch->gold == 1000;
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

static bool transition_bank_case(int mode, bool recreate) {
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
        SET_BIT(nested.extra_flags, ITEM_INVENTORY);
    } else if (mode == 5) {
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
    bool prepared = recreate ? bank_prepare_recreate(&snapshot, &ch) : bank_prepare_reclass(&snapshot, &ch);
    if (mode != 0 && mode != 5) {
        return !prepared && ch.carrying == &carried && ch.gold == 123;
    }
    bool correct = prepared && !snapshot.character.carrying && snapshot.character.vault &&
                   snapshot.character.vault->wear_loc == WEAR_NONE && snapshot.character.vault->contains == &nested &&
                   (mode != 5 || IS_OBJ_STAT(snapshot.character.vault->contains, ITEM_MELT_DROP)) &&
                   snapshot.character.vault_gold == 133 && snapshot.character.vault_silver == 476 &&
                   snapshot.character.gold == 0 && snapshot.character.silver == 0 && ch.carrying == &carried &&
                   carried.wear_loc == WEAR_BODY && ch.gold == 123 && ch.vault_gold == 10;
    if (prepared) {
        bank_snapshot_free(&snapshot);
    }
    return correct;
}

static bool recreate_bank_no_remove_case(void) {
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    OBJ_INDEX_DATA index = {0};
    OBJ_DATA worn = {0};
    ch.pcdata = &pc;
    ch.name = "Bankfixture";
    ch.carrying = &worn;
    worn.pIndexData = &index;
    worn.carried_by = &ch;
    worn.wear_loc = WEAR_BODY;
    SET_BIT(worn.extra_flags, ITEM_NOREMOVE);
    BANK_SNAPSHOT snapshot;
    bool prepared = bank_prepare_recreate(&snapshot, &ch);
    if (!prepared) {
        return false;
    }
    bool success = snapshot.character.carrying == NULL && snapshot.character.vault &&
                   snapshot.character.vault->wear_loc == WEAR_NONE &&
                   IS_OBJ_STAT(snapshot.character.vault, ITEM_NOREMOVE) && ch.carrying == &worn &&
                   worn.wear_loc == WEAR_BODY;
    bank_snapshot_free(&snapshot);
    return success;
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
    if (mode == 5) {
        pc.birthsign = BIRTHSIGN_WINTER;
        pc.birth_hp_bonus = 51;
        ch.max_hit = 251;
    }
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
    } else if (mode == 5) {
        success = snapshot.pcdata.birthsign == BIRTHSIGN_WINTER && snapshot.character.max_hit == 21 &&
                  snapshot.pcdata.perm_hit == 20;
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
    ok(reclass_reset_case(5), "reclass preserves the birthsign and recalculates its level-one resource bonus");
    ok(transition_bank_case(0, false), "reclass bank candidate preserves worn and nested items and live state");
    ok(transition_bank_case(1, false), "reclass bank candidate rejects a restricted nested item");
    ok(transition_bank_case(2, false), "reclass bank candidate rejects currency overflow");
    ok(transition_bank_case(3, false), "reclass bank candidate rejects insufficient vault capacity");
    ok(transition_bank_case(4, false), "reclass bank candidate rejects worn non-removable equipment");
    ok(transition_bank_case(0, true), "recreation bank candidate preserves worn and nested items and live state");
    ok(transition_bank_case(1, true), "recreation bank candidate rejects a restricted nested item");
    ok(transition_bank_case(5, true), "recreation banks nested melt-on-drop items without changing their flag");
    ok(transition_bank_case(2, true), "recreation bank candidate rejects currency overflow");
    ok(transition_bank_case(3, true), "recreation bank candidate rejects insufficient vault capacity");
    ok(recreate_bank_no_remove_case(), "recreation can bank worn non-removable equipment without changing the player");
    ok(coin_transaction_case(0), "gold deposit updates balances without saving");
    ok(coin_transaction_case(1), "silver withdrawal accepts quantity syntax without saving");
    ok(coin_transaction_case(2), "oversized currency amounts are rejected");
    ok(coin_transaction_case(3), "gold deposit does not depend on a save");
    ok(coin_transaction_case(4), "currency transactions require a banker");
    ok(coin_transaction_case(5), "currency withdrawal rejects an insufficient balance");
    ok(coin_transaction_case(6), "currency deposit rejects balance overflow");
    ok(coin_transaction_case(7), "bank deposit works while carrying an item omitted from normal saves");
    ok(vault_command_case(0), "vault put moves an item without saving");
    ok(vault_command_case(1), "vault put does not depend on a save");
    ok(vault_command_case(2), "vault get moves an item without saving");
    ok(vault_command_case(16), "vault store is no longer accepted");
    ok(vault_command_case(17), "vault retrieve is no longer accepted");
    ok(vault_command_case(3), "vault stores no-drop items");
    ok(vault_command_case(4), "vault retrieval does not depend on a save");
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
    ok(vault_command_case(15), "melt-on-drop items can be stored and retrieved with their flag intact");
    ok(commodity_command_case(0), "legacy egg deposit consumes the item without saving");
    ok(commodity_command_case(1), "egg deposit does not depend on a save");
    ok(commodity_command_case(2), "egg deposit accepts quantity syntax");
    ok(commodity_command_case(3), "egg withdrawal accepts all syntax without saving");
    ok(commodity_command_case(4), "egg withdrawal does not depend on a save");
    ok(commodity_command_case(5), "egg deposit refuses modified items");
    ok(brick_command_case(0), "brick deposit accepts quantity syntax");
    ok(brick_command_case(1), "brick withdrawal accepts all syntax");
    ok(brick_command_case(2), "brick withdrawal does not depend on a save");
    ok(brick_command_case(3), "brick withdrawal respects carry weight");
    ok(shard_command_case(0), "deposit accepts a shard quantity");
    ok(shard_command_case(1), "deposit accepts all.shard");
    ok(shard_command_case(2), "deposit accepts the legacy shard quantity form");
    ok(shard_command_case(3), "deposit rejects modified shards");
    ok(shard_command_case(4), "deposit rejects shard balance overflow");
    ok(shard_command_case(5), "withdraw accepts a shard quantity");
    ok(shard_command_case(6), "withdraw accepts all.shard");
    ok(shard_command_case(7), "withdraw rejects an insufficient shard balance");
    ok(shard_command_case(8), "shard withdrawal respects carry weight");
    ok(shard_command_case(9), "shard deposits require a banker");
    ok(shard_command_case(10), "deposit all includes shards, eggs and bricks");
    ok(shard_command_case(11), "withdraw all includes shards, eggs and bricks");
    ok(shard_command_case(12), "a modified commodity prevents an entire mixed deposit");
    ok(shard_command_case(13), "deposit all works when shards are the only commodity");
    ok(shard_command_case(14), "withdraw all works when shards are the only commodity");
    ok(money_change_case(true), "money changers exchange silver for gold and silver remainder");
    ok(money_change_case(false), "money changers exchange gold for silver");
    ok(bank_persist_case(40), "shard balances survive a player-file save and reload");
    ok(bank_persist_case(41), "player files without shards load with a zero shard balance");
    ok(bank_persist_case(0), "gold deposits survive a player-file save and reload");
    ok(bank_persist_case(1), "vault deposits survive a player-file save and reload");
    ok(bank_persist_case(36), "melt-on-drop vault deposits retain their flag after save and reload");
    ok(bank_persist_case(2), "egg deposits survive a player-file save and reload");
    ok(bank_persist_case(3), "vault changes remain in memory until the next save");
    ok(bank_persist_case(4), "coin changes remain in memory until the next save");
    ok(bank_persist_case(5), "egg withdrawals survive a player-file save and reload");
    ok(bank_persist_case(6), "egg changes remain in memory until the next save");
    ok(bank_persist_case(7), "reclass bank candidate persists possessions without modifying the live character");
    ok(bank_persist_case(8), "failed reclass candidate save preserves live and saved possessions");
    ok(bank_persist_case(9), "pending reclass resumes through login and saves completed creation");
    ok(bank_persist_case(10), "interrupted reclass creation retains the pending player file");
    ok(bank_persist_case(11), "failed completed-creation save retains the pending player file");
    ok(bank_persist_case(12), "account-owned pending reclass resumes and completes creation");
    ok(bank_persist_case(13), "failed reclass save leaves the pet's position unchanged");
    ok(bank_persist_case(14), "recreation candidate saves and reloads its build, experience, and vault");
    ok(bank_persist_case(15), "failed recreation candidate save preserves the original player file");
    ok(bank_persist_case(16), "player save restores nested items carried by a pet");
    ok(bank_persist_case(17), "recreation baseline preserves normally filtered inventory and a remote pet");
    ok(bank_persist_case(18), "recreation commit saves the new player and possessions");
    ok(bank_persist_case(19), "failed recreation commit restores the original player file");
    ok(bank_persist_case(20), "recreation commit saves player and clan without mutating the live clan");
    ok(bank_persist_case(21), "failed clan save restores both original player and clan files");
    ok(bank_persist_case(22), "recreation begins an isolated draft and cancellation restores the character");
    ok(bank_persist_case(23), "failed recreation baseline save restores the live character");
    ok(bank_persist_case(24), "a confirmed recreation returns the rebuilt character to the game");
    ok(bank_persist_case(25), "a confirmed clan recreation removes membership and moves the player to recall");
    ok(bank_persist_case(37), "recreation commits safely when the original room has a wall of fire");
    ok(bank_persist_case(29), "customized recreation preserves its alignment and chosen build");
    ok(bank_persist_case(38), "recreated characters receive the outfit including their chosen weapon");
    ok(bank_persist_case(39), "recreated characters retain 80 percent in their chosen weapon skill");
    ok(bank_persist_case(26), "legacy characters retain XP and item properties while marked for recreation");
    ok(bank_persist_case(27), "legacy login offers normal recreation and cancellation preserves its requirement");
    ok(bank_persist_case(28), "recreation removes a last loner record without deleting the default clan");
    ok(bank_persist_case(30), "saving and loading a legacy mutant preserves its race");
    ok(bank_persist_case(31), "saving and loading a legacy smurf preserves its race");
    ok(bank_persist_case(32), "recreating an immortal removes the immortal listing and saves mortal trust");
    ok(bank_persist_case(33), "disconnecting during recreation restores the original player and pet inventory");
    ok(bank_persist_case(34), "recreation explains when the vault has insufficient capacity");
    ok(bank_persist_case(35), "recreation identifies an item the vault cannot store");
}

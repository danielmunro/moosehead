#include "../src/birthsign.h"
#include "../src/affect.h"
#include "../src/magic.h"
#include <gc.h>
#include <stdio.h>
#include "../src/const.h"
#include "../src/character.h"
#include "../src/room.h"
#include "../src/object.h"
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "../src/save.h"
#include "../src/db.h"
#include "../src/handler.h"
#include "../src/recycle.h"

void fread_obj(CHAR_DATA *ch, FILE *fp);
void fwrite_obj(CHAR_DATA *ch, OBJ_DATA *obj, FILE *fp, int nest);
void fread_pet(CHAR_DATA *ch, FILE *fp);
void fwrite_pet(CHAR_DATA *pet, FILE *fp);
void obj_update(void);
extern char *string_space;
extern char *top_string;

static bool loaded_pet_has_expected_race(bool check_owner) {
    const int vnum = 123;
    const int hash = vnum % MAX_KEY_HASH;
    MOB_INDEX_DATA prototype = {0};
    CHAR_DATA owner = {0};
    MOB_INDEX_DATA *old_index = mob_index_hash[hash];
    CHAR_DATA *old_char_list = char_list;
    char *old_string_space = string_space;
    char *old_top_string = top_string;
    bool old_boot = fBootDb;
    int human = race_lookup("human");
    int elf = race_lookup("elf");

    string_space = GC_MALLOC(4500000);
    top_string = string_space;
    fBootDb = false;
    prototype.vnum = vnum;
    prototype.new_format = true;
    prototype.act = ACT_IS_NPC;
    prototype.race = human;
    prototype.next = old_index;
    mob_index_hash[hash] = &prototype;
    owner.race = human;

    FILE *fp = tmpfile();
    bool result = false;
    if (fp) {
        fputs("Vnum 123\nRace elf~\nEnd\n", fp);
        rewind(fp);
        fread_pet(&owner, fp);
        result = owner.pet && (check_owner ? owner.race == human : owner.pet->race == elf);
        fclose(fp);
    }
    char_list = old_char_list;
    if (owner.pet)
        free_char(owner.pet);
    mob_index_hash[hash] = old_index;
    GC_FREE(string_space);
    string_space = old_string_space;
    top_string = old_top_string;
    fBootDb = old_boot;
    return result;
}

void test_pet_load_preserves_owner_race(void) {
    ok(loaded_pet_has_expected_race(true), "loading a pet preserves its owner's race");
}

void test_pet_load_restores_pet_race(void) {
    ok(loaded_pet_has_expected_race(false), "loading a pet restores the pet's saved race");
}

/* Use a private directory so failure injection cannot touch real player files. */
static int save_commit_child(int mode) {
    char dir[] = "/tmp/mhs-save-test-XXXXXX";
    char temporary[128], destination[128], content[32] = {0};
    if (!mkdtemp(dir))
        return -1;
    snprintf(temporary, sizeof(temporary), "%s/temp", dir);
    snprintf(destination, sizeof(destination), "%s/player", dir);
    FILE *old = fopen(destination, "w");
    if (!old)
        return -1;
    fputs("previous save", old);
    fclose(old);
    if (mode == 1 && symlink("/dev/full", temporary) != 0)
        return -1;
    FILE *fp = fopen(temporary, "w");
    if (!fp)
        return -1;
    fputs("new save", fp);
    /* A missing parent forces rename failure without changing the old save. */
    char missing[128];
    snprintf(missing, sizeof(missing), "%s/missing/player", dir);
    bool committed = commit_player_save(fp, temporary, mode == 2 ? missing : destination);
    FILE *saved = fopen(destination, "r");
    if (saved) {
        if (!fgets(content, sizeof(content), saved))
            content[0] = '\0';
        fclose(saved);
    }
    bool expected =
        mode == 0 ? committed && !strcmp(content, "new save") : !committed && !strcmp(content, "previous save");
    unlink(temporary);
    unlink(destination);
    rmdir(dir);
    return expected ? 0 : 1;
}

static int save_commit_case(int mode) {
    fflush(stdout);
    fflush(stderr);
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        if (!freopen("/dev/null", "w", stderr))
            _exit(3);
        _exit(save_commit_child(mode));
    }
    int status;
    if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status))
        return -1;
    return WEXITSTATUS(status);
}

void test_player_save_replaces_old_file(void) {
    ok(save_commit_case(0) == 0, "a successful save replaces the previous player file");
}

void test_player_save_preserves_old_file_on_write_error(void) {
    ok(save_commit_case(1) == 0, "a write error preserves the previous player file");
}

void test_player_save_preserves_old_file_on_rename_error(void) {
    ok(save_commit_case(2) == 0, "a rename error preserves the previous player file");
}

static bool handoff_storage_case(bool clan) {
    char dir[] = "/tmp/mhs-storage-XXXXXX", path[128], contents[4096] = {0};
    if (!mkdtemp(dir))
        return false;
    snprintf(path, sizeof(path), "%s/pits.save", dir);
    OBJ_INDEX_DATA pit_index = {0}, clan_index = {0}, item_index = {0};
    OBJ_DATA pit = {0}, clan_storage = {0}, pit_item = {0}, clan_item = {0};
    ROOM_INDEX_DATA room = {0};
    pit_index.vnum = OBJ_VNUM_PIT;
    clan_index.vnum = -123;
    clan_index.item_type = ITEM_CONTAINER;
    item_index.vnum = 777;
    pit.pIndexData = &pit_index;
    pit.in_room = &room;
    pit.contains = &pit_item;
    pit.next = &clan_storage;
    clan_storage.pIndexData = &clan_index;
    clan_storage.in_room = &room;
    clan_storage.contains = &clan_item;
    pit_item.pIndexData = &item_index;
    clan_item.pIndexData = &item_index;
    pit_item.prev_owner = clan_item.prev_owner = "";
    OBJ_DATA *old = object_list;
    object_list = &pit;
    bool saved = save_pits_for_handoff(dir);
    object_list = old;
    FILE *fp = fopen(path, "r");
    if (fp) {
        size_t n = fread(contents, 1, sizeof(contents) - 1, fp);
        contents[n] = '\0';
        fclose(fp);
    }
    unlink(path);
    rmdir(dir);
    return saved && (clan ? strstr(contents, "Pit -123 ") != NULL && strstr(contents, "Vnum 777") != NULL
                          : strstr(contents, "Pit 3010 ") == NULL);
}

void test_handoff_clears_public_pits(void) { ok(handoff_storage_case(false), "handoff clears ordinary pit contents"); }

void test_handoff_preserves_clan_storage(void) {
    ok(handoff_storage_case(true), "handoff preserves persistent clan storage");
}

void fwrite_char(CHAR_DATA *ch, FILE *fp);

static int editor_saved_room_case(void) {
    DESCRIPTOR_DATA d = {.connected = CON_EDITOR, .host = "192.0.2.1"};
    char name[] = "Qzzsavecheck";
    if (__real_load_char_obj(&d, name)) {
        free_char(d.character);
        return 2;
    }
    CHAR_DATA *ch = d.character;
    ch->pcdata->email = str_dup("");
    ROOM_INDEX_DATA room = {.vnum = 4321};
    ch->was_in_room = &room;
    FILE *fp = tmpfile();
    bool found = false;
    if (fp) {
        fwrite_char(ch, fp);
        rewind(fp);
        char line[512];
        while (fgets(line, sizeof(line), fp)) {
            if (strcmp(line, "Room 4321\n") == 0) {
                found = true;
                break;
            }
        }
        fclose(fp);
    }
    ch->desc = NULL;
    free_char(ch);
    return found ? 0 : 1;
}

static void test_editor_saved_room(void) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(editor_saved_room_case());
    }
    int status;
    bool success = pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    ok(success, "saving from the editor preserves the character's original room");
}

void fread_char(CHAR_DATA *ch, FILE *fp);

static int vault_round_trip_case(int check) {
    OBJ_INDEX_DATA container_index = {0}, item_index = {0};
    container_index.vnum = 12340;
    container_index.new_format = true;
    container_index.item_type = ITEM_CONTAINER;
    container_index.name = "vault box";
    container_index.short_descr = "a vault box";
    container_index.description = "A vault box lies here.";
    container_index.material = "wood";
    item_index = container_index;
    item_index.vnum = 12341;
    item_index.item_type = ITEM_ARMOR;
    item_index.level = 40;
    item_index.name = "vault ring";
    item_index.short_descr = "a vault ring";
    int container_hash = container_index.vnum % MAX_KEY_HASH;
    int item_hash = item_index.vnum % MAX_KEY_HASH;
    OBJ_INDEX_DATA *old_container = obj_index_hash[container_hash];
    OBJ_INDEX_DATA *old_item = obj_index_hash[item_hash];
    container_index.next = old_container;
    item_index.next = old_item;
    obj_index_hash[container_hash] = &container_index;
    obj_index_hash[item_hash] = &item_index;
    bool old_boot = fBootDb;
    char *old_string_space = string_space;
    char *old_top_string = top_string;
    string_space = GC_MALLOC(4500000);
    top_string = string_space;
    fBootDb = false;
    CHAR_DATA *original = new_char(), *loaded = new_char();
    original->pcdata = new_pcdata();
    loaded->pcdata = new_pcdata();
    original->name = str_dup("Vaulttest");
    loaded->name = str_dup("Vaulttest");
    original->level = 1;
    loaded->level = 51;
    original->vault_gold = 1234;
    original->vault_silver = 5678;
    OBJ_DATA *box = create_object(&container_index, -1, false);
    OBJ_DATA *ring = create_object(&item_index, -1, false);
    ring->condition = 42;
    ring->cost = 876;
    obj_to_obj(ring, box);
    if (check == 5 || check == 7) {
        box->link_name = str_dup("Vaulttest");
        ring->link_name = str_dup("Vaulttest");
    } else if (check == 8) {
        ring->material = str_dup("silver");
    } else if (check == 6) {
        ring->timer = 5;
        ring->stolen_timer = 7;
        AFFECT_DATA *affect = new_affect();
        affect->type = skill_lookup("armor");
        affect->duration = 3;
        ring->affected = affect;
    }
    box->vault_owner = original;
    original->vault = box;
    FILE *fp = tmpfile();
    bool result = false;
    if (fp) {
        if (check == 3) {
            item_index.new_format = false;
        }
        fwrite_vault_objects(original, fp);
        item_index.new_format = true;
        rewind(fp);
        while (fread_letter(fp) == '#') {
            char *section = fread_word(fp);
            if (!str_cmp(section, "VAULT")) {
                break;
            }
            fread_vault_obj(loaded, fp);
        }
        OBJ_DATA *saved_box = loaded->vault;
        OBJ_DATA *saved_ring = saved_box ? saved_box->contains : NULL;
        if (check == 0) {
            result = saved_box && saved_ring && saved_box->pIndexData == &container_index &&
                     saved_ring->pIndexData == &item_index && saved_ring->condition == 42 && saved_ring->cost == 876;
        } else if (check == 4) {
            if (saved_box) {
                saved_box->item_type = ITEM_PORTAL;
                saved_box->value[2] = GATE_RANDOM_ROOM;
                saved_box->value[4] = 1;
                saved_box->next = NULL;
                object_list = saved_box;
                obj_update();
                result = saved_box->value[4] == 1;
            }
            fclose(fp);
            return result ? 0 : 1;
        } else if (check == 8) {
            result = saved_ring && saved_ring->material && strcmp(saved_ring->material, "silver") == 0;
        } else if (check == 6) {
            result = saved_ring && saved_ring->timer == 5 && saved_ring->stolen_timer == 7 && saved_ring->affected &&
                     saved_ring->affected->duration == 3;
        } else if (check == 7) {
            FILE *inventory = tmpfile();
            if (inventory && saved_box) {
                loaded->vault = NULL;
                saved_box->vault_owner = NULL;
                obj_to_char(saved_box, loaded);
                fwrite_obj(loaded, loaded->carrying, inventory, 0);
                rewind(inventory);
                CHAR_DATA *again = new_char();
                again->pcdata = new_pcdata();
                again->name = str_dup("Vaulttest");
                while (fread_letter(inventory) == '#') {
                    char *section = fread_word(inventory);
                    if (!str_cmp(section, "O")) {
                        break;
                    }
                    fread_obj(again, inventory);
                }
                result = again->carrying && again->carrying->contains && again->carrying->contains->link_name &&
                         str_cmp(again->carrying->contains->link_name, "Vaulttest");
                fclose(inventory);
            }
        } else if (check == 5) {
            result = saved_box && saved_ring && saved_box->link_name && saved_ring->link_name &&
                     str_cmp(saved_box->link_name, "Vaulttest") && str_cmp(saved_ring->link_name, "Vaulttest") &&
                     loaded->pcdata->linked[0] && loaded->pcdata->linked[1];
        } else if (check == 3) {
            result = saved_ring && saved_ring->condition == 42 && saved_ring->cost == 876;
        } else if (check == 1) {
            result = saved_box && saved_box->vault_owner == loaded && saved_box->wear_loc == WEAR_NONE &&
                     !loaded->carrying && loaded->carry_number == 0 && loaded->carry_weight == 0;
        } else if (check == 2) {
            if (saved_box) {
                extract_obj(saved_box);
            }
            result = loaded->vault == NULL;
        }
        fclose(fp);
    }
    free_char(original);
    free_char(loaded);
    obj_index_hash[container_hash] = old_container;
    obj_index_hash[item_hash] = old_item;
    fBootDb = old_boot;
    GC_FREE(string_space);
    string_space = old_string_space;
    top_string = old_top_string;
    return result ? 0 : 1;
}

static int run_vault_round_trip_case(int check) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(vault_round_trip_case(check));
    }
    int status;
    if (pid < 0 ||
        waitpid(pid,
                &status,
                0) != pid ||
        !WIFEXITED(status)) {
        return -1;
    }
    return WEXITSTATUS(status);
}

static bool vault_tick_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        OBJ_INDEX_DATA index = {0};
        index.vnum = 12345;
        index.new_format = true;
        index.item_type = ITEM_CONTAINER;
        index.name = "box";
        index.short_descr = "a box";
        index.description = "A box is here.";
        index.material = "wood";
        CHAR_DATA *ch = new_char();
        ch->pcdata = new_pcdata();
        OBJ_DATA *child = create_object(&index, -1, false);
        OBJ_DATA *box = create_object(&index, -1, false);
        obj_to_obj(child, box);
        box->vault_owner = ch;
        ch->vault = box;
        object_list = box;
        box->next = child;
        child->next = NULL;
        if (mode == 0) {
            box->timer = 3;
        } else if (mode == 1) {
            child->stolen_timer = 3;
        } else if (mode == 2 || mode == 5) {
            AFFECT_DATA *affect = new_affect();
            affect->duration = mode == 2 ? 2 : 0;
            affect->type = 0;
            child->affected = affect;
        } else if (mode == 3) {
            child->timer = 1;
        } else if (mode == 4 || mode == 6) {
            box->timer = 1;
            if (mode == 6) {
                box->item_type = ITEM_CORPSE_PC;
            }
        }
        obj_update();
        bool success = mode == 0   ? box->timer == 2
                       : mode == 1 ? child->stolen_timer == 2
                       : mode == 2 ? child->affected && child->affected->duration == 1
                       : mode == 3 ? box->contains == NULL
                       : mode == 4 ? ch->vault == NULL && object_list == NULL
                       : mode == 6 ? ch->vault == child && child->vault_owner == ch
                                   : child->affected == NULL;
        _exit(success ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void test_vault_persistence(void) {
    ok(run_vault_round_trip_case(0) == 0, "vault round trip retains nested high-level equipment and properties");
    ok(run_vault_round_trip_case(1) == 0, "vault objects load outside character inventory and carry totals");
    ok(run_vault_round_trip_case(2) == 0, "extracting a stored item removes it from the vault");
    ok(run_vault_round_trip_case(3) == 0, "vault loading preserves older object properties after a prototype update");
    ok(run_vault_round_trip_case(4) == 0, "world updates do not move a stored portal");
    ok(run_vault_round_trip_case(5) == 0, "vault round trip retains links on stored and nested items");
    ok(run_vault_round_trip_case(6) == 0, "vault round trip retains timers and temporary effects");
    ok(run_vault_round_trip_case(7) == 0, "retrieved containers retain nested item links after saving");
    ok(run_vault_round_trip_case(8) == 0, "vault round trip retains modified item materials");
    ok(vault_tick_case(0), "stored item expiration timers advance");
    ok(vault_tick_case(1), "nested stored item stolen timers advance");
    ok(vault_tick_case(2), "nested stored item effect durations advance");
    ok(vault_tick_case(3), "expired nested stored items are removed");
    ok(vault_tick_case(4), "expired stored containers safely remove their contents");
    ok(vault_tick_case(5), "expired stored item effects are removed");
    ok(vault_tick_case(6), "expired stored player corpses preserve their contents");
}

static void test_birthsign_persistence(void) {
    DESCRIPTOR_DATA d = {.connected = CON_GET_NEW_RACE, .host = "192.0.2.1"};
    char name[] = "Qzzbirthcheck";
    if (__real_load_char_obj(&d, name)) {
        free_char(d.character);
        fail("birthsign survives character save and load");
        return;
    }
    CHAR_DATA *source = d.character;
    source->pcdata->email = str_dup("");
    source->pcdata->birthsign = BIRTHSIGN_GREAT_EVIL;
    DESCRIPTOR_DATA target_descriptor = {.connected = CON_GET_NEW_RACE, .host = "192.0.2.1"};
    char target_name[] = "Qzzbirthtarget";
    if (__real_load_char_obj(&target_descriptor, target_name)) {
        source->desc = NULL;
        free_char(source);
        free_char(target_descriptor.character);
        fail("birthsign survives character save and load");
        return;
    }
    CHAR_DATA *target = target_descriptor.character;
    char *old_string_space = string_space;
    char *old_top_string = top_string;
    bool old_boot = fBootDb;
    string_space = GC_MALLOC(4500000);
    top_string = string_space;
    fBootDb = false;
    FILE *fp = tmpfile();
    bool success = false;
    if (fp) {
        char header[32];
        fwrite_char(source, fp);
        rewind(fp);
        if (fgets(header, sizeof(header), fp)) {
            fread_char(target, fp);
            success = target->pcdata->birthsign == BIRTHSIGN_GREAT_EVIL;
        }
        fclose(fp);
    }
    ok(success, "birthsign survives character save and load");
    source->desc = NULL;
    target->desc = NULL;
    free_char(source);
    free_char(target);
    GC_FREE(string_space);
    string_space = old_string_space;
    top_string = old_top_string;
    fBootDb = old_boot;
}

static void test_birthsign_legacy_default(void) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    FILE *fp = tmpfile();
    bool success = false;
    if (fp) {
        fputs("End\n", fp);
        rewind(fp);
        fread_char(ch, fp);
        success = ch->pcdata->birthsign == BIRTHSIGN_NONE;
        fclose(fp);
    }
    ok(success, "older character files load without a birthsign");
    free_char(ch);
}

static void test_vault_currency_load(void) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    FILE *fp = tmpfile();
    bool success = false;
    if (fp) {
        fputs("VaultGold 1234\nVaultSilver 5678\nEnd\n", fp);
        rewind(fp);
        fread_char(ch, fp);
        success = ch->vault_gold == 1234 && ch->vault_silver == 5678;
        fclose(fp);
    }
    ok(success, "character loading restores separate banked currency balances");
    free_char(ch);
}

static void test_vault_currency_write(void) {
    DESCRIPTOR_DATA d = {.connected = CON_GET_NEW_RACE, .host = "192.0.2.1"};
    char name[] = "Qzzbankcheck";
    if (__real_load_char_obj(&d, name)) {
        free_char(d.character);
        fail("character saving writes separate banked currency balances");
        return;
    }
    CHAR_DATA *ch = d.character;
    ch->pcdata->email = str_dup("");
    ch->vault_gold = 1234;
    ch->vault_silver = 5678;
    FILE *fp = tmpfile();
    bool gold_found = false, silver_found = false;
    if (fp) {
        fwrite_char(ch, fp);
        rewind(fp);
        char line[512];
        while (fgets(line, sizeof(line), fp)) {
            if (strcmp(line, "VaultGold 1234\n") == 0) {
                gold_found = true;
            }
            if (strcmp(line, "VaultSilver 5678\n") == 0) {
                silver_found = true;
            }
        }
        fclose(fp);
    }
    ok(gold_found && silver_found, "character saving writes separate banked currency balances");
    ch->desc = NULL;
    free_char(ch);
}

static void test_vault_legacy_defaults(void) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    FILE *fp = tmpfile();
    bool success = false;
    if (fp) {
        fputs("End\n", fp);
        rewind(fp);
        fread_char(ch, fp);
        success = ch->vault_gold == 0 && ch->vault_silver == 0 && ch->vault == NULL;
        fclose(fp);
    }
    ok(success, "existing character files load with empty bank storage");
    free_char(ch);
}

static bool mercenary_round_trip(int scenario) {
    DESCRIPTOR_DATA source_descriptor = {.connected = CON_GET_NEW_RACE, .host = "192.0.2.1"};
    DESCRIPTOR_DATA target_descriptor = {.connected = CON_GET_NEW_RACE, .host = "192.0.2.1"};
    char source_name[] = "Qzzmercsource", target_name[] = "Qzzmerctarget";
    if (__real_load_char_obj(&source_descriptor, source_name) ||
        __real_load_char_obj(&target_descriptor, target_name)) {
        return false;
    }
    CHAR_DATA *source = source_descriptor.character;
    CHAR_DATA *target = target_descriptor.character;
    char *old_string_space = string_space;
    char *old_top_string = top_string;
    bool old_boot = fBootDb;
    string_space = GC_MALLOC(4500000);
    top_string = string_space;
    fBootDb = false;
    source->pcdata->email = str_dup("");
    source->vault_gold = 7000;
    source->pcdata->mercenary_auto_renew = true;
    for (int i = 0; i < MAX_MERCENARIES; i++) {
        MERCENARY_CONTRACT *merc = &source->pcdata->mercenaries[i];
        merc->active = true;
        merc->role = i + 1;
        merc->identity = i + 3;
        merc->stat_level = 30 + i;
        merc->vnum = 5000 + i;
        merc->room_vnum = 9000 + i;
        merc->ticks = 70 - i;
        merc->hit = 100 + i;
        merc->max_hit = 200 + i;
        merc->mana = 300 + i;
        merc->max_mana = 400 + i;
        merc->move = 500 + i;
        merc->max_move = 600 + i;
        merc->position = POS_STANDING;
        merc->affected_by = AFF_HASTE;
        merc->affected_by_ext = AFF_EXT_BLOODY;
    }
    int skill = skill_lookup("bless");
    AFFECT_DATA *affect = new_affect();
    affect->type = skill;
    affect->where = TO_AFFECTS;
    affect->level = 20;
    affect->duration = 4;
    affect->modifier = 2;
    affect->location = APPLY_HITROLL;
    affect->bitvector = AFF_HASTE;
    affect->caster_id = source->id;
    source->pcdata->mercenaries[1].affects = affect;
    AFFECT_DATA *flash = new_affect();
    flash->type = skill;
    flash->where = TO_AFFECTS;
    flash->level = 15;
    flash->duration = 2;
    flash->modifier = 1;
    flash->location = APPLY_HITROLL;
    flash->caster_id = source->id;
    source->pcdata->mercenaries[1].flash_affects = flash;
    if (scenario == 4) {
        affect->type = -1;
        affect->where = TO_VULN;
        affect->bitvector = VULN_DISTRACTION;
    } else if (scenario == 5) {
        flash->type = -1;
        flash->where = TO_VULN;
        flash->bitvector = VULN_DISTRACTION;
    }
    CHAR_DATA *before = char_list;
    FILE *fp = tmpfile();
    bool success = false;
    if (fp && skill >= 0) {
        char header[32];
        fwrite_char(source, fp);
        rewind(fp);
        if (fgets(header, sizeof(header), fp)) {
            fread_char(target, fp);
            MERCENARY_CONTRACT *merc = &target->pcdata->mercenaries[1];
            if (scenario == 0) {
                success = target->vault_gold == 7000 && target->pcdata->mercenary_auto_renew &&
                          target->pcdata->mercenaries[0].active && target->pcdata->mercenaries[2].active &&
                          merc->active && merc->role == 2 && merc->identity == 4 && merc->stat_level == 31 &&
                          merc->vnum == 5001 && merc->room_vnum == 9001 && merc->ticks == 69 && merc->hit == 101 &&
                          merc->max_hit == 201 && merc->mana == 301 && merc->max_mana == 401 && merc->move == 501 &&
                          merc->max_move == 601 && merc->position == POS_STANDING && merc->affected_by == AFF_HASTE &&
                          merc->affected_by_ext == AFF_EXT_BLOODY;
            } else if (scenario == 1) {
                success = merc->affects && merc->affects->type == skill && merc->affects->duration == 4 &&
                          merc->affects->modifier == 2 && merc->affects->location == APPLY_HITROLL &&
                          merc->affects->bitvector == AFF_HASTE;
            } else if (scenario == 2) {
                success = char_list == before && target->pet == NULL;
            } else if (scenario == 4) {
                success = merc->affects && merc->affects->type == -1 && merc->affects->where == TO_VULN &&
                          merc->affects->bitvector == VULN_DISTRACTION;
            } else if (scenario == 5) {
                success = merc->flash_affects && merc->flash_affects->type == -1 &&
                          merc->flash_affects->where == TO_VULN && merc->flash_affects->bitvector == VULN_DISTRACTION;
            } else {
                success = merc->affects && merc->affects->caster_id == -1 && merc->flash_affects &&
                          merc->flash_affects->type == skill && merc->flash_affects->duration == 2 &&
                          merc->flash_affects->caster_id == -1;
            }
        }
    }
    if (fp) {
        fclose(fp);
    }
    source->desc = NULL;
    target->desc = NULL;
    free_char(source);
    free_char(target);
    GC_FREE(string_space);
    string_space = old_string_space;
    top_string = old_top_string;
    fBootDb = old_boot;
    return success;
}

static bool mercenary_invalid_affect_case(bool check_save) {
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    FILE *fp = tmpfile();
    bool success = false;
    if (fp) {
        fputs("MercContract 0 1 5000 9000 72 100 200 300 400 500 600 8 0 0\n"
              "MercAffect 0 'unknown mercenary skill' 0 1 2 3 4 0\nEnd\n",
              fp);
        rewind(fp);
        fread_char(ch, fp);
        success = check_save ? !__real_save_char_obj(ch) : ch->pcdata->mercenary_data_invalid;
        fclose(fp);
    }
    free_char(ch);
    return success;
}

static void test_mercenary_persistence(void) {
    ok(mercenary_round_trip(0), "player saves retain three detached mercenary contracts with vault gold");
    ok(mercenary_round_trip(1), "player saves retain mercenary affects");
    ok(mercenary_round_trip(2), "loading mercenary contracts does not create live mobiles");
    ok(mercenary_round_trip(3), "player saves preserve flash affects and owner caster identity");
    ok(mercenary_round_trip(4), "player saves retain unnamed mercenary affects");
    ok(mercenary_round_trip(5), "player saves retain unnamed mercenary flash affects");
    ok(mercenary_invalid_affect_case(false), "unknown mercenary affects mark the loaded data invalid");
    ok(mercenary_invalid_affect_case(true), "invalid mercenary data prevents overwriting the player file");
    PC_DATA *legacy = new_pcdata();
    bool empty = !legacy->mercenary_auto_renew;
    for (int i = 0; i < MAX_MERCENARIES; i++) {
        empty = empty && !legacy->mercenaries[i].active;
    }
    ok(empty, "characters without mercenary records start without contracts");
    free_pcdata(legacy);
}

static bool pet_save_position_case(int position, bool check_live_position) {
    MOB_INDEX_DATA prototype = {0};
    CHAR_DATA pet = {.pIndexData = &prototype, .name = "test pet", .position = position};
    FILE *fp = tmpfile();
    if (!fp) {
        return false;
    }
    fwrite_pet(&pet, fp);
    rewind(fp);
    char line[256];
    int saved_position = -1;
    while (fgets(line, sizeof(line), fp)) {
        if (sscanf(line, "Pos %d", &saved_position) == 1) {
            break;
        }
    }
    fclose(fp);
    return check_live_position ? pet.position == position
                               : saved_position == (position == POS_FIGHTING ? POS_STANDING : position);
}

void run_save_tests(void) {
    test_birthsign_persistence();
    test_birthsign_legacy_default();
    ok(pet_save_position_case(POS_SLEEPING, true), "saving a pet does not change its live position");
    ok(pet_save_position_case(POS_SLEEPING, false), "a sleeping pet is saved asleep");
    ok(pet_save_position_case(POS_FIGHTING, false), "a fighting pet is saved standing");
    test_mercenary_persistence();
    test_vault_persistence();
    test_vault_currency_load();
    test_vault_currency_write();
    test_vault_legacy_defaults();
    test_editor_saved_room();
    test_handoff_clears_public_pits();
    test_handoff_preserves_clan_storage();
    test_player_save_replaces_old_file();
    test_player_save_preserves_old_file_on_write_error();
    test_player_save_preserves_old_file_on_rename_error();
    test_pet_load_preserves_owner_race();
    test_pet_load_restores_pet_race();
}

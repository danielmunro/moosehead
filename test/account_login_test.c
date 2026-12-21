#include <argon2.h>
#include <crypt.h>
#include <ctype.h>
#include <fcntl.h>
#include <gc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>

#include "../src/account.h"
#include "../src/account_auth.h"
#include "../src/comm.h"
#include "../src/character.h"
#include "../src/clan.h"
#include "../src/object.h"
#include "../src/db.h"
#include "../src/act_comm.h"
#include "../src/act_wiz.h"
#include "../src/interp.h"
#include "../src/paths.h"
#include "../src/room.h"
#include "../src/area.h"
#include "../src/recycle.h"
#include "../src/string_util.h"

void nanny(DESCRIPTOR_DATA *d, char *argument);
void read_from_buffer(DESCRIPTOR_DATA *d);

static int fail_directory_fsync_after;
int __real_fsync(int fd);
int __wrap_fsync(int fd) {
    struct stat info;
    if (fail_directory_fsync_after > 0 && fstat(fd, &info) == 0 && S_ISDIR(info.st_mode) &&
        --fail_directory_fsync_after == 0) {
        errno = EIO;
        return -1;
    }
    return __real_fsync(fd);
}

static bool bank_test_paths;
static bool bank_test_fail_rename;
static int bank_test_fail_rename_at;
static bool clan_test_paths;
static bool clan_test_fail_rename;
static bool clan_test_crash_rename;
static bool bank_save_test_real;
static char bank_test_directory[512];
FILE *__real_fopen(const char *path, const char *mode);
int __real_rename(const char *old_path, const char *new_path);
int __real_remove(const char *path);

static const char *bank_test_path(const char *path, char *mapped, size_t size) {
    if (clan_test_paths && strncmp(path, CLAN_DIR, strlen(CLAN_DIR)) == 0) {
        snprintf(mapped,
                 size,
                 "%s/%s",
                 bank_test_directory,
                 path + strlen(CLAN_DIR));
        return mapped;
    }
    if (bank_test_paths && strncmp(path, PLAYER_DIR, strlen(PLAYER_DIR)) == 0) {
        snprintf(mapped,
                 size,
                 "%s/%s",
                 bank_test_directory,
                 path + strlen(PLAYER_DIR));
        return mapped;
    }
    return path;
}

FILE *__wrap_fopen(const char *path, const char *mode) {
    char mapped[1024];
    return __real_fopen(bank_test_path(path, mapped, sizeof(mapped)), mode);
}

int __wrap_rename(const char *old_path, const char *new_path) {
    if (bank_test_fail_rename_at > 0 && strcmp(old_path, TEMP_FILE) == 0 && --bank_test_fail_rename_at == 0) {
        errno = EIO;
        return -1;
    }
    if (clan_test_crash_rename && strcmp(old_path, TEMP_FILE2) == 0) {
        _exit(77);
    }
    if (clan_test_fail_rename && strcmp(old_path, TEMP_FILE2) == 0) {
        errno = EIO;
        return -1;
    }
    if (bank_test_paths && bank_test_fail_rename && strcmp(old_path, TEMP_FILE) == 0) {
        errno = EIO;
        return -1;
    }
    char old_mapped[1024], new_mapped[1024];
    return __real_rename(bank_test_path(old_path, old_mapped, sizeof(old_mapped)),
                         bank_test_path(new_path, new_mapped, sizeof(new_mapped)));
}

int __wrap_remove(const char *path) {
    char mapped[1024];
    return __real_remove(bank_test_path(path, mapped, sizeof(mapped)));
}

static bool recreate_commit_test_paths;
RECREATE_SAVE_RESULT __real_recreate_commit_files(CHAR_DATA *original, const CHAR_DATA *draft, const char *directory,
                                                  const char *player_path, const char *clan_path,
                                                  const char *clan_messages_path);
RECREATE_SAVE_RESULT __wrap_recreate_commit_files(CHAR_DATA *original, const CHAR_DATA *draft, const char *directory,
                                                  const char *player_path, const char *clan_path,
                                                  const char *clan_messages_path) {
    if (!recreate_commit_test_paths) {
        return __real_recreate_commit_files(original,
                                            draft,
                                            directory,
                                            player_path,
                                            clan_path,
                                            clan_messages_path);
    }
    char player[1024], clan[1024], messages[1024];
    const char *mapped_player = bank_test_path(player_path, player, sizeof(player));
    const char *mapped_clan = clan_path ? bank_test_path(clan_path, clan, sizeof(clan)) : NULL;
    const char *mapped_messages =
        clan_messages_path ? bank_test_path(clan_messages_path, messages, sizeof(messages)) : NULL;
    return __real_recreate_commit_files(original,
                                        draft,
                                        bank_test_directory,
                                        mapped_player,
                                        mapped_clan,
                                        mapped_messages);
}

static bool bank_save_test_active;
static bool bank_save_test_success;
static int bank_save_test_calls;
static CHAR_DATA bank_save_test_candidate;
static int bank_save_test_eggs;
static int bank_save_test_bricks;
static int bank_save_test_vault_objects;
static int bank_save_test_carried_objects;

static bool creation_commit_test_active;
static bool creation_commit_test_save_failure;
static bool creation_commit_test_recovery_failure;
static char creation_commit_test_players[512];

static bool rename_test_paths;
static bool delete_test_unlink_failure;

int __real_stat(const char *path, struct stat *info);
int __real_unlink(const char *path);

int __wrap_stat(const char *path, struct stat *info) {
    if (rename_test_paths && strncmp(path, PLAYER_DIR, strlen(PLAYER_DIR)) == 0) {
        char mapped[1024];
        snprintf(mapped,
                 sizeof(mapped),
                 "%s/%s",
                 creation_commit_test_players,
                 path + strlen(PLAYER_DIR));
        return __real_stat(mapped, info);
    }
    return __real_stat(path, info);
}

int __wrap_unlink(const char *path) {
    char protected_path[1024];
    snprintf(protected_path, sizeof(protected_path), "%s/Oldhero", creation_commit_test_players);
    if (delete_test_unlink_failure && strcmp(path, protected_path) == 0) {
        errno = EACCES;
        return -1;
    }
    if (rename_test_paths && strncmp(path, PLAYER_DIR, strlen(PLAYER_DIR)) == 0) {
        char mapped[1024];
        snprintf(mapped,
                 sizeof(mapped),
                 "%s/%s",
                 creation_commit_test_players,
                 path + strlen(PLAYER_DIR));
        return __real_unlink(mapped);
    }
    if (rename_test_paths && strncmp(path, GOD_DIR, strlen(GOD_DIR)) == 0) {
        errno = ENOENT;
        return -1;
    }
    return __real_unlink(path);
}

bool __real_save_char_obj(CHAR_DATA *ch);
bool __real_account_store_recover_pending(ACCOUNT_STORE *store, const char *player_directory);

bool __wrap_save_char_obj(CHAR_DATA *ch) {
    if (bank_save_test_active) {
        bank_save_test_calls++;
        bank_save_test_candidate = *ch;
        bank_save_test_eggs = ch->pcdata->bank_eggs;
        bank_save_test_bricks = ch->pcdata->bank_bricks;
        bank_save_test_vault_objects = 0;
        bank_save_test_carried_objects = 0;
        for (OBJ_DATA *obj = ch->vault; obj; obj = obj->next_content) {
            bank_save_test_vault_objects++;
        }
        for (OBJ_DATA *obj = ch->carrying; obj; obj = obj->next_content) {
            bank_save_test_carried_objects++;
        }
        return bank_save_test_real ? __real_save_char_obj(ch) : bank_save_test_success;
    }
    if (!creation_commit_test_active) {
        return __real_save_char_obj(ch);
    }
    if (creation_commit_test_save_failure) {
        return false;
    }
    char path[1024];
    snprintf(path,
             sizeof(path),
             "%s/%s",
             creation_commit_test_players,
             ch->name);
    FILE *fp = fopen(path, "w");
    return fp && fclose(fp) == 0;
}

bool __wrap_account_store_recover_pending(ACCOUNT_STORE *store, const char *player_directory) {
    if (!creation_commit_test_active) {
        return __real_account_store_recover_pending(store, player_directory);
    }
    return !creation_commit_test_recovery_failure &&
           __real_account_store_recover_pending(store, creation_commit_test_players);
}

static int account_creation_commit_case(int mode) {
    char accounts_dir[] = "/tmp/mhs-creation-accounts-XXXXXX", players_dir[] = "/tmp/mhs-creation-players-XXXXXX";
    const char *id = "0123456789abcdef0123456789abcdef";
    ACCOUNT account = {.id = (char *)id, .email = "one@example.com", .password_hash = "$hash", .verified = true};
    if (!mkdtemp(accounts_dir) || !mkdtemp(players_dir) || !account_store_load(&accounts, accounts_dir) ||
        !account_store_save(&accounts, &account)) {
        return 0;
    }
    accounts_ready = true;
    creation_commit_test_active = true;
    creation_commit_test_save_failure = mode == 1;
    creation_commit_test_recovery_failure = mode == 2;
    snprintf(creation_commit_test_players, sizeof(creation_commit_test_players), "%s", players_dir);
    CHAR_DATA *ch = new_char();
    ch->name = str_dup("Newhero");
    DESCRIPTOR_DATA d = {.character = ch};
    memcpy(d.account_id, id, 33);
    int saved_stderr = -1, null_fd = -1;
    if (mode == 2) {
        fflush(stderr);
        saved_stderr = dup(STDERR_FILENO);
        null_fd = open("/dev/null", O_WRONLY);
        if (saved_stderr < 0 || null_fd < 0 || dup2(null_fd, STDERR_FILENO) < 0) {
            return 0;
        }
    }
    bool committed = commit_account_character(&d);
    if (mode == 2) {
        fflush(stderr);
        dup2(saved_stderr, STDERR_FILENO);
        close(saved_stderr);
        close(null_fd);
    }
    bool recovered = true;
    if (mode == 2) {
        recovered = !accounts_ready && account_store_load(&accounts, accounts_dir) &&
                    __real_account_store_recover_pending(&accounts, players_dir);
    }
    const ACCOUNT *owner = account_find_owner(&accounts, "Newhero");
    bool success = recovered && (mode == 1   ? !committed && !owner
                                 : mode == 2 ? !committed && owner && owner->character_count == 1
                                             : committed && owner && owner->character_count == 1);
    char path[1024];
    snprintf(path, sizeof(path), "%s/Newhero", players_dir);
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             accounts_dir,
             id);
    unlink(path);
    free_char(ch);
    account_store_clear(&accounts);
    rmdir(players_dir);
    rmdir(accounts_dir);
    return success;
}

static int run_account_creation_commit_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(account_creation_commit_case(mode) ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int character_rename_case(int mode) {
    char accounts_dir[] = "/tmp/mhs-command-accounts-XXXXXX", players_dir[] = "/tmp/mhs-command-players-XXXXXX";
    const char *id = "0123456789abcdef0123456789abcdef";
    const char *other_id = "fedcba9876543210fedcba9876543210";
    char *characters[] = {"Oldhero"}, *other_characters[] = {"Newhero"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "one@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = characters,
                       .character_count = mode == 2 ? 0 : 1};
    ACCOUNT other_account = {.id = (char *)other_id,
                             .email = "two@example.com",
                             .password_hash = "$hash",
                             .verified = true,
                             .characters = other_characters,
                             .character_count = 1};
    if (!mkdtemp(accounts_dir) || !mkdtemp(players_dir) || !account_store_load(&accounts, accounts_dir) ||
        !account_store_save(&accounts, &account) || (mode == 3 && !account_store_save(&accounts, &other_account))) {
        return 0;
    }
    char path[1024];
    snprintf(path, sizeof(path), "%s/Oldhero", players_dir);
    FILE *fp = fopen(path, "w");
    if (!fp || fclose(fp) != 0) {
        return 0;
    }
    accounts_ready = mode != 4;
    creation_commit_test_active = true;
    creation_commit_test_save_failure = mode == 1;
    creation_commit_test_recovery_failure = mode == 5;
    snprintf(creation_commit_test_players, sizeof(creation_commit_test_players), "%s", players_dir);
    rename_test_paths = true;
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Oldhero");
    ch->level = 10;
    ROOM_INDEX_DATA room = {0};
    ch->in_room = &room;
    room.people = ch;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.80");
    d->connected = CON_PLAYING;
    d->character = ch;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    ch->desc = d;
    if (mode != 2) {
        snprintf(d->account_id, sizeof(d->account_id), "%s", id);
    }
    descriptor_list = d;
    char_list = ch;
    int saved_stderr = -1, null_fd = -1;
    if (mode == 5) {
        fflush(stderr);
        saved_stderr = dup(STDERR_FILENO);
        null_fd = open("/dev/null", O_WRONLY);
        if (saved_stderr < 0 || null_fd < 0 || dup2(null_fd, STDERR_FILENO) < 0) {
            return 0;
        }
    }
    char argument[] = "Oldhero Newhero";
    do_rename(ch, argument);
    if (mode == 5) {
        fflush(stderr);
        dup2(saved_stderr, STDERR_FILENO);
        close(saved_stderr);
        close(null_fd);
    }
    bool recovered = true;
    if (mode == 5) {
        recovered = !accounts_ready && account_store_load(&accounts, accounts_dir) &&
                    __real_account_store_recover_pending(&accounts, players_dir);
    }
    const ACCOUNT *old_owner = account_find_owner(&accounts, "Oldhero");
    const ACCOUNT *new_owner = account_find_owner(&accounts, "Newhero");
    snprintf(path, sizeof(path), "%s/Oldhero", players_dir);
    bool old_exists = access(path, F_OK) == 0;
    snprintf(path, sizeof(path), "%s/Newhero", players_dir);
    bool new_exists = access(path, F_OK) == 0;
    bool success =
        recovered &&
        (mode == 0 || mode == 5 ? strcmp(ch->name, "Newhero") == 0 && !old_owner && new_owner &&
                                      strcmp(new_owner->id, id) == 0 && !old_exists && new_exists
         : mode == 2 ? strcmp(ch->name, "Newhero") == 0 && !old_owner && !new_owner && !old_exists && new_exists
                     : strcmp(ch->name, "Oldhero") == 0 && old_owner && strcmp(old_owner->id, id) == 0 &&
                           !old_owner->pending_character && old_exists && !new_exists);
    descriptor_list = NULL;
    char_list = NULL;
    ch->desc = NULL;
    free_char(ch);
    free_descriptor(d);
    snprintf(path, sizeof(path), "%s/Oldhero", players_dir);
    unlink(path);
    snprintf(path, sizeof(path), "%s/Newhero", players_dir);
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             accounts_dir,
             id);
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             accounts_dir,
             other_id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(players_dir);
    rmdir(accounts_dir);
    return success;
}

static int run_character_rename_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(character_rename_case(mode) ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int character_delete_case(int mode) {
    char accounts_dir[] = "/tmp/mhs-delete-command-accounts-XXXXXX";
    char players_dir[] = "/tmp/mhs-delete-command-players-XXXXXX", path[1024], missing[1024];
    const char *id = "0123456789abcdef0123456789abcdef";
    char *characters[] = {"Oldhero", "Another"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "one@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = mode == 1 ? characters + 1 : characters,
                       .character_count = mode == 1 ? 1 : 2};
    if (!mkdtemp(accounts_dir) || !mkdtemp(players_dir) || !account_store_load(&accounts, accounts_dir) ||
        !account_store_save(&accounts, &account)) {
        return 0;
    }
    snprintf(path, sizeof(path), "%s/Oldhero", players_dir);
    FILE *fp = fopen(path, "w");
    if (!fp || fclose(fp) != 0) {
        return 0;
    }
    accounts_ready = mode != 2;
    creation_commit_test_active = true;
    creation_commit_test_recovery_failure = mode == 3;
    snprintf(creation_commit_test_players, sizeof(creation_commit_test_players), "%s", players_dir);
    rename_test_paths = true;
    delete_test_unlink_failure = mode == 8;
    char *original_directory = accounts.directory;
    if (mode == 7) {
        snprintf(missing, sizeof(missing), "%s/missing", accounts_dir);
        accounts.directory = missing;
    }
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
        return 0;
    }
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Oldhero");
    ch->level = 10;
    ch->id = 12345;
    ch->pcdata->confirm_delete = mode != 4;
    AREA_DATA area = {.nplayer = 1};
    ROOM_INDEX_DATA room = {.area = &area};
    ch->in_room = &room;
    room.people = ch;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.80");
    d->descriptor = sockets[0];
    d->connected = CON_PLAYING;
    d->character = ch;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    ch->desc = d;
    if (mode != 1) {
        snprintf(d->account_id, sizeof(d->account_id), "%s", mode == 6 ? "fedcba9876543210fedcba9876543210" : id);
    }
    descriptor_list = d;
    char_list = ch;
    char argument[8] = "";
    if (mode == 5) {
        snprintf(argument, sizeof(argument), "cancel");
    }
    do_delete(ch, argument);
    if (mode == 7) {
        accounts.directory = original_directory;
    }
    bool quit_completed = descriptor_list == NULL && char_list == NULL;
    bool recovered = true;
    if (mode == 3 || mode == 8) {
        const ACCOUNT *pending = account_find_owner(&accounts, "Oldhero");
        recovered = !accounts_ready && pending && pending->pending_delete && access(path, F_OK) == 0;
        delete_test_unlink_failure = false;
        recovered = recovered && account_store_load(&accounts, accounts_dir) &&
                    __real_account_store_recover_pending(&accounts, players_dir);
    }
    const ACCOUNT *owner = account_find_owner(&accounts, "Oldhero");
    const ACCOUNT *other = account_find_owner(&accounts, "Another");
    bool old_exists = access(path, F_OK) == 0;
    bool success = recovered && other &&
                   other->character_count == (mode == 2 || mode == 4 || mode == 5 || mode == 6 || mode == 7 ? 2 : 1) &&
                   (mode == 0 || mode == 1 || mode == 3 || mode == 8
                        ? quit_completed && !owner && !old_exists
                        : !quit_completed && owner && !owner->pending_delete && old_exists &&
                              (mode != 4 || ch->pcdata->confirm_delete) && (mode != 5 || !ch->pcdata->confirm_delete));
    if (!quit_completed) {
        descriptor_list = NULL;
        char_list = NULL;
        ch->desc = NULL;
        d->character = NULL;
        free_char(ch);
        free_descriptor(d);
        close(sockets[0]);
    }
    close(sockets[1]);
    delete_test_unlink_failure = false;
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             accounts_dir,
             id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(players_dir);
    rmdir(accounts_dir);
    return success;
}

static int run_character_delete_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        int null_fd = open("/dev/null", O_WRONLY);
        if (null_fd < 0 || dup2(null_fd, STDOUT_FILENO) < 0 || dup2(null_fd, STDERR_FILENO) < 0) {
            _exit(2);
        }
        close(null_fd);
        _exit(character_delete_case(mode) ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static bool claim_test_active;
static bool claim_test_pet;
static MOB_INDEX_DATA claim_test_pet_index;
static int claim_test_loaded;
static char claim_test_last_name[65];

bool __real_load_char_obj(DESCRIPTOR_DATA *d, char *name);

bool __wrap_load_char_obj(DESCRIPTOR_DATA *d, char *name) {
    if (!claim_test_active) {
        return __real_load_char_obj(d, name);
    }
    claim_test_loaded++;
    snprintf(claim_test_last_name, sizeof(claim_test_last_name), "%s", name);
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup(name);
    ch->desc = d;
    d->character = ch;
    ch->pcdata->pwd = str_dup(crypt("old password", "$6$fixture$"));
    if (claim_test_pet) {
        CHAR_DATA *pet = new_char();
        pet->act = ACT_IS_NPC;
        pet->pIndexData = &claim_test_pet_index;
        pet->name = str_dup("test pet");
        pet->master = ch;
        ch->pet = pet;
        add_to_group(pet, ch);
        pet->next = char_list;
        char_list = pet;
        claim_test_pet_index.count++;
        mobile_count++;
    }
    return strcmp(name, "Existing") == 0;
}

static int account_creation_menu_case(int mode) {
    char dir[] = "/tmp/mhs-create-menu-XXXXXX", path[512];
    const char *id = "0123456789abcdef0123456789abcdef";
    char *characters[] = {"Newhero"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "menu@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = mode == 3 ? characters : NULL,
                       .character_count = mode == 3 ? 1 : 0};
    if (!mkdtemp(dir) || !account_store_load(&accounts, dir) || !account_store_save(&accounts, &account)) {
        return 0;
    }
    accounts_ready = true;
    claim_test_active = true;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.112");
    d->connected = CON_ACCOUNT_MENU;
    memcpy(d->account_id, id, 33);
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    descriptor_list = d;
    char new_choice[] = "n";
    nanny(d, new_choice);
    bool started = d->connected == CON_CREATE_NAME && d->account_creation;
    if (mode == 1) {
        char cancel[] = "q";
        nanny(d, cancel);
    } else if (mode >= 2) {
        char name[] = "Newhero";
        nanny(d, name);
        if (mode == 2 && d->connected == CON_CONFIRM_NEW_NAME) {
            char yes[] = "y";
            nanny(d, yes);
        }
    }
    bool success = started && (mode == 0   ? d->connected == CON_CREATE_NAME
                               : mode == 1 ? d->connected == CON_ACCOUNT_MENU && !d->account_creation
                               : mode == 2 ? d->connected == CON_GET_SURNAME && d->character &&
                                                 d->character->gen_data && !account_find_owner(&accounts, "Newhero")
                                           : d->connected == CON_CREATE_NAME && !d->character);
    descriptor_list = NULL;
    if (d->character) {
        free_char(d->character);
        d->character = NULL;
    }
    free_descriptor(d);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             dir,
             id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(dir);
    return success;
}

static int run_account_creation_menu_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(account_creation_menu_case(mode) ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int account_claim_case(int mode) {
    char directory[] = "/tmp/mhs-claim-XXXXXX", path[512];
    const char *id = "0123456789abcdef0123456789abcdef";
    char *owned[] = {"Existing"};
    if (!mkdtemp(directory) || !account_store_load(&accounts, directory)) {
        return 2;
    }
    ACCOUNT account = {.id = (char *)id,
                       .email = "claim@example.com",
                       .password_hash = "hash",
                       .verified = true,
                       .characters = mode == 2 ? owned : NULL,
                       .character_count = mode == 2 ? 1 : 0};
    if (!account_store_save(&accounts, &account)) {
        return 2;
    }
    accounts_ready = true;
    claim_test_active = true;
    claim_test_pet = mode == 4;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.111");
    d->connected = CON_ACCOUNT_MENU;
    memcpy(d->account_id, id, 33);
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    descriptor_list = d;
    DESCRIPTOR_DATA *other = NULL;
    if (mode == 5) {
        other = new_descriptor();
        other->character = new_char();
        other->character->name = str_dup("Existing");
        other->connected = CON_PLAYING;
        other->next = d;
        descriptor_list = other;
    }
    char choice[] = "c", name[13], secret[32];
    snprintf(name, sizeof(name), "%s", mode == 3 ? "absent" : "existing");
    snprintf(secret, sizeof(secret), "%s", mode == 1 ? "wrong password" : "old password");
    nanny(d, choice);
    nanny(d, name);
    if (d->connected == CON_CLAIM_PASSWORD) {
        nanny(d, secret);
    }
    const ACCOUNT *owner = account_find_owner(&accounts, "Existing");
    bool success =
        d->connected == CON_ACCOUNT_MENU &&
        (mode == 0   ? owner && strcmp(owner->id, id) == 0 && claim_test_loaded == 1 && secret[0] == '\0'
         : mode == 2 ? owner && claim_test_loaded == 0
         : mode == 4 ? owner && claim_test_loaded == 1 && char_list == NULL && claim_test_pet_index.count == 0
         : mode == 5 ? !owner && claim_test_loaded == 0
                     : !owner && claim_test_loaded == 1);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             directory,
             id);
    unlink(path);
    descriptor_list = NULL;
    if (other) {
        free_char(other->character);
        other->character = NULL;
        free_descriptor(other);
    }
    free_descriptor(d);
    account_store_clear(&accounts);
    rmdir(directory);
    return success ? 0 : 1;
}

static int run_account_claim_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(account_claim_case(mode));
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static char registration_test_code[33];
static unsigned registration_test_mail_count;

bool __wrap_account_mail_available(void) { return true; }

uint64_t __wrap_account_mail_submit(const char *recipient, const char *code) {
    if (!recipient || !code) {
        return 0;
    }
    snprintf(registration_test_code, sizeof(registration_test_code), "%s", code);
    return ++registration_test_mail_count;
}

static bool recovery_test_clock_enabled;
static time_t recovery_test_now;

time_t __real_time(time_t *value);
time_t __wrap_time(time_t *value) {
    if (!recovery_test_clock_enabled) {
        return __real_time(value);
    }
    if (value) {
        *value = recovery_test_now;
    }
    return recovery_test_now;
}

static uint64_t registration_test_watched_request;
static bool registration_test_hash_completed;

bool __real_account_auth_poll(uint64_t *request, char id[33], char hash[256], bool *valid);
bool __wrap_account_auth_poll(uint64_t *request, char id[33], char hash[256], bool *valid) {
    bool available = __real_account_auth_poll(request, id, hash, valid);
    if (available && registration_test_watched_request && *request == registration_test_watched_request) {
        registration_test_hash_completed = true;
    }
    return available;
}

static unsigned recovery_test_mail_count;
static char recovery_test_code[33];
static bool recovery_test_poll_fake;
static uint64_t recovery_test_pending_mail;

bool __real_account_mail_poll(uint64_t *request, bool *sent);
bool __wrap_account_mail_poll(uint64_t *request, bool *sent) {
    if (!recovery_test_poll_fake) {
        return __real_account_mail_poll(request, sent);
    }
    if (!recovery_test_pending_mail) {
        return false;
    }
    *request = recovery_test_pending_mail;
    *sent = true;
    recovery_test_pending_mail = 0;
    return true;
}

uint64_t __wrap_account_mail_recovery_submit(const char *recipient, const char *code) {
    if (!recipient || !code) {
        return 0;
    }
    snprintf(recovery_test_code, sizeof(recovery_test_code), "%s", code);
    uint64_t request = ++recovery_test_mail_count + 1000;
    if (recovery_test_poll_fake) {
        recovery_test_pending_mail = request;
    }
    return request;
}

static int account_recovery_case(int mode) {
    char directory[] = "/tmp/mhs-recovery-XXXXXX", path[512], hash[256];
    const char *id = "0123456789abcdef0123456789abcdef";
    const char *old_password = "old account password";
    const char *new_password = "  new account password  ";
    const char *salt = "fixed-test-salt!";
    if (!mkdtemp(directory) ||
        argon2id_hash_encoded(2,
                              19456,
                              1,
                              old_password,
                              strlen(old_password),
                              salt,
                              strlen(salt),
                              32,
                              hash,
                              sizeof(hash)) != ARGON2_OK ||
        !account_store_load(&accounts, directory)) {
        return 2;
    }
    char *characters[] = {"Rauen"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "player@example.com",
                       .password_hash = hash,
                       .verified = true,
                       .characters = characters,
                       .character_count = 1};
    if (!account_store_save(&accounts, &account)) {
        return 2;
    }
    accounts_ready = true;
    DESCRIPTOR_DATA *d = new_descriptor();
    DESCRIPTOR_DATA *other = NULL;
    d->host = str_dup("192.0.2.60");
    d->connected = CON_GET_NAME;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    descriptor_list = d;
    if (mode == 9 || mode == 13) {
        d->input_received = true;
        if (mode == 13) {
            d->connected = CON_RECOVERY_PASSWORD;
            strcpy(d->inlast, "previous command");
            strcpy(d->inbuf, "!pass~word\n");
        } else {
            strcpy(d->inbuf, "@recover\nplayer@example.com\n!pass~word\n");
        }
        read_from_buffer(d);
        bool success = mode == 13 ? d->inlast[0] == '\0' && strcmp(d->incomm, "!pass~word") == 0
                                  : strcmp(d->incomm, "@recover") == 0 &&
                                        strcmp(d->inbuf, "player@example.com\n!pass~word\n") == 0;
        descriptor_list = NULL;
        free_descriptor(d);
        snprintf(path,
                 sizeof(path),
                 "%s/%s.acct",
                 directory,
                 id);
        unlink(path);
        account_store_clear(&accounts);
        rmdir(directory);
        return success ? 0 : 1;
    }
    if (mode == 11 || mode == 15) {
        recovery_test_clock_enabled = true;
        recovery_test_now = 100000;
        recovery_test_poll_fake = mode == 15;
    }
    char command[] = "@recover", email[64];
    snprintf(email, sizeof(email), "%s", mode == 2 ? "unknown@example.com" : "PLAYER@example.com");
    nanny(d, command);
    nanny(d, email);
    bool started = d->connected == CON_RECOVERY_CODE && strstr(d->outbuf, "If the account exists") != NULL;
    if (mode == 1 || mode == 2 || mode == 3 || mode == 10 || mode == 15) {
        if (mode == 15) {
            process_account_auth();
        }
        int attempts = mode == 3 || mode == 10 || mode == 15 ? 5 : 1;
        for (int i = 0; i < attempts; i++) {
            char wrong[] = "incorrect";
            nanny(d, wrong);
        }
        if (mode == 10 || mode == 15) {
            if (mode == 15) {
                recovery_test_now += 61;
            }
            char retry[] = "@recover", same_email[] = "player@example.com";
            nanny(d, retry);
            nanny(d, same_email);
            if (mode == 10 && d->connected == CON_RECOVERY_CODE) {
                char old_code[33];
                snprintf(old_code, sizeof(old_code), "%s", recovery_test_code);
                nanny(d, old_code);
            }
        }
    } else {
        char code[33], replay[33];
        snprintf(code, sizeof(code), "%s", recovery_test_code);
        snprintf(replay, sizeof(replay), "%s", code);
        if (mode == 11) {
            recovery_test_now += 901;
        }
        nanny(d, code);
        if (mode == 4) {
            other = new_descriptor();
            other->host = str_dup("192.0.2.61");
            other->connected = CON_RECOVERY_CODE;
            other->outsize = 2048;
            other->outbuf = GC_MALLOC(other->outsize);
            memcpy(other->account_candidate, d->account_candidate, sizeof(other->account_candidate));
            other->next = d;
            descriptor_list = other;
            nanny(other, replay);
        } else if (mode == 7) {
            char short_password[] = "short";
            nanny(d, short_password);
        } else if (d->connected == CON_RECOVERY_PASSWORD) {
            if (mode == 6 || mode == 12) {
                const ACCOUNT *existing = account_find_id(&accounts, id);
                ACCOUNT changed = *existing;
                if (mode == 6) {
                    changed.password_hash = "$changed";
                } else {
                    changed.email = "new@example.com";
                }
                if (!account_store_save(&accounts, &changed)) {
                    return 2;
                }
            }
            if (mode == 8) {
                free(accounts.directory);
                accounts.directory = strdup("/nonexistent-mhs-account-store");
            }
            char password[64];
            snprintf(password, sizeof(password), "%s", new_password);
            nanny(d, password);
            started = started && password[0] == '\0';
            if (mode == 5) {
                descriptor_list = NULL;
            }
            for (int i = 0; i < 500; i++) {
                struct timespec delay = {.tv_nsec = 10000000};
                nanosleep(&delay, NULL);
                process_account_auth();
                if (mode != 5 && d->connected != CON_RECOVERY_HASHING) {
                    break;
                }
                if (mode == 5 && i >= 100) {
                    break;
                }
            }
        }
    }
    if (mode == 14 && d->connected == CON_GET_NAME) {
        char login[] = "@account", login_email[] = "player@example.com", login_password[64];
        snprintf(login_password, sizeof(login_password), "%s", new_password);
        nanny(d, login);
        nanny(d, login_email);
        nanny(d, login_password);
        for (int i = 0; i < 500 && d->connected == CON_ACCOUNT_AUTH_PENDING; i++) {
            struct timespec delay = {.tv_nsec = 10000000};
            nanosleep(&delay, NULL);
            process_account_auth();
        }
    }
    const ACCOUNT *result = account_find_id(&accounts, id);
    bool old_ok = result && argon2id_verify(result->password_hash, old_password, strlen(old_password)) == ARGON2_OK;
    bool success =
        started && result && result->character_count == 1 && strcmp(result->characters[0], "Rauen") == 0 &&
        (mode == 0   ? d->connected == CON_GET_NAME &&
                           argon2id_verify(result->password_hash, new_password, strlen(new_password)) == ARGON2_OK
         : mode == 2 ? d->connected == CON_RECOVERY_CODE && recovery_test_mail_count == 0 && old_ok
         : mode == 3 ? d->connected == CON_GET_NAME && old_ok
         : mode == 4 ? other && other->connected == CON_RECOVERY_CODE && d->connected == CON_RECOVERY_PASSWORD && old_ok
         : mode == 6 ? d->connected == CON_GET_NAME && strcmp(result->password_hash, "$changed") == 0
         : mode == 7 ? d->connected == CON_GET_NAME && old_ok
         : mode == 8 ? d->connected == CON_GET_NAME && old_ok
         : mode == 11 ? d->connected == CON_GET_NAME && old_ok
         : mode == 12 ? d->connected == CON_GET_NAME && old_ok && strcmp(result->email, "new@example.com") == 0
         : mode == 15 ? d->connected == CON_RECOVERY_CODE && recovery_test_mail_count == 2 && old_ok
         : mode == 14 ? d->connected == CON_ACCOUNT_MENU && strcmp(d->account_id, id) == 0 &&
                            argon2id_verify(result->password_hash, new_password, strlen(new_password)) == ARGON2_OK
         : mode == 10 ? d->connected == CON_GET_NAME && recovery_test_mail_count == 1 && old_ok
         : mode == 1  ? d->connected == CON_RECOVERY_CODE && old_ok
                      : old_ok);
    descriptor_list = NULL;
    if (other) {
        free_descriptor(other);
    }
    free_descriptor(d);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             directory,
             id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(directory);
    return success ? 0 : 1;
}

static int run_account_recovery_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(account_recovery_case(mode));
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static DESCRIPTOR_DATA *registration_test_descriptor(void) {
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.81");
    d->connected = CON_GET_NAME;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    return d;
}

static int account_registration_case(int mode) {
    char directory[] = "/tmp/mhs-registration-XXXXXX";
    if (!mkdtemp(directory) || !account_store_load(&accounts, directory)) {
        return 2;
    }
    accounts_ready = true;
    DESCRIPTOR_DATA *d = registration_test_descriptor(), *other = NULL;
    descriptor_list = d;
    char command[] = "@signup", email[] = "new@example.com", original_code[33];
    nanny(d, command);
    nanny(d, email);
    bool prepared = d->connected == CON_REGISTER_CODE && registration_test_code[0] &&
                    !account_find_email(&accounts, "new@example.com");
    snprintf(original_code, sizeof(original_code), "%s", registration_test_code);
    if (mode == 1 || mode == 3) {
        for (int i = 0; i < (mode == 3 ? 5 : 1); i++) {
            char wrong[] = "wrong-code";
            nanny(d, wrong);
        }
    } else if (mode == 2) {
        d->connected = CON_GET_NAME;
        char retry[] = "@signup", same_email[] = "NEW@example.com";
        nanny(d, retry);
        nanny(d, same_email);
    } else if (mode == 4) {
        char resend[] = "resend";
        nanny(d, resend);
    } else {
        if (mode == 13) {
            int sockets[2];
            if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
                return 2;
            }
            d->descriptor = sockets[0];
            close_socket(d);
            close(sockets[1]);
            d = registration_test_descriptor();
            descriptor_list = d;
            char retry[] = "@signup", same_email[] = "new@example.com";
            nanny(d, retry);
            nanny(d, same_email);
            prepared = prepared && d->connected == CON_REGISTER_CODE && registration_test_mail_count == 1;
        }
        if (mode == 6) {
            char attacker_password[] = "attacker chosen password";
            nanny(d, attacker_password);
        }
        if (mode == 6 || mode == 7) {
            other = registration_test_descriptor();
            other->next = d;
            descriptor_list = other;
            char retry[] = "@signup", same_email[] = "new@example.com";
            nanny(other, retry);
            nanny(other, same_email);
        }
        DESCRIPTOR_DATA *verified = mode == 6 ? other : d;
        char code[33];
        snprintf(code, sizeof(code), "%s", original_code);
        nanny(verified, code);
        prepared = prepared && verified->connected == CON_REGISTER_PASSWORD && code[0] == '\0';
        if (mode == 12) {
            other = registration_test_descriptor();
            other->next = d;
            descriptor_list = other;
            char retry[] = "@signup", same_email[] = "new@example.com";
            nanny(other, retry);
            nanny(other, same_email);
            prepared = prepared && other->connected == CON_GET_NAME && verified->connected == CON_REGISTER_PASSWORD;
        }
        if (mode == 7) {
            char replay[33];
            snprintf(replay, sizeof(replay), "%s", original_code);
            nanny(other, replay);
            prepared = prepared && other->connected == CON_GET_NAME && verified->connected == CON_REGISTER_PASSWORD;
        }
        if (mode == 8) {
            int sockets[2];
            if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
                return 2;
            }
            d->descriptor = sockets[0];
            close_socket(d);
            close(sockets[1]);
            d = registration_test_descriptor();
            descriptor_list = d;
            char retry[] = "@signup", same_email[] = "new@example.com";
            nanny(d, retry);
            nanny(d, same_email);
            prepared = prepared && registration_test_mail_count == 2 && d->connected == CON_REGISTER_CODE;
        } else if (mode != 10) {
            if (mode == 9) {
                char short_password[] = "short";
                nanny(verified, short_password);
                prepared = prepared && short_password[0] == '\0' && verified->connected == CON_REGISTER_PASSWORD;
            }
            if (mode == 11) {
                free(accounts.directory);
                accounts.directory = strdup("/nonexistent-mhs-signup-store");
            }
            char password[] = "long enough password";
            nanny(verified, password);
            prepared = prepared && password[0] == '\0';
            if (mode == 5) {
                registration_test_watched_request = d->account_request;
                int sockets[2];
                if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
                    return 2;
                }
                d->descriptor = sockets[0];
                close_socket(d);
                close(sockets[1]);
                d = registration_test_descriptor();
                descriptor_list = d;
                char retry[] = "@signup", same_email[] = "new@example.com";
                nanny(d, retry);
                nanny(d, same_email);
                prepared = prepared && d->connected == CON_REGISTER_CODE && registration_test_mail_count == 2;
                for (int i = 0; i < 500 && !registration_test_hash_completed; i++) {
                    struct timespec delay = {.tv_nsec = 10000000};
                    nanosleep(&delay, NULL);
                    process_account_auth();
                }
                prepared = prepared && registration_test_hash_completed;
            } else {
                for (int i = 0; i < 500 && verified->connected == CON_REGISTER_HASHING; i++) {
                    struct timespec delay = {.tv_nsec = 10000000};
                    nanosleep(&delay, NULL);
                    process_account_auth();
                }
            }
        }
    }
    const ACCOUNT *account = account_find_email(&accounts, "new@example.com");
    DESCRIPTOR_DATA *verified = mode == 6 ? other : d;
    bool success =
        prepared &&
        (mode == 1 || mode == 2 || mode == 4 || mode == 5 || mode == 8 ? !account && d->connected == CON_REGISTER_CODE
         : mode == 3                                                   ? !account && d->connected == CON_GET_NAME
         : mode == 10 ? !account && d->connected == CON_REGISTER_PASSWORD
         : mode == 11
             ? !account && d->connected == CON_GET_NAME
             : account && account->verified && verified->connected == CON_ACCOUNT_MENU &&
                   argon2id_verify(account->password_hash, "long enough password", 20) == ARGON2_OK &&
                   (mode != 6 || argon2id_verify(account->password_hash, "attacker chosen password", 24) != ARGON2_OK));
    char path[512];
    if (account) {
        snprintf(path,
                 sizeof(path),
                 "%s/%s.acct",
                 directory,
                 account->id);
        unlink(path);
    }
    descriptor_list = NULL;
    if (other) {
        free_descriptor(other);
    }
    free_descriptor(d);
    account_store_clear(&accounts);
    rmdir(directory);
    return success ? 0 : 1;
}

static int run_account_registration_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(account_registration_case(mode));
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int account_login_case(int mode) {
    char directory[] = "/tmp/mhs-login-XXXXXX", path[512], hash[256];
    const char *id = "0123456789abcdef0123456789abcdef";
    const char *salt = "fixed-test-salt!";
    const char *password = mode == 6 ? " leading password " : "correct horse";
    char *characters[] = {"Rauen"};
    if (!mkdtemp(directory) ||
        argon2id_hash_encoded(2,
                              19456,
                              1,
                              password,
                              strlen(password),
                              salt,
                              strlen(salt),
                              32,
                              hash,
                              sizeof(hash)) != ARGON2_OK ||
        !account_store_load(&accounts, directory)) {
        return 2;
    }
    ACCOUNT account = {.id = (char *)id,
                       .email = "player@example.com",
                       .password_hash = hash,
                       .verified = mode != 2,
                       .characters = characters,
                       .character_count = 1};
    if (!account_store_save(&accounts, &account)) {
        return 2;
    }
    accounts_ready = true;
    DESCRIPTOR_DATA *d = new_descriptor();
    DESCRIPTOR_DATA *second_descriptor = NULL;
    d->host = str_dup("192.0.2.42");
    d->connected = CON_GET_NAME;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    descriptor_list = d;
    bool success = false;
    if (mode == 3) {
        char name[] = "Rauen";
        nanny(d, name);
        success = d->connected == CON_GET_NAME && !d->character && strstr(d->outbuf, "owning account") != NULL;
    } else if (mode == 8) {
        d->input_received = true;
        strcpy(d->inbuf, "  @account\nplayer@example.com\npass~word\n");
        read_from_buffer(d);
        success = strcmp(d->incomm, "  @account") == 0 && strcmp(d->inbuf, "player@example.com\npass~word\n") == 0;
    } else if (mode == 7) {
        d->connected = CON_ACCOUNT_EMAIL;
        d->input_received = true;
        strcpy(d->inbuf, "player@example.com\npass~word\n");
        read_from_buffer(d);
        success = strcmp(d->incomm, "player@example.com") == 0 && strcmp(d->inbuf, "pass~word\n") == 0;
    } else if (mode == 5) {
        d->connected = CON_ACCOUNT_PASSWORD;
        strcpy(d->inlast, "previous command");
        strcpy(d->inbuf, "!pass~word\n");
        d->input_received = true;
        read_from_buffer(d);
        success = d->inlast[0] == '\0' && strcmp(d->incomm, "!pass~word") == 0;
    } else {
        char command[] = "@account";
        char email[64];
        snprintf(email, sizeof(email), "%s", mode == 10 ? "missing@example.com" : "PLAYER@example.com");
        char secret[32];
        snprintf(secret, sizeof(secret), "%s", mode == 1 ? "wrong" : password);
        nanny(d, command);
        nanny(d, email);
        nanny(d, secret);
        for (int i = 0; i < 500 && d->connected == CON_ACCOUNT_AUTH_PENDING; i++) {
            struct timespec delay = {.tv_nsec = 10000000};
            nanosleep(&delay, NULL);
            process_account_auth();
        }
        if (mode == 0 || mode == 6) {
            success = d->connected == CON_ACCOUNT_MENU && strcmp(d->account_id, id) == 0 &&
                      strstr(d->outbuf, "Rauen") != NULL;
        } else if (mode == 1 || mode == 2 || mode == 10) {
            success = d->connected == CON_ACCOUNT_EMAIL && d->account_id[0] == '\0';
        } else if (mode == 9) {
            success = secret[0] == '\0';
        } else if (mode == 4) {
            char invalid[] = "2";
            nanny(d, invalid);
            success = d->connected == CON_ACCOUNT_MENU && !d->character;
        } else if (mode >= 13 && mode <= 17) {
            const char *choices[] = {"Rauen",
                                     "1",
                                     "Missing",
                                     "rAuEn",
                                     "rauen  "};
            char selected[32];
            snprintf(selected, sizeof(selected), "%s", choices[mode - 13]);
            claim_test_active = true;
            claim_test_loaded = 0;
            claim_test_last_name[0] = '\0';
            nanny(d, selected);
            success = mode == 15 ? claim_test_loaded == 0 && d->connected == CON_ACCOUNT_MENU
                                 : claim_test_loaded == 1 && strcmp(claim_test_last_name, "Rauen") == 0 &&
                                       strstr(d->outbuf, "That character file is unavailable") != NULL;
            claim_test_active = false;
        } else if (mode == 18) {
            char *other_characters[] = {"Another"};
            ACCOUNT other = {.id = "fedcba9876543210fedcba9876543210",
                             .email = "other@example.com",
                             .password_hash = hash,
                             .verified = true,
                             .characters = other_characters,
                             .character_count = 1};
            bool saved = account_store_save(&accounts, &other);
            char other_name[] = "Another";
            claim_test_active = true;
            claim_test_loaded = 0;
            nanny(d, other_name);
            success = saved && d->connected == CON_ACCOUNT_MENU && claim_test_loaded == 0;
            claim_test_active = false;
        } else if (mode == 11) {
            second_descriptor = new_descriptor();
            second_descriptor->host = str_dup("192.0.2.42");
            second_descriptor->connected = CON_GET_NAME;
            second_descriptor->outsize = 2048;
            second_descriptor->outbuf = GC_MALLOC(second_descriptor->outsize);
            second_descriptor->next = d;
            descriptor_list = second_descriptor;
            char second_command[] = "@account";
            char second_email[] = "player@example.com";
            char second_password[] = "correct horse";
            nanny(second_descriptor, second_command);
            nanny(second_descriptor, second_email);
            nanny(second_descriptor, second_password);
            for (int i = 0; i < 500 && second_descriptor->connected == CON_ACCOUNT_AUTH_PENDING; i++) {
                struct timespec delay = {.tv_nsec = 10000000};
                nanosleep(&delay, NULL);
                process_account_auth();
            }
            success = d->connected == CON_ACCOUNT_MENU && second_descriptor->connected == CON_ACCOUNT_MENU &&
                      strcmp(d->account_id, second_descriptor->account_id) == 0;
        } else if (mode == 12) {
            bool signed_in = d->connected == CON_ACCOUNT_MENU && strcmp(d->account_id, id) == 0;
            char *other_characters[] = {"Another"};
            ACCOUNT other = {.id = "fedcba9876543210fedcba9876543210",
                             .email = "other@example.com",
                             .password_hash = hash,
                             .verified = true,
                             .characters = other_characters,
                             .character_count = 1};
            bool saved = account_store_save(&accounts, &other);
            char other_name[] = "Another";
            d->connected = CON_GET_NAME;
            nanny(d, other_name);
            success = signed_in && saved && d->connected == CON_GET_NAME && !d->character &&
                      strstr(d->outbuf, "owning account") != NULL;
        }
    }
    descriptor_list = NULL;
    if (second_descriptor) {
        free_descriptor(second_descriptor);
    }
    free_descriptor(d);
    account_store_clear(&accounts);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             directory,
             id);
    unlink(path);
    snprintf(path, sizeof(path), "%s/fedcba9876543210fedcba9876543210.acct", directory);
    unlink(path);
    rmdir(directory);
    return success ? 0 : 1;
}

static int run_account_login_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid < 0) {
        return -1;
    }
    if (pid == 0) {
        _exit(account_login_case(mode));
    }
    int status;
    if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status)) {
        return -1;
    }
    return WEXITSTATUS(status);
}

static void test_account_login_rate_limit(void) {
    bool allowed = true;
    for (int i = 0; i < 5; i++) {
        allowed = allowed && account_auth_allow_attempt("rate-limit-test", 1000);
    }
    ok(allowed && !account_auth_allow_attempt("rate-limit-test", 1001) &&
           account_auth_allow_attempt("rate-limit-test", 1060),
       "account login attempts are rate-limited per host");
}

static void test_account_password_hash(void) {
    const char *id = "1234567890abcdef1234567890abcdef";
    const char *password = "a signup password";
    uint64_t submitted = account_auth_hash_submit(id, password), request = 0;
    char result_id[33], hash[256];
    bool valid = false, received = false;
    for (int i = 0; submitted && i < 500 && !received; i++) {
        received = account_auth_poll(&request, result_id, hash, &valid);
        if (!received) {
            struct timespec delay = {.tv_nsec = 10000000};
            nanosleep(&delay, NULL);
        }
    }
    ok(received && request == submitted && valid && strcmp(result_id, id) == 0 &&
           argon2id_verify(hash, password, strlen(password)) == ARGON2_OK,
       "account signup hashes passwords asynchronously with Argon2id");
}

static int camp_command_case(int mode) {
    char accounts_dir[] = "/tmp/mhs-characters-accounts-XXXXXX";
    char players_dir[] = "/tmp/mhs-characters-players-XXXXXX";
    const char *id = "0123456789abcdef0123456789abcdef";
    char *characters[] = {"Oldhero", "Another"};
    ACCOUNT account = {.id = (char *)id,
                       .email = "one@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = characters,
                       .character_count = 2};
    if (!mkdtemp(accounts_dir) || !mkdtemp(players_dir) || !account_store_load(&accounts, accounts_dir) ||
        !account_store_save(&accounts, &account)) {
        return 1;
    }
    accounts_ready = true;
    creation_commit_test_active = true;
    creation_commit_test_save_failure = mode == 3;
    snprintf(creation_commit_test_players, sizeof(creation_commit_test_players), "%s", players_dir);
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) != 0) {
        return 1;
    }
    CHAR_DATA *ch = new_char();
    ch->pcdata = new_pcdata();
    ch->name = str_dup("Oldhero");
    ch->level = 10;
    ch->id = 12345;
    ch->position = mode == 1 ? POS_FIGHTING : POS_STANDING;
    AREA_DATA area = {.nplayer = 1};
    ROOM_INDEX_DATA room = {.area = &area};
    ch->in_room = &room;
    room.people = ch;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.80");
    d->descriptor = sockets[0];
    d->connected = CON_PLAYING;
    d->character = ch;
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    d->outbuf[0] = '\0';
    ch->desc = d;
    if (mode != 2) {
        snprintf(d->account_id, sizeof(d->account_id), "%s", id);
    }
    descriptor_list = d;
    char_list = ch;
    do_camp(ch, "");
    char player_path[1024];
    snprintf(player_path, sizeof(player_path), "%s/Oldhero", players_dir);
    bool saved = access(player_path, F_OK) == 0;
    bool success = mode == 0 ? d->connected == CON_ACCOUNT_MENU && !d->character && char_list == NULL && saved &&
                                   strcmp(d->account_id, id) == 0 && strstr(d->outbuf, "Another") != NULL
                             : d->connected == CON_PLAYING && d->character == ch && !saved &&
                                   (mode != 1 || strstr(d->outbuf, "fighting") != NULL) &&
                                   (mode != 2 || strstr(d->outbuf, "logged in to an account") != NULL) &&
                                   (mode != 3 || strstr(d->outbuf, "Unable to save") != NULL);
    return success ? 0 : 1;
}

static int run_camp_command_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        int null_fd = open("/dev/null", O_WRONLY);
        if (null_fd >= 0) {
            dup2(null_fd, STDOUT_FILENO);
            dup2(null_fd, STDERR_FILENO);
            close(null_fd);
        }
        _exit(camp_command_case(mode));
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int account_menu_details_case(int mode) {
    char directory[] = "/tmp/mhs-menu-details-XXXXXX", path[512];
    const char *id = "0123456789abcdef0123456789abcdef";
    char *characters[] = {"Older", "Newer", "Missing"};
    if (!mkdtemp(directory) || !account_store_load(&accounts, directory)) {
        return 0;
    }
    ACCOUNT account = {.id = (char *)id,
                       .email = "details@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = characters,
                       .character_count = 3};
    if (!account_store_save(&accounts, &account)) {
        return 0;
    }
    snprintf(bank_test_directory, sizeof(bank_test_directory), "%s", directory);
    bank_test_paths = true;
    snprintf(path, sizeof(path), "%s/Older", directory);
    FILE *fp = fopen(path, "w");
    if (!fp) {
        return 0;
    }
    fputs("#PLAYER\nLogO 100\nDesc A description\nLevl 60\n~\nRace human~\nCla 0\nLevl 12\nClan honor~\nRank "
          "3\nEnd\n#END\n",
          fp);
    fclose(fp);
    snprintf(path, sizeof(path), "%s/Newer", directory);
    fp = fopen(path, "w");
    if (!fp) {
        return 0;
    }
    fputs("#PLAYER\nLogO 200\nRace dragon~\nCla 9\nLevl 25\nClan loner~\nEnd\n#END\n", fp);
    fclose(fp);
    snprintf(path, sizeof(path), "%s/Missing", directory);
    fp = fopen(path, "w");
    if (!fp) {
        return 0;
    }
    fputs("#PLAYER\nClan outcast~\nEnd\n#END\n", fp);
    fclose(fp);
    accounts_ready = true;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.42");
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    memcpy(d->account_id, id, 33);
    descriptor_list = d;
    show_account_menu(d);
    bool success = false;
    if (mode == 0) {
        success = strstr(d->outbuf, "1. [25 Dragon Sam] [ Loner ] Newer") &&
                  strstr(d->outbuf, "2. [12  Human Mag] [ Honor /3] Older") &&
                  strstr(d->outbuf, "3. [details unavailable] [Outcast] Missing");
    } else if (mode == 1) {
        snprintf(path, sizeof(path), "%s/Older", directory);
        fp = fopen(path, "w");
        if (fp) {
            fputs("#PLAYER\nLogO 500\nRace human~\nCla 0\nLevl 12\nEnd\n", fp);
            fclose(fp);
        }
        char choice[] = "1";
        claim_test_active = true;
        claim_test_loaded = 0;
        claim_test_last_name[0] = '\0';
        nanny(d, choice);
        success = fp && claim_test_loaded == 1 && strcmp(claim_test_last_name, "Newer") == 0;
        claim_test_active = false;
    }
    descriptor_list = NULL;
    free_descriptor(d);
    bank_test_paths = false;
    snprintf(path, sizeof(path), "%s/Older", directory);
    unlink(path);
    snprintf(path, sizeof(path), "%s/Newer", directory);
    unlink(path);
    snprintf(path, sizeof(path), "%s/Missing", directory);
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             directory,
             id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(directory);
    return success;
}

static int run_account_menu_details_case(int mode) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(account_menu_details_case(mode) ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int account_menu_alignment_case(size_t count, int width) {
    char directory[] = "/tmp/mhs-menu-alignment-XXXXXX", path[512];
    const char *id = "0123456789abcdef0123456789abcdef";
    char names[100][13], *characters[100];
    for (size_t i = 0; i < count; i++) {
        snprintf(names[i],
                 sizeof(names[i]),
                 "Player%c%c", (int)('a' + i / 26), (int)('a' + i % 26));
        characters[i] = names[i];
    }
    if (!mkdtemp(directory) || !account_store_load(&accounts, directory)) {
        return 0;
    }
    ACCOUNT account = {.id = (char *)id,
                       .email = "alignment@example.com",
                       .password_hash = "$hash",
                       .verified = true,
                       .characters = characters,
                       .character_count = count};
    if (!account_store_save(&accounts, &account)) {
        return 0;
    }
    snprintf(bank_test_directory, sizeof(bank_test_directory), "%s", directory);
    bank_test_paths = true;
    snprintf(path,
             sizeof(path),
             "%s/%s",
             directory,
             names[0]);
    FILE *fp = fopen(path, "w");
    if (!fp) {
        return 0;
    }
    fputs("#PLAYER\nRace human~\nCla 0\nLevl 12\nEnd\n#END\n", fp);
    fclose(fp);

    CLAN_DATA outcast = {.name = "Outcast", .default_clan = CLAN_OUTCAST};
    CLAN_DATA loner = {.name = "Loner", .default_clan = CLAN_LONER, .next = &outcast};
    CLAN_DATA clan = {.name = "Example", .next = &loner};
    CLAN_CHAR ranked = {.name = names[0], .rank = 4, .clan = &clan};
    CLAN_CHAR lone = {.name = names[1], .clan = &loner};
    CLAN_CHAR cast = {.name = names[2], .clan = &outcast};
    clan.members = &ranked;
    loner.members = &lone;
    outcast.members = &cast;
    clan_first = &clan;

    accounts_ready = true;
    DESCRIPTOR_DATA *d = new_descriptor();
    d->host = str_dup("192.0.2.42");
    d->outsize = 2048;
    d->outbuf = GC_MALLOC(d->outsize);
    memcpy(d->account_id, id, 33);
    descriptor_list = d;
    show_account_menu(d);
    bool success = strstr(d->outbuf, "[12  Human Mag] <Example /4> Playeraa") &&
                   strstr(d->outbuf, "[details unavailable] < Loner > Playerab") &&
                   strstr(d->outbuf, "[details unavailable] <Outcast> Playerac") &&
                   strstr(d->outbuf, "[details unavailable] Playerad\n");
    size_t rows = 0;
    const char *line = d->outbuf;
    while (*line) {
        while (*line == '\r' || *line == '\n') {
            line++;
        }
        const char *end = strchr(line, '\n');
        if (!end) {
            break;
        }
        const char *number = line;
        while (*number == ' ') {
            number++;
        }
        if (isdigit((unsigned char)*number)) {
            char *after;
            unsigned long value = strtoul(number, &after, 10);
            rows++;
            if (value != rows || after[0] != '.' || after[1] != ' ' || after[2] != '[' ||
                after + 2 - line != width + 2) {
                success = false;
            }
        }
        line = end + 1;
    }
    success = success && rows == count;
    descriptor_list = NULL;
    free_descriptor(d);
    clan_first = NULL;
    bank_test_paths = false;
    snprintf(path,
             sizeof(path),
             "%s/%s",
             directory,
             names[0]);
    unlink(path);
    snprintf(path,
             sizeof(path),
             "%s/%s.acct",
             directory,
             id);
    unlink(path);
    account_store_clear(&accounts);
    rmdir(directory);
    return success;
}

static int run_account_menu_alignment_case(size_t count, int width) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        _exit(account_menu_alignment_case(count, width) ? 0 : 1);
    }
    int status;
    return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void run_account_login_tests(void) {
    ok(run_account_menu_alignment_case(9, 1) == 0, "character menu aligns nine entries and shows clan affiliations");
    ok(run_account_menu_alignment_case(10, 2) == 0, "character menu aligns ten entries");
    ok(run_account_menu_alignment_case(99, 2) == 0, "character menu aligns 99 entries");
    ok(run_account_menu_alignment_case(100, 3) == 0, "character menu aligns 100 entries");
    ok(run_account_menu_details_case(0) == 0, "character menu shows details in most recent save order");
    ok(run_account_menu_details_case(1) == 0, "number selection follows the displayed order");
    ok(run_camp_command_case(0) == 0, "camp saves and returns to the account menu");
    ok(run_camp_command_case(1) == 0, "camp is blocked during combat");
    ok(run_camp_command_case(2) == 0, "camp requires an account session");
    ok(run_camp_command_case(3) == 0, "camp stays in game if saving fails");
    test_account_password_hash();
    ok(run_character_delete_case(0) == 0, "confirmed deletion removes the owned character and releases its name");
    ok(run_character_delete_case(1) == 0, "unclaimed characters can still be deleted");
    ok(run_character_delete_case(2) == 0, "deletion is refused when account storage is unavailable");
    ok(run_character_delete_case(3) == 0, "interrupted deletion completes during account recovery");
    ok(run_character_delete_case(4) == 0, "the first delete command only requests confirmation");
    ok(run_character_delete_case(5) == 0, "a delete argument cancels confirmation");
    ok(run_character_delete_case(6) == 0, "a different account cannot delete an owned character");
    ok(run_character_delete_case(7) == 0, "failed account preparation leaves the character intact");
    ok(run_character_delete_case(8) == 0, "a player-file removal failure retains ownership until recovery");
    ok(run_character_rename_case(0) == 0, "renaming a character transfers its account ownership");
    ok(run_character_rename_case(1) == 0, "a failed renamed-player save retains the original name and ownership");
    ok(run_character_rename_case(2) == 0, "an unclaimed character can still be renamed");
    ok(run_character_rename_case(3) == 0, "renaming rejects a name reserved by another account");
    ok(run_character_rename_case(4) == 0, "renaming fails safely when account storage is unavailable");
    ok(run_character_rename_case(5) == 0, "an interrupted account rename is completed on recovery");
    ok(run_account_recovery_case(0) == 0, "email recovery replaces the password and preserves characters");
    ok(run_account_recovery_case(1) == 0, "an incorrect recovery code leaves the password unchanged");
    ok(run_account_recovery_case(2) == 0, "unknown recovery emails receive the same response without a message");
    ok(run_account_recovery_case(3) == 0, "recovery code attempts are bounded");
    ok(run_account_recovery_case(4) == 0, "a recovery code cannot be reused");
    ok(run_account_recovery_case(5) == 0, "disconnecting during password hashing does not change the password");
    ok(run_account_recovery_case(6) == 0, "recovery does not overwrite a password changed in another session");
    ok(run_account_recovery_case(7) == 0, "invalid new passwords do not change the account");
    ok(run_account_recovery_case(8) == 0, "a failed password save leaves the previous password intact");
    ok(run_account_recovery_case(9) == 0, "pipelined recovery input preserves later lines");
    ok(run_account_recovery_case(10) == 0, "failed guesses cannot bypass the per-email resend limit");
    ok(run_account_recovery_case(11) == 0, "expired recovery codes cannot change the password");
    ok(run_account_recovery_case(12) == 0, "a code sent to an old email cannot reset the account");
    ok(run_account_recovery_case(13) == 0, "recovery passwords bypass command history and substitution");
    ok(run_account_recovery_case(14) == 0, "the new password signs into the recovered account");
    ok(run_account_recovery_case(15) == 0, "a new recovery code can be requested after the cooldown");
    ok(run_account_creation_menu_case(0) == 0, "account menu starts character creation");
    ok(run_account_creation_menu_case(1) == 0, "character creation can be cancelled before naming");
    ok(run_account_creation_menu_case(2) == 0, "account character creation starts without a separate password");
    ok(run_account_creation_menu_case(3) == 0, "account character creation rejects an owned name");
    ok(run_account_creation_commit_case(0) == 0, "completed account creation saves ownership");
    ok(run_account_creation_commit_case(1) == 0, "failed player save releases the pending name");
    ok(run_account_creation_commit_case(2) == 0, "a saved character is linked after interrupted account commit");
    ok(run_account_claim_case(0) == 0, "a valid character password claims the character");
    ok(run_account_claim_case(1) == 0, "an incorrect character password cannot claim it");
    ok(run_account_claim_case(2) == 0, "an already claimed character cannot be claimed again");
    ok(run_account_claim_case(3) == 0, "a missing character cannot be claimed");
    ok(run_account_claim_case(4) == 0, "claiming cleans up the temporarily loaded pet");
    ok(run_account_claim_case(5) == 0, "a connected character cannot be claimed");
    ok(run_account_registration_case(0) == 0, "a valid email code creates a verified account");
    ok(run_account_registration_case(1) == 0, "an incorrect email code does not create an account");
    ok(run_account_registration_case(2) == 0, "a pending registration can be resumed by email");
    ok(run_account_registration_case(3) == 0, "verification attempts are bounded");
    ok(run_account_registration_case(4) == 0, "verification resends are rate-limited");
    ok(run_account_registration_case(5) == 0,
       "disconnect during signup hashing cannot create an account or affect a recycled descriptor");
    ok(run_account_registration_case(6) == 0, "the email verifier chooses the signup password");
    ok(run_account_registration_case(7) == 0, "a signup verification code cannot be reused");
    ok(run_account_registration_case(8) == 0, "disconnect after verification requires a new signup code");
    ok(run_account_registration_case(9) == 0, "a short signup password can be retried after verification");
    ok(run_account_registration_case(10) == 0, "email verification alone does not create an account");
    ok(run_account_registration_case(11) == 0, "signup account save failure does not create an account");
    ok(run_account_registration_case(12) == 0, "another connection cannot take over a verified signup");
    ok(run_account_registration_case(13) == 0, "signup can resume after disconnect before email verification");
    test_account_login_rate_limit();
    ok(run_account_login_case(0) == 0, "verified account login displays its characters");
    ok(run_account_login_case(1) == 0, "wrong account password is rejected");
    ok(run_account_login_case(2) == 0, "unverified accounts cannot reach the character menu");
    ok(run_account_login_case(3) == 0, "claimed characters cannot use the legacy login");
    ok(run_account_login_case(4) == 0, "character menu rejects choices outside the account list");
    ok(run_account_login_case(5) == 0, "account passwords bypass command history and substitution");
    ok(run_account_login_case(6) == 0, "account passwords preserve leading and trailing spaces");
    ok(run_account_login_case(7) == 0, "buffered account input does not transform the following password");
    ok(run_account_login_case(8) == 0, "pipelined account login preserves the following password");
    ok(run_account_login_case(9) == 0, "account password input is cleared after submission");
    ok(run_account_login_case(10) == 0, "unknown accounts cannot reach the character menu");
    ok(run_account_login_case(11) == 0, "an account supports multiple simultaneous sessions");
    ok(run_account_login_case(12) == 0, "an account cannot select another account's character");
    ok(run_account_login_case(13) == 0, "character menu selects an owned character by name");
    ok(run_account_login_case(14) == 0, "character menu selects an owned character by number");
    ok(run_account_login_case(15) == 0, "character menu rejects an unknown name");
    ok(run_account_login_case(16) == 0, "character name selection ignores case");
    ok(run_account_login_case(17) == 0, "character name selection ignores trailing spaces");
    ok(run_account_login_case(18) == 0, "character menu rejects names owned by another account");
}

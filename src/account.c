#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "account.h"

ACCOUNT_STORE accounts;
bool accounts_ready;

static unsigned email_bucket(const char *email) {
    unsigned hash = 0;
    for (; *email; email++) {
        hash = (hash * 31 + (unsigned char)tolower((unsigned char)*email)) % ACCOUNT_EMAIL_BUCKETS;
    }
    return hash;
}

static bool valid_text(const char *value, size_t limit) {
    if (!value || !*value || strlen(value) > limit) {
        return false;
    }
    for (const unsigned char *p = (const unsigned char *)value; *p; p++) {
        if (*p < 32 || *p >= 127 || *p == '~') {
            return false;
        }
    }
    return true;
}

static bool valid_account(const ACCOUNT *account) {
    if (!account || !account->id || strlen(account->id) != ACCOUNT_ID_LENGTH || !valid_text(account->email, 254) ||
        !valid_text(account->password_hash, 255) || (account->character_count && !account->characters)) {
        return false;
    }
    for (const char *p = account->id; *p; p++) {
        if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f'))) {
            return false;
        }
    }
    if (account->pending_character) {
        size_t n = strlen(account->pending_character);
        if (n < 2 || n > 12) {
            return false;
        }
        for (const unsigned char *p = (const unsigned char *)account->pending_character; *p; p++) {
            if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) {
                return false;
            }
        }
        for (size_t i = 0; i < account->character_count; i++) {
            if (account->characters[i] && strcasecmp(account->pending_character, account->characters[i]) == 0) {
                return false;
            }
        }
    }
    if (account->pending_rename_from) {
        size_t n = strlen(account->pending_rename_from);
        bool owned = false;
        if (!account->pending_character || n < 2 || n > 12) {
            return false;
        }
        for (const unsigned char *p = (const unsigned char *)account->pending_rename_from; *p; p++) {
            if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) {
                return false;
            }
        }
        for (size_t i = 0; i < account->character_count; i++) {
            if (account->characters[i] && strcasecmp(account->pending_rename_from, account->characters[i]) == 0) {
                owned = true;
                break;
            }
        }
        if (!owned) {
            return false;
        }
    }
    if (account->pending_delete) {
        size_t n = strlen(account->pending_delete);
        bool owned = false;
        if (account->pending_character || account->pending_rename_from || n < 2 || n > 12) {
            return false;
        }
        for (const unsigned char *p = (const unsigned char *)account->pending_delete; *p; p++) {
            if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'))) {
                return false;
            }
        }
        for (size_t i = 0; i < account->character_count; i++) {
            if (account->characters[i] && strcasecmp(account->pending_delete, account->characters[i]) == 0) {
                owned = true;
                break;
            }
        }
        if (!owned) {
            return false;
        }
    }
    for (size_t i = 0; i < account->character_count; i++) {
        if (!valid_text(account->characters[i], 64)) {
            return false;
        }
        for (size_t j = 0; j < i; j++) {
            if (strcasecmp(account->characters[i], account->characters[j]) == 0) {
                return false;
            }
        }
    }
    return true;
}

static void free_account(ACCOUNT *account) {
    if (!account) {
        return;
    }
    free(account->id);
    free(account->email);
    free(account->password_hash);
    free(account->pending_character);
    free(account->pending_rename_from);
    free(account->pending_delete);
    for (size_t i = 0; i < account->character_count; i++) {
        free(account->characters[i]);
    }
    free(account->characters);
    free(account);
}

void account_store_clear(ACCOUNT_STORE *store) {
    ACCOUNT *account = store->accounts;
    while (account) {
        ACCOUNT *next = account->next;
        free_account(account);
        account = next;
    }
    free(store->directory);
    memset(store, 0, sizeof(*store));
}

const ACCOUNT *account_find_id(const ACCOUNT_STORE *store, const char *id) {
    if (!id) {
        return NULL;
    }
    for (ACCOUNT *p = store->accounts; p; p = p->next) {
        if (strcmp(p->id, id) == 0) {
            return p;
        }
    }
    return NULL;
}

const ACCOUNT *account_find_email(const ACCOUNT_STORE *store, const char *email) {
    if (!email) {
        return NULL;
    }
    for (ACCOUNT *p = store->emails[email_bucket(email)]; p; p = p->email_next) {
        if (strcasecmp(p->email, email) == 0) {
            return p;
        }
    }
    return NULL;
}

const ACCOUNT *account_find_owner(const ACCOUNT_STORE *store, const char *name) {
    if (!name) {
        return NULL;
    }
    for (ACCOUNT *p = store->accounts; p; p = p->next) {
        if (p->pending_character && strcasecmp(p->pending_character, name) == 0) {
            return p;
        }
        for (size_t i = 0; i < p->character_count; i++) {
            if (strcasecmp(p->characters[i], name) == 0) {
                return p;
            }
        }
    }
    return NULL;
}

static ACCOUNT *clone_account(const ACCOUNT *source) {
    ACCOUNT *copy = calloc(1, sizeof(*copy));
    if (!copy) {
        return NULL;
    }
    copy->id = strdup(source->id);
    copy->email = strdup(source->email);
    copy->password_hash = strdup(source->password_hash);
    copy->verified = source->verified;
    if (source->pending_character) {
        copy->pending_character = strdup(source->pending_character);
        if (!copy->pending_character) {
            free_account(copy);
            return NULL;
        }
    }
    if (source->pending_rename_from) {
        copy->pending_rename_from = strdup(source->pending_rename_from);
        if (!copy->pending_rename_from) {
            free_account(copy);
            return NULL;
        }
    }
    if (source->pending_delete) {
        copy->pending_delete = strdup(source->pending_delete);
        if (!copy->pending_delete) {
            free_account(copy);
            return NULL;
        }
    }
    if (!copy->id || !copy->email || !copy->password_hash) {
        free_account(copy);
        return NULL;
    }
    if (source->character_count) {
        copy->characters = calloc(source->character_count, sizeof(*copy->characters));
        if (!copy->characters) {
            free_account(copy);
            return NULL;
        }
    }
    for (size_t i = 0; i < source->character_count; i++) {
        copy->characters[i] = strdup(source->characters[i]);
        if (!copy->characters[i]) {
            free_account(copy);
            return NULL;
        }
        copy->character_count++;
    }
    return copy;
}

static const ACCOUNT *conflicting_account(const ACCOUNT_STORE *store, const ACCOUNT *account) {
    const ACCOUNT *match = account_find_email(store, account->email);
    if (match && strcmp(match->id, account->id) != 0) {
        return match;
    }
    if (account->pending_character) {
        match = account_find_owner(store, account->pending_character);
        if (match && strcmp(match->id, account->id) != 0) {
            return match;
        }
    }
    for (size_t i = 0; i < account->character_count; i++) {
        match = account_find_owner(store, account->characters[i]);
        if (match && strcmp(match->id, account->id) != 0) {
            return match;
        }
    }
    return NULL;
}

static void replace_account(ACCOUNT_STORE *store, ACCOUNT *account) {
    ACCOUNT **link = &store->accounts;
    while (*link && strcmp((*link)->id, account->id) != 0) {
        link = &(*link)->next;
    }
    if (*link) {
        ACCOUNT *old = *link;
        ACCOUNT **email = &store->emails[email_bucket(old->email)];
        while (*email != old) {
            email = &(*email)->email_next;
        }
        *email = old->email_next;
        *link = old->next;
        free_account(old);
    }
    account->next = store->accounts;
    store->accounts = account;
    unsigned bucket = email_bucket(account->email);
    account->email_next = store->emails[bucket];
    store->emails[bucket] = account;
}

bool account_store_save(ACCOUNT_STORE *store, const ACCOUNT *account) {
    if (!store || !store->directory || !valid_account(account) || conflicting_account(store, account)) {
        return false;
    }
    ACCOUNT *copy = clone_account(account);
    if (!copy) {
        return false;
    }
    char path[4096], temp[4096];
    if (snprintf(path,
                 sizeof(path),
                 "%s/%s.acct",
                 store->directory,
                 copy->id) >= (int)sizeof(path) ||
        snprintf(temp, sizeof(temp), "%s/.account-XXXXXX", store->directory) >= (int)sizeof(temp)) {
        free_account(copy);
        return false;
    }
    int fd = mkstemp(temp);
    if (fd < 0) {
        free_account(copy);
        return false;
    }
    FILE *fp = fdopen(fd, "w");
    if (!fp) {
        close(fd);
        unlink(temp);
        free_account(copy);
        return false;
    }
    fprintf(fp,
            "#ACCOUNT\nId %s~\nEmail %s~\nPassword %s~\nVerified %d\n",
            copy->id,
            copy->email,
            copy->password_hash,
            copy->verified ? 1 : 0);
    for (size_t i = 0; i < copy->character_count; i++) {
        fprintf(fp, "Character %s~\n", copy->characters[i]);
    }
    if (copy->pending_character) {
        fprintf(fp, "PendingCharacter %s~\n", copy->pending_character);
    }
    if (copy->pending_rename_from) {
        fprintf(fp, "PendingRenameFrom %s~\n", copy->pending_rename_from);
    }
    if (copy->pending_delete) {
        fprintf(fp, "PendingDelete %s~\n", copy->pending_delete);
    }
    fprintf(fp, "End\n");
    bool failed = ferror(fp);
    if (fclose(fp) != 0) {
        failed = true;
    }
    if (failed || rename(temp, path) != 0) {
        unlink(temp);
        free_account(copy);
        return false;
    }
    replace_account(store, copy);
    return true;
}

static bool set_field(char **field, const char *value) {
    if (*field) {
        return false;
    }
    *field = strdup(value);
    return *field != NULL;
}

static ACCOUNT *read_account(const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) {
        return NULL;
    }
    ACCOUNT *account = calloc(1, sizeof(*account));
    char *line = NULL;
    size_t capacity = 0;
    bool header = false, verified = false, ended = false, valid = account != NULL;
    ssize_t length;
    while (valid && (length = getline(&line, &capacity, fp)) != -1) {
        if (length > 1024 || memchr(line, '\0', (size_t)length)) {
            valid = false;
            break;
        }
        while (length && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
            line[--length] = '\0';
        }
        if (!header) {
            header = strcmp(line, "#ACCOUNT") == 0;
            valid = header;
            continue;
        }
        if (ended) {
            valid = false;
            break;
        }
        if (strcmp(line, "End") == 0) {
            ended = true;
            continue;
        }
        if (strncmp(line, "Verified ", 9) == 0) {
            if (verified || (strcmp(line + 9, "0") && strcmp(line + 9, "1"))) {
                valid = false;
            } else {
                verified = true;
                account->verified = line[9] == '1';
            }
            continue;
        }
        char *space = strchr(line, ' ');
        if (!space || length < 2 || line[length - 1] != '~') {
            valid = false;
            break;
        }
        *space = '\0';
        line[length - 1] = '\0';
        const char *value = space + 1;
        if (strcmp(line, "Id") == 0) {
            valid = set_field(&account->id, value);
        } else if (strcmp(line, "Email") == 0) {
            valid = set_field(&account->email, value);
        } else if (strcmp(line, "Password") == 0) {
            valid = set_field(&account->password_hash, value);
        } else if (strcmp(line, "PendingCharacter") == 0) {
            valid = set_field(&account->pending_character, value);
        } else if (strcmp(line, "PendingRenameFrom") == 0) {
            valid = set_field(&account->pending_rename_from, value);
        } else if (strcmp(line, "PendingDelete") == 0) {
            valid = set_field(&account->pending_delete, value);
        } else if (strcmp(line, "Character") == 0) {
            char **items = realloc(account->characters, (account->character_count + 1) * sizeof(*items));
            if (!items) {
                valid = false;
            } else {
                account->characters = items;
                items[account->character_count] = strdup(value);
                if (!items[account->character_count]) {
                    valid = false;
                } else {
                    account->character_count++;
                }
            }
        } else {
            valid = false;
        }
    }
    if (ferror(fp)) {
        valid = false;
    }
    if (fclose(fp) != 0) {
        valid = false;
    }
    free(line);
    if (!valid || !header || !verified || !ended || !valid_account(account)) {
        free_account(account);
        return NULL;
    }
    return account;
}

bool account_store_load(ACCOUNT_STORE *store, const char *directory) {
    if (!store || !directory || !*directory) {
        return false;
    }
    if (mkdir(directory, 0700) != 0 && errno != EEXIST) {
        return false;
    }
    DIR *dir = opendir(directory);
    if (!dir) {
        return false;
    }
    ACCOUNT_STORE loaded = {0};
    loaded.directory = strdup(directory);
    bool ok = loaded.directory != NULL;
    while (ok) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno) {
                ok = false;
            }
            break;
        }
        size_t n = strlen(entry->d_name);
        if (n < 5 || strcmp(entry->d_name + n - 5, ".acct") != 0) {
            continue;
        }
        char path[4096];
        if (snprintf(path,
                     sizeof(path),
                     "%s/%s",
                     directory,
                     entry->d_name) >= (int)sizeof(path)) {
            ok = false;
            break;
        }
        ACCOUNT *account = read_account(path);
        if (!account || n != ACCOUNT_ID_LENGTH + 5 || strncmp(entry->d_name, account->id, ACCOUNT_ID_LENGTH) != 0) {
            fprintf(stderr, "Invalid account file: %s\n", path);
            free_account(account);
            ok = false;
            break;
        }
        const ACCOUNT *other = conflicting_account(&loaded, account);
        if (other) {
            fprintf(stderr,
                    "Conflicting account files: %s and %s/%s.acct\n",
                    path,
                    directory,
                    other->id);
            free_account(account);
            ok = false;
            break;
        }
        replace_account(&loaded, account);
    }
    if (closedir(dir) != 0) {
        ok = false;
    }
    if (!ok) {
        account_store_clear(&loaded);
        return false;
    }
    account_store_clear(store);
    *store = loaded;
    return true;
}

bool account_store_begin_delete(ACCOUNT_STORE *store, const char *name) {
    if (!store || !name) {
        return false;
    }
    const ACCOUNT *owner = account_find_owner(store, name);
    if (!owner || owner->pending_character || owner->pending_delete) {
        return false;
    }
    ACCOUNT pending = *owner;
    pending.pending_delete = (char *)name;
    return account_store_save(store, &pending);
}

bool account_store_begin_rename(ACCOUNT_STORE *store, const char *old_name, const char *new_name) {
    if (!store || !old_name || !new_name) {
        return false;
    }
    const ACCOUNT *owner = account_find_owner(store, old_name);
    if (!owner || owner->pending_character || owner->pending_delete || account_find_owner(store, new_name)) {
        return false;
    }
    ACCOUNT pending = *owner;
    pending.pending_character = (char *)new_name;
    pending.pending_rename_from = (char *)old_name;
    return account_store_save(store, &pending);
}

/* Finish or roll back an interrupted creation, rename, or deletion. */
bool account_store_recover_pending(ACCOUNT_STORE *store, const char *player_directory) {
    if (!store || !player_directory) {
        return false;
    }
    for (;;) {
        const ACCOUNT *account = store->accounts;
        while (account && !account->pending_character && !account->pending_delete) {
            account = account->next;
        }
        if (!account) {
            return true;
        }
        struct stat directory_info;
        if (stat(player_directory, &directory_info) != 0 || !S_ISDIR(directory_info.st_mode)) {
            return false;
        }
        if (account->pending_delete) {
            size_t count = account->character_count - 1;
            char **characters = count ? calloc(count, sizeof(*characters)) : NULL;
            if (count && !characters) {
                return false;
            }
            size_t next = 0;
            for (size_t i = 0; i < account->character_count; i++) {
                if (strcasecmp(account->characters[i], account->pending_delete) != 0) {
                    characters[next++] = account->characters[i];
                }
            }
            char name[13], path[4096];
            snprintf(name, sizeof(name), "%s", account->pending_delete);
            name[0] = (char)toupper((unsigned char)name[0]);
            for (size_t i = 1; name[i]; i++) {
                name[i] = (char)tolower((unsigned char)name[i]);
            }
            if (snprintf(path,
                         sizeof(path),
                         "%s/%s",
                         player_directory,
                         name) >= (int)sizeof(path) ||
                (unlink(path) != 0 && errno != ENOENT)) {
                free(characters);
                return false;
            }
            ACCOUNT updated = *account;
            updated.pending_delete = NULL;
            updated.characters = characters;
            updated.character_count = count;
            bool saved = account_store_save(store, &updated);
            free(characters);
            if (!saved) {
                return false;
            }
            continue;
        }
        char path[4096];
        if (snprintf(path,
                     sizeof(path),
                     "%s/%s",
                     player_directory,
                     account->pending_character) >= (int)sizeof(path)) {
            return false;
        }
        struct stat info;
        bool exists = stat(path, &info) == 0;
        if ((!exists && errno != ENOENT) || (exists && !S_ISREG(info.st_mode))) {
            return false;
        }
        ACCOUNT updated = *account;
        updated.pending_character = NULL;
        updated.pending_rename_from = NULL;
        char **characters = NULL;
        if (exists) {
            size_t count = account->character_count + (account->pending_rename_from ? 0 : 1);
            characters = calloc(count, sizeof(*characters));
            if (!characters) {
                return false;
            }
            for (size_t i = 0; i < account->character_count; i++) {
                characters[i] = account->pending_rename_from &&
                                        strcasecmp(account->characters[i], account->pending_rename_from) == 0
                                    ? account->pending_character
                                    : account->characters[i];
            }
            if (account->pending_rename_from) {
                char old_name[13], old_path[4096];
                snprintf(old_name, sizeof(old_name), "%s", account->pending_rename_from);
                old_name[0] = (char)toupper((unsigned char)old_name[0]);
                for (size_t i = 1; old_name[i]; i++) {
                    old_name[i] = (char)tolower((unsigned char)old_name[i]);
                }
                if (snprintf(old_path,
                             sizeof(old_path),
                             "%s/%s",
                             player_directory,
                             old_name) >= (int)sizeof(old_path) ||
                    (unlink(old_path) != 0 && errno != ENOENT)) {
                    free(characters);
                    return false;
                }
            } else {
                characters[account->character_count] = account->pending_character;
            }
            updated.characters = characters;
            updated.character_count = count;
        }
        bool saved = account_store_save(store, &updated);
        free(characters);
        if (!saved) {
            return false;
        }
    }
}

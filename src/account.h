#pragma once

#include <stdbool.h>
#include <stddef.h>

#define ACCOUNT_PASSWORD_MIN_LENGTH 12
#define ACCOUNT_PASSWORD_MAX_LENGTH 128
#define ACCOUNT_ID_LENGTH 32
#define ACCOUNT_EMAIL_BUCKETS 257

typedef struct account {
    char *id;
    char *email;
    char *password_hash;
    bool verified;
    char **characters;
    size_t character_count;
    char *pending_character;
    char *pending_rename_from;
    char *pending_delete;
    struct account *next;
    struct account *email_next;
} ACCOUNT;

typedef struct account_store {
    char *directory;
    ACCOUNT *accounts;
    ACCOUNT *emails[ACCOUNT_EMAIL_BUCKETS];
} ACCOUNT_STORE;

/* Stores must be initialized to zero before loading. */
extern ACCOUNT_STORE accounts;
extern bool accounts_ready;

bool account_store_load(ACCOUNT_STORE *store, const char *directory);
void account_store_clear(ACCOUNT_STORE *store);
/* Lookup results belong to the store and become invalid after a save or reload. */
const ACCOUNT *account_find_id(const ACCOUNT_STORE *store, const char *id);
const ACCOUNT *account_find_email(const ACCOUNT_STORE *store, const char *email);
const ACCOUNT *account_find_owner(const ACCOUNT_STORE *store, const char *name);
bool account_store_save(ACCOUNT_STORE *store, const ACCOUNT *account);
bool account_store_begin_delete(ACCOUNT_STORE *store, const char *name);
bool account_store_begin_rename(ACCOUNT_STORE *store, const char *old_name, const char *new_name);
bool account_store_recover_pending(ACCOUNT_STORE *store, const char *player_directory);

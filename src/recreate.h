#pragma once

#include <stddef.h>

#include "types.h"
#include "bank.h"

/* Return false if the preserved experience cannot be represented in a player file. */
bool recreate_experience(int experience, int old_rate, bool remorted, int *result);
int recreate_qualifying_level(int experience, int new_rate);

typedef enum {
    RECREATE_READY,
    RECREATE_BAD_SESSION,
    RECREATE_RESTRICTED,
    RECREATE_IN_COMBAT_OR_EVENT,
    RECREATE_TRANSFORMED,
    RECREATE_PENDING_RECLASS,
    RECREATE_DEBIT_LEVELS,
    RECREATE_CLAN_LEADER,
    RECREATE_LAST_CLAN_MEMBER,
    RECREATE_INVALID_CLAN
} RECREATE_ELIGIBILITY;

RECREATE_ELIGIBILITY recreate_eligibility(const CHAR_DATA *ch);
CHAR_DATA *recreate_new_draft(const CHAR_DATA *original);
bool recreate_begin(CHAR_DATA *original);
bool recreate_cancel(DESCRIPTOR_DATA *descriptor);
bool recreate_suspend(CHAR_DATA *original);
void recreate_resume(CHAR_DATA *original);

/* The candidate borrows strings and nested items from both inputs; keep them alive until bank_snapshot_free. */
bool recreate_prepare(BANK_SNAPSHOT *snapshot, CHAR_DATA *original, const CHAR_DATA *draft);

/* Render a completed candidate without changing either character. */
bool recreate_preview(char *output, size_t size, CHAR_DATA *original, const CHAR_DATA *draft);

typedef enum { RECREATE_SAVE_OK, RECREATE_SAVE_FAILED, RECREATE_SAVE_RECOVERY_REQUIRED } RECREATE_SAVE_RESULT;

RECREATE_SAVE_RESULT recreate_commit_files(CHAR_DATA *original, const CHAR_DATA *draft, const char *directory,
                                           const char *player_path, const char *clan_path,
                                           const char *clan_messages_path);

#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    RECREATE_JOURNAL_FAILED,
    RECREATE_JOURNAL_STARTED,
    RECREATE_JOURNAL_RECOVERY_REQUIRED
} RECREATE_JOURNAL_RESULT;

/* The journal directory and all target files must be on the same persistent data volume. */
RECREATE_JOURNAL_RESULT recreate_journal_begin(const char *directory, const char *const *paths, size_t count);
bool recreate_journal_recover(const char *directory);
bool recreate_journal_finish(const char *directory);

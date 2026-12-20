#pragma once

#include <stdbool.h>
#include <stddef.h>

/* The journal directory and all target files must be on the same persistent data volume. */
bool recreate_journal_begin(const char *directory, const char *const *paths, size_t count);
bool recreate_journal_recover(const char *directory);
bool recreate_journal_finish(const char *directory);

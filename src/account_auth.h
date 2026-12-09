#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

/* Called from the game thread before submitting a password check. */
bool account_auth_allow_attempt(const char *host, time_t now);

/* Submit verification to a bounded worker; zero means the queue is full. */
uint64_t account_auth_submit(const char *id, const char *hash, const char *password);
/* Generate an Argon2id hash on the same bounded worker pool. */
uint64_t account_auth_hash_submit(const char *id, const char *password);
uint64_t account_auth_change_submit(const char *id, const char *hash, const char *old_password,
                                    const char *new_password);
/* Results are consumed on the game thread. */
bool account_auth_poll(uint64_t *request, char id[33], char hash[256], bool *valid);

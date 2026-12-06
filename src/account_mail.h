#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Initialize once on the game thread, before submitting any requests. */
bool account_mail_init(void);
bool account_mail_available(void);
/* Returns zero when mail is not configured or all worker slots are occupied. */
uint64_t account_mail_submit(const char *recipient, const char *code);
uint64_t account_mail_recovery_submit(const char *recipient, const char *code);
/* Results are consumed on the game thread. */
bool account_mail_poll(uint64_t *request, bool *sent);

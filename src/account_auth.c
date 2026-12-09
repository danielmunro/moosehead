#define _POSIX_C_SOURCE 200809L
#include <argon2.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>

#include "account_auth.h"

#define MAX_PENDING_AUTH 8

typedef struct auth_job {
    uint64_t request;
    char id[33];
    char hash[256];
    char *password;
    char *new_password;
    bool valid;
    bool create_hash;
    struct auth_job *next;
} AUTH_JOB;

static pthread_mutex_t auth_lock = PTHREAD_MUTEX_INITIALIZER;
static AUTH_JOB *completed;
static unsigned pending;
static uint64_t next_request;

typedef struct login_limit {
    char host[256];
    time_t started;
    unsigned attempts;
} LOGIN_LIMIT;

static LOGIN_LIMIT login_limits[256];

bool account_auth_allow_attempt(const char *host, time_t now) {
    if (!host || !*host || strlen(host) >= sizeof(login_limits[0].host)) {
        host = "(unknown)";
    }
    LOGIN_LIMIT *entry = NULL;
    LOGIN_LIMIT *oldest = &login_limits[0];
    for (size_t i = 0; i < sizeof(login_limits) / sizeof(login_limits[0]); i++) {
        if (strcmp(login_limits[i].host, host) == 0) {
            entry = &login_limits[i];
            break;
        }
        if (!login_limits[i].host[0]) {
            oldest = &login_limits[i];
            break;
        }
        if (login_limits[i].started < oldest->started) {
            oldest = &login_limits[i];
        }
    }
    if (!entry) {
        entry = oldest;
        memcpy(entry->host, host, strlen(host) + 1);
        entry->started = now;
        entry->attempts = 0;
    }
    if (now < entry->started || now - entry->started >= 60) {
        entry->started = now;
        entry->attempts = 0;
    }
    if (entry->attempts >= 5) {
        return false;
    }
    entry->attempts++;
    return true;
}

static void wipe(void *value, size_t length) {
    volatile unsigned char *bytes = value;
    while (length--) {
        *bytes++ = 0;
    }
}

static void *verify_password(void *value) {
    AUTH_JOB *job = value;
    if (job->new_password) {
        job->valid = strncmp(job->hash, "$argon2id$", 10) == 0 &&
                     argon2id_verify(job->hash, job->password, strlen(job->password)) == ARGON2_OK;
        if (job->valid) {
            unsigned char salt[16];
            job->valid = getrandom(salt, sizeof(salt), 0) == sizeof(salt) &&
                         argon2id_hash_encoded(2,
                                               19456,
                                               1,
                                               job->new_password,
                                               strlen(job->new_password),
                                               salt,
                                               sizeof(salt),
                                               32,
                                               job->hash,
                                               sizeof(job->hash)) == ARGON2_OK;
            wipe(salt, sizeof(salt));
        }
        wipe(job->new_password, strlen(job->new_password));
        free(job->new_password);
        job->new_password = NULL;
    } else if (job->create_hash) {
        unsigned char salt[16];
        job->valid =
            getrandom(salt, sizeof(salt), 0) == sizeof(salt) && argon2id_hash_encoded(2,
                                                                                      19456,
                                                                                      1,
                                                                                      job->password,
                                                                                      strlen(job->password),
                                                                                      salt,
                                                                                      sizeof(salt),
                                                                                      32,
                                                                                      job->hash,
                                                                                      sizeof(job->hash)) == ARGON2_OK;
        wipe(salt, sizeof(salt));
    } else if (job->id[0] && strncmp(job->hash, "$argon2id$", 10) == 0) {
        job->valid = argon2id_verify(job->hash, job->password, strlen(job->password)) == ARGON2_OK;
    } else {
        /* Perform comparable work for unknown or unsupported accounts. */
        unsigned char output[32];
        const char salt[] = "mhs-account-login";
        argon2id_hash_raw(2,
                          19456,
                          1,
                          job->password,
                          strlen(job->password),
                          salt,
                          sizeof(salt) - 1,
                          output,
                          sizeof(output));
        wipe(output, sizeof(output));
        job->valid = false;
    }
    wipe(job->password, strlen(job->password));
    free(job->password);
    job->password = NULL;
    pthread_mutex_lock(&auth_lock);
    job->next = completed;
    completed = job;
    pthread_mutex_unlock(&auth_lock);
    return NULL;
}

static uint64_t submit(const char *id, const char *hash, const char *password, const char *new_password,
                       bool create_hash) {
    if (!id || !hash || !password || strlen(id) > 32 || strlen(hash) > 255) {
        return 0;
    }
    AUTH_JOB *job = calloc(1, sizeof(*job));
    if (!job) {
        return 0;
    }
    job->password = strdup(password);
    if (!job->password) {
        free(job);
        return 0;
    }
    if (new_password) {
        job->new_password = strdup(new_password);
        if (!job->new_password) {
            wipe(job->password, strlen(job->password));
            free(job->password);
            free(job);
            return 0;
        }
    }
    job->create_hash = create_hash;
    memcpy(job->id, id, strlen(id) + 1);
    memcpy(job->hash, hash, strlen(hash) + 1);
    pthread_mutex_lock(&auth_lock);
    if (pending >= MAX_PENDING_AUTH) {
        pthread_mutex_unlock(&auth_lock);
        wipe(job->password, strlen(job->password));
        free(job->password);
        if (job->new_password) {
            wipe(job->new_password, strlen(job->new_password));
            free(job->new_password);
        }
        free(job);
        return 0;
    }
    pending++;
    if (++next_request == 0) {
        ++next_request;
    }
    job->request = next_request;
    pthread_mutex_unlock(&auth_lock);
    pthread_t thread;
    uint64_t request = job->request;
    if (pthread_create(&thread, NULL, verify_password, job) != 0) {
        pthread_mutex_lock(&auth_lock);
        pending--;
        pthread_mutex_unlock(&auth_lock);
        wipe(job->password, strlen(job->password));
        free(job->password);
        if (job->new_password) {
            wipe(job->new_password, strlen(job->new_password));
            free(job->new_password);
        }
        free(job);
        return 0;
    }
    pthread_detach(thread);
    return request;
}

uint64_t account_auth_submit(const char *id, const char *hash, const char *password) {
    return submit(id,
                  hash,
                  password,
                  NULL,
                  false);
}

uint64_t account_auth_hash_submit(const char *id, const char *password) {
    return submit(id,
                  "",
                  password,
                  NULL,
                  true);
}

uint64_t account_auth_change_submit(const char *id, const char *hash, const char *old_password,
                                    const char *new_password) {
    if (!new_password) {
        return 0;
    }
    return submit(id,
                  hash,
                  old_password,
                  new_password,
                  false);
}

bool account_auth_poll(uint64_t *request, char id[33], char hash[256], bool *valid) {
    pthread_mutex_lock(&auth_lock);
    AUTH_JOB *job = completed;
    if (job) {
        completed = job->next;
        pending--;
    }
    pthread_mutex_unlock(&auth_lock);
    if (!job) {
        return false;
    }
    *request = job->request;
    memcpy(id, job->id, sizeof(job->id));
    memcpy(hash, job->hash, sizeof(job->hash));
    *valid = job->valid;
    wipe(job, sizeof(*job));
    free(job);
    return true;
}

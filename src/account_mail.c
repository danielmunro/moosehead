#define _POSIX_C_SOURCE 200809L
#include <curl/curl.h>
#include <jansson.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "account_mail.h"

#define MAX_MAIL_WORKERS 4

typedef struct mail_job {
    uint64_t request;
    char *recipient;
    char *code;
    bool sent;
    bool recovery;
    struct mail_job *next;
} MAIL_JOB;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static MAIL_JOB *completed;
static unsigned pending;
static uint64_t next_request;
static const char *api_key;
static const char *sender;
static bool ready;

bool account_mail_init(void) {
    api_key = getenv("MHS_RESEND_API_KEY");
    sender = getenv("MHS_EMAIL_FROM");
    ready = api_key && *api_key && sender && *sender && curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    return ready;
}

bool account_mail_available(void) { return ready; }

static size_t discard_response(char *data, size_t size, size_t count, void *context) {
    (void)data;
    (void)context;
    return size * count;
}

static void *send_mail(void *value) {
    MAIL_JOB *job = value;
    CURL *curl = curl_easy_init();
    char body[256];
    snprintf(body, sizeof(body),
             job->recovery ? "Your Moosehead password reset code is %s. It expires in 15 minutes."
                           : "Your Moosehead verification code is %s. It expires in 15 minutes.",
             job->code);
    json_t *message = json_pack("{s:s,s:s,s:s,s:s}",
                                "from",
                                sender,
                                "to",
                                job->recipient,
                                "subject",
                                job->recovery ? "Moosehead password reset" : "Moosehead account verification",
                                "text",
                                body);
    char *payload = message ? json_dumps(message, JSON_COMPACT) : NULL;
    size_t header_length = strlen(api_key) + sizeof("Authorization: Bearer ");
    char *authorization = malloc(header_length);
    struct curl_slist *headers = NULL;
    if (authorization) {
        snprintf(authorization, header_length, "Authorization: Bearer %s", api_key);
        headers = curl_slist_append(NULL, authorization);
        if (headers) {
            struct curl_slist *next = curl_slist_append(headers, "Content-Type: application/json");
            if (next) {
                headers = next;
                if (curl && payload) {
                    curl_easy_setopt(curl, CURLOPT_URL, "https://api.resend.com/emails");
                    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
                    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload);
                    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
                    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
                    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
                    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard_response);
                    long status = 0;
                    if (curl_easy_perform(curl) == CURLE_OK &&
                        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status) == CURLE_OK) {
                        job->sent = status >= 200 && status < 300;
                    }
                }
            }
        }
    }
    curl_slist_free_all(headers);
    free(authorization);
    free(payload);
    if (message) {
        json_decref(message);
    }
    if (curl) {
        curl_easy_cleanup(curl);
    }
    memset(job->code, 0, strlen(job->code));
    free(job->code);
    free(job->recipient);
    job->code = NULL;
    job->recipient = NULL;
    pthread_mutex_lock(&lock);
    job->next = completed;
    completed = job;
    pthread_mutex_unlock(&lock);
    return NULL;
}

static uint64_t submit(const char *recipient, const char *code, bool recovery) {
    if (!ready || !recipient || !*recipient || !code || !*code || strlen(recipient) > 254 || strlen(code) > 32) {
        return 0;
    }
    MAIL_JOB *job = calloc(1, sizeof(*job));
    if (!job) {
        return 0;
    }
    job->recovery = recovery;
    job->recipient = strdup(recipient);
    job->code = strdup(code);
    if (!job->recipient || !job->code) {
        free(job->recipient);
        free(job->code);
        free(job);
        return 0;
    }
    pthread_mutex_lock(&lock);
    if (pending >= MAX_MAIL_WORKERS) {
        pthread_mutex_unlock(&lock);
        memset(job->code, 0, strlen(job->code));
        free(job->recipient);
        free(job->code);
        free(job);
        return 0;
    }
    pending++;
    if (++next_request == 0) {
        next_request++;
    }
    job->request = next_request;
    pthread_mutex_unlock(&lock);
    pthread_t thread;
    uint64_t request = job->request;
    if (pthread_create(&thread, NULL, send_mail, job) != 0) {
        pthread_mutex_lock(&lock);
        pending--;
        pthread_mutex_unlock(&lock);
        memset(job->code, 0, strlen(job->code));
        free(job->recipient);
        free(job->code);
        free(job);
        return 0;
    }
    pthread_detach(thread);
    return request;
}

uint64_t account_mail_submit(const char *recipient, const char *code) { return submit(recipient, code, false); }

uint64_t account_mail_recovery_submit(const char *recipient, const char *code) { return submit(recipient, code, true); }

bool account_mail_poll(uint64_t *request, bool *sent) {
    pthread_mutex_lock(&lock);
    MAIL_JOB *job = completed;
    if (job) {
        completed = job->next;
        pending--;
    }
    pthread_mutex_unlock(&lock);
    if (!job) {
        return false;
    }
    *request = job->request;
    *sent = job->sent;
    free(job);
    return true;
}

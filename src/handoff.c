#include <sys/types.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "types.h"
#include "character.h"
#include "comm.h"
#include "handoff.h"
#include "account.h"
#include "db.h"
#include "string_util.h"
#include "recycle.h"
#include "recreate.h"
#include "save.h"

#define HANDOFF_TOKEN_LENGTH 32
#define HANDOFF_MAX_AGE 900

static bool frozen;
static char used_tokens[1024][HANDOFF_TOKEN_LENGTH + 1];
static size_t used_count;

static bool handoff_path(char *path, size_t size, const char *name) {
    const char *dir = getenv("MHS_HANDOFF_DIR");
    if (!dir || !*dir)
        return false;
    int len = snprintf(path,
                       size,
                       "%s/%s",
                       dir,
                       name);
    return len >= 0 && (size_t)len < size;
}

/* The proxy writes the peer record before opening its game connection. */
void handoff_client_address(DESCRIPTOR_DATA *d) {
    char filename[128], path[1024], client[INET6_ADDRSTRLEN];
    unsigned char address[sizeof(struct in6_addr)];
    unsigned int port;
    if (!d->host ||
        snprintf(filename,
                 sizeof(filename),
                 "peers/%s_%d",
                 d->host,
                 d->port) >= (int)sizeof(filename) ||
        !handoff_path(path, sizeof(path), filename))
        return;
    FILE *fp = fopen(path, "r");
    if (!fp)
        return;
    bool valid = fscanf(fp, "%45s %u", client, &port) == 2 && port > 0 && port <= 65535 &&
                 (inet_pton(AF_INET, client, address) == 1 || inet_pton(AF_INET6, client, address) == 1);
    fclose(fp);
    unlink(path);
    if (!valid)
        return;
    d->proxy_port = d->port;
    d->port = (int)port;
    str_free(d->host);
    d->host = str_dup(client);
}

static bool random_token(char token[HANDOFF_TOKEN_LENGTH + 1]) {
    unsigned char bytes[HANDOFF_TOKEN_LENGTH / 2];
    static const char hex[] = "0123456789abcdef";
    FILE *random = fopen("/dev/urandom", "rb");
    if (!random)
        return false;
    bool ok = fread(bytes, 1, sizeof(bytes), random) == sizeof(bytes);
    if (fclose(random) != 0)
        ok = false;
    if (!ok)
        return false;
    for (size_t i = 0; i < sizeof(bytes); i++) {
        token[2 * i] = hex[bytes[i] >> 4];
        token[2 * i + 1] = hex[bytes[i] & 15];
    }
    token[HANDOFF_TOKEN_LENGTH] = '\0';
    return true;
}

static void mark_failed(const char *directory) {
    char path[1024];
    if (snprintf(path, sizeof(path), "%s/failed", directory) >= (int)sizeof(path))
        return;
    FILE *fp = fopen(path, "w");
    if (fp)
        fclose(fp);
}

bool handoff_poll(const char *player_directory) {
    char request[1024], temporary[1024], manifest[1024], owners_tmp[1024], owners_path[1024];
    if (frozen)
        return true;
    if (!handoff_path(request, sizeof(request), "request") || access(request, F_OK) != 0)
        return false;
    const char *directory = getenv("MHS_HANDOFF_DIR");
    unlink(request);
    if (!handoff_path(temporary, sizeof(temporary), "sessions.tmp") ||
        !handoff_path(manifest, sizeof(manifest), "sessions") ||
        !handoff_path(owners_tmp, sizeof(owners_tmp), "owners.tmp") ||
        !handoff_path(owners_path, sizeof(owners_path), "owners")) {
        mark_failed(directory);
        return false;
    }
    int fd = open(temporary, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        mark_failed(directory);
        return false;
    }
    FILE *fp = fdopen(fd, "w");
    if (!fp) {
        close(fd);
        unlink(temporary);
        mark_failed(directory);
        return false;
    }
    int owner_fd = open(owners_tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    FILE *owners = owner_fd >= 0 ? fdopen(owner_fd, "w") : NULL;
    if (!owners) {
        if (owner_fd >= 0) {
            close(owner_fd);
        }
        fclose(fp);
        unlink(temporary);
        unlink(owners_tmp);
        mark_failed(directory);
        return false;
    }
    bool ok = true;
    for (DESCRIPTOR_DATA *d = descriptor_list; d; d = d->next) {
        recreate_cancel(d);
    }
    /* Link-dead players remain in the world and can change after disconnecting. */
    for (CHAR_DATA *ch = char_list; ch; ch = ch->next) {
        if (!IS_NPC(ch) && !ch->desc && !save_char_obj(ch)) {
            ok = false;
            break;
        }
    }
    for (DESCRIPTOR_DATA *d = descriptor_list; ok && d; d = d->next) {
        CHAR_DATA *ch = d->original ? d->original : d->character;
        if ((d->connected == CON_PLAYING || d->connected == CON_EDITOR) && ch && !IS_NPC(ch)) {
            if (!save_char_obj(ch)) {
                ok = false;
                break;
            }
            if (d->proxy_port) {
                const ACCOUNT *owner = accounts_ready ? account_find_owner(&accounts, ch->name) : NULL;
                bool authenticated = accounts_ready && (owner ? owner->verified && strcmp(owner->id, d->account_id) == 0
                                                              : d->account_id[0] == '\0');
                if (!authenticated) {
                    if (fprintf(fp, "%d - -\n", d->proxy_port) < 0) {
                        ok = false;
                        break;
                    }
                    continue;
                }
                char token[HANDOFF_TOKEN_LENGTH + 1];
                if (!random_token(token) ||
                    fprintf(fp,
                            "%d %s %s\n",
                            d->proxy_port,
                            token,
                            ch->name) < 0 ||
                    fprintf(owners, "%s %s\n", token, owner ? owner->id : "-") < 0) {
                    ok = false;
                    break;
                }
            }
        } else if (d->proxy_port && fprintf(fp, "%d - -\n", d->proxy_port) < 0) {
            ok = false;
            break;
        }
    }
    if (ferror(fp) || ferror(owners))
        ok = false;
    if (fclose(fp) != 0)
        ok = false;
    if (fclose(owners) != 0)
        ok = false;
    if (ok && !save_pits_for_handoff(player_directory))
        ok = false;
    if (ok && rename(owners_tmp, owners_path) != 0)
        ok = false;
    if (ok && rename(temporary, manifest) != 0)
        ok = false;
    if (!ok) {
        unlink(temporary);
        unlink(owners_tmp);
        mark_failed(directory);
        return false;
    }
    frozen = true;
    return true;
}

bool handoff_restore(DESCRIPTOR_DATA *d, const char *token) {
    char path[1024], name[MAX_INPUT_LENGTH], saved_token[HANDOFF_TOKEN_LENGTH + 1];
    struct stat info;
    int port;
    if (strlen(token) != HANDOFF_TOKEN_LENGTH || used_count >= 1024 || !handoff_path(path, sizeof(path), "sessions") ||
        stat(path, &info) != 0 || time(NULL) - info.st_mtime > HANDOFF_MAX_AGE)
        return false;
    for (size_t i = 0; i < used_count; i++)
        if (!strcmp(used_tokens[i], token))
            return false;
    FILE *fp = fopen(path, "r");
    if (!fp)
        return false;
    bool found = false;
    while (fscanf(fp,
                  "%d %32s %255s",
                  &port,
                  saved_token,
                  name) == 3) {
        if (!strcmp(token, saved_token)) {
            found = true;
            break;
        }
    }
    fclose(fp);
    if (!found)
        return false;
    for (CHAR_DATA *ch = char_list; ch; ch = ch->next)
        if (!IS_NPC(ch) && str_cmp(ch->name, name))
            return false;
    if (!accounts_ready) {
        return false;
    }
    char saved_owner[ACCOUNT_ID_LENGTH + 1] = {0}, owner_token[HANDOFF_TOKEN_LENGTH + 1];
    if (handoff_path(path, sizeof(path), "owners")) {
        FILE *owners = fopen(path, "r");
        if (!owners && errno != ENOENT) {
            return false;
        }
        if (owners) {
            int fields;
            bool matched = false;
            while ((fields = fscanf(owners, "%32s %32s", owner_token, saved_owner)) == 2) {
                if (strcmp(token, owner_token) == 0) {
                    matched = true;
                    break;
                }
                saved_owner[0] = '\0';
            }
            bool invalid = ferror(owners) || (!matched && fields != EOF);
            if (fclose(owners) != 0 || invalid) {
                return false;
            }
        }
    }
    const ACCOUNT *owner = account_find_owner(&accounts, name);
    if (owner) {
        if (!owner->verified || strcmp(saved_owner, owner->id) != 0) {
            return false;
        }
    } else if (saved_owner[0] && strcmp(saved_owner, "-") != 0) {
        return false;
    }
    if (!load_char_obj(d, name)) {
        if (d->character) {
            free_char(d->character);
            d->character = NULL;
        }
        return false;
    }
    if (owner) {
        memcpy(d->account_id, owner->id, sizeof(d->account_id));
    }
    strcpy(used_tokens[used_count++], token);
    return true;
}

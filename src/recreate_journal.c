#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "recreate_journal.h"

#define RECREATE_JOURNAL_FILES 8
#define RECREATE_JOURNAL_PATH 4096

static bool path_for(char *result, size_t size, const char *directory, const char *name) {
    int n = snprintf(result,
                     size,
                     "%s/%s",
                     directory,
                     name);
    return n >= 0 && (size_t)n < size;
}

static bool backup_path(char *result, size_t size, const char *directory, size_t index) {
    int n = snprintf(result,
                     size,
                     "%s/.recreate-backup-%zu",
                     directory,
                     index);
    return n >= 0 && (size_t)n < size;
}

static bool sync_directory(const char *directory) {
    int fd = open(directory, O_RDONLY);
    if (fd < 0) {
        return false;
    }
    bool success = fsync(fd) == 0;
    if (close(fd) != 0) {
        success = false;
    }
    return success;
}

static bool sync_parent(const char *path) {
    char parent[RECREATE_JOURNAL_PATH];
    if (snprintf(parent, sizeof(parent), "%s", path) >= (int)sizeof(parent)) {
        return false;
    }
    char *slash = strrchr(parent, '/');
    if (!slash || slash == parent) {
        return false;
    }
    *slash = '\0';
    return sync_directory(parent);
}

static bool copy_file(const char *source, const char *destination) {
    int input = open(source, O_RDONLY);
    if (input < 0) {
        return false;
    }
    int output = open(destination, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (output < 0) {
        close(input);
        return false;
    }
    bool success = true;
    char buffer[8192];
    ssize_t length;
    while ((length = read(input, buffer, sizeof(buffer))) > 0) {
        ssize_t offset = 0;
        while (offset < length) {
            ssize_t written = write(output, buffer + offset, (size_t)(length - offset));
            if (written <= 0) {
                success = false;
                break;
            }
            offset += written;
        }
        if (!success) {
            break;
        }
    }
    if (length < 0 || fsync(output) != 0) {
        success = false;
    }
    if (close(input) != 0) {
        success = false;
    }
    if (close(output) != 0) {
        success = false;
    }
    return success;
}

static bool valid_target(const char *directory, const char *path) {
    size_t length = strlen(directory);
    return length && path && strncmp(directory, path, length) == 0 && path[length] == '/' && path[length + 1] &&
           strncmp(path + length + 1, ".recreate-", 10) != 0 && !strchr(path, '\n') && !strchr(path, '\r') &&
           !strstr(path, "/../") && strcmp(path + strlen(path) - 3, "/..") != 0;
}

static void remove_backups(const char *directory) {
    char path[RECREATE_JOURNAL_PATH];
    for (size_t i = 0; i < RECREATE_JOURNAL_FILES; i++) {
        if (backup_path(path, sizeof(path), directory, i)) {
            unlink(path);
        }
    }
}

RECREATE_JOURNAL_RESULT recreate_journal_begin(const char *directory, const char *const *paths, size_t count) {
    char marker[RECREATE_JOURNAL_PATH], temporary[RECREATE_JOURNAL_PATH], backup[RECREATE_JOURNAL_PATH];
    bool existed[RECREATE_JOURNAL_FILES] = {0};
    if (!directory || !paths || count == 0 || count > RECREATE_JOURNAL_FILES ||
        !path_for(marker, sizeof(marker), directory, ".recreate-journal") ||
        !path_for(temporary, sizeof(temporary), directory, ".recreate-journal-tmp")) {
        return RECREATE_JOURNAL_FAILED;
    }
    if (access(marker, F_OK) == 0 || errno != ENOENT) {
        return RECREATE_JOURNAL_RECOVERY_REQUIRED;
    }
    for (size_t i = 0; i < count; i++) {
        if (!valid_target(directory, paths[i]) || !backup_path(backup, sizeof(backup), directory, i)) {
            remove_backups(directory);
            return RECREATE_JOURNAL_FAILED;
        }
        for (size_t j = 0; j < i; j++) {
            if (strcmp(paths[i], paths[j]) == 0) {
                remove_backups(directory);
                return RECREATE_JOURNAL_FAILED;
            }
        }
        struct stat info;
        if (stat(paths[i], &info) == 0) {
            existed[i] = true;
            if (!S_ISREG(info.st_mode) || !copy_file(paths[i], backup)) {
                remove_backups(directory);
                return RECREATE_JOURNAL_FAILED;
            }
        } else if (errno != ENOENT) {
            remove_backups(directory);
            return RECREATE_JOURNAL_FAILED;
        }
    }
    if (!sync_directory(directory)) {
        remove_backups(directory);
        return RECREATE_JOURNAL_FAILED;
    }
    FILE *file = fopen(temporary, "w");
    if (!file) {
        remove_backups(directory);
        return RECREATE_JOURNAL_FAILED;
    }
    fprintf(file, "MHS recreation 1\n%zu\n", count);
    for (size_t i = 0; i < count; i++) {
        fprintf(file, "%c %s\n", existed[i] ? 'E' : 'M', paths[i]);
    }
    bool success = !ferror(file) && fflush(file) == 0 && fsync(fileno(file)) == 0;
    if (fclose(file) != 0) {
        success = false;
    }
    if (!success || rename(temporary, marker) != 0) {
        unlink(temporary);
        remove_backups(directory);
        return RECREATE_JOURNAL_FAILED;
    }
    return sync_directory(directory) ? RECREATE_JOURNAL_STARTED : RECREATE_JOURNAL_RECOVERY_REQUIRED;
}

bool recreate_journal_recover(const char *directory) {
    char marker[RECREATE_JOURNAL_PATH], backup[RECREATE_JOURNAL_PATH], temporary[RECREATE_JOURNAL_PATH];
    if (!directory || !path_for(marker, sizeof(marker), directory, ".recreate-journal")) {
        return false;
    }
    FILE *file = fopen(marker, "r");
    if (!file) {
        return errno == ENOENT;
    }
    char header[64], line[RECREATE_JOURNAL_PATH], paths[RECREATE_JOURNAL_FILES][RECREATE_JOURNAL_PATH];
    bool existed[RECREATE_JOURNAL_FILES];
    size_t count;
    bool success = fgets(header, sizeof(header), file) && strcmp(header, "MHS recreation 1\n") == 0 &&
                   fgets(line, sizeof(line), file) && sscanf(line, "%zu", &count) == 1 && count > 0 &&
                   count <= RECREATE_JOURNAL_FILES;
    for (size_t i = 0; success && i < count; i++) {
        success = fgets(line, sizeof(line), file) && (line[0] == 'E' || line[0] == 'M') && line[1] == ' ';
        if (!success) {
            break;
        }
        existed[i] = line[0] == 'E';
        size_t length = strlen(line);
        if (length < 4 || line[length - 1] != '\n') {
            success = false;
            break;
        }
        line[length - 1] = '\0';
        success = valid_target(directory, line + 2) &&
                  snprintf(paths[i], sizeof(paths[i]), "%s", line + 2) < (int)sizeof(paths[i]);
    }
    if (fclose(file) != 0) {
        success = false;
    }
    for (size_t i = 0; success && i < count; i++) {
        if (existed[i]) {
            int n = snprintf(temporary, sizeof(temporary), "%s.recreate-restore", paths[i]);
            success = n >= 0 && (size_t)n < sizeof(temporary) &&
                      backup_path(backup,
                                  sizeof(backup),
                                  directory,
                                  i) &&
                      copy_file(backup, temporary) && rename(temporary, paths[i]) == 0 && sync_parent(paths[i]);
        } else {
            success = (unlink(paths[i]) == 0 || errno == ENOENT) && sync_parent(paths[i]);
        }
    }
    if (!success || unlink(marker) != 0 || !sync_directory(directory)) {
        return false;
    }
    remove_backups(directory);
    return sync_directory(directory);
}

bool recreate_journal_finish(const char *directory) {
    char marker[RECREATE_JOURNAL_PATH], header[64], line[RECREATE_JOURNAL_PATH];
    if (!directory || !path_for(marker, sizeof(marker), directory, ".recreate-journal")) {
        return false;
    }
    FILE *file = fopen(marker, "r");
    if (!file) {
        return false;
    }
    size_t count;
    bool success = fgets(header, sizeof(header), file) && strcmp(header, "MHS recreation 1\n") == 0 &&
                   fgets(line, sizeof(line), file) && sscanf(line, "%zu", &count) == 1 && count > 0 &&
                   count <= RECREATE_JOURNAL_FILES;
    for (size_t i = 0; success && i < count; i++) {
        success = fgets(line, sizeof(line), file) && (line[0] == 'E' || line[0] == 'M') && line[1] == ' ';
        if (!success) {
            break;
        }
        size_t length = strlen(line);
        if (length < 4 || line[length - 1] != '\n') {
            success = false;
            break;
        }
        line[length - 1] = '\0';
        const char *path = line + 2;
        if (!valid_target(directory, path)) {
            success = false;
            break;
        }
        int fd = open(path, O_RDONLY);
        if (fd < 0) {
            success = errno == ENOENT;
        } else {
            success = fsync(fd) == 0;
            if (close(fd) != 0) {
                success = false;
            }
        }
        if (success) {
            success = sync_parent(path);
        }
    }
    if (fclose(file) != 0) {
        success = false;
    }
    if (!success || unlink(marker) != 0 || !sync_directory(directory)) {
        return false;
    }
    remove_backups(directory);
    return sync_directory(directory);
}

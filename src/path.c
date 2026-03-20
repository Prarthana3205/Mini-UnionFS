#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <sys/stat.h>
#include <errno.h>
#include "common.h"

int resolve_path(const char *path, char *resolved_path) {
    struct mini_unionfs_state *state = UNIONFS_DATA;

    char upper_path[PATH_MAX];
    char lower_path[PATH_MAX];
    char whiteout_path[PATH_MAX];

    struct stat st;

    // Build upper and lower paths
    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);
    snprintf(lower_path, PATH_MAX, "%s%s", state->lower_dir, path);

    // ---- Build whiteout path ----
    char temp[PATH_MAX];
    strcpy(temp, path);

    char *last_slash = strrchr(temp, '/');

    if (last_slash == NULL) {
        // Should not happen since path starts with '/'
        snprintf(whiteout_path, PATH_MAX, "%s/.wh.%s",
                 state->upper_dir, temp);
    } else {
        char dir[PATH_MAX];
        char file[PATH_MAX];

        // Split into dir and filename
        strncpy(dir, temp, last_slash - temp + 1);
        dir[last_slash - temp + 1] = '\0';

        strcpy(file, last_slash + 1);

        snprintf(whiteout_path, PATH_MAX, "%s%s.wh.%s",
                 state->upper_dir, dir, file);
    }

    // ---- Step 1: Whiteout check ----
    if (lstat(whiteout_path, &st) == 0) {
        return -ENOENT;
    }

    // ---- Step 2: Upper ----
    if (lstat(upper_path, &st) == 0) {
        strcpy(resolved_path, upper_path);
        return 0;
    }

    // ---- Step 3: Lower ----
    if (lstat(lower_path, &st) == 0) {
        strcpy(resolved_path, lower_path);
        return 0;
    }

    // ---- Step 4: Not found ----
    return -ENOENT;
}

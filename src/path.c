#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <sys/stat.h>
#include <errno.h>
#include "common.h"

// Helper to safely concatenate paths
static int safe_path_concat(char *dest, size_t dest_len, const char *base, const char *suffix) {
    size_t base_len = strlen(base);
    size_t suffix_len = strlen(suffix);
    
    if (base_len + suffix_len >= dest_len) {
        return -ENAMETOOLONG;
    }
    
    strcpy(dest, base);
    strcat(dest, suffix);
    return 0;
}

int resolve_path(const char *path, char *resolved_path) {
    struct mini_unionfs_state *state = UNIONFS_DATA;

    char upper_path[PATH_MAX];
    char lower_path[PATH_MAX];
    char whiteout_path[PATH_MAX];

    struct stat st;

    // Build upper and lower paths
    if (safe_path_concat(upper_path, PATH_MAX, state->upper_dir, path) != 0) {
        return -ENAMETOOLONG;
    }
    
    if (safe_path_concat(lower_path, PATH_MAX, state->lower_dir, path) != 0) {
        return -ENAMETOOLONG;
    }

    // ---- Build whiteout path ----
    char *last_slash = strrchr(path, '/');

    if (last_slash == NULL || last_slash == path) {
        // Root or no slash
        if (snprintf(whiteout_path, PATH_MAX, "%s/.wh.%s",
                     state->upper_dir, path + 1) >= PATH_MAX) {
            return -ENAMETOOLONG;
        }
    } else {
        // Has directory component
        int dir_len = last_slash - path;
        char dir[PATH_MAX];
        const char *file = last_slash + 1;
        
        strncpy(dir, path, dir_len);
        dir[dir_len] = '\0';
        
        if (snprintf(whiteout_path, PATH_MAX, "%s%s/.wh.%s",
                     state->upper_dir, dir, file) >= PATH_MAX) {
            return -ENAMETOOLONG;
        }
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

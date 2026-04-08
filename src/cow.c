// Copy on Write Logic
#include "cow.h"
#include "common.h"

#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <limits.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

int ensure_cow_copy(const char *path, struct mini_unionfs_state *state)
{
    char lower_path[PATH_MAX];
    char upper_path[PATH_MAX];
    struct stat st;

    // Build full paths
    snprintf(lower_path, PATH_MAX, "%s%s", state->lower_dir, path);
    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    // If already exists in upper → nothing to do
    if (lstat(upper_path, &st) == 0)
        return 0;

    // If not in lower → nothing to copy
    if (lstat(lower_path, &st) == -1)
        return -ENOENT;

    // -------- Ensure parent directories exist --------
    char dir_path[PATH_MAX];
    strcpy(dir_path, upper_path);

    char *last_slash = strrchr(dir_path, '/');
    if (last_slash) {
        *last_slash = '\0';

        char cmd[PATH_MAX];
        snprintf(cmd, PATH_MAX, "mkdir -p \"%s\"", dir_path);
        system(cmd);
    }

    // -------- Copy file --------
    int in = open(lower_path, O_RDONLY);
    if (in < 0)
        return -errno;

    int out = open(upper_path, O_WRONLY | O_CREAT | O_TRUNC, st.st_mode);
    if (out < 0) {
        close(in);
        return -errno;
    }

    char buf[4096];
    ssize_t n;

    while ((n = read(in, buf, sizeof(buf))) > 0) {
        if (write(out, buf, n) != n) {
            close(in);
            close(out);
            return -EIO;
        }
    }

    close(in);
    close(out);

    return 0;
}

// Copy on Write Logic
#include "cow.h"
#include "path.h"
#include "common.h"
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <limits.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>

int ensure_cow_copy(const char *path, struct mini_unionfs_state *state)
{
    char lower_path[PATH_MAX];
    char upper_path[PATH_MAX];

    struct stat st;

    snprintf(lower_path, PATH_MAX, "%s%s", state->lower_dir, path);
    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    // If already exists in upper → nothing to do
    if (lstat(upper_path, &st) == 0)
        return 0;

    // If not in lower → nothing to copy
    if (lstat(lower_path, &st) == -1)
        return -ENOENT;

    // Open lower file
    int in = open(lower_path, O_RDONLY);
    if (in < 0)
        return -errno;

    // Create upper file
    int out = open(upper_path, O_WRONLY | O_CREAT | O_TRUNC, st.st_mode);
    if (out < 0)
    {
        close(in);
        return -errno;
    }

    // Copy data
    char buf[4096];
    ssize_t n;

    while ((n = read(in, buf, sizeof(buf))) > 0)
    {
        write(out, buf, n);
    }

    close(in);
    close(out);

    return 0;
}

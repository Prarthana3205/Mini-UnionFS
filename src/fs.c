#define FUSE_USE_VERSION 31
#include <fuse.h>
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fs.h"
#include "path.h"
#include "common.h"
#include <string.h>
#include <limits.h>
#include <dirent.h>

static int unionfs_getattr(const char *path, struct stat *stbuf, struct fuse_file_info *fi)
{
char resolved[PATH_MAX];
int res;

memset(stbuf, 0, sizeof(struct stat));

fprintf(stderr, "GETATTR: %s\n", path);

// Handle root directory
if (strcmp(path, "/") == 0) {
stbuf->st_mode = S_IFDIR | 0755;
stbuf->st_nlink = 2;
return 0;
}

res = resolve_path(path, resolved);

if (res == -ENOENT) {
return -ENOENT;
}

if (lstat(resolved, stbuf) == -1) {
return -errno;
}

return 0;
}

static int unionfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, enum fuse_readdir_flags flags) 
{
    DIR *dp;
    struct dirent *de;

    char upper_path[PATH_MAX];
    char lower_path[PATH_MAX];

    struct mini_unionfs_state *state = UNIONFS_DATA;

    char seen[1024][256];
    int seen_count = 0;

    fprintf(stderr, "READDIR: %s\n", path);

    filler(buf, ".", NULL, 0, 0);
    filler(buf, "..", NULL, 0, 0);

    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    dp = opendir(upper_path);
    if (dp != NULL) {
        while ((de = readdir(dp)) != NULL) {

            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;

            if (strncmp(de->d_name, ".wh.", 4) == 0)
                continue;

            fprintf(stderr, "UPPER: %s\n", de->d_name);

            filler(buf, de->d_name, NULL, 0, 0);

            strcpy(seen[seen_count++], de->d_name);
        }
        closedir(dp);
    }

    snprintf(lower_path, PATH_MAX, "%s%s", state->lower_dir, path);

    dp = opendir(lower_path);
    if (dp != NULL) {
        while ((de = readdir(dp)) != NULL) {

            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;

            int hidden = 0;

            char whiteout[PATH_MAX];
            snprintf(whiteout, PATH_MAX, "%s%s/.wh.%s",
                     state->upper_dir, path, de->d_name);

            struct stat st;
            if (lstat(whiteout, &st) == 0) {
                hidden = 1;
            }

            if (hidden)
                continue;

            fprintf(stderr, "LOWER: %s\n", de->d_name);

            int already_seen = 0;
            for (int i = 0; i < seen_count; i++) {
                if (strcmp(seen[i], de->d_name) == 0) {
                    already_seen = 1;
                    break;
                }
            }

            if (already_seen)
                continue;

            filler(buf, de->d_name, NULL, 0, 0);
        }
        closedir(dp);
    }

    return 0;
}

static int unionfs_open(const char *path, struct fuse_file_info *fi)
{
char resolved[PATH_MAX];
int res;

fprintf(stderr, "OPEN: %s\n", path);

res = resolve_path(path, resolved);
if (res != 0)
return res;

return 0;
}

static int unionfs_read(const char *path, char *buf, size_t size, off_t offset,
                        struct fuse_file_info *fi)
{
char resolved[PATH_MAX];
int fd;
int res;

fprintf(stderr, "READ: %s\n", path);

res = resolve_path(path, resolved);
if (res != 0)
return res;

fd = open(resolved, O_RDONLY);
if (fd == -1)
return -errno;

res = pread(fd, buf, size, offset);
if (res == -1)
res = -errno;

close(fd);
return res;
}
static int unionfs_create(const char *path, mode_t mode,
                          struct fuse_file_info *fi)
{
    char upper_path[PATH_MAX];

    struct mini_unionfs_state *state =
        (struct mini_unionfs_state *)fuse_get_context()->private_data;

    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    int fd = open(upper_path, fi->flags, mode);
    if (fd < 0)
        return -errno;

    close(fd);
    return 0;
}
static int unionfs_write(const char *path,
                         const char *buf,
                         size_t size,
                         off_t offset,
                         struct fuse_file_info *fi)
{
    char upper_path[PATH_MAX];
    char lower_path[PATH_MAX];

    struct mini_unionfs_state *state =
        (struct mini_unionfs_state *)fuse_get_context()->private_data;

    fprintf(stderr, "WRITE: %s\n", path);

    // Build paths
    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);
    snprintf(lower_path, PATH_MAX, "%s%s", state->lower_dir, path);

    // -------- COW LOGIC --------
    if (access(upper_path, F_OK) != 0 && access(lower_path, F_OK) == 0)
    {
        int in = open(lower_path, O_RDONLY);
        if (in < 0)
            return -errno;

        int out = open(upper_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (out < 0)
        {
            close(in);
            return -errno;
        }

        char buffer[4096];
        ssize_t n;

        while ((n = read(in, buffer, sizeof(buffer))) > 0)
        {
            write(out, buffer, n);
        }

        close(in);
        close(out);
    }

    // -------- WRITE TO UPPER --------
    int fd = open(upper_path, O_WRONLY | O_CREAT, 0644);
    if (fd < 0)
        return -errno;

    int res = pwrite(fd, buf, size, offset);
    if (res < 0)
        res = -errno;

    close(fd);
    return res;
}

struct fuse_operations unionfs_oper = { 
.getattr = unionfs_getattr, 
.readdir = unionfs_readdir,
.open    = unionfs_open,
.read    = unionfs_read,
.write   = unionfs_write,
.create = unionfs_create,
};

#include <stdio.h>
#include <errno.h>
#include "fs.h"
#include "path.h"
#include "common.h"
#include "whiteout.h"
#include "cow.h"

#include <string.h>
#include <limits.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>


// ---------------- GETATTR ----------------
static int unionfs_getattr(const char *path, struct stat *stbuf, struct fuse_file_info *fi)
{
    (void)fi;

    char resolved[PATH_MAX];
    int res;

    memset(stbuf, 0, sizeof(struct stat));

    res = resolve_path(path, resolved);

    if (res == -ENOENT)
        return -ENOENT;

    if (lstat(resolved, stbuf) == -1)
        return -errno;

    return 0;
}


// ---------------- ACCESS ----------------
static int unionfs_access(const char *path, int mask)
{
    char resolved[PATH_MAX];
    int res = resolve_path(path, resolved);

    if (res == -ENOENT)
        return -ENOENT;

    if (access(resolved, mask) == -1)
        return -errno;

    return 0;
}


// ---------------- READDIR ----------------
static int unionfs_readdir(const char *path,
                           void *buf,
                           fuse_fill_dir_t filler,
                           off_t offset,
                           struct fuse_file_info *fi,
                           enum fuse_readdir_flags flags)
{
    (void)offset;
    (void)fi;
    (void)flags;

    DIR *dp;
    struct dirent *de;

    char upper_path[PATH_MAX];
    char lower_path[PATH_MAX];

    struct mini_unionfs_state *state = UNIONFS_DATA;

    char seen[1024][256];
    int seen_count = 0;

    // Default entries
    filler(buf, ".", NULL, 0, 0);
    filler(buf, "..", NULL, 0, 0);

    // -------- UPPER --------
    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    dp = opendir(upper_path);
    if (dp != NULL) {
        while ((de = readdir(dp)) != NULL) {

            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;

            if (strncmp(de->d_name, ".wh.", 4) == 0)
                continue;

            filler(buf, de->d_name, NULL, 0, 0);

            if (seen_count < 1024)
                strcpy(seen[seen_count++], de->d_name);
        }
        closedir(dp);
    }

    // -------- LOWER --------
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
            if (lstat(whiteout, &st) == 0)
                hidden = 1;

            if (hidden)
                continue;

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


// ---------------- OPEN ----------------
static int unionfs_open(const char *path, struct fuse_file_info *fi)
{
    char resolved[PATH_MAX];
    int res = resolve_path(path, resolved);

    if (res == -ENOENT)
        return -ENOENT;

    return 0;
}


// ---------------- READ ----------------
static int unionfs_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi)
{
    (void)fi;

    char resolved[PATH_MAX];
    int res = resolve_path(path, resolved);

    if (res == -ENOENT)
        return -ENOENT;

    int fd = open(resolved, O_RDONLY);
    if (fd == -1)
        return -errno;

    res = pread(fd, buf, size, offset);
    if (res == -1)
        res = -errno;

    close(fd);
    return res;
}


// ---------------- CREATE ----------------
static int unionfs_create(const char *path, mode_t mode,
                          struct fuse_file_info *fi)
{
    char upper_path[PATH_MAX];
    struct mini_unionfs_state *state = UNIONFS_DATA;

    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    int fd = open(upper_path, fi->flags, mode);
    if (fd < 0)
        return -errno;

    close(fd);
    return 0;
}


// ---------------- MKDIR ----------------
static int unionfs_mkdir(const char *path, mode_t mode)
{
    char upper_path[PATH_MAX];
    struct mini_unionfs_state *state = UNIONFS_DATA;

    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    if (mkdir(upper_path, mode) == -1)
        return -errno;

    return 0;
}


// ---------------- RMDIR ----------------
static int unionfs_rmdir(const char *path)
{
    char upper_path[PATH_MAX];
    struct mini_unionfs_state *state = UNIONFS_DATA;

    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    if (rmdir(upper_path) == -1)
        return -errno;

    return 0;
}


// ---------------- WRITE ----------------
static int unionfs_write(const char *path,
                         const char *buf,
                         size_t size,
                         off_t offset,
                         struct fuse_file_info *fi)
{
    char upper_path[PATH_MAX];
    struct mini_unionfs_state *state = UNIONFS_DATA;

    // Copy-on-Write
    int res = ensure_cow_copy(path, state);
    if (res < 0 && res != -ENOENT)
        return res;

    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    int fd = open(upper_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return -errno;

    res = pwrite(fd, buf, size, offset);
    if (res < 0)
        res = -errno;

    close(fd);
    return res;
}


// ---------------- OPERATIONS ----------------
struct fuse_operations unionfs_oper = {
    .getattr = unionfs_getattr,
    .access  = unionfs_access,
    .readdir = unionfs_readdir,
    .open    = unionfs_open,
    .read    = unionfs_read,
    .write   = unionfs_write,
    .create  = unionfs_create,
    .unlink  = unionfs_unlink,
    .mkdir   = unionfs_mkdir,
    .rmdir   = unionfs_rmdir,
};

#include <stdio.h>
#include <errno.h>
#include "fs.h"
#include "path.h"
#include "common.h"
#include "whiteout.h"
#include <string.h>
#include <limits.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

static int unionfs_getattr(const char *path, struct stat *stbuf)
{
	char resolved[PATH_MAX];
	int res;

	memset(stbuf, 0, sizeof(struct stat));

	// Call your function
	res = resolve_path(path, resolved);

	if (res == -ENOENT) {
	return -ENOENT;
	}

	// Call lstat on resolved path
	if (lstat(resolved, stbuf) == -1) {
	return -errno;
	}

	return 0;
}

static int unionfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi) 
{
    (void)offset;
    (void)fi;
    DIR *dp;
    struct dirent *de;

    char upper_path[PATH_MAX];
    char lower_path[PATH_MAX];

    struct mini_unionfs_state *state = UNIONFS_DATA;

    // Track seen files (to avoid duplicates)
    char seen[1024][256];
    int seen_count = 0;

    // Add default entries
    filler(buf, ".", NULL, 0);
    filler(buf, "..", NULL, 0);

    // ------------------ UPPER DIR ------------------
    snprintf(upper_path, PATH_MAX, "%s%s", state->upper_dir, path);

    dp = opendir(upper_path);
    if (dp != NULL) {
        while ((de = readdir(dp)) != NULL) {

            // Skip . and ..
            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;

            // Skip whiteout files
            if (strncmp(de->d_name, ".wh.", 4) == 0)
                continue;

            // Add to output
            filler(buf, de->d_name, NULL, 0);

            // Mark as seen
            strcpy(seen[seen_count++], de->d_name);
        }
        closedir(dp);
    }

    // ------------------ LOWER DIR ------------------
    snprintf(lower_path, PATH_MAX, "%s%s", state->lower_dir, path);

    dp = opendir(lower_path);
    if (dp != NULL) {
        while ((de = readdir(dp)) != NULL) {

            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
                continue;

            int hidden = 0;

            // Check if whiteout exists
            char whiteout[PATH_MAX];
            snprintf(whiteout, PATH_MAX, "%s%s/.wh.%s",
                     state->upper_dir, path, de->d_name);

            struct stat st;
            if (lstat(whiteout, &st) == 0) {
                hidden = 1;
            }

            if (hidden)
                continue;

            // Check if already in upper
            int already_seen = 0;
            for (int i = 0; i < seen_count; i++) {
                if (strcmp(seen[i], de->d_name) == 0) {
                    already_seen = 1;
                    break;
                }
            }

            if (already_seen)
                continue;

            // Add to output
            filler(buf, de->d_name, NULL, 0);
        }
        closedir(dp);
    }

    return 0;
}

static int unionfs_open(const char *path, struct fuse_file_info *fi)
{
    char resolved[PATH_MAX];
    int res = resolve_path(path, resolved);
    if (res == -ENOENT) {
        return -ENOENT;
    }

    int fd = open(resolved, fi->flags);
    if (fd == -1) {
        return -errno;
    }

    close(fd);
    return 0;
}

static int unionfs_read(const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi)
{
    (void)fi;

    char resolved[PATH_MAX];
    int res = resolve_path(path, resolved);
    if (res == -ENOENT) {
        return -ENOENT;
    }

    int fd = open(resolved, O_RDONLY);
    if (fd == -1) {
        return -errno;
    }

    res = pread(fd, buf, size, offset);
    if (res == -1) {
        res = -errno;
    }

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
.unlink=unionfs_unlink,
};


#define FUSE_USE_VERSION 31
#include <fuse.h>
#include <stdio.h>
#include <errno.h>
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

static int unionfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, enum fuse_readdir_flags flags) 
{
    DIR *dp;
    struct dirent *de;

    char upper_path[PATH_MAX];
    char lower_path[PATH_MAX];

    struct mini_unionfs_state *state = UNIONFS_DATA;

    // Track seen files (to avoid duplicates)
    char seen[1024][256];
    int seen_count = 0;

    // Add default entries
    filler(buf, ".", NULL, 0, 0);
    filler(buf, "..", NULL, 0, 0);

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
            filler(buf, de->d_name, NULL, 0, 0);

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
            filler(buf, de->d_name, NULL, 0, 0);
        }
        closedir(dp);
    }

    return 0;
}

struct fuse_operations unionfs_oper = { 
	.getattr = unionfs_getattr, 
	.readdir = unionfs_readdir,
};

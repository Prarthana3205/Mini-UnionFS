#define FUSE_USE_VERSION 31
#include <fuse.h>
#include <stdio.h>
#include <errno.h>
#include "fs.h"

static int unionfs_getattr(const char *path, struct stat *stbuf, struct fuse_file_info *fi)
{
    return -ENOENT;
}

static int unionfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler, off_t offset, struct fuse_file_info *fi, enum fuse_readdir_flags flags)
{
    return 0;
}

struct fuse_operations unionfs_oper = { .getattr = unionfs_getattr, .readdir = unionfs_readdir,};

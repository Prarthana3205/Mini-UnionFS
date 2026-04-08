#define FUSE_USE_VERSION 30
#ifndef COMMON_H
#define COMMON_H
#include <fuse3/fuse.h>

struct mini_unionfs_state {
    char *lower_dir;
    char *upper_dir;
};

#define UNIONFS_DATA ((struct mini_unionfs_state *) \
    fuse_get_context()->private_data)

#endif

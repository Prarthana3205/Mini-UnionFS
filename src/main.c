#define FUSE_USE_VERSION 31
#include <fuse.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include "common.h"
#include "fs.h"

int main(int argc, char *argv[]) {

    if (argc < 4) {
        fprintf(stderr, "Usage: %s <lower_dir> <upper_dir> <mount_point>\n", argv[0]);
        return 1;
    }

    struct mini_unionfs_state *state =
        malloc(sizeof(struct mini_unionfs_state));

    state->lower_dir = realpath(argv[1], NULL);
    state->upper_dir = realpath(argv[2], NULL);

    // Shift arguments for FUSE
    // argv[0] = program
    // argv[1] = mountpoint
    // rest = fuse args

    char *fuse_argv[argc];
    fuse_argv[0] = argv[0];
    fuse_argv[1] = argv[3];

    for (int i = 4; i < argc; i++) {
        fuse_argv[i - 2] = argv[i];
    }

    int fuse_argc = argc - 2;

    return fuse_main(fuse_argc, fuse_argv, &unionfs_oper, state);
}

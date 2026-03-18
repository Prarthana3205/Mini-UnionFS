#define FUSE_USE_VERSION 31
#include <fuse.h>
#include <stdio.h>
#include <stdlib.h>
#include "fs.h"

int main(int argc, char *argv[]) {
    struct mini_unionfs_state *state =
    malloc(sizeof(struct mini_unionfs_state));

    state->lower_dir = realpath(argv[1], NULL);
    state->upper_dir = realpath(argv[2], NULL);

    return fuse_main(argc - 2, argv + 2, &unionfs_oper, state);
}

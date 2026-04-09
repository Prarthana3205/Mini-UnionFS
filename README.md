# Mini-UnionFS

Mini-UnionFS is a small userspace union filesystem built with FUSE.
It combines two directories into a single mounted view:

- a lower directory that acts like the base layer
- an upper directory that acts like the writable layer

When both layers contain the same file, the upper layer takes priority.
When a file is deleted from the mounted filesystem, Mini-UnionFS uses a whiteout file in the upper layer to hide the lower-layer file.

## Features

- Layer stacking with upper-over-lower priority
- Path resolution across both layers
- Whiteout-based deletion handling
- Copy-on-write for writes to lower-layer files
- Basic POSIX operations:
	- getattr
	- readdir
	- read
	- write
	- create
	- unlink
	- mkdir
	- rmdir

## Project Structure

- [src/main.c](src/main.c): program entry point and FUSE startup
- [src/fs.c](src/fs.c): FUSE callbacks and filesystem operation routing
- [src/path.c](src/path.c): path resolution logic
- [src/cow.c](src/cow.c): copy-on-write implementation
- [src/whiteout.c](src/whiteout.c): unlink and whiteout handling
- [include/common.h](include/common.h): shared state and FUSE context helper
- [include/fs.h](include/fs.h): FUSE operations declaration
- [include/path.h](include/path.h): path resolution declaration
- [include/cow.h](include/cow.h): copy-on-write declaration
- [include/whiteout.h](include/whiteout.h): unlink declaration

## How It Works

### Path resolution

The mounted path is resolved in this order:

1. Check for a matching whiteout in the upper layer.
2. Check whether the file exists in the upper layer.
3. Check whether the file exists in the lower layer.
4. If none of the above exist, return ENOENT.

This ensures that the upper layer hides the lower layer when both contain the same name, and that deletions are respected through whiteouts.

### Copy-on-write

If a file exists only in the lower layer and is modified through the mount, the file is first copied into the upper layer. The write then happens on the upper copy, leaving the lower layer unchanged.

### Whiteouts

If a file exists in the lower layer and is deleted from the mount, Mini-UnionFS creates a hidden whiteout file in the upper layer named .wh.<filename>. This marks the file as removed from the merged view without deleting it from the lower layer.

## Build Requirements

- Linux
- gcc
- FUSE 3 development libraries
- pkg-config

On Debian or Ubuntu, install the dependencies with:

```bash
sudo apt update
sudo apt install build-essential pkg-config libfuse3-dev
```

## Build

From the repository root:

```bash
make
```

This produces the binary `mini_unionfs`.

To clean the build:

```bash
make clean
```

## Run

Usage:

```bash
./mini_unionfs <lower_dir> <upper_dir> <mount_point>
```

Example:

```bash
mkdir -p /tmp/miniufs/lower /tmp/miniufs/upper /tmp/miniufs/mnt
echo "hello" > /tmp/miniufs/lower/example.txt
./mini_unionfs /tmp/miniufs/lower /tmp/miniufs/upper /tmp/miniufs/mnt
```

In a second terminal, browse the mounted filesystem:

```bash
ls /tmp/miniufs/mnt
cat /tmp/miniufs/mnt/example.txt
```

To unmount:

```bash
fusermount -u /tmp/miniufs/mnt
```

## Test

The assignment provides a shell script that checks the core behaviors:

- layer visibility
- copy-on-write
- whiteout deletion

Run it from the repository root after building:

```bash
bash test_unionfs.sh
```

## Notes

- The implementation prefers the upper layer when a file exists in both layers.
- Whiteout files are stored in the upper directory and hidden from directory listings.
- The code uses fixed-size buffers for path handling, so very long paths can return ENAMETOOLONG.
- This is a simplified educational union filesystem, not a full production overlayfs replacement.

## License

No license has been specified for this project.

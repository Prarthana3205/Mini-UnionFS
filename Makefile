CC = gcc

CFLAGS = -Wall -Iinclude -D_FILE_OFFSET_BITS=64 `pkg-config fuse3 --cflags`
LDFLAGS = `pkg-config fuse3 --libs`

SRC = src/main.c src/fs.c src/path.c src/cow.c src/whiteout.c
OUT = mini_unionfs

all:
	$(CC) $(SRC) -o $(OUT) $(CFLAGS) $(LDFLAGS)

clean:
	rm -f $(OUT)

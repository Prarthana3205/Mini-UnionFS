#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "common.h"
#include "whiteout.h"

static int ensure_upper_parent_dirs(const char *path)
{
	struct mini_unionfs_state *state = UNIONFS_DATA;
	char rel_path[PATH_MAX];
	char current[PATH_MAX];
	char *saveptr = NULL;

	if (snprintf(rel_path, sizeof(rel_path), "%s", path[0] == '/' ? path + 1 : path) >= (int)sizeof(rel_path)) {
		return -ENAMETOOLONG;
	}

	char *last_slash = strrchr(rel_path, '/');
	if (last_slash == NULL) {
		return 0;
	}
	*last_slash = '\0';

	if (snprintf(current, sizeof(current), "%s", state->upper_dir) >= (int)sizeof(current)) {
		return -ENAMETOOLONG;
	}

	char *token = strtok_r(rel_path, "/", &saveptr);
	while (token != NULL) {
		size_t cur_len = strlen(current);
		int need_sep = (cur_len > 0 && current[cur_len - 1] != '/');

		if (snprintf(current + cur_len, sizeof(current) - cur_len, "%s%s", need_sep ? "/" : "", token) >= (int)(sizeof(current) - cur_len)) {
			return -ENAMETOOLONG;
		}

		if (mkdir(current, 0755) == -1 && errno != EEXIST) {
			return -errno;
		}

		token = strtok_r(NULL, "/", &saveptr);
	}

	return 0;
}

int unionfs_unlink(const char *path)
{
	struct mini_unionfs_state *state = UNIONFS_DATA;
	struct stat st;
	char upper_path[PATH_MAX];
	char lower_path[PATH_MAX];
	char whiteout_path[PATH_MAX];
	const char *base;

	if (strcmp(path, "/") == 0) {
		return -EISDIR;
	}

	if (snprintf(upper_path, sizeof(upper_path), "%s%s", state->upper_dir, path) >= (int)sizeof(upper_path) ||
		snprintf(lower_path, sizeof(lower_path), "%s%s", state->lower_dir, path) >= (int)sizeof(lower_path)) {
		return -ENAMETOOLONG;
	}

	if (lstat(upper_path, &st) == 0) {
		if (unlink(upper_path) == -1) {
			return -errno;
		}
		return 0;
	}

	if (lstat(lower_path, &st) == -1) {
		return -ENOENT;
	}

	int res = ensure_upper_parent_dirs(path);
	if (res < 0) {
		return res;
	}

	base = strrchr(path, '/');
	base = (base != NULL) ? base + 1 : path;
	if (base[0] == '\0') {
		return -EINVAL;
	}

		char dir_part[PATH_MAX];
		const char *slash = strrchr(path, '/');
		if (slash == NULL) {
			if (snprintf(whiteout_path, sizeof(whiteout_path), "%s/.wh.%s", state->upper_dir, base) >= (int)sizeof(whiteout_path)) {
				return -ENAMETOOLONG;
			}
		} else {
			size_t len = (size_t)(slash - path + 1);
			if (len >= sizeof(dir_part)) {
				return -ENAMETOOLONG;
			}
			memcpy(dir_part, path, len);
			dir_part[len] = '\0';

			if (snprintf(whiteout_path, sizeof(whiteout_path), "%s%s.wh.%s", state->upper_dir, dir_part, base) >= (int)sizeof(whiteout_path)) {
				return -ENAMETOOLONG;
			}
		}

		int fd = creat(whiteout_path, 0644);
		if (fd == -1) {
			return -errno;
		}

	close(fd);
	return 0;
}

// SPDX-License-Identifier: BSD-3-Clause-Clear
/*
 * ssdfs-tools -- SSDFS file system utilities.
 *
 * tests/vm/ssdfs-remount-race.c - race of file creation and RW remount.
 *
 * The volume is mounted in RO mode by means of the new mount API:
 * the superblock is read-only, but the mount has no MNT_READONLY flag.
 * So, only SB_RDONLY protects the volume against write operations.
 * A child process creates files in a loop, while the parent remounts
 * the volume into RW state (fspick + FSCONFIG_CMD_RECONFIGURE).
 * A file creation can happen during the remount (for example, while
 * the deferred inodes btree is being created). Such creation has to
 * fail with -EROFS or to succeed completely.
 *
 * Usage: ssdfs-remount-race <device> <mount point> [delay in usec]
 *
 * Output: "reconfigure rc <rc>, created <N>, erofs <N>, other_err <N>".
 * Exit code: 0 - remount succeeded and no unexpected errors,
 *            1 - failure, 2 - usage or mount API error.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <linux/mount.h>

/* syscall numbers are common for all architectures (except alpha) */
#ifndef __NR_move_mount
#define __NR_move_mount		429
#endif
#ifndef __NR_fsopen
#define __NR_fsopen		430
#endif
#ifndef __NR_fsconfig
#define __NR_fsconfig		431
#endif
#ifndef __NR_fsmount
#define __NR_fsmount		432
#endif
#ifndef __NR_fspick
#define __NR_fspick		433
#endif

#define MAX_CREATED_FILES	50
#define STOP_DELAY_USEC		200000

enum {
	CREATED_FILES,
	EROFS_ERRORS,
	OTHER_ERRORS,
	STOP_FLAG,
	COUNTERS_MAX
};

static int sys_fsopen(const char *name, unsigned int flags)
{
	return syscall(__NR_fsopen, name, flags);
}

static int sys_fsconfig(int fd, unsigned int cmd, const char *key,
			const void *value, int aux)
{
	return syscall(__NR_fsconfig, fd, cmd, key, value, aux);
}

static int sys_fsmount(int fd, unsigned int flags, unsigned int attr_flags)
{
	return syscall(__NR_fsmount, fd, flags, attr_flags);
}

static int sys_fspick(int dfd, const char *path, unsigned int flags)
{
	return syscall(__NR_fspick, dfd, path, flags);
}

static int sys_move_mount(int from_dfd, const char *from_path,
			  int to_dfd, const char *to_path,
			  unsigned int flags)
{
	return syscall(__NR_move_mount, from_dfd, from_path,
			to_dfd, to_path, flags);
}

static void create_files(const char *mnt, volatile long *counters)
{
	char path[4096];
	long i = 0;

	while (!counters[STOP_FLAG] &&
	       counters[CREATED_FILES] < MAX_CREATED_FILES) {
		int fd;

		snprintf(path, sizeof(path), "%s/f%ld", mnt, i);

		fd = open(path, O_CREAT | O_WRONLY, 0644);
		if (fd >= 0) {
			close(fd);
			counters[CREATED_FILES]++;
			i++;
		} else if (errno == EROFS) {
			counters[EROFS_ERRORS]++;
		} else {
			if (counters[OTHER_ERRORS] < 5) {
				fprintf(stderr, "open %s: %s\n",
					path, strerror(errno));
			}
			counters[OTHER_ERRORS]++;
		}
	}
}

int main(int argc, char *argv[])
{
	const char *dev, *mnt;
	volatile long *counters;
	int delay_usec = 0;
	int fsfd, mfd, pfd;
	int err;
	pid_t pid;

	if (argc < 3) {
		fprintf(stderr,
			"usage: %s <device> <mount point> [delay in usec]\n",
			argv[0]);
		return 2;
	}

	dev = argv[1];
	mnt = argv[2];
	if (argc > 3)
		delay_usec = atoi(argv[3]);

	counters = mmap(NULL, sizeof(long) * COUNTERS_MAX,
			PROT_READ | PROT_WRITE,
			MAP_SHARED | MAP_ANONYMOUS, -1, 0);
	if (counters == MAP_FAILED) {
		perror("mmap");
		return 2;
	}
	memset((void *)counters, 0, sizeof(long) * COUNTERS_MAX);

	fsfd = sys_fsopen("ssdfs", 0);
	if (fsfd < 0) {
		perror("fsopen");
		return 2;
	}

	if (sys_fsconfig(fsfd, FSCONFIG_SET_STRING, "source", dev, 0) ||
	    sys_fsconfig(fsfd, FSCONFIG_SET_FLAG, "ro", NULL, 0) ||
	    sys_fsconfig(fsfd, FSCONFIG_CMD_CREATE, NULL, NULL, 0)) {
		perror("fsconfig");
		return 2;
	}

	/* no MOUNT_ATTR_RDONLY: only SB_RDONLY protects the volume */
	mfd = sys_fsmount(fsfd, 0, 0);
	if (mfd < 0) {
		perror("fsmount");
		return 2;
	}

	if (sys_move_mount(mfd, "", AT_FDCWD, mnt, MOVE_MOUNT_F_EMPTY_PATH)) {
		perror("move_mount");
		return 2;
	}

	pid = fork();
	if (pid < 0) {
		perror("fork");
		return 2;
	} else if (pid == 0) {
		create_files(mnt, counters);
		_exit(0);
	}

	usleep(delay_usec);

	pfd = sys_fspick(AT_FDCWD, mnt, 0);
	if (pfd < 0) {
		perror("fspick");
		counters[STOP_FLAG] = 1;
		waitpid(pid, NULL, 0);
		return 2;
	}

	err = sys_fsconfig(pfd, FSCONFIG_SET_FLAG, "rw", NULL, 0);
	if (!err)
		err = sys_fsconfig(pfd, FSCONFIG_CMD_RECONFIGURE,
				   NULL, NULL, 0);
	if (err)
		err = errno;

	usleep(STOP_DELAY_USEC);
	counters[STOP_FLAG] = 1;
	waitpid(pid, NULL, 0);

	printf("reconfigure rc %d (%s), created %ld, erofs %ld, other_err %ld\n",
	       err, err ? strerror(err) : "ok",
	       counters[CREATED_FILES], counters[EROFS_ERRORS],
	       counters[OTHER_ERRORS]);

	close(pfd);
	close(mfd);
	close(fsfd);

	return (err || counters[OTHER_ERRORS]) ? 1 : 0;
}

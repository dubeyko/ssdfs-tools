/*
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 *
 * ssdfs-utils -- SSDFS file system utilities.
 *
 * tests/vm/ssdfs-snapshot-test.c - SSDFS snapshot IOCTLs test.
 *
 * Executed inside the VM (as root) on mounted SSDFS volume.
 *
 * Usage: ssdfs-snapshot-test <mount point> <command> [expected count]
 *
 * Commands:
 *   create  - create two one-time snapshots and one periodic rule
 *             (the rule creates snapshots on syncfs)
 *   list    - list snapshots; check ordering, size query and
 *             direct fetch; [expected] is minimal number of snapshots
 *   rules   - list snapshot rules; [expected] is exact number of rules
 *   modify  - change expiration of the first snapshot (by UUID)
 *   remove  - remove the first snapshot (by UUID)
 *   rmeach  - remove all snapshots one by one (by UUID)
 *   rmrange - remove all snapshots by one REMOVE_RANGE request
 *   truncate - check truncated list (buffer for one item returns
 *             the oldest snapshot and the size of the full list)
 *   rule <threshold> [expiration] - create periodic (SYNCFS) snapshot
 *             rule (expiration: 1 - WEEK ... 4 - NEVER, default NEVER)
 *   rulewindow <expected> - check the rolling window of the only rule:
 *             the number of rule's snapshots (linked by UUID prefix)
 *             and that they are the newest ones
 *   rulecheck <threshold> <min number> [expiration] - check the only
 *             snapshot rule (-1 skips the check of the field)
 *   modrule - change expiration of the first rule (WEEK), the threshold
 *             is undefined (it has to be kept)
 *   rmrule  - remove the first rule by UUID (snapshots are kept)
 *
 * Output: "PASS: ..." / "FAIL: ..." lines and the final
 *         "SNAPSHOT-TEST <command>: fails=<N>" line.
 * Exit code: 0 if all checks passed, 1 otherwise, 2 for usage error.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <uuid/uuid.h>
#include <linux/ssdfs_ioctl.h>

#define SNAPSHOT_TEST_DIRECT_FETCH_MAX	(64)

static int fails;

#define CHECK(cond, ...) \
	do { \
		if (cond) { \
			printf("PASS: " __VA_ARGS__); \
		} else { \
			fails++; \
			printf("FAIL: " __VA_ARGS__); \
		} \
		printf("\n"); \
	} while (0)

static void any_time_range(struct ssdfs_time_range *range)
{
	range->minute = SSDFS_ANY_MINUTE;
	range->hour = SSDFS_ANY_HOUR;
	range->day = SSDFS_ANY_DAY;
	range->month = SSDFS_ANY_MONTH;
	range->year = SSDFS_ANY_YEAR;
}

/* snapshot info constants (see SSDFS ABI) */
#define TEST_READ_ONLY_SNAPSHOT		(1)
#define TEST_ONE_TIME_SNAPSHOT		(1)
#define TEST_PERIODIC_SNAPSHOT		(2)
#define TEST_EXPIRATION_IN_WEEK		(1)
#define TEST_NEVER_EXPIRED		(4)
#define TEST_SYNCFS_FREQUENCY		(1)
#define TEST_UNDEFINED_THRESHOLD	(0)

static void create_snapshot_rule(int fd, const char *name, int type,
				 __u32 threshold, int expiration)
{
	struct ssdfs_snapshot_info info;
	int err;

	memset(&info, 0, sizeof(info));
	strncpy(info.name, name, sizeof(info.name) - 1);
	info.mode = TEST_READ_ONLY_SNAPSHOT;
	info.type = type;
	info.expiration = expiration;
	info.frequency = TEST_SYNCFS_FREQUENCY;
	info.snapshots_threshold = threshold;
	any_time_range(&info.time_range);

	err = ioctl(fd, SSDFS_IOC_CREATE_SNAPSHOT, &info);
	CHECK(err == 0, "CREATE_SNAPSHOT %s type %d: rc %d, errno %d",
	      name, type, err, err ? errno : 0);

	err = syncfs(fd);
	CHECK(err == 0, "syncfs after create: rc %d", err);
}

static void create_snapshot(int fd, const char *name, int type)
{
	/* the periodic rule expires after 3 snapshots */
	create_snapshot_rule(fd, name, type, 3, TEST_NEVER_EXPIRED);
}

/*
 * Size query (buf == 0), then fetch into allocated buffer.
 * Returns number of items or -1. ENODATA means no items.
 * The kernel returns the size of the full list in buf_size.
 */
static long fetch_items(int fd, unsigned long cmd, size_t item_size,
			void **items)
{
	struct ssdfs_snapshot_info info;
	__u64 alloc_size;
	__u64 written;
	void *buf;
	int err;

	*items = NULL;

	memset(&info, 0, sizeof(info));
	any_time_range(&info.time_range);

	err = ioctl(fd, cmd, &info);
	if (err && errno == ENODATA) {
		printf("INFO: size query: ENODATA (nothing to report)\n");
		return 0;
	}
	CHECK(err == 0, "size query: rc %d, errno %d, buf_size %llu",
	      err, err ? errno : 0, (unsigned long long)info.buf_size);
	if (err)
		return -1;
	if (info.buf_size == 0)
		return 0;

	alloc_size = info.buf_size;
	buf = calloc(1, alloc_size);
	if (!buf) {
		CHECK(0, "allocate %llu bytes",
		      (unsigned long long)info.buf_size);
		return -1;
	}

	info.buf = (__u64)(uintptr_t)buf;
	err = ioctl(fd, cmd, &info);
	if (err && errno == ENODATA) {
		free(buf);
		return 0;
	}
	CHECK(err == 0, "fetch: rc %d, errno %d, full size %llu",
	      err, err ? errno : 0, (unsigned long long)info.buf_size);
	if (err) {
		free(buf);
		return -1;
	}
	CHECK(info.buf_size % item_size == 0,
	      "full list size is aligned on item size");

	written = info.buf_size < alloc_size ? info.buf_size : alloc_size;
	if (info.buf_size > alloc_size) {
		printf("INFO: list is truncated: %llu of %llu items\n",
		       (unsigned long long)(written / item_size),
		       (unsigned long long)(info.buf_size / item_size));
	}

	*items = buf;
	return written / item_size;
}

static long list_snapshots(int fd, struct ssdfs_snapshot_details **items)
{
	return fetch_items(fd, SSDFS_IOC_LIST_SNAPSHOTS,
			   sizeof(struct ssdfs_snapshot_details),
			   (void **)items);
}

static void cmd_list(int fd, long expected)
{
	struct ssdfs_snapshot_details big[SNAPSHOT_TEST_DIRECT_FETCH_MAX];
	struct ssdfs_snapshot_details *details = NULL;
	struct ssdfs_snapshot_info info;
	long direct_count, direct_total;
	long n, i;
	int err;

	n = list_snapshots(fd, &details);
	for (i = 0; i < n; i++) {
		printf("INFO: snapshot[%ld] time %llu, cno %llu, mode %u, "
		       "expiration %u, ino %llu\n",
		       i, (unsigned long long)details[i].create_time,
		       (unsigned long long)details[i].cno, details[i].mode,
		       details[i].expiration,
		       (unsigned long long)details[i].ino);
	}
	for (i = 1; i < n; i++) {
		CHECK(details[i].create_time > details[i - 1].create_time,
		      "snapshot[%ld] has unique, ordered create time", i);
	}
	if (expected >= 0) {
		CHECK(n >= expected, "LIST_SNAPSHOTS count %ld (expected >= %ld)",
		      n, expected);
	}

	/* direct fetch without size query */
	memset(&info, 0, sizeof(info));
	any_time_range(&info.time_range);
	info.buf = (__u64)(uintptr_t)big;
	info.buf_size = sizeof(big);
	err = ioctl(fd, SSDFS_IOC_LIST_SNAPSHOTS, &info);
	direct_total = err ? 0 : (long)(info.buf_size / sizeof(big[0]));
	direct_count = direct_total < SNAPSHOT_TEST_DIRECT_FETCH_MAX ?
			direct_total : SNAPSHOT_TEST_DIRECT_FETCH_MAX;
	printf("INFO: direct fetch: rc %d, errno %d, count %ld, total %ld\n",
	       err, err ? errno : 0, direct_count, direct_total);
	if (n >= 0) {
		CHECK((!err && direct_total == n) ||
		      (n == 0 && err && errno == ENODATA),
		      "direct fetch total %ld (size query count %ld)",
		      direct_total, n);
	}

	free(details);
}

static long list_rules(int fd, struct ssdfs_snapshot_rule_details **rules)
{
	char uuid_str[37];
	long n, i;

	n = fetch_items(fd, SSDFS_IOC_LIST_SNAPSHOT_RULES,
			sizeof(struct ssdfs_snapshot_rule_details),
			(void **)rules);
	for (i = 0; i < n; i++) {
		struct ssdfs_snapshot_rule_details *r = &(*rules)[i];

		uuid_unparse(r->uuid, uuid_str);
		printf("INFO: rule[%ld] uuid %s, mode %u, type %u, "
		       "expiration %u, frequency %u, threshold %u, "
		       "number %u, ino %llu\n",
		       i, uuid_str, r->mode, r->type, r->expiration,
		       r->frequency, r->snapshots_threshold,
		       r->snapshots_number, (unsigned long long)r->ino);
	}

	return n;
}

static void cmd_rules(int fd, long expected)
{
	struct ssdfs_snapshot_rule_details *rules = NULL;
	long n;

	n = list_rules(fd, &rules);
	if (expected >= 0) {
		CHECK(n == expected,
		      "LIST_SNAPSHOT_RULES count %ld (expected %ld)",
		      n, expected);
	}

	free(rules);
}

static void cmd_modify_remove(int fd, int is_remove)
{
	struct ssdfs_snapshot_details *details = NULL;
	struct ssdfs_snapshot_details *after_details = NULL;
	struct ssdfs_snapshot_info info;
	const char *op = is_remove ? "remove" : "modify";
	long n, after;
	int err;

	n = list_snapshots(fd, &details);
	if (n <= 0) {
		CHECK(0, "%s: no snapshots", op);
		free(details);
		return;
	}

	memset(&info, 0, sizeof(info));
	memcpy(info.uuid, details[0].uuid, sizeof(info.uuid));
	info.mode = TEST_READ_ONLY_SNAPSHOT;
	info.type = TEST_ONE_TIME_SNAPSHOT;
	info.expiration = TEST_EXPIRATION_IN_WEEK;
	info.frequency = TEST_SYNCFS_FREQUENCY;
	any_time_range(&info.time_range);

	err = ioctl(fd, is_remove ? SSDFS_IOC_REMOVE_SNAPSHOT :
				    SSDFS_IOC_MODIFY_SNAPSHOT, &info);
	CHECK(err == 0, "%s snapshot[0]: rc %d, errno %d",
	      op, err, err ? errno : 0);
	syncfs(fd);

	after = list_snapshots(fd, &after_details);
	if (is_remove) {
		CHECK(after == n - 1, "remove: count %ld -> %ld", n, after);
	} else {
		CHECK(after == n && after_details &&
		      after_details[0].expiration == TEST_EXPIRATION_IN_WEEK,
		      "modify: count %ld -> %ld, expiration %u",
		      n, after,
		      after_details ? after_details[0].expiration : 0);
	}

	free(after_details);
	free(details);
}

static void cmd_rmeach(int fd)
{
	struct ssdfs_snapshot_details *details = NULL;
	struct ssdfs_snapshot_info info;
	long n, prev = -1;
	int err;

	for (;;) {
		free(details);
		details = NULL;

		n = list_snapshots(fd, &details);
		printf("INFO: %ld snapshot(s) left\n", n);
		if (n <= 0)
			break;

		if (prev >= 0)
			CHECK(n == prev - 1, "count %ld -> %ld", prev, n);
		prev = n;

		memset(&info, 0, sizeof(info));
		memcpy(info.uuid, details[0].uuid, sizeof(info.uuid));
		any_time_range(&info.time_range);

		err = ioctl(fd, SSDFS_IOC_REMOVE_SNAPSHOT, &info);
		CHECK(err == 0, "remove snapshot: rc %d, errno %d",
		      err, err ? errno : 0);
		if (err)
			break;
	}

	CHECK(n == 0, "rmeach: final count %ld", n);
	free(details);
}

static void cmd_rmrange(int fd)
{
	struct ssdfs_snapshot_details *details = NULL;
	struct ssdfs_snapshot_info info;
	long n;
	int err;

	memset(&info, 0, sizeof(info));
	any_time_range(&info.time_range);

	err = ioctl(fd, SSDFS_IOC_REMOVE_RANGE, &info);
	CHECK(err == 0, "REMOVE_RANGE: rc %d, errno %d",
	      err, err ? errno : 0);
	syncfs(fd);

	n = list_snapshots(fd, &details);
	CHECK(n == 0, "after REMOVE_RANGE count %ld", n);
	free(details);
}

/*
 * Check truncated output: the buffer keeps only one item,
 * the kernel returns the oldest snapshot and the size of the full list.
 */
static void cmd_truncate(int fd)
{
	struct ssdfs_snapshot_details *details = NULL;
	struct ssdfs_snapshot_details one;
	struct ssdfs_snapshot_rule_details rule;
	struct ssdfs_snapshot_info info;
	size_t item_size = sizeof(struct ssdfs_snapshot_details);
	long n;
	int err;

	n = list_snapshots(fd, &details);
	if (n < 2) {
		CHECK(0, "truncate: needs at least 2 snapshots (found %ld)", n);
		free(details);
		return;
	}

	/* buffer for one item */
	memset(&one, 0, sizeof(one));
	memset(&info, 0, sizeof(info));
	any_time_range(&info.time_range);
	info.buf = (__u64)(uintptr_t)&one;
	info.buf_size = sizeof(one);
	err = ioctl(fd, SSDFS_IOC_LIST_SNAPSHOTS, &info);
	CHECK(err == 0, "truncated fetch: rc %d, errno %d",
	      err, err ? errno : 0);
	CHECK(!err && info.buf_size == (__u64)n * item_size,
	      "truncated fetch returns full size %llu (expected %llu)",
	      (unsigned long long)info.buf_size,
	      (unsigned long long)(n * item_size));
	CHECK(!err && one.create_time == details[0].create_time &&
	      !memcmp(one.uuid, details[0].uuid, sizeof(one.uuid)),
	      "truncated fetch returns the oldest snapshot");

	/* buffer cannot keep even one item */
	memset(&info, 0, sizeof(info));
	any_time_range(&info.time_range);
	info.buf = (__u64)(uintptr_t)&one;
	info.buf_size = sizeof(one) - 1;
	err = ioctl(fd, SSDFS_IOC_LIST_SNAPSHOTS, &info);
	CHECK(err && errno == E2BIG,
	      "too small buffer: rc %d, errno %d (expected E2BIG)",
	      err, err ? errno : 0);

	/* rules: buffer for one item returns full size */
	memset(&rule, 0, sizeof(rule));
	memset(&info, 0, sizeof(info));
	any_time_range(&info.time_range);
	info.buf = (__u64)(uintptr_t)&rule;
	info.buf_size = sizeof(rule);
	err = ioctl(fd, SSDFS_IOC_LIST_SNAPSHOT_RULES, &info);
	if (err && errno == ENODATA) {
		printf("INFO: no snapshot rules\n");
	} else {
		CHECK(err == 0 && info.buf_size >= sizeof(rule) &&
		      info.buf_size % sizeof(rule) == 0,
		      "rules fetch: rc %d, errno %d, full size %llu",
		      err, err ? errno : 0,
		      (unsigned long long)info.buf_size);
	}

	free(details);
}

static void cmd_rule(int fd, long threshold, long expiration)
{
	if (threshold < 0) {
		CHECK(0, "rule: threshold is not defined");
		return;
	}

	create_snapshot_rule(fd, "rule", TEST_PERIODIC_SNAPSHOT,
			     (__u32)threshold,
			     expiration > 0 ? (int)expiration :
					      TEST_NEVER_EXPIRED);
}

/* see SSDFS_SNAPSHOT_RULE_UUID_PREFIX_LEN */
#define TEST_RULE_UUID_PREFIX_LEN	(8)

/*
 * Check the rolling window of the only rule: the rule's snapshots
 * (UUID starts from the rule's UUID prefix) are the newest ones and
 * their number is @expected. Prints UUID of the oldest rule's snapshot.
 */
static void cmd_rulewindow(int fd, long expected)
{
	struct ssdfs_snapshot_rule_details *rules = NULL;
	struct ssdfs_snapshot_details *details = NULL;
	char uuid_str[37];
	long n, i, linked = 0, first = -1;

	n = list_rules(fd, &rules);
	CHECK(n == 1, "rulewindow: rules count %ld (expected 1)", n);
	if (n != 1) {
		free(rules);
		return;
	}

	n = list_snapshots(fd, &details);
	for (i = 0; i < n; i++) {
		if (memcmp(details[i].uuid, rules[0].uuid,
			   TEST_RULE_UUID_PREFIX_LEN) != 0)
			continue;
		if (first < 0)
			first = i;
		linked++;
	}

	if (first >= 0) {
		uuid_unparse(details[first].uuid, uuid_str);
		printf("INFO: oldest rule's snapshot uuid %s\n", uuid_str);
	}

	CHECK(linked == expected,
	      "rulewindow: rule's snapshots %ld (expected %ld), total %ld",
	      linked, expected, n);
	CHECK(first < 0 || n - first == linked,
	      "rulewindow: rule's snapshots are the newest ones");

	free(details);
	free(rules);
}

/* check the only rule: threshold, min number of snapshots, expiration */
static void cmd_rulecheck(int fd, long threshold, long min_number,
			  long expiration)
{
	struct ssdfs_snapshot_rule_details *rules = NULL;
	long n;

	n = list_rules(fd, &rules);
	CHECK(n == 1, "rulecheck: rules count %ld (expected 1)", n);
	if (n != 1) {
		free(rules);
		return;
	}

	CHECK(rules[0].type == TEST_PERIODIC_SNAPSHOT &&
	      rules[0].frequency == TEST_SYNCFS_FREQUENCY,
	      "rulecheck: type %u, frequency %u",
	      rules[0].type, rules[0].frequency);
	if (threshold >= 0) {
		CHECK(rules[0].snapshots_threshold == (__u32)threshold,
		      "rulecheck: threshold %u (expected %ld)",
		      rules[0].snapshots_threshold, threshold);
	}
	if (min_number >= 0) {
		CHECK(rules[0].snapshots_number >= (__u32)min_number,
		      "rulecheck: snapshots number %u (expected >= %ld)",
		      rules[0].snapshots_number, min_number);
	}
	if (expiration >= 0) {
		CHECK(rules[0].expiration == (__u32)expiration,
		      "rulecheck: expiration %u (expected %ld)",
		      rules[0].expiration, expiration);
	}

	free(rules);
}

/* change expiration of the first rule, threshold is undefined */
static void cmd_modrule(int fd)
{
	struct ssdfs_snapshot_rule_details *rules = NULL;
	struct ssdfs_snapshot_info info;
	long n;
	int err;

	n = list_rules(fd, &rules);
	if (n <= 0) {
		CHECK(0, "modrule: no rules");
		free(rules);
		return;
	}

	memset(&info, 0, sizeof(info));
	memcpy(info.uuid, rules[0].uuid, sizeof(info.uuid));
	info.mode = rules[0].mode;
	info.type = rules[0].type;
	info.expiration = TEST_EXPIRATION_IN_WEEK;
	info.frequency = rules[0].frequency;
	info.snapshots_threshold = TEST_UNDEFINED_THRESHOLD;
	any_time_range(&info.time_range);

	err = ioctl(fd, SSDFS_IOC_MODIFY_SNAPSHOT, &info);
	CHECK(err == 0, "modrule: rc %d, errno %d", err, err ? errno : 0);

	free(rules);
}

/* remove the first rule by UUID: the snapshots have to be kept */
static void cmd_rmrule(int fd)
{
	struct ssdfs_snapshot_rule_details *rules = NULL;
	struct ssdfs_snapshot_details *details = NULL;
	struct ssdfs_snapshot_info info;
	long n, before, after;
	int err;

	n = list_rules(fd, &rules);
	if (n <= 0) {
		CHECK(0, "rmrule: no rules");
		free(rules);
		return;
	}

	before = list_snapshots(fd, &details);
	free(details);
	details = NULL;

	memset(&info, 0, sizeof(info));
	memcpy(info.uuid, rules[0].uuid, sizeof(info.uuid));
	any_time_range(&info.time_range);

	err = ioctl(fd, SSDFS_IOC_REMOVE_SNAPSHOT, &info);
	CHECK(err == 0, "rmrule: rc %d, errno %d", err, err ? errno : 0);
	free(rules);
	rules = NULL;

	n = list_rules(fd, &rules);
	CHECK(n == 0, "rmrule: rules count %ld (expected 0)", n);
	free(rules);

	after = list_snapshots(fd, &details);
	CHECK(after == before,
	      "rmrule: snapshots are kept (%ld -> %ld)", before, after);
	free(details);
}

static void usage(void)
{
	fprintf(stderr,
		"Usage: ssdfs-snapshot-test <mount point> "
		"create|list|rules|modify|remove|rmeach|rmrange|truncate "
		"[expected count]\n"
		"       ssdfs-snapshot-test <mount point> rule <threshold> "
		"[expiration]\n"
		"       ssdfs-snapshot-test <mount point> rulewindow <expected>\n"
		"       ssdfs-snapshot-test <mount point> rulecheck "
		"<threshold> <min number> [expiration]\n"
		"       ssdfs-snapshot-test <mount point> modrule|rmrule\n");
}

int main(int argc, char **argv)
{
	const char *cmd;
	long expected;
	int fd;

	if (argc < 3) {
		usage();
		return 2;
	}

	cmd = argv[2];
	expected = argc > 3 ? atol(argv[3]) : -1;

	fd = open(argv[1], O_RDONLY | O_DIRECTORY);
	if (fd < 0) {
		perror("open");
		return 2;
	}

	if (!strcmp(cmd, "create")) {
		create_snapshot(fd, "one-time-1", TEST_ONE_TIME_SNAPSHOT);
		create_snapshot(fd, "one-time-2", TEST_ONE_TIME_SNAPSHOT);
		create_snapshot(fd, "periodic", TEST_PERIODIC_SNAPSHOT);
	} else if (!strcmp(cmd, "list")) {
		cmd_list(fd, expected);
	} else if (!strcmp(cmd, "rules")) {
		cmd_rules(fd, expected);
	} else if (!strcmp(cmd, "modify")) {
		cmd_modify_remove(fd, 0);
	} else if (!strcmp(cmd, "remove")) {
		cmd_modify_remove(fd, 1);
	} else if (!strcmp(cmd, "rmeach")) {
		cmd_rmeach(fd);
	} else if (!strcmp(cmd, "rmrange")) {
		cmd_rmrange(fd);
	} else if (!strcmp(cmd, "truncate")) {
		cmd_truncate(fd);
	} else if (!strcmp(cmd, "rule")) {
		cmd_rule(fd, expected, argc > 4 ? atol(argv[4]) : -1);
	} else if (!strcmp(cmd, "rulewindow")) {
		cmd_rulewindow(fd, expected);
	} else if (!strcmp(cmd, "rulecheck")) {
		cmd_rulecheck(fd, expected,
			      argc > 4 ? atol(argv[4]) : -1,
			      argc > 5 ? atol(argv[5]) : -1);
	} else if (!strcmp(cmd, "modrule")) {
		cmd_modrule(fd);
	} else if (!strcmp(cmd, "rmrule")) {
		cmd_rmrule(fd);
	} else {
		usage();
		close(fd);
		return 2;
	}

	close(fd);
	printf("SNAPSHOT-TEST %s: fails=%d\n", cmd, fails);
	return fails ? 1 : 0;
}

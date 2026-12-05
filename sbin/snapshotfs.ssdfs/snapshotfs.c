/*
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 *
 * ssdfs-utils -- SSDFS file system utilities.
 *
 * sbin/snapshotfs.c - implementation of snapshot management utility.
 *
 * Copyright (c) 2014-2019 HGST, a Western Digital Company.
 *              http://www.hgst.com/
 * Copyright (c) 2014-2026 Viacheslav Dubeyko <slava@dubeyko.com>
 *              http://www.ssdfs.org/
 *
 * (C) Copyright 2014-2019, HGST, Inc., All rights reserved.
 *
 * Created by HGST, San Jose Research Center, Storage Architecture Group
 * Authors: Viacheslav Dubeyko <slava@dubeyko.com>
 *
 * Acknowledgement: Cyril Guyot
 *                  Zvonimir Bandic
 */

#define _LARGEFILE64_SOURCE
#define __USE_FILE_OFFSET64
#define _GNU_SOURCE
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <linux/fs.h>
#include <getopt.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <paths.h>
#include <blkid/blkid.h>
#include <uuid/uuid.h>
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#include <time.h>

#include "snapshotfs.h"

/*
 * ssdfs_snapshotfs_fetch() - get snapshots (or rules) details
 * @fd: file descriptor
 * @cmd: ioctl command
 * @info: prepared request [in|out]
 * @item_size: size of one item in the output buffer
 * @items: pointer on the allocated buffer [out]
 * @count: number of extracted items [out]
 * @total: number of items in the full list [out]
 *
 * This function asks the kernel about the required buffer size
 * (@info->buf is zero), allocates the buffer and extracts the items.
 * The kernel fills the buffer by as many items as it can keep and
 * returns the size of the full list. So, @count is less than @total
 * if new items have been created after the size query.
 * The caller has to free the @items buffer.
 *
 * RETURN:
 * [success] - 0 (@count can be zero if there is nothing to show).
 * [failure] - -1 with errno set.
 */
static
int ssdfs_snapshotfs_fetch(int fd, unsigned long cmd,
			   struct ssdfs_snapshot_info *info,
			   size_t item_size, void **items,
			   size_t *count, size_t *total)
{
	__u64 buf_size;
	void *buf;
	int err;

	*items = NULL;
	*count = 0;
	*total = 0;

	/* size query */
	info->buf = 0;
	info->buf_size = 0;

	err = ioctl(fd, cmd, info);
	if (err && errno == ENODATA)
		return 0;
	else if (err)
		return -1;

	buf_size = info->buf_size;
	if (buf_size == 0)
		return 0;

	if (buf_size % item_size) {
		errno = EPROTO;
		return -1;
	}

	buf = calloc(1, buf_size);
	if (!buf) {
		errno = ENOMEM;
		return -1;
	}

	info->buf = (__u64)(uintptr_t)buf;
	info->buf_size = buf_size;

	err = ioctl(fd, cmd, info);
	info->buf = 0;

	if (err && errno == ENODATA) {
		/* everything has been deleted after size query */
		free(buf);
		return 0;
	} else if (err) {
		free(buf);
		return -1;
	}

	/* the kernel returns the size of the full list */
	*total = info->buf_size / item_size;
	*count = (info->buf_size < buf_size ? info->buf_size : buf_size) /
								item_size;
	*items = buf;
	return 0;
}

static
const char *ssdfs_snapshot_mode_str(__u32 mode)
{
	switch (mode) {
	case SSDFS_READ_ONLY_SNAPSHOT:
		return SSDFS_READ_ONLY_MODE_STR;
	case SSDFS_READ_WRITE_SNAPSHOT:
		return SSDFS_READ_WRITE_MODE_STR;
	default:
		return "UNKNOWN";
	}
}

static
const char *ssdfs_snapshot_expiration_str(__u32 expiration)
{
	switch (expiration) {
	case SSDFS_EXPIRATION_IN_WEEK:
		return SSDFS_WEEK_EXPIRATION_POINT_STR;
	case SSDFS_EXPIRATION_IN_MONTH:
		return SSDFS_MONTH_EXPIRATION_POINT_STR;
	case SSDFS_EXPIRATION_IN_YEAR:
		return SSDFS_YEAR_EXPIRATION_POINT_STR;
	case SSDFS_NEVER_EXPIRED:
		return SSDFS_NEVER_EXPIRED_STR;
	default:
		return "UNKNOWN";
	}
}

static
void ssdfs_snapshot_time_str(__u64 create_time, char *buf, size_t size)
{
	time_t secs = (time_t)(create_time / 1000000000ULL);
	unsigned long nsecs = (unsigned long)(create_time % 1000000000ULL);
	struct tm tm;
	size_t len;

	if (!localtime_r(&secs, &tm)) {
		snprintf(buf, size, "%llu", (unsigned long long)create_time);
		return;
	}

	len = strftime(buf, size, "%Y-%m-%d %H:%M:%S", &tm);
	if (len == 0) {
		snprintf(buf, size, "%llu", (unsigned long long)create_time);
		return;
	}

	snprintf(buf + len, size - len, ".%09lu", nsecs);
}

static
void ssdfs_show_snapshots_header(void)
{
	SSDFS_INFO("%-29s %-36s %-10s %-6s %12s %10s\n",
		   "CREATE TIME", "UUID", "MODE", "EXPIRE", "CNO", "INO");
}

static
void ssdfs_show_snapshot(struct ssdfs_snapshot_details *details)
{
	char time_buf[64];
	char uuid_buf[UUID_STR_LEN];

	ssdfs_snapshot_time_str(details->create_time,
				time_buf, sizeof(time_buf));
	uuid_unparse(details->uuid, uuid_buf);

	SSDFS_INFO("%-29s %-36s %-10s %-6s %12llu %10llu\n",
		   time_buf, uuid_buf,
		   ssdfs_snapshot_mode_str(details->mode),
		   ssdfs_snapshot_expiration_str(details->expiration),
		   (unsigned long long)details->cno,
		   (unsigned long long)details->ino);
}

static
void ssdfs_show_snapshot_details(struct ssdfs_snapshot_details *details)
{
	char time_buf[64];
	char uuid_buf[UUID_STR_LEN];

	ssdfs_snapshot_time_str(details->create_time,
				time_buf, sizeof(time_buf));
	uuid_unparse(details->uuid, uuid_buf);

	SSDFS_INFO("UUID:        %s\n", uuid_buf);
	SSDFS_INFO("create time: %s (%llu ns)\n", time_buf,
		   (unsigned long long)details->create_time);
	SSDFS_INFO("checkpoint:  %llu\n",
		   (unsigned long long)details->cno);
	SSDFS_INFO("mode:        %s\n",
		   ssdfs_snapshot_mode_str(details->mode));
	SSDFS_INFO("expiration:  %s\n",
		   ssdfs_snapshot_expiration_str(details->expiration));
	SSDFS_INFO("root inode:  %llu\n",
		   (unsigned long long)details->ino);
}

static
int ssdfs_list_snapshots(int fd, struct ssdfs_snapshot_options *options,
			 struct ssdfs_snapshot_info *info)
{
	struct ssdfs_snapshot_details *details = NULL;
	size_t count = 0;
	size_t total = 0;
	size_t i;
	u32 shown = 0;
	int err;

	err = ssdfs_snapshotfs_fetch(fd, SSDFS_IOC_LIST_SNAPSHOTS, info,
				     sizeof(*details), (void **)&details,
				     &count, &total);
	if (err)
		return -1;

	SSDFS_DBG(options->show_debug,
		  "extracted %zu of %zu snapshot(s)\n", count, total);

	for (i = 0; i < count; i++) {
		if (shown >= options->list.max_number)
			break;

		if (options->list.mode != SSDFS_UNKNOWN_SNAPSHOT_MODE &&
		    options->list.mode != (int)details[i].mode)
			continue;

		if (shown == 0)
			ssdfs_show_snapshots_header();

		ssdfs_show_snapshot(&details[i]);
		shown++;
	}

	if (shown == 0)
		SSDFS_INFO("no snapshots\n");

	if (count < total) {
		SSDFS_WARN("the list is not full: %zu of %zu snapshots "
			   "have been extracted (new snapshots have been "
			   "created during the request)\n",
			   count, total);
	}

	free(details);
	return 0;
}

static
int ssdfs_show_details(int fd, struct ssdfs_snapshot_options *options,
		       struct ssdfs_snapshot_info *info)
{
	struct ssdfs_snapshot_details *details = NULL;
	size_t count = 0;
	size_t total = 0;
	size_t i;
	u32 shown = 0;
	int err;

	if (options->show_details.name && !options->show_details.id) {
		SSDFS_WARN("snapshot names are not stored: "
			   "please, use id=<UUID> to select the snapshot\n");
	}

	err = ssdfs_snapshotfs_fetch(fd, SSDFS_IOC_SHOW_DETAILS, info,
				     sizeof(*details), (void **)&details,
				     &count, &total);
	if (err)
		return -1;

	for (i = 0; i < count; i++) {
		if (options->show_details.id &&
		    memcmp(details[i].uuid, options->show_details.id,
			   SSDFS_UUID_SIZE) != 0)
			continue;

		if (shown > 0)
			SSDFS_INFO("\n");

		ssdfs_show_snapshot_details(&details[i]);
		shown++;
	}

	free(details);

	if (shown == 0) {
		errno = ENOENT;
		return -1;
	}

	return 0;
}

static
void ssdfs_set_default_create_options(struct ssdfs_snapshot_options *options)
{
	options->create.name = NULL;
	options->create.mode = SSDFS_READ_ONLY_SNAPSHOT;
	options->create.type = SSDFS_ONE_TIME_SNAPSHOT;
	options->create.expiration = SSDFS_NEVER_EXPIRED;
	options->create.frequency = SSDFS_UNKNOWN_FREQUENCY;
	options->create.snapshots_threshold = SSDFS_INFINITE_SNAPSHOTS_NUMBER;
}

static
void ssdfs_prepare_create_snapshot_info(struct ssdfs_snapshot_options *options,
					struct ssdfs_snapshot_info *info)
{
	if (options->create.name)
		memcpy(info->name, options->create.name, SSDFS_MAX_NAME_LEN);

	/* set uuid using libuuid */
	uuid_generate(info->uuid);

	info->mode = options->create.mode;
	info->type = options->create.type;
	info->expiration = options->create.expiration;
	info->frequency = options->create.frequency;
	info->snapshots_threshold = options->create.snapshots_threshold;
}

static
void ssdfs_set_default_list_options(struct ssdfs_snapshot_options *options)
{
	options->list.time_range.minute = SSDFS_ANY_MINUTE;
	options->list.time_range.hour = SSDFS_ANY_HOUR;
	options->list.time_range.day = SSDFS_ANY_DAY;
	options->list.time_range.month = SSDFS_ANY_MONTH;
	options->list.time_range.year = SSDFS_ANY_YEAR;
	options->list.mode = SSDFS_UNKNOWN_SNAPSHOT_MODE;
	options->list.type = SSDFS_UNKNOWN_SNAPSHOT_TYPE;
	options->list.max_number = SSDFS_INFINITE_SNAPSHOTS_NUMBER;
}

static
void ssdfs_prepare_list_snapshot_info(struct ssdfs_snapshot_options *options,
					struct ssdfs_snapshot_info *info)
{
	memcpy(&info->time_range, &options->list.time_range,
		sizeof(struct ssdfs_time_range));
	info->mode = options->list.mode;
	info->type = options->list.type;
}

static
void ssdfs_set_default_modify_options(struct ssdfs_snapshot_options *options)
{
	options->modify.time_range.minute = SSDFS_ANY_MINUTE;
	options->modify.time_range.hour = SSDFS_ANY_HOUR;
	options->modify.time_range.day = SSDFS_ANY_DAY;
	options->modify.time_range.month = SSDFS_ANY_MONTH;
	options->modify.time_range.year = SSDFS_ANY_YEAR;
	options->modify.name = NULL;
	options->modify.id = NULL;
	options->modify.mode = SSDFS_UNKNOWN_SNAPSHOT_MODE;
	options->modify.type = SSDFS_UNKNOWN_SNAPSHOT_TYPE;
	options->modify.expiration = SSDFS_UNKNOWN_EXPIRATION_POINT;
	options->modify.frequency = SSDFS_UNKNOWN_FREQUENCY;
	options->modify.snapshots_threshold = SSDFS_UNDEFINED_SNAPSHOTS_NUMBER;
}

static
void ssdfs_prepare_modify_snapshot_info(struct ssdfs_snapshot_options *options,
					struct ssdfs_snapshot_info *info)
{
	memcpy(&info->time_range, &options->modify.time_range,
		sizeof(struct ssdfs_time_range));

	if (options->modify.name)
		memcpy(info->name, options->modify.name, SSDFS_MAX_NAME_LEN);

	if (options->modify.id)
		memcpy(info->uuid, options->modify.id, SSDFS_UUID_SIZE);

	info->mode = options->modify.mode;
	info->type = options->modify.type;
	info->expiration = options->modify.expiration;
	info->frequency = options->modify.frequency;
	info->snapshots_threshold = options->modify.snapshots_threshold;
}

static
void ssdfs_set_default_remove_options(struct ssdfs_snapshot_options *options)
{
	options->remove.name = NULL;
	options->remove.id = NULL;
}

static
void ssdfs_prepare_remove_snapshot_info(struct ssdfs_snapshot_options *options,
					struct ssdfs_snapshot_info *info)
{
	/* the snapshot is selected by UUID in any time range */
	info->time_range.minute = SSDFS_ANY_MINUTE;
	info->time_range.hour = SSDFS_ANY_HOUR;
	info->time_range.day = SSDFS_ANY_DAY;
	info->time_range.month = SSDFS_ANY_MONTH;
	info->time_range.year = SSDFS_ANY_YEAR;

	if (options->remove.name)
		memcpy(info->name, options->remove.name, SSDFS_MAX_NAME_LEN);

	if (options->remove.id)
		memcpy(info->uuid, options->remove.id, SSDFS_UUID_SIZE);
}

static void
ssdfs_set_default_remove_range_options(struct ssdfs_snapshot_options *options)
{
	options->remove_range.time_range.minute = SSDFS_ANY_MINUTE;
	options->remove_range.time_range.hour = SSDFS_ANY_HOUR;
	options->remove_range.time_range.day = SSDFS_ANY_DAY;
	options->remove_range.time_range.month = SSDFS_ANY_MONTH;
	options->remove_range.time_range.year = SSDFS_ANY_YEAR;
}

static void
ssdfs_prepare_remove_range_snapshot_info(struct ssdfs_snapshot_options *options,
					 struct ssdfs_snapshot_info *info)
{
	memcpy(&info->time_range, &options->remove_range.time_range,
		sizeof(struct ssdfs_time_range));
}

static void
ssdfs_set_default_show_details_options(struct ssdfs_snapshot_options *options)
{
	options->show_details.name = NULL;
	options->show_details.id = NULL;
}

static void
ssdfs_prepare_show_details_snapshot_info(struct ssdfs_snapshot_options *options,
					 struct ssdfs_snapshot_info *info)
{
	info->time_range.minute = SSDFS_ANY_MINUTE;
	info->time_range.hour = SSDFS_ANY_HOUR;
	info->time_range.day = SSDFS_ANY_DAY;
	info->time_range.month = SSDFS_ANY_MONTH;
	info->time_range.year = SSDFS_ANY_YEAR;

	if (options->show_details.name) {
		memcpy(info->name, options->show_details.name,
			SSDFS_MAX_NAME_LEN);
	}

	if (options->show_details.id)
		memcpy(info->uuid, options->show_details.id, SSDFS_UUID_SIZE);
}

int main(int argc, char *argv[])
{
	int fd;
	struct ssdfs_snapshot_options options;
	struct ssdfs_snapshot_info info;
	int err = 0;

	ssdfs_set_default_create_options(&options);
	ssdfs_set_default_list_options(&options);
	ssdfs_set_default_modify_options(&options);
	ssdfs_set_default_remove_options(&options);
	ssdfs_set_default_remove_range_options(&options);
	ssdfs_set_default_show_details_options(&options);

	parse_options(argc, argv, &options);

	SSDFS_DBG(options.show_debug,
		  "options have been parsed\n");

	memset(&info, 0, sizeof(info));

	SSDFS_DBG(options.show_debug,
		  "try to open file/folder\n");

	fd = open(argv[optind], O_DIRECTORY);
	if (fd == -1) {
		fd = open(argv[optind], O_RDWR | O_LARGEFILE);
		if (fd == -1) {
			SSDFS_ERR("unable to open %s: %s\n",
				  argv[optind], strerror(errno));
			exit(EXIT_FAILURE);
		}
	}

	SSDFS_DBG(options.show_debug,
		  "execute operation\n");

	switch (options.operation) {
	case SSDFS_CREATE_SNAPSHOT:
		ssdfs_prepare_create_snapshot_info(&options, &info);

		err = ioctl(fd, SSDFS_IOC_CREATE_SNAPSHOT, &info);
		if (err) {
			SSDFS_ERR("ioctl failed for %s: %s\n",
				  argv[optind], strerror(errno));
			goto snapshotfs_failed;
		}

		err = syncfs(fd);
		if (err) {
			SSDFS_ERR("syncfs failed for %s: %s\n",
				  argv[optind], strerror(errno));
			goto snapshotfs_failed;
		}
		break;

	case SSDFS_LIST_SNAPSHOTS:
		ssdfs_prepare_list_snapshot_info(&options, &info);

		err = ssdfs_list_snapshots(fd, &options, &info);
		if (err) {
			SSDFS_ERR("ioctl failed for %s: %s\n",
				  argv[optind], strerror(errno));
			goto snapshotfs_failed;
		}
		break;

	case SSDFS_MODIFY_SNAPSHOT:
		ssdfs_prepare_modify_snapshot_info(&options, &info);

		err = ioctl(fd, SSDFS_IOC_MODIFY_SNAPSHOT, &info);
		if (err) {
			SSDFS_ERR("ioctl failed for %s: %s\n",
				  argv[optind], strerror(errno));
			goto snapshotfs_failed;
		}
		break;

	case SSDFS_REMOVE_SNAPSHOT:
		ssdfs_prepare_remove_snapshot_info(&options, &info);

		err = ioctl(fd, SSDFS_IOC_REMOVE_SNAPSHOT, &info);
		if (err) {
			SSDFS_ERR("ioctl failed for %s: %s\n",
				  argv[optind], strerror(errno));
			goto snapshotfs_failed;
		}
		break;

	case SSDFS_REMOVE_RANGE:
		ssdfs_prepare_remove_range_snapshot_info(&options, &info);

		err = ioctl(fd, SSDFS_IOC_REMOVE_RANGE, &info);
		if (err) {
			SSDFS_ERR("ioctl failed for %s: %s\n",
				  argv[optind], strerror(errno));
			goto snapshotfs_failed;
		}
		break;

	case SSDFS_SHOW_SNAPSHOT_DETAILS:
		ssdfs_prepare_show_details_snapshot_info(&options, &info);

		err = ssdfs_show_details(fd, &options, &info);
		if (err) {
			SSDFS_ERR("ioctl failed for %s: %s\n",
				  argv[optind], strerror(errno));
			goto snapshotfs_failed;
		}
		break;

	default:
		err = -ERANGE;
		SSDFS_ERR("unknown operation %#x\n",
			  options.operation);
		goto snapshotfs_failed;
	}

	SSDFS_DBG(options.show_debug,
		  "operation has been executed\n");

snapshotfs_failed:
	close(fd);
	exit(err ? EXIT_FAILURE : EXIT_SUCCESS);
}

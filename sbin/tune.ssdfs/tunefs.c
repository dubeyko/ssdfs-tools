/*
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 *
 * ssdfs-utils -- SSDFS file system utilities.
 *
 * sbin/tunefs.c - implementation of tunefs.ssdfs (volume tuning) utility.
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
#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>
#include <libgen.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>

#include "ssdfs_tools.h"
#include "tunefs.h"

static
void ssdfs_tunefs_show_current_configuration(struct ssdfs_tunefs_options *options)
{
	struct ssdfs_tunefs_metadata_options *metadata;

	metadata = &options->old_config.metadata_options;

	SSDFS_TUNEFS_SHOW("CURRENT VOLUME CONFIGURATION:\n");

	SSDFS_TUNEFS_SHOW("UUID: %s\n",
			  uuid_string(options->old_config.fs_uuid));
	SSDFS_TUNEFS_SHOW("LABEL: %s\n", options->old_config.fs_label);

	SSDFS_TUNEFS_SHOW("\n");

	SSDFS_TUNEFS_SHOW("SEGMENT NUMBER: %llu\n", options->old_config.nsegs);
	SSDFS_TUNEFS_SHOW("PAGE (LOGICAL BLOCK) SIZE: %u\n",
			  options->old_config.pagesize);
	SSDFS_TUNEFS_SHOW("ERASE BLOCK SIZE: %u\n",
			  options->old_config.erasesize);
	SSDFS_TUNEFS_SHOW("SEGMENT SIZE: %u\n",
			  options->old_config.segsize);
	SSDFS_TUNEFS_SHOW("ERASE BLOCKS PER SEGMENT: %u\n",
			  options->old_config.pebs_per_seg);
	SSDFS_TUNEFS_SHOW("LOGICAL BLOCKS (PAGES) PER ERASE BLOCK: %u\n",
			  options->old_config.pages_per_peb);
	SSDFS_TUNEFS_SHOW("LOGICAL BLOCKS (PAGES) PER SEGMENT: %u\n",
			  options->old_config.pages_per_seg);
	SSDFS_TUNEFS_SHOW("VOLUME CREATION_TIME: %s\n",
		   ssdfs_nanoseconds_to_time(options->old_config.fs_ctime));
	SSDFS_TUNEFS_SHOW("RAW INODE SIZE: %u\n",
			  options->old_config.raw_inode_size);
	SSDFS_TUNEFS_SHOW("CREATE THREADS PER SEGMENT: %u\n",
			  options->old_config.create_threads_per_seg);
	SSDFS_TUNEFS_SHOW("MIGRATION THRESHOLD: %u\n",
			  options->old_config.migration_threshold);

	SSDFS_TUNEFS_SHOW("\n");

	metadata = &options->old_config.metadata_options;

	if (metadata->blk_bmap.flags & SSDFS_BLK_BMAP_CREATE_COPY) {
		SSDFS_TUNEFS_SHOW("BLOCK BITMAP: HAS_BACKUP_COPY\n");
	}

	switch (metadata->blk_bmap.compression) {
	case SSDFS_BLK_BMAP_NOCOMPR_TYPE:
		SSDFS_TUNEFS_SHOW("BLOCK BITMAP: UNCOMPRESSED BLOB\n");
		break;

	case SSDFS_BLK_BMAP_ZLIB_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("BLOCK BITMAP: ZLIB COMPRESSION\n");
		break;

	case SSDFS_BLK_BMAP_LZO_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("BLOCK BITMAP: LZO COMPRESSION\n");
		break;

	case SSDFS_BLK_BMAP_LZ4_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("BLOCK BITMAP: LZ4 COMPRESSION\n");
		break;

	case SSDFS_BLK_BMAP_ZSTD_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("BLOCK BITMAP: ZSTD COMPRESSION\n");
		break;

	default:
		SSDFS_TUNEFS_SHOW("BLOCK BITMAP: UNRECOGNIZED COMPRESSION\n");
		break;
	}

	if (metadata->blk2off_tbl.flags & SSDFS_BLK2OFF_TBL_CREATE_COPY) {
		SSDFS_TUNEFS_SHOW("OFFSET TRANSLATION TABLE: HAS_BACKUP_COPY\n");
	}

	switch (metadata->blk2off_tbl.compression) {
	case SSDFS_BLK2OFF_TBL_NOCOMPR_TYPE:
		SSDFS_TUNEFS_SHOW("OFFSET TRANSLATION TABLE: UNCOMPRESSED BLOB\n");
		break;

	case SSDFS_BLK2OFF_TBL_ZLIB_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("OFFSET TRANSLATION TABLE: ZLIB COMPRESSION\n");
		break;

	case SSDFS_BLK2OFF_TBL_LZO_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("OFFSET TRANSLATION TABLE: LZO COMPRESSION\n");
		break;

	case SSDFS_BLK2OFF_TBL_LZ4_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("OFFSET TRANSLATION TABLE: LZ4 COMPRESSION\n");
		break;

	case SSDFS_BLK2OFF_TBL_ZSTD_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("OFFSET TRANSLATION TABLE: ZSTD COMPRESSION\n");
		break;

	default:
		SSDFS_TUNEFS_SHOW("OFFSET TRANSLATION TABLE: UNRECOGNIZED COMPRESSION\n");
		break;
	}

	SSDFS_TUNEFS_SHOW("\n");

	SSDFS_TUNEFS_SHOW("SUPERBLOCK SEGMENT: FULL LOG PAGES: %u\n",
			  options->old_config.sb_seg_log_pages);

	SSDFS_TUNEFS_SHOW("SEGMENT BITMAP: FULL LOG PAGES: %u\n",
			  options->old_config.segbmap_log_pages);

	if (options->old_config.segbmap_flags & SSDFS_SEGBMAP_HAS_COPY) {
		SSDFS_TUNEFS_SHOW("SEGMENT BITMAP: HAS_BACKUP_COPY\n");
	}

	if (options->old_config.segbmap_flags & SSDFS_SEGBMAP_MAKE_ZLIB_COMPR) {
		SSDFS_TUNEFS_SHOW("SEGMENT BITMAP: ZLIB COMPRESSION\n");
	} else if (options->old_config.segbmap_flags &
						SSDFS_SEGBMAP_MAKE_LZO_COMPR) {
		SSDFS_TUNEFS_SHOW("SEGMENT BITMAP: LZO COMPRESSION\n");
	} else if (options->old_config.segbmap_flags &
						SSDFS_SEGBMAP_MAKE_LZ4_COMPR) {
		SSDFS_TUNEFS_SHOW("SEGMENT BITMAP: LZ4 COMPRESSION\n");
	} else if (options->old_config.segbmap_flags &
						SSDFS_SEGBMAP_MAKE_ZSTD_COMPR) {
		SSDFS_TUNEFS_SHOW("SEGMENT BITMAP: ZSTD COMPRESSION\n");
	} else {
		SSDFS_TUNEFS_SHOW("SEGMENT BITMAP: UNCOMPRESSED BLOB\n");
	}

	SSDFS_TUNEFS_SHOW("MAPPING TABLE: FULL LOG PAGES: %u\n",
			  options->old_config.maptbl_log_pages);

	if (options->old_config.maptbl_flags & SSDFS_MAPTBL_HAS_COPY) {
		SSDFS_TUNEFS_SHOW("MAPPING TABLE: HAS_BACKUP_COPY\n");
	}

	if (options->old_config.maptbl_flags & SSDFS_MAPTBL_MAKE_ZLIB_COMPR) {
		SSDFS_TUNEFS_SHOW("MAPPING TABLE: ZLIB COMPRESSION\n");
	} else if (options->old_config.maptbl_flags &
						SSDFS_MAPTBL_MAKE_LZO_COMPR) {
		SSDFS_TUNEFS_SHOW("MAPPING TABLE: LZO COMPRESSION\n");
	} else if (options->old_config.maptbl_flags &
						SSDFS_MAPTBL_MAKE_LZ4_COMPR) {
		SSDFS_TUNEFS_SHOW("MAPPING TABLE: LZ4 COMPRESSION\n");
	} else if (options->old_config.maptbl_flags &
						SSDFS_MAPTBL_MAKE_ZSTD_COMPR) {
		SSDFS_TUNEFS_SHOW("MAPPING TABLE: ZSTD COMPRESSION\n");
	} else {
		SSDFS_TUNEFS_SHOW("MAPPING TABLE: UNCOMPRESSED BLOB\n");
	}

	SSDFS_TUNEFS_SHOW("BTREE: LEAF NODE: FULL LOG PAGES: %u\n",
			  options->old_config.lnodes_seg_log_pages);
	SSDFS_TUNEFS_SHOW("BTREE: HYBRID NODE: FULL LOG PAGES: %u\n",
			  options->old_config.hnodes_seg_log_pages);
	SSDFS_TUNEFS_SHOW("BTREE: INDEX NODE: FULL LOG PAGES: %u\n",
			  options->old_config.inodes_seg_log_pages);

	SSDFS_TUNEFS_SHOW("\n");

	SSDFS_TUNEFS_SHOW("USER DATA: FULL LOG PAGES: %u\n",
			  options->old_config.user_data_log_pages);

	switch (metadata->user_data.compression) {
	case SSDFS_USER_DATA_NOCOMPR_TYPE:
		SSDFS_TUNEFS_SHOW("USER DATA: UNCOMPRESSED BLOB\n");
		break;

	case SSDFS_USER_DATA_ZLIB_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("USER DATA: ZLIB COMPRESSION\n");
		break;

	case SSDFS_USER_DATA_LZO_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("USER DATA: LZO COMPRESSION\n");
		break;

	case SSDFS_USER_DATA_LZ4_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("USER DATA: LZ4 COMPRESSION\n");
		break;

	case SSDFS_USER_DATA_ZSTD_COMPR_TYPE:
		SSDFS_TUNEFS_SHOW("USER DATA: ZSTD COMPRESSION\n");
		break;

	default:
		SSDFS_TUNEFS_SHOW("USER DATA: UNRECOGNIZED COMPRESSION\n");
		break;
	}

	SSDFS_TUNEFS_SHOW("USER DATA: MIGRATION THRESHOLD: %u\n",
			  metadata->user_data.migration_threshold);

	if (options->old_config.is_zns_device) {
		SSDFS_TUNEFS_SHOW("ZNS DEVICE: ZONE SIZE: %llu\n",
				  options->old_config.zone_size);
		SSDFS_TUNEFS_SHOW("ZNS DEVICE: ZONE CAPACITY: %llu\n",
				  options->old_config.zone_capacity);
		SSDFS_TUNEFS_SHOW("ZNS DEVICE: MAX OPEN ZONES: %u\n",
				  options->old_config.max_open_zones);
		SSDFS_TUNEFS_SHOW("ZNS DEVICE: LOGICAL BLOCKS PER ZONE: %u\n",
				  options->old_config.leb_pages_capacity);
		SSDFS_TUNEFS_SHOW("ZNS DEVICE: "
				  "LOGICAL BLOCKS AVAILABLE FOR WRITE PER ZONE: %u\n",
				  options->old_config.peb_pages_capacity);
	}
}

static inline
void ssdfs_tunefs_show_backup_copy(struct ssdfs_tunefs_option *option,
				   const char *subsystem)
{
	switch (option->state) {
	case SSDFS_ENABLE_OPTION:
		SSDFS_TUNEFS_SHOW("%s: enable backup copy\n",
				  subsystem);
		break;

	case SSDFS_DISABLE_OPTION:
		SSDFS_TUNEFS_SHOW("%s: disable backup copy\n",
				  subsystem);
		break;

	default:
		/* do nothing */
		break;
	}
}

static inline
void ssdfs_tunefs_show_compression(struct ssdfs_tunefs_option *option,
				   const char *subsystem)
{
	switch (option->state) {
	case SSDFS_ENABLE_OPTION:
		switch (option->value) {
		case SSDFS_UNCOMPRESSED_BLOB:
			SSDFS_TUNEFS_SHOW("%s: enable %s compression\n",
					  subsystem,
					  SSDFS_NONE_COMPRESSION_STRING);
			break;

		case SSDFS_ZLIB_BLOB:
			SSDFS_TUNEFS_SHOW("%s: enable %s compression\n",
					  subsystem,
					  SSDFS_ZLIB_COMPRESSION_STRING);
			break;

		case SSDFS_LZO_BLOB:
			SSDFS_TUNEFS_SHOW("%s: enable %s compression\n",
					  subsystem,
					  SSDFS_LZO_COMPRESSION_STRING);
			break;

		case SSDFS_LZ4_BLOB:
			SSDFS_TUNEFS_SHOW("%s: enable %s compression\n",
					  subsystem,
					  SSDFS_LZ4_COMPRESSION_STRING);
			break;

		case SSDFS_ZSTD_BLOB:
			SSDFS_TUNEFS_SHOW("%s: enable %s compression\n",
					  subsystem,
					  SSDFS_ZSTD_COMPRESSION_STRING);
			break;

		default:
			/* do nothing */
			break;
		}
		break;

	default:
		/* do nothing */
		break;
	}
}

static inline
void ssdfs_tunefs_show_log_pages(struct ssdfs_tunefs_option *option,
				 const char *subsystem)
{
	switch (option->state) {
	case SSDFS_ENABLE_OPTION:
		SSDFS_TUNEFS_SHOW("%s: set log pages %d\n",
				  subsystem,
				  option->value);
		break;

	default:
		/* do nothing */
		break;
	}
}

static inline
void ssdfs_tunefs_show_migration_threshold(struct ssdfs_tunefs_option *option,
					   const char *subsystem)
{
	switch (option->state) {
	case SSDFS_ENABLE_OPTION:
		SSDFS_TUNEFS_SHOW("%s: set migration threshold %d\n",
				  subsystem,
				  option->value);
		break;

	default:
		/* do nothing */
		break;
	}
}

static inline
int is_ssdfs_tunefs_option_requested(struct ssdfs_tunefs_option *option)
{
	return option->state == SSDFS_ENABLE_OPTION ||
		option->state == SSDFS_DISABLE_OPTION;
}

static
int is_ssdfs_tunefs_any_option_requested(struct ssdfs_tunefs_config_request *config)
{
	struct ssdfs_tunefs_option *options[] = {
		&config->blkbmap.has_backup_copy,
		&config->blkbmap.compression,
		&config->blk2off_tbl.has_backup_copy,
		&config->blk2off_tbl.compression,
		&config->segbmap.log_pages,
		&config->segbmap.compression,
		&config->maptbl.log_pages,
		&config->maptbl.compression,
		&config->btree.lnode_log_pages,
		&config->btree.hnode_log_pages,
		&config->btree.inode_log_pages,
		&config->user_data_seg.log_pages,
		&config->user_data_seg.migration_threshold,
		&config->user_data_seg.compression,
	};
	size_t i;

	if (config->label.state == SSDFS_ENABLE_OPTION)
		return SSDFS_TRUE;

	for (i = 0; i < sizeof(options) / sizeof(options[0]); i++) {
		if (is_ssdfs_tunefs_option_requested(options[i]))
			return SSDFS_TRUE;
	}

	return SSDFS_FALSE;
}

static
void ssdfs_tunefs_show_requested_configuration(struct ssdfs_tunefs_options *options)
{
	struct ssdfs_tunefs_config_request *config;
	struct ssdfs_tunefs_volume_label_option *label;
	struct ssdfs_tunefs_blkbmap_options *blkbmap;
	struct ssdfs_tunefs_blk2off_table_options *blk2off_tbl;
	struct ssdfs_tunefs_segbmap_options *segbmap;
	struct ssdfs_tunefs_maptbl_options *maptbl;
	struct ssdfs_tunefs_btree_options *btree;
	struct ssdfs_tunefs_user_data_options *user_data_seg;

	config = &options->new_config;

	SSDFS_TUNEFS_SHOW("REQUESTED VOLUME CONFIGURATION:\n");
	SSDFS_TUNEFS_SHOW("\n");

	/* volume label option */
	label = &config->label;

	if (label->state == SSDFS_ENABLE_OPTION) {
		SSDFS_TUNEFS_SHOW("LABEL: %s\n", label->volume_label);
	}

	/* block bitmap options */
	blkbmap = &config->blkbmap;
	ssdfs_tunefs_show_backup_copy(&blkbmap->has_backup_copy,
				      SSDFS_TUNEFS_BLOCK_BITMAP_STRING);
	ssdfs_tunefs_show_compression(&blkbmap->compression,
				      SSDFS_TUNEFS_BLOCK_BITMAP_STRING);

	/* offsets table options */
	blk2off_tbl = &config->blk2off_tbl;
	ssdfs_tunefs_show_backup_copy(&blk2off_tbl->has_backup_copy,
				      SSDFS_TUNEFS_BLK2OFF_TABLE_STRING);
	ssdfs_tunefs_show_compression(&blk2off_tbl->compression,
				      SSDFS_TUNEFS_BLK2OFF_TABLE_STRING);

	/* segment bitmap options */
	segbmap = &config->segbmap;
	ssdfs_tunefs_show_log_pages(&segbmap->log_pages,
				    SSDFS_TUNEFS_SEGMENT_BITMAP_STRING);
	ssdfs_tunefs_show_compression(&segbmap->compression,
				      SSDFS_TUNEFS_SEGMENT_BITMAP_STRING);

	/* PEB mapping table options */
	maptbl = &config->maptbl;
	ssdfs_tunefs_show_log_pages(&maptbl->log_pages,
				    SSDFS_TUNEFS_MAPPING_TABLE_STRING);
	ssdfs_tunefs_show_compression(&maptbl->compression,
				      SSDFS_TUNEFS_MAPPING_TABLE_STRING);

	/* btree options */
	btree = &config->btree;
	ssdfs_tunefs_show_log_pages(&btree->lnode_log_pages,
				    SSDFS_TUNEFS_BTREE_LNODE_STRING);
	ssdfs_tunefs_show_log_pages(&btree->hnode_log_pages,
				    SSDFS_TUNEFS_BTREE_HNODE_STRING);
	ssdfs_tunefs_show_log_pages(&btree->inode_log_pages,
				    SSDFS_TUNEFS_BTREE_INODE_STRING);

	/* user data options */
	user_data_seg = &config->user_data_seg;
	ssdfs_tunefs_show_log_pages(&user_data_seg->log_pages,
				    SSDFS_TUNEFS_USER_DATA_STRING);
	ssdfs_tunefs_show_migration_threshold(&user_data_seg->migration_threshold,
					      SSDFS_TUNEFS_USER_DATA_STRING);
	ssdfs_tunefs_show_compression(&user_data_seg->compression,
				      SSDFS_TUNEFS_USER_DATA_STRING);
}

static inline
void ssdfs_tunefs_explain_option(struct ssdfs_tunefs_option *option,
				 const char *subsystem,
				 const char *option_name)
{
	switch (option->state) {
	case SSDFS_IGNORE_OPTION:
	case SSDFS_ENABLE_OPTION:
	case SSDFS_DISABLE_OPTION:
		/* option has not been requested or it has been accepted */
		break;

	case SSDFS_DONT_SUPPORT_OPTION:
		SSDFS_TUNEFS_SHOW("%s: requested value %d of %s "
				  "is not supported "
				  "(it can be defined by mkfs.ssdfs only "
				  "or it is not available in the driver).\n",
				  subsystem,
				  option->value,
				  option_name);
		break;

	case SSDFS_USE_RECOMMENDED_VALUE:
		SSDFS_TUNEFS_SHOW("%s: value %d is out of range for %s. "
				  "Please, use recommended value %d.\n",
				  subsystem,
				  option->value,
				  option_name,
				  option->recommended_value);
		break;

	case SSDFS_UNRECOGNIZED_VALUE:
		SSDFS_TUNEFS_SHOW("%s: value %d is not recognized for %s. "
				  "Please, use recommended value %d.\n",
				  subsystem,
				  option->value,
				  option_name,
				  option->recommended_value);
		break;

	case SSDFS_NOT_IMPLEMENTED_OPTION:
		SSDFS_TUNEFS_SHOW("%s: support of %s is not implemented yet.\n",
				  subsystem,
				  option_name);
		break;

	case SSDFS_OPTION_HAS_BEEN_APPLIED:
		/* do nothing */
		break;

	default:
		SSDFS_ERR("unrecognized responce: "
			  "%s: %s: code %#x\n",
			  subsystem, option_name,
			  option->state);
		break;
	}
}

static
void ssdfs_tunefs_explain_configuration_failure(struct ssdfs_tunefs_options *options)
{
	struct ssdfs_tunefs_config_request *config;
	struct ssdfs_tunefs_volume_label_option *label;
	struct ssdfs_tunefs_blkbmap_options *blkbmap;
	struct ssdfs_tunefs_blk2off_table_options *blk2off_tbl;
	struct ssdfs_tunefs_segbmap_options *segbmap;
	struct ssdfs_tunefs_maptbl_options *maptbl;
	struct ssdfs_tunefs_btree_options *btree;
	struct ssdfs_tunefs_user_data_options *user_data_seg;

	config = &options->new_config;

	/* volume label option */
	label = &config->label;
	switch (label->state) {
	case SSDFS_IGNORE_OPTION:
	case SSDFS_ENABLE_OPTION:
		/* option has not been requested or it has been accepted */
		break;

	case SSDFS_DONT_SUPPORT_OPTION:
		SSDFS_TUNEFS_SHOW("%s don't support %s\n",
				  SSDFS_TUNEFS_LABEL_STRING,
				  SSDFS_TUNEFS_VOLUME_LABEL_OPTION_STRING);
		break;

	case SSDFS_NOT_IMPLEMENTED_OPTION:
		SSDFS_TUNEFS_SHOW("%s: support of %s is not implemented yet.\n",
				  SSDFS_TUNEFS_LABEL_STRING,
				  SSDFS_TUNEFS_VOLUME_LABEL_OPTION_STRING);
		break;

	case SSDFS_OPTION_HAS_BEEN_APPLIED:
		/* do nothing */
		break;

	default:
		SSDFS_ERR("unrecognized responce: "
			  "%s: %s: code %#x\n",
			  SSDFS_TUNEFS_LABEL_STRING,
			  SSDFS_TUNEFS_VOLUME_LABEL_OPTION_STRING,
			  label->state);
		break;
	}

	/* block bitmap options */
	blkbmap = &config->blkbmap;
	ssdfs_tunefs_explain_option(&blkbmap->has_backup_copy,
				    SSDFS_TUNEFS_BLOCK_BITMAP_STRING,
				    SSDFS_TUNEFS_HAS_BACKUP_OPTION_STRING);
	ssdfs_tunefs_explain_option(&blkbmap->compression,
				    SSDFS_TUNEFS_BLOCK_BITMAP_STRING,
				    SSDFS_TUNEFS_COMPRESSION_OPTION_STRING);

	/* offsets table options */
	blk2off_tbl = &config->blk2off_tbl;
	ssdfs_tunefs_explain_option(&blk2off_tbl->has_backup_copy,
				    SSDFS_TUNEFS_BLK2OFF_TABLE_STRING,
				    SSDFS_TUNEFS_HAS_BACKUP_OPTION_STRING);
	ssdfs_tunefs_explain_option(&blk2off_tbl->compression,
				    SSDFS_TUNEFS_BLK2OFF_TABLE_STRING,
				    SSDFS_TUNEFS_COMPRESSION_OPTION_STRING);

	/* segment bitmap options */
	segbmap = &config->segbmap;
	ssdfs_tunefs_explain_option(&segbmap->log_pages,
				    SSDFS_TUNEFS_SEGMENT_BITMAP_STRING,
				    SSDFS_TUNEFS_LOG_PAGES_OPTION_STRING);
	ssdfs_tunefs_explain_option(&segbmap->compression,
				    SSDFS_TUNEFS_SEGMENT_BITMAP_STRING,
				    SSDFS_TUNEFS_COMPRESSION_OPTION_STRING);

	/* PEB mapping table options */
	maptbl = &config->maptbl;
	ssdfs_tunefs_explain_option(&maptbl->log_pages,
				    SSDFS_TUNEFS_MAPPING_TABLE_STRING,
				    SSDFS_TUNEFS_LOG_PAGES_OPTION_STRING);
	ssdfs_tunefs_explain_option(&maptbl->compression,
				    SSDFS_TUNEFS_MAPPING_TABLE_STRING,
				    SSDFS_TUNEFS_COMPRESSION_OPTION_STRING);

	/* btree options */
	btree = &config->btree;
	ssdfs_tunefs_explain_option(&btree->lnode_log_pages,
				    SSDFS_TUNEFS_BTREE_LNODE_STRING,
				    SSDFS_TUNEFS_LOG_PAGES_OPTION_STRING);
	ssdfs_tunefs_explain_option(&btree->hnode_log_pages,
				    SSDFS_TUNEFS_BTREE_HNODE_STRING,
				    SSDFS_TUNEFS_LOG_PAGES_OPTION_STRING);
	ssdfs_tunefs_explain_option(&btree->inode_log_pages,
				    SSDFS_TUNEFS_BTREE_INODE_STRING,
				    SSDFS_TUNEFS_LOG_PAGES_OPTION_STRING);

	/* user data options */
	user_data_seg = &config->user_data_seg;
	ssdfs_tunefs_explain_option(&user_data_seg->log_pages,
				    SSDFS_TUNEFS_USER_DATA_STRING,
				    SSDFS_TUNEFS_LOG_PAGES_OPTION_STRING);
	ssdfs_tunefs_explain_option(&user_data_seg->migration_threshold,
				    SSDFS_TUNEFS_USER_DATA_STRING,
				    SSDFS_TUNEFS_MIGRATION_THRESHOLD_OPTION_STRING);
	ssdfs_tunefs_explain_option(&user_data_seg->compression,
				    SSDFS_TUNEFS_USER_DATA_STRING,
				    SSDFS_TUNEFS_COMPRESSION_OPTION_STRING);
}

static inline
void ssdfs_tunefs_init_option(struct ssdfs_tunefs_option *option,
			      int state, int value, int recommended_value)
{
	option->state = state;
	option->value = value;
	option->recommended_value = recommended_value;
}

static inline
void ssdfs_tunefs_init_all_options(struct ssdfs_tunefs_config_request *request)
{
	struct ssdfs_tunefs_volume_label_option *label;
	struct ssdfs_tunefs_blkbmap_options *blkbmap;
	struct ssdfs_tunefs_blk2off_table_options *blk2off_tbl;
	struct ssdfs_tunefs_segbmap_options *segbmap;
	struct ssdfs_tunefs_maptbl_options *maptbl;
	struct ssdfs_tunefs_btree_options *btree;
	struct ssdfs_tunefs_user_data_options *user_data_seg;

	/* volume label option */
	label = &request->label;
	label->state = SSDFS_IGNORE_OPTION;
	memset(label->volume_label, 0, sizeof(label->volume_label));

	/* block bitmap options */
	blkbmap = &request->blkbmap;
	ssdfs_tunefs_init_option(&blkbmap->has_backup_copy,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&blkbmap->compression,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_UNKNOWN_COMPRESSION,
				 SSDFS_ZLIB_BLOB);

	/* offsets table options */
	blk2off_tbl = &request->blk2off_tbl;
	ssdfs_tunefs_init_option(&blk2off_tbl->has_backup_copy,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&blk2off_tbl->compression,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_UNKNOWN_COMPRESSION,
				 SSDFS_ZLIB_BLOB);

	/* segment bitmap options */
	segbmap = &request->segbmap;
	ssdfs_tunefs_init_option(&segbmap->has_backup_copy,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&segbmap->log_pages,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&segbmap->migration_threshold,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&segbmap->compression,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_UNKNOWN_COMPRESSION,
				 SSDFS_ZLIB_BLOB);

	/* PEB mapping table options */
	maptbl = &request->maptbl;
	ssdfs_tunefs_init_option(&maptbl->has_backup_copy,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&maptbl->log_pages,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&maptbl->migration_threshold,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&maptbl->reserved_pebs_per_fragment,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&maptbl->compression,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_UNKNOWN_COMPRESSION,
				 SSDFS_ZLIB_BLOB);

	/* btree options */
	btree = &request->btree;
	ssdfs_tunefs_init_option(&btree->min_index_area_size,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&btree->lnode_log_pages,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&btree->hnode_log_pages,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&btree->inode_log_pages,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);

	/* user data options */
	user_data_seg = &request->user_data_seg;
	ssdfs_tunefs_init_option(&user_data_seg->log_pages,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&user_data_seg->migration_threshold,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_TUNEFS_UNKNOWN_OPTION_VALUE,
				 SSDFS_TUNEFS_UNKNOWN_RECOMMENDED_VALUE);
	ssdfs_tunefs_init_option(&user_data_seg->compression,
				 SSDFS_IGNORE_OPTION,
				 SSDFS_UNKNOWN_COMPRESSION,
				 SSDFS_ZLIB_BLOB);
}

/************************************************************************
 *                 Apply request by remount of the volume               *
 ************************************************************************/

/*
 * New mount API (Linux 5.2+). The definitions are local because
 * <linux/mount.h> conflicts with <sys/mount.h> for older C libraries.
 */
#ifndef SYS_fsconfig
#define SYS_fsconfig			431
#endif
#ifndef SYS_fspick
#define SYS_fspick			433
#endif

#define SSDFS_TUNEFS_FSPICK_CLOEXEC		0x00000001
#define SSDFS_TUNEFS_FSCONFIG_SET_FLAG		0
#define SSDFS_TUNEFS_FSCONFIG_CMD_RECONFIGURE	7

/*
 * ssdfs_tunefs_find_mount_point() - find root of the mount
 * @path: any file or folder of the mounted volume
 * @mnt: buffer for mount point path [out]
 * @mnt_size: size of the buffer
 *
 * The function walks up from @path while parent folder
 * belongs to the same file system (device).
 */
static
int ssdfs_tunefs_find_mount_point(const char *path, char *mnt, size_t mnt_size)
{
	char cur[PATH_MAX];
	char parent[PATH_MAX];
	struct stat st;
	dev_t dev;

	if (!realpath(path, cur))
		return -errno;

	if (stat(cur, &st) < 0)
		return -errno;

	if (!S_ISDIR(st.st_mode)) {
		char tmp[PATH_MAX];

		strncpy(tmp, cur, sizeof(tmp) - 1);
		tmp[sizeof(tmp) - 1] = '\0';
		strncpy(cur, dirname(tmp), sizeof(cur) - 1);
		cur[sizeof(cur) - 1] = '\0';
	}

	dev = st.st_dev;

	while (strcmp(cur, "/") != 0) {
		char tmp[PATH_MAX];

		strncpy(tmp, cur, sizeof(tmp) - 1);
		tmp[sizeof(tmp) - 1] = '\0';
		strncpy(parent, dirname(tmp), sizeof(parent) - 1);
		parent[sizeof(parent) - 1] = '\0';

		if (stat(parent, &st) < 0)
			return -errno;

		if (st.st_dev != dev)
			break;

		strncpy(cur, parent, sizeof(cur) - 1);
		cur[sizeof(cur) - 1] = '\0';
	}

	if (strlen(cur) >= mnt_size)
		return -ENAMETOOLONG;

	strcpy(mnt, cur);
	return 0;
}

/*
 * ssdfs_tunefs_get_mount_state() - get mount state of the volume
 * @mnt: mount point
 * @state: mount state (RO or RW) [out]
 */
static
int ssdfs_tunefs_get_mount_state(const char *mnt,
				 enum ssdfs_tunefs_mount_state *state)
{
	struct statvfs st;

	*state = SSDFS_TUNEFS_UNKNOWN_MOUNT_STATE;

	if (statvfs(mnt, &st) < 0)
		return -errno;

	if (st.f_flag & ST_RDONLY)
		*state = SSDFS_TUNEFS_READ_ONLY_STATE;
	else
		*state = SSDFS_TUNEFS_READ_WRITE_STATE;

	return 0;
}

/*
 * ssdfs_tunefs_mount_state_flag() - convert mount state into mount flag
 * @state: mount state
 *
 * RETURN: "ro" or "rw" flag, or NULL for invalid state.
 */
static inline
const char *ssdfs_tunefs_mount_state_flag(enum ssdfs_tunefs_mount_state state)
{
	switch (state) {
	case SSDFS_TUNEFS_READ_ONLY_STATE:
		return "ro";

	case SSDFS_TUNEFS_READ_WRITE_STATE:
		return "rw";

	default:
		/* do nothing */
		break;
	}

	return NULL;
}

/*
 * ssdfs_tunefs_legacy_remount() - remount by means of mount(2)
 * @mnt: mount point
 * @state: requested mount state (RO or RW)
 *
 * mount(2) with MS_REMOUNT resets per-mount flags that are not
 * given in the call. So, the current flags are passed explicitly.
 */
static
int ssdfs_tunefs_legacy_remount(const char *mnt,
				enum ssdfs_tunefs_mount_state state)
{
	struct statvfs st;
	unsigned long flags = MS_REMOUNT;

	if (statvfs(mnt, &st) < 0)
		return -errno;

	if (st.f_flag & ST_NOSUID)
		flags |= MS_NOSUID;
	if (st.f_flag & ST_NODEV)
		flags |= MS_NODEV;
	if (st.f_flag & ST_NOEXEC)
		flags |= MS_NOEXEC;
	if (st.f_flag & ST_SYNCHRONOUS)
		flags |= MS_SYNCHRONOUS;
	if (st.f_flag & ST_MANDLOCK)
		flags |= MS_MANDLOCK;
	if (st.f_flag & ST_NOATIME)
		flags |= MS_NOATIME;
	if (st.f_flag & ST_NODIRATIME)
		flags |= MS_NODIRATIME;
	if (st.f_flag & ST_RELATIME)
		flags |= MS_RELATIME;

	switch (state) {
	case SSDFS_TUNEFS_READ_ONLY_STATE:
		flags |= MS_RDONLY;
		break;

	case SSDFS_TUNEFS_READ_WRITE_STATE:
		/* MS_RDONLY is not set */
		break;

	default:
		return -EINVAL;
	}

	if (mount(NULL, mnt, NULL, flags, NULL) < 0)
		return -errno;

	return 0;
}

/*
 * ssdfs_tunefs_remount() - remount the volume into RO or RW state
 * @mnt: mount point
 * @state: requested mount state (RO or RW)
 * @show_debug: show debug output
 *
 * The new mount API changes the RO/RW state of the superblock only.
 * All other mount options and per-mount flags are kept as is.
 * mount(2) is used if the new mount API is not available.
 */
static
int ssdfs_tunefs_remount(const char *mnt,
			 enum ssdfs_tunefs_mount_state state,
			 int show_debug)
{
	const char *flag = ssdfs_tunefs_mount_state_flag(state);
	int fd;
	int err = 0;

	if (!flag) {
		SSDFS_ERR("invalid mount state %#x\n", state);
		return -EINVAL;
	}

	fd = syscall(SYS_fspick, AT_FDCWD, mnt, SSDFS_TUNEFS_FSPICK_CLOEXEC);
	if (fd < 0) {
		if (errno == ENOSYS) {
			SSDFS_DBG(show_debug,
				  "fspick is not supported: use mount(2)\n");
			return ssdfs_tunefs_legacy_remount(mnt, state);
		}

		return -errno;
	}

	if (syscall(SYS_fsconfig, fd, SSDFS_TUNEFS_FSCONFIG_SET_FLAG,
		    flag, NULL, 0) < 0) {
		err = -errno;
		goto finish_remount;
	}

	if (syscall(SYS_fsconfig, fd, SSDFS_TUNEFS_FSCONFIG_CMD_RECONFIGURE,
		    NULL, NULL, 0) < 0) {
		err = -errno;
		goto finish_remount;
	}

finish_remount:
	close(fd);
	return err;
}

static
void ssdfs_tunefs_show_apply_now_notes(void)
{
	SSDFS_TUNEFS_SHOW("NOTES:\n");
	SSDFS_TUNEFS_SHOW("(1) log pages of user data and b-tree segments: "
			  "new value is used by segments opened from now on; "
			  "segments that are in use keep the old value "
			  "until the next mount.\n");
	SSDFS_TUNEFS_SHOW("(2) log pages of segment bitmap and "
			  "PEB mapping table: new value is used "
			  "after the next mount.\n");
}

/*
 * ssdfs_tunefs_set_config() - send the request to the driver
 */
static
int ssdfs_tunefs_set_config(int fd, const char *path,
			    struct ssdfs_volume_environment *env)
{
	int err;

	SSDFS_DBG(env->generic.show_debug, "try set config\n");

	err = ioctl(fd, SSDFS_IOC_TUNEFS_SET_CONFIG, &env->options);
	if (err) {
		int saved_errno = errno;

		SSDFS_ERR("ioctl failed for %s: %s\n",
			  path, strerror(saved_errno));

		if (saved_errno == EINVAL) {
			SSDFS_TUNEFS_SHOW("\nREJECTED OPTIONS:\n");
			ssdfs_tunefs_explain_configuration_failure(&env->options);
		}

		return -saved_errno;
	}

	return 0;
}

/*
 * ssdfs_tunefs_apply_now() - apply the request by remount of the volume
 * @path: any file or folder of the mounted volume
 * @env: volume environment
 *
 * (1) remount the volume into RO state (metadata is flushed);
 * (2) send the request to the driver;
 * (3) remount the volume into RW state (the request is applied).
 */
static
int ssdfs_tunefs_apply_now(const char *path,
			   struct ssdfs_volume_environment *env)
{
	char mnt[PATH_MAX];
	enum ssdfs_tunefs_mount_state initial_state;
	int fd;
	int err;

	err = ssdfs_tunefs_find_mount_point(path, mnt, sizeof(mnt));
	if (err) {
		SSDFS_ERR("unable to find mount point of %s: %s\n",
			  path, strerror(-err));
		return err;
	}

	SSDFS_DBG(env->generic.show_debug, "mount point: %s\n", mnt);

	err = ssdfs_tunefs_get_mount_state(mnt, &initial_state);
	if (err) {
		SSDFS_ERR("unable to get state of %s: %s\n",
			  mnt, strerror(-err));
		return err;
	}

	/*
	 * Folder is opened in read-only mode. Otherwise,
	 * the opened file prevents remount into RO state.
	 */
	fd = open(mnt, O_DIRECTORY | O_RDONLY);
	if (fd == -1) {
		err = -errno;
		SSDFS_ERR("unable to open %s: %s\n",
			  mnt, strerror(errno));
		return err;
	}

	ssdfs_tunefs_show_requested_configuration(&env->options);
	SSDFS_TUNEFS_SHOW("\n");

	if (initial_state == SSDFS_TUNEFS_READ_WRITE_STATE) {
		SSDFS_TUNEFS_SHOW("REMOUNT %s INTO RO STATE...\n", mnt);

		err = ssdfs_tunefs_remount(mnt, SSDFS_TUNEFS_READ_ONLY_STATE,
					   env->generic.show_debug);
		if (err) {
			SSDFS_ERR("unable to remount %s into RO state: %s\n",
				  mnt, strerror(-err));
			if (err == -EBUSY) {
				SSDFS_ERR("some files are opened for write. "
					  "Please, close these files or "
					  "use tune.ssdfs without "
					  "--apply-now.\n");
			}
			SSDFS_ERR("nothing has been changed\n");
			goto close_volume;
		}
	}

	err = ssdfs_tunefs_set_config(fd, mnt, env);
	if (err) {
		if (initial_state == SSDFS_TUNEFS_READ_WRITE_STATE) {
			int err2;

			err2 = ssdfs_tunefs_remount(mnt,
						SSDFS_TUNEFS_READ_WRITE_STATE,
						env->generic.show_debug);
			if (err2) {
				SSDFS_ERR("unable to remount %s "
					  "into RW state: %s\n",
					  mnt, strerror(-err2));
			}
		}
		goto close_volume;
	}

	if (initial_state == SSDFS_TUNEFS_READ_ONLY_STATE) {
		SSDFS_TUNEFS_SHOW("\nTHE VOLUME IS MOUNTED IN RO STATE. "
				  "NEW CONFIGURATION WILL BE APPLIED "
				  "DURING REMOUNT INTO RW STATE "
				  "(mount -o remount,rw %s).\n", mnt);
		SSDFS_TUNEFS_SHOW("THE REQUEST IS DISCARDED IF THE VOLUME "
				  "IS UNMOUNTED IN RO STATE.\n");
		goto close_volume;
	}

	SSDFS_TUNEFS_SHOW("REMOUNT %s INTO RW STATE "
			  "(APPLY NEW CONFIGURATION)...\n", mnt);

	err = ssdfs_tunefs_remount(mnt, SSDFS_TUNEFS_READ_WRITE_STATE,
				   env->generic.show_debug);
	if (err) {
		SSDFS_ERR("unable to remount %s into RW state: %s\n",
			  mnt, strerror(-err));
		SSDFS_ERR("the volume stays in RO state. "
			  "New configuration will be applied "
			  "during remount into RW state or "
			  "it is discarded by unmount in RO state.\n");
		goto close_volume;
	}

	memset(&env->options.new_config, 0,
		sizeof(env->options.new_config));

	err = ioctl(fd, SSDFS_IOC_TUNEFS_GET_CONFIG, &env->options);
	if (err) {
		err = -errno;
		SSDFS_ERR("ioctl failed for %s: %s\n",
			  mnt, strerror(errno));
		goto close_volume;
	}

	SSDFS_TUNEFS_SHOW("\n");
	ssdfs_tunefs_show_current_configuration(&env->options);
	SSDFS_TUNEFS_SHOW("\n");

	if (is_ssdfs_tunefs_any_option_requested(&env->options.new_config)) {
		err = -EAGAIN;
		SSDFS_ERR("new configuration has not been applied\n");
		SSDFS_TUNEFS_SHOW("PENDING REQUEST:\n");
		ssdfs_tunefs_show_requested_configuration(&env->options);
		goto close_volume;
	}

	SSDFS_TUNEFS_SHOW("NEW CONFIGURATION HAS BEEN APPLIED.\n");
	ssdfs_tunefs_show_apply_now_notes();

close_volume:
	close(fd);
	return err;
}

int main(int argc, char *argv[])
{
	struct ssdfs_volume_environment env = {
		.need_get_config = SSDFS_FALSE,
		.apply_now = SSDFS_FALSE,
		.generic.show_debug = SSDFS_FALSE,
		.generic.show_info = SSDFS_TRUE,
		.generic.device_type = SSDFS_DEVICE_TYPE_MAX,
	};
	int fd;
	int err = 0;

	ssdfs_tunefs_init_all_options(&env.options.new_config);

	parse_options(argc, argv, &env);

	if (env.need_get_config) {
		if (is_ssdfs_tunefs_any_option_requested(&env.options.new_config)) {
			SSDFS_ERR("get_config option cannot be combined "
				  "with configuration change options\n");
			print_usage();
			exit(EXIT_FAILURE);
		}

		if (env.apply_now) {
			SSDFS_ERR("get_config option cannot be combined "
				  "with apply-now option\n");
			print_usage();
			exit(EXIT_FAILURE);
		}
	} else if (!is_ssdfs_tunefs_any_option_requested(&env.options.new_config)) {
		SSDFS_ERR("nothing to change: "
			  "please, define at least one option\n");
		print_usage();
		exit(EXIT_FAILURE);
	}

	if (env.apply_now) {
		err = ssdfs_tunefs_apply_now(argv[optind], &env);
		exit(err ? EXIT_FAILURE : EXIT_SUCCESS);
	}

	SSDFS_DBG(env.generic.show_debug, "try open: %s\n", argv[optind]);

	fd = open(argv[optind], O_DIRECTORY);
	if (fd == -1) {
		fd = open(argv[optind], O_RDWR | O_LARGEFILE);
		if (fd == -1) {
			SSDFS_ERR("unable to open %s: %s\n",
				  argv[optind], strerror(errno));
			exit(EXIT_FAILURE);
		}
	}

	if (env.need_get_config) {
		SSDFS_DBG(env.generic.show_debug, "try get config\n");
		err = ioctl(fd, SSDFS_IOC_TUNEFS_GET_CONFIG, &env.options);
		if (err) {
			SSDFS_ERR("ioctl failed for %s: %s\n",
				  argv[optind], strerror(errno));
			goto tunefs_failed;
		}

		SSDFS_DBG(env.generic.show_debug, "show current configuration\n");

		ssdfs_tunefs_show_current_configuration(&env.options);

		if (is_ssdfs_tunefs_any_option_requested(&env.options.new_config)) {
			SSDFS_TUNEFS_SHOW("\n");
			SSDFS_TUNEFS_SHOW("PENDING REQUEST "
					  "(WILL BE APPLIED DURING UNMOUNT "
					  "OR REMOUNT FROM RO INTO RW STATE):\n");
			ssdfs_tunefs_show_requested_configuration(&env.options);
		}
	} else {
		SSDFS_DBG(env.generic.show_debug, "show requested configuration\n");

		ssdfs_tunefs_show_requested_configuration(&env.options);

		SSDFS_TUNEFS_SHOW("\n");

		err = ssdfs_tunefs_set_config(fd, argv[optind], &env);
		if (err)
			goto tunefs_failed;

		SSDFS_DBG(env.generic.show_debug, "show current configuration\n");

		ssdfs_tunefs_show_current_configuration(&env.options);

		SSDFS_TUNEFS_SHOW("\n");

		SSDFS_DBG(env.generic.show_debug, "show requested configuration\n");

		ssdfs_tunefs_show_requested_configuration(&env.options);

		SSDFS_TUNEFS_SHOW("\n");

		SSDFS_TUNEFS_SHOW("CONFIGURATION WILL BE CHANGED DURING "
				  "UNMOUNT (PLEASE, UNMOUNT AND MOUNT "
				  "THE VOLUME) OR DURING REMOUNT FROM RO "
				  "INTO RW STATE. USE --apply-now OPTION "
				  "TO APPLY IT RIGHT AWAY.\n");
	}

tunefs_failed:
	close(fd);
	exit(err ? EXIT_FAILURE : EXIT_SUCCESS);
}

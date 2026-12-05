/*
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 *
 * SSDFS -- SSD-oriented File System.
 *
 * include/uapi/linux/ssdfs_ioctl.h - SSDFS IOCTL interface.
 *
 * Copyright (c) 2019-2026 Viacheslav Dubeyko <slava@dubeyko.com>
 *              http://www.ssdfs.org/
 * All rights reserved.
 *
 * Authors: Viacheslav Dubeyko <slava@dubeyko.com>
 */

/*
 * This header is the single definition of SSDFS IOCTL interface.
 * It is shared by the SSDFS driver and ssdfs-tools (ssdfs-tools keeps
 * an identical copy in include/linux/ssdfs_ioctl.h).
 *
 * Rules:
 * (1) only fixed-width types of <linux/types.h> are used;
 * (2) no kernel-internal types (pointers, atomic_t, bool, locks);
 * (3) every padding is explicit (__reserved fields have to be zero);
 * (4) the size of a structure is encoded in the IOCTL command number,
 *     so, any change of a structure's size changes the IOCTL number.
 */

#ifndef _UAPI_LINUX_SSDFS_IOCTL_H
#define _UAPI_LINUX_SSDFS_IOCTL_H

#include <linux/types.h>
#include <linux/ioctl.h>
#include <linux/ssdfs_fs.h>

/************************************************************************
 *                     Testing (SSDFS_IOC_DO_TESTING)                   *
 ************************************************************************/

/*
 * struct ssdfs_dentries_tree_testing - dentries tree testing environment
 * @files_number_threshold: maximum number of files
 */
struct ssdfs_dentries_tree_testing {
	__u64 files_number_threshold;
};

/*
 * struct ssdfs_extents_tree_testing - extents tree testing environment
 * @file_size_threshold: maximum size of file in bytes
 * @extent_len_threshold: maximum extent length in logical blocks
 * @__reserved1: padding, has to be zero
 * @__reserved2: padding, has to be zero
 */
struct ssdfs_extents_tree_testing {
	__u64 file_size_threshold;
	__u16 extent_len_threshold;
	__u16 __reserved1;
	__u32 __reserved2;
};

/*
 * struct ssdfs_block_bitmap_testing - block bitmap testing environment
 * @capacity: items capacity in block bitmap
 * @pre_alloc_blks_per_iteration: pre-allocate blocks per iteration
 * @alloc_blks_per_iteration: allocate blocks per iteration
 * @invalidate_blks_per_iteration: invalidate blocks per iteration
 * @reserved_metadata_blks_per_iteration: reserve metadata blocks per iteration
 */
struct ssdfs_block_bitmap_testing {
	__u32 capacity;
	__u32 pre_alloc_blks_per_iteration;
	__u32 alloc_blks_per_iteration;
	__u32 invalidate_blks_per_iteration;
	__u32 reserved_metadata_blks_per_iteration;
};

/*
 * struct ssdfs_blk2off_testing - blk2off table testing environment
 * @capacity: items capacity in the blk2off table
 */
struct ssdfs_blk2off_testing {
	__u32 capacity;
};

/*
 * struct ssdfs_peb_mapping_table_testing - PEB mapping table testing environment
 * @iterations_number: total iterations number
 * @peb_mappings_per_iteration: number of mapping operations per iteration
 * @add_migrations_per_iteration: number of migrating PEBs per iteration
 * @exclude_migrations_per_iteration: number of finishing PEB migrations
 */
struct ssdfs_peb_mapping_table_testing {
	__u32 iterations_number;
	__u32 peb_mappings_per_iteration;
	__u32 add_migrations_per_iteration;
	__u32 exclude_migrations_per_iteration;
};

/*
 * struct ssdfs_memory_primitives_testing - memory primitives testing environment
 * @iterations_number: total iterations number
 * @__reserved: padding, has to be zero
 * @capacity: total capacity of items
 * @count: total count of items
 * @item_size: item size in bytes
 * @test_types: type of tests
 */
struct ssdfs_memory_primitives_testing {
	__u32 iterations_number;
	__u32 __reserved;
	__u64 capacity;
	__u64 count;
	__u32 item_size;
	__u32 test_types;
};

/* Types of memory primitives tests */
#define SSDFS_ENABLE_FOLIO_VECTOR_TESTING	(1 << 0)
#define SSDFS_ENABLE_FOLIO_ARRAY_TESTING	(1 << 1)
#define SSDFS_ENABLE_DYNAMIC_ARRAY_TESTING	(1 << 2)

/*
 * struct ssdfs_segment_bitmap_testing - segment bitmap testing environment
 * @iterations_number: total iterations number
 * @using_segs_per_iteration: number of using segments per iteration
 * @used_segs_per_iteration: number of used segments per iteration
 * @pre_dirty_segs_per_iteration: number of pre-dirty segments per iteration
 * @dirty_segs_per_iteration: number of dirty segments per iteration
 * @cleaned_segs_per_iteration: number of cleaned segments per iteration
 */
struct ssdfs_segment_bitmap_testing {
	__u32 iterations_number;
	__u32 using_segs_per_iteration;
	__u32 used_segs_per_iteration;
	__u32 pre_dirty_segs_per_iteration;
	__u32 dirty_segs_per_iteration;
	__u32 cleaned_segs_per_iteration;
};

/*
 * struct ssdfs_shared_dictionary_testing - shared dictionary testing environment
 * @names_number: count of generated names
 * @name_len: length of the name
 * @step_factor: growing factor of symbol calulation
 */
struct ssdfs_shared_dictionary_testing {
	__u32 names_number;
	__u32 name_len;
	__u32 step_factor;
};

/*
 * struct ssdfs_xattr_tree_testing - xattr tree testing environment
 * @xattrs_number: number of extended attributes
 * @name_len: length of the name
 * @step_factor: growing factor of symbol calulation
 * @blob_len: length of blob
 * @blob_pattern: pattern to generate the blob
 */
struct ssdfs_xattr_tree_testing {
	__u32 xattrs_number;
	__u32 name_len;
	__u32 step_factor;
	__u32 blob_len;
	__u64 blob_pattern;
};

/*
 * struct ssdfs_shextree_testing - shared extents tree testing environment
 * @extents_number_threshold: maximum number of shared extents
 * @extent_len: extent length
 * @ref_count_threshold: upper bound for reference counter of shared extent
 */
struct ssdfs_shextree_testing {
	__u64 extents_number_threshold;
	__u32 extent_len;
	__u32 ref_count_threshold;
};

/*
 * struct ssdfs_snapshots_tree_testing - snapshots tree testing environment
 * @snapshots_number_threshold: maximum number of snapshots
 */
struct ssdfs_snapshots_tree_testing {
	__u64 snapshots_number_threshold;
};

/*
 * struct ssdfs_testing_environment - define testing environment
 * @subsystems: enable testing particular subsystems
 * @page_size: logical block size in bytes
 * @__reserved1: padding, has to be zero
 *
 * @dentries_tree: dentries tree testing environment
 * @extents_tree: extents tree testing environment
 * @block_bitmap: block bitmap testing environment
 * @blk2off_table: blk2off table testing environment
 * @mapping_table: mapping table testing environment
 * @memory_primitives: memory primitives testing environment
 * @segment_bitmap: segment bitmap testing environment
 * @shared_dictionary: shared dictionary testing environment
 * @__reserved2: padding, has to be zero
 * @xattr_tree: xattr tree testing environment
 * @shextree: shared extents tree testing environment
 * @snapshots_tree: snaphots tree testing environment
 */
struct ssdfs_testing_environment {
	__u64 subsystems;
	__u32 page_size;
	__u32 __reserved1;

	struct ssdfs_dentries_tree_testing dentries_tree;
	struct ssdfs_extents_tree_testing extents_tree;
	struct ssdfs_block_bitmap_testing block_bitmap;
	struct ssdfs_blk2off_testing blk2off_table;
	struct ssdfs_peb_mapping_table_testing mapping_table;
	struct ssdfs_memory_primitives_testing memory_primitives;
	struct ssdfs_segment_bitmap_testing segment_bitmap;
	struct ssdfs_shared_dictionary_testing shared_dictionary;
	__u32 __reserved2;
	struct ssdfs_xattr_tree_testing xattr_tree;
	struct ssdfs_shextree_testing shextree;
	struct ssdfs_snapshots_tree_testing snapshots_tree;
};

/* Subsystem tests */
#define SSDFS_ENABLE_EXTENTS_TREE_TESTING	(1 << 0)
#define SSDFS_ENABLE_DENTRIES_TREE_TESTING	(1 << 1)
#define SSDFS_ENABLE_BLOCK_BMAP_TESTING		(1 << 2)
#define SSDFS_ENABLE_BLK2OFF_TABLE_TESTING	(1 << 3)
#define SSDFS_ENABLE_PEB_MAPPING_TABLE_TESTING	(1 << 4)
#define SSDFS_ENABLE_MEMORY_PRIMITIVES_TESTING	(1 << 5)
#define SSDFS_ENABLE_SEGMENT_BITMAP_TESTING	(1 << 6)
#define SSDFS_ENABLE_SHARED_DICTIONARY_TESTING	(1 << 7)
#define SSDFS_ENABLE_XATTR_TREE_TESTING		(1 << 8)
#define SSDFS_ENABLE_SHEXTREE_TESTING		(1 << 9)
#define SSDFS_ENABLE_SNAPSHOTS_TREE_TESTING	(1 << 10)

/************************************************************************
 *                          Snapshot IOCTLs                             *
 ************************************************************************/

/*
 * struct ssdfs_time_range - time range definition
 * @minute: minute of the time range
 * @hour: hour of the time range
 * @day: day of the time range
 * @month: month of the time range
 * @year: year of the time range
 */
struct ssdfs_time_range {
	__u32 minute;
	__u32 hour;
	__u32 day;
	__u32 month;
	__u32 year;
};

#define SSDFS_ANY_MINUTE			0xFFFFFFFFU
#define SSDFS_ANY_HOUR				0xFFFFFFFFU
#define SSDFS_ANY_DAY				0xFFFFFFFFU
#define SSDFS_ANY_MONTH				0xFFFFFFFFU
#define SSDFS_ANY_YEAR				0xFFFFFFFFU

/*
 * struct ssdfs_snapshot_info - snapshot details
 * @name: snapshot name
 * @uuid: snapshot UUID
 * @mode: snapshot mode (READ-ONLY|READ-WRITE)
 * @type: snapshot type (PERIODIC|ONE-TIME)
 * @expiration: snapshot expiration time (WEEK|MONTH|YEAR|NEVER)
 * @frequency: taking snapshot frequency (FSYNC|HOUR|DAY|WEEK)
 * @snapshots_threshold: max number of simultaneously available snapshots
 * @time_range: time range to select/modify/delete snapshots
 * @buf: user-space address of buffer to share the snapshot details
 * @buf_size: size of buffer in bytes
 *
 * SSDFS_IOC_LIST_SNAPSHOTS and SSDFS_IOC_SHOW_DETAILS fill @buf by
 * array of struct ssdfs_snapshot_details. SSDFS_IOC_LIST_SNAPSHOT_RULES
 * fills @buf by array of struct ssdfs_snapshot_rule_details.
 *
 * If @buf is zero (size query), then the ioctl succeeds and returns
 * in @buf_size the size of the full list in bytes (zero if the list
 * is empty).
 *
 * Otherwise, @buf is filled by as many whole items as it can keep
 * (snapshots are ordered by creation time, the oldest first) and,
 * on success, @buf_size contains the size of the full list in bytes,
 * like snprintf(). So, the number of written bytes is
 * min(@buf_size, size of the buffer) rounded down to the item size.
 * If the returned @buf_size is bigger than the size of the buffer,
 * then the list has been truncated (for example, new snapshots have
 * been created after the size query).
 *
 * The ioctl fails with ENODATA if there is nothing to report and
 * with E2BIG if @buf cannot keep even one item.
 * The @buf is a 64-bit value (not a pointer) to keep the same
 * layout for 32-bit and 64-bit user-space.
 */
struct ssdfs_snapshot_info {
	char name[SSDFS_MAX_NAME_LEN + 1];
	__u8 uuid[SSDFS_UUID_SIZE];

	__s32 mode;
	__s32 type;
	__s32 expiration;
	__s32 frequency;
	__u32 snapshots_threshold;
	struct ssdfs_time_range time_range;

	__u64 buf;
	__u64 buf_size;
};

/*
 * struct ssdfs_snapshot_details - snapshot details
 * @create_time: snapshot's timestamp
 * @cno: snapshot's checkpoint
 * @mode: snapshot mode (READ-ONLY|READ-WRITE)
 * @expiration: snapshot expiration time (WEEK|MONTH|YEAR|NEVER)
 * @ino: target/root object's inode ID
 * @uuid: snapshot's UUID
 */
struct ssdfs_snapshot_details {
	__u64 create_time;
	__u64 cno;
	__u32 mode;
	__u32 expiration;
	__u64 ino;
	__u8 uuid[SSDFS_UUID_SIZE];
};

/*
 * struct ssdfs_snapshot_rule_details - snapshot rule details
 * @mode: snapshot mode (READ-ONLY|READ-WRITE)
 * @type: snapshot type (PERIODIC|ONE-TIME)
 * @expiration: snapshot expiration time (WEEK|MONTH|YEAR|NEVER)
 * @frequency: taking snapshot frequency (FSYNC|HOUR|DAY|WEEK)
 * @snapshots_threshold: max number of simultaneously available snapshots
 * @snapshots_number: currently created number of snapshots
 * @last_snapshot_cno: checkpoint of last snapshot
 * @ino: target/root object's inode ID
 * @uuid: snapshot's UUID
 */
struct ssdfs_snapshot_rule_details {
	__u32 mode;
	__u32 type;
	__u32 expiration;
	__u32 frequency;
	__u32 snapshots_threshold;
	__u32 snapshots_number;
	__u64 last_snapshot_cno;
	__u64 ino;
	__u8 uuid[SSDFS_UUID_SIZE];
};

/************************************************************************
 *                           Tunefs IOCTLs                              *
 ************************************************************************/

/*
 * Option possible states
 */
enum {
	/* REQUEST */
	SSDFS_IGNORE_OPTION,
	SSDFS_ENABLE_OPTION,
	SSDFS_DISABLE_OPTION,

	/* RESPONCE */
	SSDFS_DONT_SUPPORT_OPTION,
	SSDFS_USE_RECOMMENDED_VALUE,
	SSDFS_UNRECOGNIZED_VALUE,
	SSDFS_NOT_IMPLEMENTED_OPTION,
	SSDFS_OPTION_HAS_BEEN_APPLIED,
};

/*
 * struct ssdfs_tunefs_option - option state
 * @state: option state (ignore, enable, disable)
 * @value: option value
 * @recommended_value: value returned by driver as better option
 */
struct ssdfs_tunefs_option {
	__s32 state;
	__s32 value;
	__s32 recommended_value;
};

/*
 * struct ssdfs_tunefs_volume_label_option - volume label option
 * @state: option state (ignore, enable, disable)
 * @volume_label: volume label
 */
struct ssdfs_tunefs_volume_label_option {
	__s32 state;
	char volume_label[SSDFS_VOLUME_LABEL_MAX];
};

/*
 * struct ssdfs_tunefs_blkbmap_options - block bitmap options
 * @has_backup_copy: backup copy is present?
 * @compression: compression type
 */
struct ssdfs_tunefs_blkbmap_options {
	struct ssdfs_tunefs_option has_backup_copy;
	struct ssdfs_tunefs_option compression;
};

/*
 * struct ssdfs_tunefs_blk2off_table_options - offsets table options
 * @has_backup_copy: backup copy is present?
 * @compression: compression type
 */
struct ssdfs_tunefs_blk2off_table_options {
	struct ssdfs_tunefs_option has_backup_copy;
	struct ssdfs_tunefs_option compression;
};

/*
 * struct ssdfs_tunefs_segbmap_options - segment bitmap options
 * @has_backup_copy: backup copy is present?
 * @log_pages: count of pages in the full log
 * @migration_threshold: max amount of migrating PEBs for segment
 * @compression: compression type
 */
struct ssdfs_tunefs_segbmap_options {
	struct ssdfs_tunefs_option has_backup_copy;
	struct ssdfs_tunefs_option log_pages;
	struct ssdfs_tunefs_option migration_threshold;
	struct ssdfs_tunefs_option compression;
};

/*
 * struct ssdfs_tunefs_maptbl_options - PEB mapping table options
 * @has_backup_copy: backup copy is present?
 * @log_pages: count of pages in the full log
 * @migration_threshold: max amount of migrating PEBs for segment
 * @reserved_pebs_per_fragment: percentage of reserved PEBs for fragment
 * @compression: compression type
 */
struct ssdfs_tunefs_maptbl_options {
	struct ssdfs_tunefs_option has_backup_copy;
	struct ssdfs_tunefs_option log_pages;
	struct ssdfs_tunefs_option migration_threshold;
	struct ssdfs_tunefs_option reserved_pebs_per_fragment;
	struct ssdfs_tunefs_option compression;
};

/*
 * struct ssdfs_tunefs_btree_options - btree options
 * @min_index_area_size: minimal index area's size in bytes
 * @lnode_log_pages: leaf node's log pages
 * @hnode_log_pages: hybrid node's log pages
 * @inode_log_pages: index node's log pages
 */
struct ssdfs_tunefs_btree_options {
	struct ssdfs_tunefs_option min_index_area_size;
	struct ssdfs_tunefs_option lnode_log_pages;
	struct ssdfs_tunefs_option hnode_log_pages;
	struct ssdfs_tunefs_option inode_log_pages;
};

/*
 * struct ssdfs_tunefs_user_data_options - user data options
 * @log_pages: count of pages in the full log
 * @migration_threshold: max amount of migrating PEBs for segment
 * @compression: compression type
 */
struct ssdfs_tunefs_user_data_options {
	struct ssdfs_tunefs_option log_pages;
	struct ssdfs_tunefs_option migration_threshold;
	struct ssdfs_tunefs_option compression;
};

/*
 * struct ssdfs_tunefs_metadata_options - metadata options
 * @blk_bmap.flags: block bitmap's flags
 * @blk_bmap.compression: compression type
 *
 * @blk2off_tbl.flags: offset translation table's flags
 * @blk2off_tbl.compression: compression type
 *
 * @user_data.flags: user data's flags
 * @user_data.compression: compression type
 * @user_data.migration_threshold: default value of destination PEBs in migration
 *
 * Segment bitmap and mapping table options are delivered by means of
 * segbmap_flags and maptbl_flags fields of struct ssdfs_current_volume_config.
 */
struct ssdfs_tunefs_metadata_options {
	struct {
		__u16 flags;
		__u8 compression;
		__u8 __reserved;
	} blk_bmap;

	struct {
		__u16 flags;
		__u8 compression;
		__u8 __reserved;
	} blk2off_tbl;

	struct {
		__u16 flags;
		__u8 compression;
		__u8 __reserved;
		__u16 migration_threshold;
	} user_data;
};

/*
 * struct ssdfs_current_volume_config - current volume config
 * @fs_uuid: 128-bit volume's uuid
 * @fs_label: volume name
 * @nsegs: number of segments on the volume
 * @pagesize: page size in bytes
 * @erasesize: physical erase block size in bytes
 * @segsize: segment size in bytes
 * @pebs_per_seg: physical erase blocks per segment
 * @pages_per_peb: pages per physical erase block
 * @pages_per_seg: pages per segment
 * @leb_pages_capacity: maximal number of logical blocks per LEB
 * @peb_pages_capacity: maximal number of NAND pages can be written per PEB
 * @fs_ctime: volume create timestamp (mkfs phase)
 * @raw_inode_size: raw inode size in bytes
 * @create_threads_per_seg: number of creation threads per segment
 * @metadata_options: metadata options
 * @sb_seg_log_pages: full log size in sb segment (pages count)
 * @segbmap_log_pages: full log size in segbmap segment (pages count)
 * @segbmap_flags: segment bitmap flags
 * @maptbl_log_pages: full log size in maptbl segment (pages count)
 * @maptbl_flags: mapping table flags
 * @lnodes_seg_log_pages: full log size in leaf nodes segment (pages count)
 * @hnodes_seg_log_pages: full log size in hybrid nodes segment (pages count)
 * @inodes_seg_log_pages: full log size in index nodes segment (pages count)
 * @user_data_log_pages: full log size in user data segment (pages count)
 * @migration_threshold: default value of destination PEBs in migration
 * @__reserved1: padding, has to be zero
 * @is_zns_device: file system volume is on ZNS device
 * @__reserved2: padding, has to be zero
 * @zone_size: zone size in bytes
 * @zone_capacity: zone capacity in bytes available for write operations
 * @max_open_zones: open zones limitation (upper bound)
 * @__reserved3: padding, has to be zero
 */
struct ssdfs_current_volume_config {
	__u8 fs_uuid[SSDFS_UUID_SIZE];
	char fs_label[SSDFS_VOLUME_LABEL_MAX];

	__u64 nsegs;
	__u32 pagesize;
	__u32 erasesize;
	__u32 segsize;
	__u32 pebs_per_seg;
	__u32 pages_per_peb;
	__u32 pages_per_seg;
	__u32 leb_pages_capacity;
	__u32 peb_pages_capacity;
	__u64 fs_ctime;
	__u16 raw_inode_size;
	__u16 create_threads_per_seg;

	struct ssdfs_tunefs_metadata_options metadata_options;

	__u16 sb_seg_log_pages;

	__u16 segbmap_log_pages;
	__u16 segbmap_flags;

	__u16 maptbl_log_pages;
	__u16 maptbl_flags;

	__u16 lnodes_seg_log_pages;
	__u16 hnodes_seg_log_pages;
	__u16 inodes_seg_log_pages;
	__u16 user_data_log_pages;

	__u16 migration_threshold;
	__u16 __reserved1;

	__s32 is_zns_device;
	__u32 __reserved2;
	__u64 zone_size;
	__u64 zone_capacity;
	__u32 max_open_zones;
	__u32 __reserved3;
};

/*
 * struct ssdfs_tunefs_config_request - tunefs config request
 * @label: volume label option
 * @blkbmap: block bitmap options
 * @blk2off_tbl: offset translation table options
 * @segbmap: segment bitmap options
 * @maptbl: PEB mapping table options
 * @btree: btree options
 * @user_data_seg: user data segment's options
 */
struct ssdfs_tunefs_config_request {
	struct ssdfs_tunefs_volume_label_option label;
	struct ssdfs_tunefs_blkbmap_options blkbmap;
	struct ssdfs_tunefs_blk2off_table_options blk2off_tbl;
	struct ssdfs_tunefs_segbmap_options segbmap;
	struct ssdfs_tunefs_maptbl_options maptbl;
	struct ssdfs_tunefs_btree_options btree;
	struct ssdfs_tunefs_user_data_options user_data_seg;
};

/*
 * struct ssdfs_tunefs_options - tunefs options
 * @old_config: current volume configuration
 * @new_config: tunefs configuration request
 * @__reserved: padding, has to be zero
 */
struct ssdfs_tunefs_options {
	struct ssdfs_current_volume_config old_config;
	struct ssdfs_tunefs_config_request new_config;
	__u32 __reserved;
};

/************************************************************************
 *                     FDP (Flexible Data Placement)                    *
 ************************************************************************/

/*
 * SSDFS_FDP_STREAM_NONE - no explicit placement hint (device default)
 *
 * Using stream 0 tells the block layer and FDP-capable NVMe devices to
 * apply their own placement policy, giving up host-directed placement.
 */
#define SSDFS_FDP_STREAM_NONE		0

/*
 * struct ssdfs_fdp_hint - per-file FDP write-stream preference
 * @write_stream: FDP placement stream ID for this file's user data.
 * @reserved: padding, must be zero
 */
struct ssdfs_fdp_hint {
	__u8  write_stream;
	__u8  reserved[3];
};

/*
 * struct ssdfs_fdp_info - FDP capability and current configuration
 * @streams_count: number of FDP write streams on this device (0 = no FDP)
 * @inode_stream: the explicit stream set on the queried inode (0 = auto)
 * @reserved: padding, must be zero
 */
struct ssdfs_fdp_info {
	__u16 streams_count;
	__u8  inode_stream;
	__u8  reserved;
};

/************************************************************************
 *                           IOCTL commands                             *
 ************************************************************************/

#define SSDFS_IOCTL_MAGIC 0xdf

/*
 * SSDFS_IOC_DO_TESTING - run internal testing
 */
#define SSDFS_IOC_DO_TESTING		_IOW(SSDFS_IOCTL_MAGIC, 1, \
					     struct ssdfs_testing_environment)

/*
 * Snapshot related IOCTLs
 */
#define SSDFS_IOC_CREATE_SNAPSHOT	_IOW(SSDFS_IOCTL_MAGIC, 2, \
					     struct ssdfs_snapshot_info)
#define SSDFS_IOC_LIST_SNAPSHOTS	_IOWR(SSDFS_IOCTL_MAGIC, 3, \
					     struct ssdfs_snapshot_info)
#define SSDFS_IOC_MODIFY_SNAPSHOT	_IOW(SSDFS_IOCTL_MAGIC, 4, \
					     struct ssdfs_snapshot_info)
#define SSDFS_IOC_REMOVE_SNAPSHOT	_IOW(SSDFS_IOCTL_MAGIC, 5, \
					     struct ssdfs_snapshot_info)
#define SSDFS_IOC_REMOVE_RANGE		_IOW(SSDFS_IOCTL_MAGIC, 6, \
					     struct ssdfs_snapshot_info)
#define SSDFS_IOC_SHOW_DETAILS		_IOWR(SSDFS_IOCTL_MAGIC, 7, \
					     struct ssdfs_snapshot_info)
#define SSDFS_IOC_LIST_SNAPSHOT_RULES	_IOWR(SSDFS_IOCTL_MAGIC, 8, \
					     struct ssdfs_snapshot_info)

/*
 * The tunefs related IOCTLs
 */
#define SSDFS_IOC_TUNEFS_GET_CONFIG	_IOR(SSDFS_IOCTL_MAGIC, 9, \
					     struct ssdfs_tunefs_options)
#define SSDFS_IOC_TUNEFS_SET_CONFIG	_IOWR(SSDFS_IOCTL_MAGIC, 10, \
					     struct ssdfs_tunefs_options)

/*
 * Force shutdown flags passed to SSDFS_IOC_SHUTDOWN.
 *
 * SSDFS_GOING_DOWN_DEFAULT  - write back all dirty data and metadata,
 *                             then mark filesystem as shut down.
 * SSDFS_GOING_DOWN_FULLSYNC - same as DEFAULT (alias).
 * SSDFS_GOING_DOWN_NOSYNC   - mark filesystem as shut down immediately
 *                             without flushing any data to disk.
 */
#define SSDFS_GOING_DOWN_DEFAULT	0x1
#define SSDFS_GOING_DOWN_FULLSYNC	0x2
#define SSDFS_GOING_DOWN_NOSYNC		0x4

/*
 * SSDFS_IOC_SHUTDOWN - force filesystem shutdown
 *
 * Accepts a __u32 flags argument (one of SSDFS_GOING_DOWN_*).
 * Requires CAP_SYS_ADMIN.
 */
#define SSDFS_IOC_SHUTDOWN		_IOR(SSDFS_IOCTL_MAGIC, 11, __u32)

/*
 * FDP (Flexible Data Placement) hint IOCTLs
 *
 * These IOCTLs allow user-space to participate in FDP placement decisions.
 * They have no effect on non-FDP devices.
 */

/*
 * SSDFS_IOC_SET_FDP_HINT - attach a FDP write-stream preference to an inode
 */
#define SSDFS_IOC_SET_FDP_HINT		_IOW(SSDFS_IOCTL_MAGIC, 12, \
					     struct ssdfs_fdp_hint)

/*
 * SSDFS_IOC_GET_FDP_INFO - query FDP capabilities and per-inode stream
 */
#define SSDFS_IOC_GET_FDP_INFO		_IOR(SSDFS_IOCTL_MAGIC, 13, \
					     struct ssdfs_fdp_info)

#endif /* _UAPI_LINUX_SSDFS_IOCTL_H */

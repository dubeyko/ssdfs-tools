/*
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 *
 * ssdfs-utils -- SSDFS file system utilities.
 *
 * include/ssdfs_tools.h - SSDFS tools' declarations.
 *
 * Copyright (c) 2020-2026 Viacheslav Dubeyko <slava@dubeyko.com>
 * All rights reserved.
 *              http://www.ssdfs.org/
 *
 * Authors: Viacheslav Dubeyko <slava@dubeyko.com>
 */

#ifndef _SSDFS_TOOLS_H
#define _SSDFS_TOOLS_H

#ifdef pr_fmt
#undef pr_fmt
#endif

#include "version.h"

#define pr_fmt(fmt) SSDFS_UTILS_VERSION ": " fmt

#include <zlib.h>
#include <sys/ioctl.h>
#include <time.h>

#include "kerncompat.h"
#include "ssdfs_abi.h"
#include "ssdfs_constants.h"
#include <linux/ssdfs_ioctl.h>

#define SSDFS_ERR(fmt, ...) \
	fprintf(stderr, pr_fmt("%s:%d:%s(): " fmt), \
		__FILE__, __LINE__, __func__, ##__VA_ARGS__)

#define SSDFS_WARN(fmt, ...) \
	fprintf(stderr, pr_fmt("WARNING: " fmt), ##__VA_ARGS__)

#define SSDFS_INFO(fmt, ...) \
	fprintf(stdout, fmt, ##__VA_ARGS__)

#define SSDFS_FILE_INFO(stream, fmt, ...) \
	fprintf(stream, fmt, ##__VA_ARGS__)

#define SSDFS_DBG(show, fmt, ...) \
	do { \
		if (show) { \
			fprintf(stderr, pr_fmt("%s:%d:%s(): " fmt), \
				__FILE__, __LINE__, __func__, ##__VA_ARGS__); \
		} \
	} while (0)

/*
 * struct ssdfs_nand_geometry - NAND geometry details
 * @erasesize: erase size in bytes
 * @writesize: NAND flash page size in bytes
 */
struct ssdfs_nand_geometry {
	u32 erasesize;
	u32 writesize;
};

/*
 * struct ssdfs_device_ops - operations set
 * @fd: file descriptor
 * @offset: offset in bytes
 * @size: size in bytes
 * @buf: pointer on data buffer
 * @erasesize: PEB size in bytes
 * @writesize: NAND flash page size in bytes
 * @info: NAND geometry details
 */
struct ssdfs_device_ops {
	/* read method */
	int (*read)(int fd, u64 offset, size_t size, void *buf, int is_debug);
	/* write method */
	int (*write)(int fd, struct ssdfs_nand_geometry *info,
		     u64 offset, size_t size, void *buf,
		     u32 *open_zones, int is_debug);
	/* erase method */
	int (*erase)(int fd, u64 offset, size_t size,
		     void *buf, size_t buf_size, int is_debug);
	/* check NAND features */
	int (*check_nand_geometry)(int fd, struct ssdfs_nand_geometry *info,
				   int is_debug);
	/* check PEB */
	int (*check_peb)(int fd, u64 offset, u32 erasesize,
			 int need_close_zone, int is_debug);
};

/*
 * struct ssdfs_environment - tool's environment
 * @show_info: show info messages
 * @show_debug: show debug messages
 * @fs_size: size in bytes of selected partition
 * @erase_size: PEB size in bytes
 * @seg_size: segment size in bytes
 * @fs_create_time: volume creation timestamp
 * @fs_uuid: volume UUID
 * @open_zones: number of open/active zones
 * @page_size: logical block size in bytes
 * @device_type: opened device type
 * @dev_name: name of device
 * @fd: device's file descriptor
 * @dev_ops: device's operations
 */
struct ssdfs_environment {
	int show_info;
	int show_debug;

	u64 fs_size;
	u32 erase_size;
	u32 seg_size;
	u64 fs_create_time;
	u8 fs_uuid[SSDFS_UUID_SIZE];
	u32 open_zones;
	u32 page_size;

	int device_type;
	const char *dev_name;
	int fd;
	const struct ssdfs_device_ops *dev_ops;
};

/*
 * struct ssdfs_peb_environment - PEB environment
 * @id: PEB's identification number
 * @pebs_count: count of PEBs in the range
 * @peb_size: PEB size in bytes
 * @log_offset: log offset in bytes
 * @log_size: log's size in bytes
 * @log_index: log index in chain
 * @logs_count: count of logs in the range
 * @log_pages: size of PEB's full log in pages
 * @create_time: PEB creation timestamp
 * @log_flags: current log's flags
 * @log_timestamp: current log's creation timestamp
 * @log_cno: current log's creation checkpoint
 */
struct ssdfs_peb_environment {
	u64 id;
	u64 pebs_count;
	u32 peb_size;

	u32 log_offset;
	u32 log_size;
	u32 log_index;
	u32 logs_count;

	u16 log_pages;
	u64 create_time;

	u32 log_flags;
	u64 log_timestamp;
	u64 log_cno;
};

/*
 * struct ssdfs_raw_buffer - raw buffer descriptor
 * @ptr: pointer on buffer
 * @size: buffer size
 */
struct ssdfs_raw_buffer {
	void *ptr;
	u32 size;
};

/*
 * struct ssdfs_raw_content_iterator - raw content iterator
 * @state: content state
 * @portion_offset: offset of block descriptors table's portion
 * @portion_size: size of portion in bytes
 * @fragment_index: index of fragment in portion
 * @fragment_size: size of fragment in bytes
 * @item_offset: item offset in bytes from area beginning
 * @item_size: item size in bytes
 */
struct ssdfs_raw_content_iterator {
	int state;

	u32 portion_offset;
	u32 portion_size;

	int fragment_index;
	u32 fragment_size;

	u32 item_offset;
	u32 item_size;
};

/*
 * Content states
 */
enum {
	SSDFS_RAW_AREA_CONTENT_UNKNOWN_STATE,
	SSDFS_RAW_AREA_CONTENT_ITERATOR_INITIALIZED,
	SSDFS_RAW_AREA_CONTENT_PROCESSED,
	SSDFS_RAW_AREA_CONTENT_STATE_MAX
};

/*
 * struct ssdfs_raw_area - raw area decriptor
 * @offset: area offset from PEB's beginning
 * @size: area size
 * @content.iter: iterator on current item
 * @content.metadata.raw_buffer: raw buffer
 * @content.metadata.blk_desc_hdr: block descriptors table header
 * @content.metadata.blk2off_tbl.hdr: block2offset table header
 * @content.metadata.blk2off_tbl.off_tbl_hdr: phys offsets table header
 * @content.uncompressed: decompressed content buffer
 * @content.delta: delta buffer
 */
struct ssdfs_raw_area {
	u64 offset;
	u32 size;

	struct {
		struct ssdfs_raw_content_iterator iter;

		union {
			u8 raw_buffer;
			struct ssdfs_area_block_table blk_desc_hdr;
			struct {
				struct ssdfs_blk2off_table_header hdr;
				struct ssdfs_phys_offset_table_header off_tbl_hdr;
			} blk2off_tbl;
		} metadata;

		struct ssdfs_raw_buffer uncompressed;
		struct ssdfs_raw_buffer delta;
	} content;
};

/*
 * struct ssdfs_raw_area_environment - raw area environment
 * @area: area descriptor
 * @buffer: buffer descriptor
 */
struct ssdfs_raw_area_environment {
	struct ssdfs_raw_area area;
	struct ssdfs_raw_buffer buffer;
};

/*
 * struct ssdfs_raw_dump_environment - raw dump environment
 * @peb_offset: PEB offset in bytes
 * @seg_hdr: segment header area
 * @desc: array of log's area descriptors
 * @content: extracted dump of data
 */
struct ssdfs_raw_dump_environment {
	u64 peb_offset;

	struct ssdfs_raw_area_environment seg_hdr;
	struct ssdfs_raw_area_environment desc[SSDFS_SEG_HDR_DESC_MAX];

	struct ssdfs_raw_buffer content;
};

#define SSDFS_CONTENT_BUFFER(area) \
	((struct ssdfs_raw_buffer *)(&area->content.uncompressed))
#define SSDFS_CONTENT_DELTA_BUFFER(area) \
	((struct ssdfs_raw_buffer *)(&area->content.delta))
#define SSDFS_CONTENT_ITER(area) \
	((struct ssdfs_raw_content_iterator *)(&area->content.iter))
#define SSDFS_CONTENT_BLK_DESC_HDR(area) \
	((struct ssdfs_area_block_table *)(&area->content.metadata.blk_desc_hdr))
#define SSDFS_RAW_SEG_HDR(dump_env) \
	((struct ssdfs_raw_buffer *)(&dump_env->seg_hdr.buffer))
#define SSDFS_RAW_AREA_ENV(dump_env, area_index) \
	((struct ssdfs_raw_area_environment *)(&dump_env->desc[area_index]))
#define SSDFS_COMPR_CONTENT(dump_env, area_index) \
	((struct ssdfs_raw_buffer *)(&SSDFS_RAW_AREA_ENV(dump_env, area_index)->buffer))
#define SSDFS_UNCOMPR_BUFFER(dump_env, area_index) \
	((struct ssdfs_raw_buffer *)(&SSDFS_RAW_AREA_ENV(dump_env, \
					area_index)->area.content.uncompressed))
#define SSDFS_DUMP_DATA(dump_env) \
	((struct ssdfs_raw_buffer *)(&dump_env->content))

union ssdfs_metadata_header {
	struct ssdfs_segment_header seg_hdr;
	struct ssdfs_partial_log_header pl_hdr;
	struct ssdfs_signature magic;
};

union ssdfs_metadata_footer {
	struct ssdfs_log_footer footer;
	struct ssdfs_partial_log_header pl_hdr;
	struct ssdfs_signature magic;
};

/*
 * struct ssdfs_folder_environment - output folder environment
 * @name: path to the folder
 * @fd: folder descriptor
 * @content.namelist: list of directory entries in the folder
 * @content.count: number of items in the list
 */
struct ssdfs_folder_environment {
	const char *name;
	int fd;

	struct {
		struct dirent **namelist;
		int count;
	} content;
};

/*
 * struct ssdfs_file_environment - data file environment
 * @fd: file descriptor
 * @inode_id: inode ID of processing file
 * @content.buffer: buffer for file's content
 * @content.size: buffer size in bytes
 */
struct ssdfs_file_environment {
	int fd;
	u64 inode_id;

	struct {
		u8 *buffer;
		size_t size;
	} content;
};

/*
 * struct ssdfs_metadata_peb_item - metadata PEB descriptor
 * @seg_id: segment ID
 * @leb_id: LEB ID
 * @peb_id: PEB ID
 * @type: PEB type
 * @index: PEB index in segment
 * @peb_creation_timestamp: PEB creation timestamp
 * @volume_creation_timestamp: volume creation timestamp
 */
struct ssdfs_metadata_peb_item {
	u64 seg_id;
	u64 leb_id;
	u64 peb_id;
	int type;
	u64 peb_creation_timestamp;
	u64 volume_creation_timestamp;
};

/*
 * struct ssdfs_metadata_map - metadata map
 * @array: metadata PEB descriptors array
 * @capacity: capacity of the array
 * @count: current number of items in the array
 */
struct ssdfs_metadata_map {
	struct ssdfs_metadata_peb_item *array;
	int capacity;
	int count;
};

/*
 * struct ssdfs_thread_state - thread state
 * @id: thread ID
 * @thread: thread descriptor
 * @err: code of error
 *
 * @base: basic environment
 * @peb: PEB environment
 * @raw_dump: raw dump environment
 * @output_folder: output folder environment
 * @checkpoint_folder: checkpoint folder environment
 * @data_file: data file environment
 * @timestamp: timestamp defining the state of files
 * @metadata_map: metadata map
 * @private_data: pointer on private data
 *
 * @name_buf: name buffer
 */
struct ssdfs_thread_state {
	unsigned int id;
	pthread_t thread;
	int err;

	struct ssdfs_environment base;
	struct ssdfs_peb_environment peb;
	struct ssdfs_raw_dump_environment raw_dump;
	struct ssdfs_folder_environment output_folder;
	struct ssdfs_folder_environment checkpoint_folder;
	struct ssdfs_file_environment data_file;
	struct ssdfs_time_range timestamp;
	struct ssdfs_metadata_map metadata_map;

	void *private_data;

	char name_buf[SSDFS_MAX_NAME_LEN + 1];
};

/*
 * struct ssdfs_threads_environment - threads environment
 * @jobs: thread state array
 * @capacity: capacity of the array
 * @requested_jobs: number of really requested jobs
 */
struct ssdfs_threads_environment {
	struct ssdfs_thread_state *jobs;
	unsigned int capacity;
	unsigned int requested_jobs;
};

/*
 * SSDFS IOCTL interface (testing, snapshots, tunefs, shutdown, FDP)
 * is declared in <linux/ssdfs_ioctl.h>. The include/linux/ssdfs_ioctl.h
 * and include/linux/ssdfs_fs.h are copies of the SSDFS driver's UAPI
 * headers. Please, don't edit them here (see scripts/check-uapi.sh).
 */

#define SSDFS_SEG_HDR(ptr) \
	((struct ssdfs_segment_header *)(ptr))
#define SSDFS_PL_HDR(ptr) \
	((struct ssdfs_partial_log_header *)(ptr))
#define SSDFS_LOG_FOOTER(ptr) \
	((struct ssdfs_log_footer *)(ptr))

/* Inline methods */

static inline
void SSDFS_CREATE_CONTENT_ITERATOR(struct ssdfs_raw_content_iterator *iter)
{
	iter->portion_offset = U32_MAX;
	iter->portion_size = 0;
	iter->fragment_index = -1;
	iter->fragment_size = 0;
	iter->item_offset = U32_MAX;
	iter->item_size = 0;
	iter->state = SSDFS_RAW_AREA_CONTENT_UNKNOWN_STATE;
}

static inline
void SSDFS_INIT_CONTENT_ITERATOR(struct ssdfs_raw_content_iterator *iter,
				 u32 portion_offset,
				 u32 portion_size,
				 int fragment_index,
				 u32 fragment_size,
				 u32 item_offset,
				 u32 item_size)
{
	iter->portion_offset = portion_offset;
	iter->portion_size = portion_size;
	iter->fragment_index = fragment_index;
	iter->fragment_size = fragment_size;
	iter->item_offset = item_offset;
	iter->item_size = item_size;
	iter->state = SSDFS_RAW_AREA_CONTENT_ITERATOR_INITIALIZED;
}

static inline
int SSDFS_CONTENT_ITERATOR_INCREMENT(struct ssdfs_raw_content_iterator *iter)
{
	switch (iter->state) {
	case SSDFS_RAW_AREA_CONTENT_ITERATOR_INITIALIZED:
		/* expected state */
		break;

	case SSDFS_RAW_AREA_CONTENT_PROCESSED:
		return -ENODATA;

	default:
		SSDFS_ERR("invalid iterator state %#x\n",
			  iter->state);
		return -EINVAL;
	}

	if ((iter->item_offset + iter->item_size) > iter->fragment_size) {
		SSDFS_ERR("invalid item size: "
			  "item_offset %u, item_size %u, "
			  "fragment_size %u\n",
			  iter->item_offset,
			  iter->item_size,
			  iter->fragment_size);
		return -ERANGE;
	}

	iter->item_offset += iter->item_size;

	if (iter->item_offset >= iter->fragment_size) {
		iter->state = SSDFS_RAW_AREA_CONTENT_PROCESSED;
		return -ENODATA;
	}

	return 0;
}

#define SSDFS_AREA_TYPE2INDEX(type)({ \
	int index; \
	switch (type) { \
	case SSDFS_LOG_BLK_DESC_AREA: \
		index = SSDFS_BLK_DESC_AREA_INDEX; \
		break; \
	case SSDFS_LOG_MAIN_AREA: \
		index = SSDFS_COLD_PAYLOAD_AREA_INDEX; \
		break; \
	case SSDFS_LOG_DIFFS_AREA: \
		index = SSDFS_WARM_PAYLOAD_AREA_INDEX; \
		break; \
	case SSDFS_LOG_JOURNAL_AREA: \
		index = SSDFS_HOT_PAYLOAD_AREA_INDEX; \
		break; \
	default: \
		BUG(); \
	}; \
	index; \
})

static inline
u32 SSDFS_AREA2BUFFER_SIZE(int area_index)
{
	u32 size = SSDFS_4KB;

	switch (area_index) {
//	case SSDFS_BLK_BMAP_INDEX:
//	case SSDFS_SNAPSHOT_RULES_AREA_INDEX:
//	case SSDFS_OFF_TABLE_INDEX:
//	case SSDFS_COLD_PAYLOAD_AREA_INDEX:
//	case SSDFS_WARM_PAYLOAD_AREA_INDEX:
//	case SSDFS_HOT_PAYLOAD_AREA_INDEX:
//	case SSDFS_BLK_DESC_AREA_INDEX:
//	case SSDFS_MAPTBL_CACHE_INDEX:
//	case SSDFS_LOG_FOOTER_INDEX:
//		break;

	default:
		/* do nothing */
		break;
	}

	return size;
}

static inline
void ssdfs_init_folder_environment(struct ssdfs_folder_environment *env)
{
	env->name = NULL;
	env->fd = -1;
	env->content.namelist = NULL;
	env->content.count = 0;
}

static inline
void ssdfs_init_file_environment(struct ssdfs_file_environment *env)
{
	env->fd = -1;
	env->inode_id = U64_MAX;
	env->content.buffer = NULL;
	env->content.size = 0;
}

static inline
int check_string(const char *str1, const char *str2)
{
	return strncasecmp(str1, str2, strlen(str2));
}

static inline
u64 detect_granularity(const char *str)
{
	if (check_string(str, SSDFS_256B_STRING) == 0)
		return SSDFS_256B;
	else if (check_string(str, SSDFS_512B_STRING) == 0)
		return SSDFS_512B;
	else if (check_string(str, SSDFS_1KB_STRING) == 0)
		return SSDFS_1KB;
	else if (check_string(str, SSDFS_2KB_STRING) == 0)
		return SSDFS_2KB;
	else if (check_string(str, SSDFS_4KB_STRING) == 0)
		return SSDFS_4KB;
	else if (check_string(str, SSDFS_8KB_STRING) == 0)
		return SSDFS_8KB;
	else if (check_string(str, SSDFS_16KB_STRING) == 0)
		return SSDFS_16KB;
	else if (check_string(str, SSDFS_32KB_STRING) == 0)
		return SSDFS_32KB;
	else if (check_string(str, SSDFS_64KB_STRING) == 0)
		return SSDFS_64KB;
	else if (check_string(str, SSDFS_128KB_STRING) == 0)
		return SSDFS_128KB;
	else if (check_string(str, SSDFS_256KB_STRING) == 0)
		return SSDFS_256KB;
	else if (check_string(str, SSDFS_512KB_STRING) == 0)
		return SSDFS_512KB;
	else if (check_string(str, SSDFS_1MB_STRING) == 0)
		return SSDFS_1MB;
	else if (check_string(str, SSDFS_2MB_STRING) == 0)
		return SSDFS_2MB;
	else if (check_string(str, SSDFS_4MB_STRING) == 0)
		return SSDFS_4MB;
	else if (check_string(str, SSDFS_8MB_STRING) == 0)
		return SSDFS_8MB;
	else if (check_string(str, SSDFS_16MB_STRING) == 0)
		return SSDFS_16MB;
	else if (check_string(str, SSDFS_32MB_STRING) == 0)
		return SSDFS_32MB;
	else if (check_string(str, SSDFS_64MB_STRING) == 0)
		return SSDFS_64MB;
	else if (check_string(str, SSDFS_128MB_STRING) == 0)
		return SSDFS_128MB;
	else if (check_string(str, SSDFS_256MB_STRING) == 0)
		return SSDFS_256MB;
	else if (check_string(str, SSDFS_512MB_STRING) == 0)
		return SSDFS_512MB;
	else if (check_string(str, SSDFS_1GB_STRING) == 0)
		return SSDFS_1GB;
	else if (check_string(str, SSDFS_2GB_STRING) == 0)
		return SSDFS_2GB;
	else if (check_string(str, SSDFS_8GB_STRING) == 0)
		return SSDFS_8GB;
	else if (check_string(str, SSDFS_16GB_STRING) == 0)
		return SSDFS_16GB;
	else if (check_string(str, SSDFS_32GB_STRING) == 0)
		return SSDFS_32GB;
	else if (check_string(str, SSDFS_64GB_STRING) == 0)
		return SSDFS_64GB;

	return U64_MAX;
}

static inline
int __check_pagesize(int pagesize)
{
	switch (pagesize) {
	case SSDFS_4KB:
	case SSDFS_8KB:
	case SSDFS_16KB:
	case SSDFS_32KB:
		/* do nothing: proper value */
		break;

	default:
		SSDFS_ERR("Unsupported page size %d. "
			  "Please, use 4KB, 8KB, 16KB, 32KB.\n",
			  pagesize);
		return -EOPNOTSUPP;
	}

	return 0;
}

static inline
int __check_segsize(u64 segsize)
{
	switch (segsize) {
	case SSDFS_128KB:
	case SSDFS_256KB:
	case SSDFS_512KB:
	case SSDFS_1MB:
	case SSDFS_2MB:
	case SSDFS_4MB:
	case SSDFS_8MB:
	case SSDFS_16MB:
	case SSDFS_32MB:
	case SSDFS_64MB:
	case SSDFS_128MB:
	case SSDFS_256MB:
	case SSDFS_512MB:
	case SSDFS_1GB:
	case SSDFS_2GB:
	case SSDFS_4GB:
	case SSDFS_8GB:
	case SSDFS_16GB:
	case SSDFS_32GB:
	case SSDFS_64GB:
		/* do nothing: proper value */
		break;

	default:
		SSDFS_ERR("Unsupported segment size %llu.\n",
			  segsize);
		return -EOPNOTSUPP;
	}

	return 0;
}

static inline
int __check_erasesize(u64 erasesize)
{
	switch (erasesize) {
	case SSDFS_128KB:
	case SSDFS_256KB:
	case SSDFS_512KB:
	case SSDFS_1MB:
	case SSDFS_2MB:
	case SSDFS_4MB:
	case SSDFS_8MB:
	case SSDFS_16MB:
	case SSDFS_32MB:
	case SSDFS_64MB:
	case SSDFS_128MB:
	case SSDFS_256MB:
	case SSDFS_512MB:
	case SSDFS_1GB:
	case SSDFS_2GB:
		/* do nothing: proper value */
		break;

	default:
		SSDFS_ERR("Unsupported erase size %llu.\n",
			  erasesize);
		return -EOPNOTSUPP;
	}

	return 0;
}

/* API declarations */

/* lib/ssdfs_common.c */
const char *uuid_string(const unsigned char *uuid);
__le32 ssdfs_crc32_le(void *data, size_t len);
int ssdfs_calculate_csum(struct ssdfs_metadata_check *check,
			 void *buf, size_t buf_size);
int is_csum_valid(struct ssdfs_metadata_check *check,
		   void *buf, size_t buf_size);
int open_device(struct ssdfs_environment *env, u32 flags);
int ssdfs_pread(int fd, u64 offset, size_t size, void *buf);
int ssdfs_pwrite(int fd, u64 offset, size_t size, void *buf);
u64 ssdfs_current_time_in_nanoseconds(void);
char *ssdfs_nanoseconds_to_time(u64 nanoseconds);
void ssdfs_nanoseconds_to_localtime(u64 nanoseconds,
				    struct tm *local_time);
int is_zoned_device(int fd);
int ssdfs_create_raw_buffer(struct ssdfs_raw_buffer *buf,
			    size_t buf_size);
int ssdfs_create_raw_area(struct ssdfs_raw_area *area,
			  u64 offset, u32 size);
int ssdfs_create_raw_area_environment(struct ssdfs_raw_area_environment *env,
				      u64 area_offset, u32 area_size,
				      size_t raw_buffer_size);
int ssdfs_create_raw_dump_environment(struct ssdfs_environment *env,
				struct ssdfs_raw_dump_environment *raw_dump);
void ssdfs_destroy_raw_buffer(struct ssdfs_raw_buffer *buf);
void ssdfs_destroy_raw_area(struct ssdfs_raw_area *area);
void ssdfs_destroy_raw_area_environment(struct ssdfs_raw_area_environment *env);
void ssdfs_destroy_raw_dump_environment(struct ssdfs_raw_dump_environment *env);
int ssdfs_read_area_content(struct ssdfs_environment *env,
			      u64 peb_id, u32 peb_size,
			      u32 area_offset, u32 size,
			      void *buf);
int ssdfs_read_blk_desc_array(struct ssdfs_environment *env,
			      u64 peb_id, u32 peb_size,
			      u32 area_offset, u32 size,
			      void *buf);
int ssdfs_read_blk2off_table(struct ssdfs_environment *env,
			     u64 peb_id, u32 peb_size,
			     u32 area_offset, u32 size,
			     void *buf);
int ssdfs_read_block_bitmap(struct ssdfs_environment *env,
			    u64 peb_id, u32 peb_size,
			    u32 area_offset, u32 size,
			    void *buf);
int ssdfs_read_mapping_table_cache(struct ssdfs_environment *env,
				   u64 peb_id, u32 peb_size,
				   u32 area_offset, u32 size,
				   void *buf);
int ssdfs_read_log_footer(struct ssdfs_environment *env,
			  u64 peb_id, u32 peb_size,
			  u32 area_offset, u32 size,
			  void *buf);
int ssdfs_read_partial_log_footer(struct ssdfs_environment *env,
				  u64 peb_id, u32 peb_size,
				  u32 area_offset, u32 size,
				  void *buf);
int ssdfs_read_segment_header(struct ssdfs_environment *env,
			      u64 peb_id, u32 peb_size,
			      u32 log_offset, u32 size,
			      void *buf);
int ssdfs_read_partial_log_header(struct ssdfs_environment *env,
				  u64 peb_id, u32 peb_size,
				  u32 log_offset, u32 size,
				  void *buf);
int ssdfs_find_any_valid_peb(struct ssdfs_environment *env,
			     struct ssdfs_segment_header *hdr);
int ssdfs_scan_device_for_valid_peb(struct ssdfs_environment *env,
				    struct ssdfs_segment_header *hdr);

/* lib/compression.c */

/*
 * Worst case of LZO1X compressed size (see LZO.FAQ of liblzo2).
 * lzo1x_1_compress() doesn't check the capacity of output buffer,
 * so the buffer has to be at least of this size. The extra 2 bytes
 * match lzo1x_worst_compress() of the kernel. LZO is the most
 * demanding among the supported compression types.
 */
#define SSDFS_LZO_WORST_COMPRESS(size) \
	((size) + ((size) / 16) + 64 + 3 + 2)

int ssdfs_zlib_compress(unsigned char *data_in,
			unsigned char *cdata_out,
			u32 *srclen, u32 *destlen,
			int is_debug);
int ssdfs_zlib_decompress(unsigned char *cdata_in,
			  unsigned char *data_out,
			  u32 srclen, u32 destlen,
			  int is_debug);
int ssdfs_lzo_compress(unsigned char *data_in,
		       unsigned char *cdata_out,
		       u32 *srclen, u32 *destlen,
		       int is_debug);
int ssdfs_lzo_decompress(unsigned char *cdata_in,
			 unsigned char *data_out,
			 u32 srclen, u32 destlen,
			 int is_debug);
int ssdfs_lz4_compress(unsigned char *data_in,
		       unsigned char *cdata_out,
		       u32 *srclen, u32 *destlen,
		       int is_debug);
int ssdfs_lz4_decompress(unsigned char *cdata_in,
			 unsigned char *data_out,
			 u32 srclen, u32 destlen,
			 int is_debug);
int ssdfs_zstd_compress(unsigned char *data_in,
			unsigned char *cdata_out,
			u32 *srclen, u32 *destlen,
			int is_debug);
int ssdfs_zstd_decompress(unsigned char *cdata_in,
			  unsigned char *data_out,
			  u32 srclen, u32 destlen,
			  int is_debug);

/* lib/mtd_readwrite.c */
int mtd_read(int fd, u64 offset, size_t size, void *buf, int is_debug);
int mtd_write(int fd, struct ssdfs_nand_geometry *info,
		u64 offset, size_t size, void *buf,
		u32 *open_zones, int is_debug);
int mtd_erase(int fd, u64 offset, size_t size,
		void *buf, size_t buf_size, int is_debug);
int mtd_check_nand_geometry(int fd, struct ssdfs_nand_geometry *info,
			    int is_debug);
int mtd_check_peb(int fd, u64 offset, u32 erasesize,
		  int need_close_zone, int is_debug);

/* lib/bdev_readwrite.c */
int bdev_read(int fd, u64 offset, size_t size, void *buf, int is_debug);
int bdev_write(int fd, struct ssdfs_nand_geometry *info,
		u64 offset, size_t size, void *buf,
		u32 *open_zones, int is_debug);
int bdev_erase(int fd, u64 offset, size_t size,
		void *buf, size_t buf_size, int is_debug);
int bdev_check_nand_geometry(int fd, struct ssdfs_nand_geometry *info,
			     int is_debug);
int bdev_check_peb(int fd, u64 offset, u32 erasesize,
		   int need_close_zone, int is_debug);

/* lib/zns_readwrite.c */
int zns_read(int fd, u64 offset, size_t size, void *buf, int is_debug);
int zns_write(int fd, struct ssdfs_nand_geometry *info,
		u64 offset, size_t size, void *buf,
		u32 *open_zones, int is_debug);
int zns_erase(int fd, u64 offset, size_t size,
		void *buf, size_t buf_size, int is_debug);
int zns_check_nand_geometry(int fd, struct ssdfs_nand_geometry *info,
			    int is_debug);
int zns_check_peb(int fd, u64 offset, u32 erasesize,
		  int need_close_zone, int is_debug);
int zns_is_conventional_peb(int fd, u64 offset, int is_debug);

static const struct ssdfs_device_ops mtd_ops = {
	.read = mtd_read,
	.write = mtd_write,
	.erase = mtd_erase,
	.check_nand_geometry = mtd_check_nand_geometry,
	.check_peb = mtd_check_peb,
};

static const struct ssdfs_device_ops bdev_ops = {
	.read = bdev_read,
	.write = bdev_write,
	.erase = bdev_erase,
	.check_nand_geometry = bdev_check_nand_geometry,
	.check_peb = bdev_check_peb,
};

static const struct ssdfs_device_ops zns_ops = {
	.read = zns_read,
	.write = zns_write,
	.erase = zns_erase,
	.check_nand_geometry = zns_check_nand_geometry,
	.check_peb = zns_check_peb,
};

#endif /* _SSDFS_TOOLS_H */

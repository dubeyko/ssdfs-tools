#!/bin/bash
# SPDX-License-Identifier: BSD-3-Clause-Clear
#
# Executed inside the VM (as root): SSDFS under memory pressure.
#
# The goal is to exercise the memory allocations of SSDFS while
# the memory reclaim is active. If SSDFS allocates memory with
# __GFP_FS while it holds own locks, then the reclaim can recurse
# into the file system (inode eviction, shrinkers) and deadlock.
# The test keeps the free memory near the low watermark during
# the file system workload:
#   (1) memory hog: anonymous memory is allocated up to
#       RESERVE_MB of available memory and partially released
#       in cycle (no swap: the reclaim has to take page cache
#       and slab objects);
#   (2) cache dropper: the inodes/dentries are evicted
#       (drop_caches) in cycle;
#   (3) workers: create/write/fsync/overwrite/truncate/rename/
#       unlink files, directories with small files, xattrs;
#       the workers are placed into memory cgroup with
#       MEMCG_MAX limit (if memory controller is available),
#       so the workers make the direct reclaim themselves;
#   (4) snapshot worker: snapshotfs.ssdfs creates snapshots.
# Then the content of the preserved files is checked (under
# memory pressure, after umount/mount).
#
# The test detects:
#   - stuck workers, sync or umount (deadlock);
#   - corrupted file content;
#   - kernel warnings: BUG, WARNING, lockdep reports (the kernel
#     with CONFIG_PROVE_LOCKING reports the __GFP_FS allocations
#     under the locks that are taken by the reclaim, even if
#     the deadlock has not happened), hung tasks
#     (CONFIG_DETECT_HUNG_TASK), OOM killing of other process
#     than the memory hog.
# The test checks that the reclaim has really happened
# (pgscan_* counters of /proc/vmstat).
#
# Usage: guest-mempressure.sh <device> <log dir>
#
# Environment:
#   MKFS_OPTS  - options of mkfs.ssdfs
#   TOOLS_DIR  - ssdfs-tools build (default: this source tree)
#   DURATION   - workload duration in seconds (default: 120)
#   WORKERS    - number of workers (default: 4)
#   RESERVE_MB - available memory left by memory hog (default: 32)
#   MEMCG_MAX  - memory limit of workers' cgroup (default: 64M,
#                0 - don't use memory cgroup)
#
# Output: PASS/FAIL/INFO lines and the final "SSDFS-TEST: PASS|FAIL"
# line. Kernel log: <log dir>/mempressure-dmesg.log
#

DEV="$1"
LOG_DIR="$2"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TOOLS_ROOT="${TOOLS_DIR:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
TOOLS="$TOOLS_ROOT/sbin"
MKFS="$TOOLS/mkfs.ssdfs/mkfs.ssdfs"
SNAPSHOTFS="$TOOLS/snapshotfs.ssdfs/snapshotfs.ssdfs"
MNT=/tmp/ssdfs-mnt
MKFS_OPTS="${MKFS_OPTS:-}"
DURATION="${DURATION:-120}"
WORKERS="${WORKERS:-4}"
RESERVE_MB="${RESERVE_MB:-32}"
MEMCG_MAX="${MEMCG_MAX:-64M}"
CGROUP=/sys/fs/cgroup/ssdfs-mempressure
STATE=/tmp/ssdfs-mempressure
DMESG_LOG="$LOG_DIR/mempressure-dmesg.log"
FAILED=0
BG_PIDS=""

step() {
	echo
	echo "===== STEP: $1 ====="
}

check() {
	local desc="$1"
	shift

	if "$@"; then
		echo "PASS: $desc"
	else
		echo "FAIL: $desc"
		FAILED=1
	fi
}

stop_background() {
	local pid

	touch "$STATE/stop"
	for pid in $BG_PIDS; do
		kill "$pid" 2>/dev/null
	done
	for pid in $BG_PIDS; do
		wait "$pid" 2>/dev/null
	done
	BG_PIDS=""
	pkill -f ssdfs-mempressure-hog 2>/dev/null
}

# The test is stuck: save the state of blocked tasks and stop
fail_stuck() {
	echo "FAIL: $1 (possible deadlock)"
	echo w > /proc/sysrq-trigger 2>/dev/null
	sleep 2
	dmesg > "$DMESG_LOG" 2>&1
	echo "INFO: blocked tasks are saved in $DMESG_LOG"
	echo "SSDFS-TEST: FAIL at $1"
	exit 1
}

do_mount() {
	mount -t ssdfs "$DEV" "$MNT" && return 0
	echo "FAIL: mount ($1)"
	echo "SSDFS-TEST: FAIL at mount ($1)"
	dmesg > "$DMESG_LOG" 2>&1
	exit 1
}

do_umount() {
	timeout 300 sync || fail_stuck "sync before umount ($1)"
	if timeout 300 umount "$MNT"; then
		echo "PASS: umount ($1)"
	else
		fail_stuck "umount ($1)"
	fi
}

vmstat_sum() {
	awk -v re="$1" '$1 ~ re { sum += $2 } END { print sum + 0 }' \
		/proc/vmstat
}

# Memory hog: keeps MemAvailable near RESERVE_MB
start_hog() {
	(
		echo 1000 > /proc/self/oom_score_adj
		while [ ! -e "$STATE/stop" ]; do
			(exec -a ssdfs-mempressure-hog python3 - \
				"$RESERVE_MB" "$STATE/stop") <<'EOF'
import os, sys, time
reserve = int(sys.argv[1]) * 1024
stop = sys.argv[2]
chunk = 4 << 20
chunks = []

def available():
    with open("/proc/meminfo") as f:
        for line in f:
            if line.startswith("MemAvailable:"):
                return int(line.split()[1])
    return 0

while not os.path.exists(stop):
    if available() > reserve + chunk // 1024:
        b = bytearray(chunk)
        for i in range(0, chunk, 4096):
            b[i] = 1
        chunks.append(b)
    else:
        # release a part: the workload allocates again
        del chunks[:max(1, len(chunks) // 8)]
        time.sleep(0.2)
EOF
		done
	) &
	BG_PIDS="$BG_PIDS $!"
}

# Evict inodes/dentries (inode eviction of SSDFS)
start_cache_dropper() {
	(
		local n=0

		while [ ! -e "$STATE/stop" ]; do
			n=$((n + 1))
			if [ $((n % 10)) -eq 0 ]; then
				echo 3 > /proc/sys/vm/drop_caches
			else
				echo 2 > /proc/sys/vm/drop_caches
			fi
			sleep 0.5
		done
	) &
	BG_PIDS="$BG_PIDS $!"
}

enter_cgroup() {
	if [ -d "$CGROUP" ]; then
		echo "$BASHPID" > "$CGROUP/cgroup.procs" 2>/dev/null
	fi
}

setup_cgroup() {
	if [ "$MEMCG_MAX" = "0" ]; then
		echo "INFO: memory cgroup is disabled (MEMCG_MAX=0)"
		return
	fi

	if [ ! -e /sys/fs/cgroup/cgroup.controllers ]; then
		mount -t cgroup2 none /sys/fs/cgroup 2>/dev/null
	fi

	if ! grep -qw memory /sys/fs/cgroup/cgroup.controllers 2>/dev/null; then
		echo "INFO: no memory controller (CONFIG_MEMCG), " \
		     "global memory pressure only"
		return
	fi

	echo "+memory" > /sys/fs/cgroup/cgroup.subtree_control 2>/dev/null
	mkdir -p "$CGROUP"
	if echo "$MEMCG_MAX" > "$CGROUP/memory.max"; then
		echo "INFO: workers' memory cgroup limit $MEMCG_MAX"
	else
		rmdir "$CGROUP"
		echo "INFO: fail to set memory cgroup limit"
	fi
}

cleanup_cgroup() {
	[ -d "$CGROUP" ] && rmdir "$CGROUP" 2>/dev/null
}

# Volume usage in percents
volume_usage() {
	df --output=pcent "$MNT" | tail -1 | tr -dc '0-9'
}

# Preserved files: <worker dir>/keep-*, checksums in <state>/<id>.md5
worker() {
	local id="$1"
	local dir="$MNT/w$id"
	local sums="$STATE/$id.md5"
	local n=0 size f

	enter_cgroup
	mkdir -p "$dir/small" "$dir/tmp"
	: > "$sums"

	while [ ! -e "$STATE/stop" ]; do
		n=$((n + 1))

		# preserved file (verified at the end)
		size=$(( (RANDOM % 1024 + 1) * 4096 ))
		f="$dir/keep-$n"
		head -c "$size" /dev/urandom > "$f.new" || break
		mv "$f.new" "$f"
		sync "$f"
		md5sum "$f" >> "$sums"

		# temporary file: overwrite, append, truncate, xattr
		f="$dir/tmp/t-$n"
		head -c $(( (RANDOM % 256 + 1) * 4096 )) /dev/urandom > "$f"
		dd if=/dev/urandom of="$f" bs=4096 count=8 \
			seek=$((RANDOM % 64)) conv=notrunc,fsync status=none
		head -c 65536 /dev/urandom >> "$f"
		truncate -s $(( (RANDOM % 128) * 4096 )) "$f"
		setfattr -n user.mp -v "worker-$id-$n" "$f" 2>/dev/null
		mv "$f" "$dir/tmp/r-$n"

		# directory with small files (dentries/inodes trees)
		if [ $((n % 5)) -eq 0 ]; then
			mkdir -p "$dir/small/d$n"
			for i in $(seq 1 64); do
				echo "$id-$n-$i" > "$dir/small/d$n/f$i"
			done
		fi

		# delete old temporary objects
		if [ $((n % 3)) -eq 0 ]; then
			rm -f "$dir/tmp/r-$((n - 2))"
			rm -rf "$dir/small/d$((n - 10))"
		fi

		# keep the volume below 60% of usage
		if [ "$(volume_usage)" -ge 60 ]; then
			for f in $(ls "$dir"/keep-* 2>/dev/null | \
				   head -n 16); do
				rm -f "$f"
				grep -vF "  $f" "$sums" > "$sums.tmp"
				mv "$sums.tmp" "$sums"
			done
			rm -f "$dir"/tmp/*
		fi
	done
}

snapshot_worker() {
	local n=0

	enter_cgroup
	while [ ! -e "$STATE/stop" ]; do
		n=$((n + 1))
		"$SNAPSHOTFS" -c "name=mp-$n" "$MNT" > /dev/null 2>&1 &&
			echo "$n" > "$STATE/snapshots"
		sync -f "$MNT"
		sleep 2
	done
}

verify_files() {
	local desc="$1"
	local id total=0 bad=0 count

	for id in $(seq 1 "$WORKERS"); do
		count=$(wc -l < "$STATE/$id.md5")
		total=$((total + count))
		if ! md5sum --quiet -c "$STATE/$id.md5" \
				> "$STATE/verify-$id.log" 2>&1; then
			bad=$((bad + $(grep -c 'FAILED' \
					"$STATE/verify-$id.log")))
		fi
	done

	echo "INFO: $desc: $total preserved files"
	check "file content $desc ($bad corrupted of $total)" \
		test "$bad" -eq 0 -a "$total" -gt 0
}

echo "kernel: $(uname -r), device: $DEV"
test -b "$DEV" || { echo "SSDFS-TEST: FAIL (no device)"; exit 1; }
command -v python3 > /dev/null || \
	{ echo "SSDFS-TEST: FAIL (no python3)"; exit 1; }
mkdir -p "$MNT" "$LOG_DIR"
rm -rf "$STATE"
mkdir -p "$STATE"
dmesg -C
echo 1 > /proc/sys/kernel/sysrq
if [ -e /proc/sys/kernel/hung_task_timeout_secs ]; then
	echo 60 > /proc/sys/kernel/hung_task_timeout_secs
	echo "INFO: hung task detection: 60 seconds"
fi
if [ -e /proc/lockdep ]; then
	echo "INFO: lockdep is enabled"
else
	echo "INFO: lockdep is disabled (CONFIG_PROVE_LOCKING)"
fi
echo "INFO: memory: $(awk '/MemTotal/ { print $2 / 1024 " MB" }' \
	/proc/meminfo), reserve $RESERVE_MB MB, duration $DURATION s, " \
	"workers $WORKERS"

step "create volume"
"$MKFS" -f $MKFS_OPTS "$DEV" > "$LOG_DIR/mempressure-mkfs.log" 2>&1 || {
	echo "SSDFS-TEST: FAIL at mkfs"
	exit 1
}
do_mount "fresh volume"
setup_cgroup

step "workload under memory pressure ($DURATION seconds)"
scan_before=$(vmstat_sum '^pgscan_(kswapd|direct)')
stall_before=$(vmstat_sum '^allocstall_')
start_hog
start_cache_dropper

WORKER_PIDS=""
for id in $(seq 1 "$WORKERS"); do
	worker "$id" &
	WORKER_PIDS="$WORKER_PIDS $!"
done
if [ -x "$SNAPSHOTFS" ]; then
	snapshot_worker &
	WORKER_PIDS="$WORKER_PIDS $!"
else
	echo "INFO: no $SNAPSHOTFS, snapshots are not created"
fi

sleep "$DURATION"
touch "$STATE/stop"

# The workers finish the current iteration
deadline=$((SECONDS + 300))
for pid in $WORKER_PIDS; do
	while kill -0 "$pid" 2>/dev/null; do
		[ $SECONDS -ge $deadline ] && fail_stuck "workers"
		sleep 1
	done
	wait "$pid"
done
echo "PASS: workers finished"
echo "INFO: snapshots created: $(cat "$STATE/snapshots" 2>/dev/null || \
	echo 0)"

# Memory pressure stays for sync and the first verification
stop_background
rm -f "$STATE/stop"
start_hog
start_cache_dropper
timeout 300 sync || fail_stuck "sync under memory pressure"
echo "PASS: sync under memory pressure"
echo 3 > /proc/sys/vm/drop_caches
verify_files "under memory pressure"
stop_background
cleanup_cgroup

scan_after=$(vmstat_sum '^pgscan_(kswapd|direct)')
stall_after=$(vmstat_sum '^allocstall_')
echo "INFO: scanned pages $((scan_after - scan_before)), " \
     "direct reclaim stalls $((stall_after - stall_before))"
check "memory reclaim was active" \
	test $((scan_after - scan_before)) -gt 0

step "umount, mount, verify"
do_umount "after workload"
do_mount "remount"
verify_files "after remount"
do_umount "after verification"

dmesg > "$DMESG_LOG" 2>&1

# The OOM killer report has call trace: the report is not a failure
# if the victim is the memory hog
oom_victims=$(grep -oE "Killed process [0-9]+ \([^)]*\)" "$DMESG_LOG" | \
	      grep -v "ssdfs-mempres\|python3" | wc -l)
oom_hog=$(grep -cE "Killed process [0-9]+ \((ssdfs-mempres|python3)" \
	  "$DMESG_LOG")
echo "INFO: OOM killer: memory hog $oom_hog times, other $oom_victims"
check "OOM killer has not killed the workload" test "$oom_victims" -eq 0

awk '/invoked oom-killer/ { skip = 1 }
     !skip { print }
     /Killed process|oom_reaper/ { skip = 0 }' "$DMESG_LOG" \
	> "$STATE/dmesg-no-oom.log"
PATTERN="BUG:|Oops|WARNING:|Call Trace|possible circular locking"
PATTERN="$PATTERN|inconsistent lock state|possible recursive locking"
PATTERN="$PATTERN|blocked for more than|lockdep"
PATTERN="$PATTERN|turning off the locking correctness validator"
if grep -qE "$PATTERN" "$STATE/dmesg-no-oom.log"; then
	echo "FAIL: kernel log"
	grep -E "$PATTERN|ssdfs.*(fail|corrupt)" \
		"$STATE/dmesg-no-oom.log" | head -20
	FAILED=1
else
	echo "PASS: kernel log clean"
fi

if [ $FAILED -eq 0 ]; then
	echo "SSDFS-TEST: PASS"
else
	echo "SSDFS-TEST: FAIL"
fi

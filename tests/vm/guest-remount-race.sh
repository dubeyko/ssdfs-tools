#!/bin/bash
# SPDX-License-Identifier: BSD-3-Clause-Clear
#
# Executed inside the VM (as root): race of file creation and
# remount into RW state. Every round re-creates the volume, mounts
# it in RO mode by the new mount API (no MNT_READONLY on the mount)
# and runs ssdfs-remount-race: a child process creates files while
# the volume is remounted into RW state (the deferred inodes btree
# is created during the remount). Every created file has to survive
# the remount, the kernel log has to be clean.
#
# Usage: guest-remount-race.sh <device> <log dir>
#
# Environment:
#   MKFS_OPTS - options of mkfs.ssdfs
#   TOOLS_DIR - ssdfs-tools build (default: this source tree)
#   DELAYS    - delays (usec) before the remount, one round per delay
#               (default: "0 0 0 100 300 1000 3000 0 0 0")
#
# Output: PASS/FAIL lines and the final "SSDFS-TEST: PASS|FAIL" line.
# Kernel log: <log dir>/remount-race-dmesg.log
#

DEV="$1"
LOG_DIR="$2"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TOOLS_ROOT="${TOOLS_DIR:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
MKFS="$TOOLS_ROOT/sbin/mkfs.ssdfs/mkfs.ssdfs"
RACE="$TOOLS_ROOT/tests/vm/ssdfs-remount-race"
MNT=/tmp/ssdfs-mnt
MKFS_OPTS="${MKFS_OPTS:-}"
DELAYS="${DELAYS:-0 0 0 100 300 1000 3000 0 0 0}"
FAILED=0

if [ -z "$DEV" ] || [ -z "$LOG_DIR" ]; then
	echo "Usage: $0 <device> <log dir>"
	exit 1
fi

if [ ! -x "$RACE" ]; then
	echo "SSDFS-TEST: FAIL ($RACE is not built)"
	exit 1
fi

mkdir -p "$MNT" "$LOG_DIR"
dmesg -C

for delay in $DELAYS; do
	# shellcheck disable=SC2086
	"$MKFS" -f $MKFS_OPTS "$DEV" >/dev/null 2>&1 || {
		echo "SSDFS-TEST: FAIL at mkfs"
		exit 1
	}

	out=$("$RACE" "$DEV" "$MNT" "$delay" 2>&1)
	rc=$?
	echo "delay $delay: $out"

	if [ $rc -ne 0 ]; then
		echo "FAIL: delay $delay: ssdfs-remount-race rc $rc"
		FAILED=1
		umount "$MNT" 2>/dev/null
		continue
	fi

	created=$(echo "$out" | sed -n 's/.*created \([0-9]*\).*/\1/p')

	sync
	umount "$MNT"
	if ! mount -t ssdfs "$DEV" "$MNT"; then
		echo "FAIL: delay $delay: mount after race"
		FAILED=1
		continue
	fi

	n=$(ls "$MNT" | wc -l)
	if [ "$n" = "$created" ]; then
		echo "PASS: delay $delay: $n files after remount"
	else
		echo "FAIL: delay $delay: $n files after remount, created $created"
		FAILED=1
	fi
	umount "$MNT"
done

dmesg > "$LOG_DIR/remount-race-dmesg.log" 2>&1
if grep -qE "BUG:|Oops|WARNING:|Call Trace|ssdfs.*(ERR|fail|invalid)" \
		"$LOG_DIR/remount-race-dmesg.log"; then
	echo "FAIL: kernel log"
	grep -E "BUG:|Oops|WARNING:|ssdfs.*(ERR|fail|invalid)" \
		"$LOG_DIR/remount-race-dmesg.log" | head -20
	FAILED=1
else
	echo "PASS: kernel log clean"
fi

if [ $FAILED -eq 0 ]; then
	echo "SSDFS-TEST: PASS"
else
	echo "SSDFS-TEST: FAIL"
fi

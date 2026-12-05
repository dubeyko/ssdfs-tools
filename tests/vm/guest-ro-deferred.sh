#!/bin/bash
# SPDX-License-Identifier: BSD-3-Clause-Clear
#
# Executed inside the VM (as root): check deferred creation of
# inodes btree. RO mount of a fresh volume (inline inodes btree)
# or of a volume with empty inodes btree defers the creation of
# generic btree until remount in RW mode:
#   (1) fresh volume: RO mount, root folder is readable, write is
#       refused, lookup of absent file, remount RW, create files,
#       check the files after remount;
#   (2) empty inodes btree (RW mount/umount without files): the same
#       steps as (1);
#   (3) RO mount and umount only, then RW mount and create a file.
#
# Usage: guest-ro-deferred.sh <device> <log dir>
#
# Environment:
#   MKFS_OPTS - options of mkfs.ssdfs
#   TOOLS_DIR - ssdfs-tools build (default: this source tree)
#
# Output: PASS/FAIL lines and the final "SSDFS-TEST: PASS|FAIL" line.
# Kernel log: <log dir>/ro-deferred-dmesg.log
#

DEV="$1"
LOG_DIR="$2"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TOOLS_ROOT="${TOOLS_DIR:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
MKFS="$TOOLS_ROOT/sbin/mkfs.ssdfs/mkfs.ssdfs"
MNT=/tmp/ssdfs-mnt
MKFS_OPTS="${MKFS_OPTS:-}"
FILES=200
FAILED=0

if [ -z "$DEV" ] || [ -z "$LOG_DIR" ]; then
	echo "Usage: $0 <device> <log dir>"
	exit 1
fi

pass() { echo "PASS: $*"; }
fail() { echo "FAIL: $*"; FAILED=1; }

mkfs_volume() {
	# shellcheck disable=SC2086
	"$MKFS" -f $MKFS_OPTS "$DEV" >/dev/null 2>&1 || {
		echo "SSDFS-TEST: FAIL at mkfs"
		exit 1
	}
}

run_case() {
	local name="$1"

	if ! mount -t ssdfs -o ro "$DEV" "$MNT"; then
		fail "$name: RO mount"
		return
	fi

	ls -la "$MNT" >/dev/null && pass "$name: root folder readable in RO" ||
		fail "$name: root folder readable in RO"
	(: > "$MNT/x") 2>/dev/null && fail "$name: write in RO succeeded" ||
		pass "$name: write in RO refused"
	ls "$MNT/absent" >/dev/null 2>&1 &&
		fail "$name: absent file found in RO" ||
		pass "$name: lookup of absent file in RO"

	if ! mount -o remount,rw "$MNT"; then
		fail "$name: remount RW"
		umount "$MNT"
		return
	fi
	pass "$name: remount RW"

	mkdir "$MNT/dir"
	for i in $(seq 1 $FILES); do
		echo "$i" > "$MNT/dir/f$i"
	done
	sync

	n=$(ls "$MNT/dir" | wc -l)
	[ "$n" = "$FILES" ] && pass "$name: $FILES files created" ||
		fail "$name: $n files created"

	umount "$MNT" || fail "$name: umount"
	if ! mount -t ssdfs "$DEV" "$MNT"; then
		fail "$name: mount after RW remount"
		return
	fi

	n=$(ls "$MNT/dir" | wc -l)
	if [ "$n" = "$FILES" ] && [ "$(cat "$MNT/dir/f77")" = 77 ]; then
		pass "$name: files after remount"
	else
		fail "$name: $n files after remount"
	fi

	rm -rf "$MNT/dir"
	umount "$MNT"
}

mkdir -p "$MNT" "$LOG_DIR"
dmesg -C

# (1) fresh volume: inline inodes btree
mkfs_volume
run_case fresh

# (2) empty generic inodes btree
mkfs_volume
mount -t ssdfs "$DEV" "$MNT" && umount "$MNT"
run_case empty

# (3) RO mount/umount only, then RW mount
mkfs_volume
if mount -t ssdfs -o ro "$DEV" "$MNT" && ls "$MNT" >/dev/null &&
   umount "$MNT"; then
	pass "ro-only: RO mount/umount"
else
	fail "ro-only: RO mount/umount"
fi
if mount -t ssdfs "$DEV" "$MNT" && touch "$MNT/a" && umount "$MNT" &&
   mount -t ssdfs "$DEV" "$MNT" && [ -e "$MNT/a" ]; then
	pass "ro-only: RW mount after RO mount"
else
	fail "ro-only: RW mount after RO mount"
fi
umount "$MNT" 2>/dev/null

dmesg > "$LOG_DIR/ro-deferred-dmesg.log" 2>&1
if grep -qE "BUG:|Oops|WARNING:|Call Trace|ssdfs.*(ERR|fail|invalid)" \
		"$LOG_DIR/ro-deferred-dmesg.log"; then
	echo "FAIL: kernel log"
	grep -E "BUG:|Oops|WARNING:|ssdfs.*(ERR|fail|invalid)" \
		"$LOG_DIR/ro-deferred-dmesg.log" | head -20
	FAILED=1
else
	echo "PASS: kernel log clean"
fi

if [ $FAILED -eq 0 ]; then
	echo "SSDFS-TEST: PASS"
else
	echo "SSDFS-TEST: FAIL"
fi

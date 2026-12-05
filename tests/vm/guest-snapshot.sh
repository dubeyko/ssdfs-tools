#!/bin/bash
# SPDX-License-Identifier: BSD-3-Clause-Clear
#
# Executed inside the VM (as root): check SSDFS snapshots subsystem
# (snapshot IOCTLs and snapshotfs.ssdfs utility):
#   (1) create, list, list rules, persistence after remount;
#   (2) modify and remove snapshot by UUID;
#   (3) remove range of snapshots, empty tree after remount;
#   (4) remove all snapshots one by one, create after remount;
#   (5) snapshot rules: persistence after remount (UUID, threshold,
#       number of snapshots, expiration), modify with undefined
#       threshold, infinite threshold, remove rule by UUID;
#   (6) rolling window of the rule with infinite threshold
#       (SYNCFS frequency, WEEK expiration: 168 snapshots);
#   (7) snapshotfs.ssdfs: create, list (size query), show details,
#       remove by UUID, invalid UUID.
#
# Usage: guest-snapshot.sh <device> <log dir>
#
# Environment:
#   MKFS_OPTS - options of mkfs.ssdfs
#   TOOLS_DIR - ssdfs-tools build (default: this source tree)
#
# Output: PASS/FAIL lines and the final "SSDFS-TEST: PASS|FAIL" line.
# Kernel log: <log dir>/snapshot-dmesg.log
#

DEV="$1"
LOG_DIR="$2"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TOOLS_ROOT="${TOOLS_DIR:-$(cd "$SCRIPT_DIR/../.." && pwd)}"
TOOLS="$TOOLS_ROOT/sbin"
MKFS="$TOOLS/mkfs.ssdfs/mkfs.ssdfs"
SNAPSHOTFS="$TOOLS/snapshotfs.ssdfs/snapshotfs.ssdfs"
SNAP_TEST="$TOOLS_ROOT/tests/vm/ssdfs-snapshot-test"
MNT=/tmp/ssdfs-mnt
MKFS_OPTS="${MKFS_OPTS:-}"
FAILED=0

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

snap_test() {
	"$SNAP_TEST" "$MNT" "$@" || FAILED=1
}

do_mount() {
	mount -t ssdfs "$DEV" "$MNT" && return 0
	echo "FAIL: mount ($1)"
	echo "SSDFS-TEST: FAIL at mount ($1)"
	dmesg > "$LOG_DIR/snapshot-dmesg.log" 2>&1
	exit 1
}

do_umount() {
	sync
	if timeout 120 umount "$MNT"; then
		echo "PASS: umount ($1)"
	else
		echo "FAIL: umount ($1)"
		echo "SSDFS-TEST: FAIL at umount ($1)"
		dmesg > "$LOG_DIR/snapshot-dmesg.log" 2>&1
		exit 1
	fi
}

new_volume() {
	"$MKFS" -f $MKFS_OPTS "$DEV" > "$LOG_DIR/snapshot-mkfs.log" 2>&1 || {
		echo "SSDFS-TEST: FAIL at mkfs"
		exit 1
	}
}

# UUID of the first snapshot rule
rule_uuid() {
	"$SNAP_TEST" "$MNT" rules -1 | \
		awk '/^INFO: rule\[0\] uuid / { sub(",", "", $4); print $4; exit }'
}

# number of snapshots
snap_count() {
	"$SNAP_TEST" "$MNT" list -1 | grep -c '^INFO: snapshot\['
}

# number of snapshots shown by snapshotfs.ssdfs -l
cli_count() {
	"$SNAPSHOTFS" -l "${1:-mode=READ_ONLY}" "$MNT" | \
		grep -cE '^[0-9]{4}-[0-9]{2}-[0-9]{2} '
}

# UUID of the first snapshot shown by snapshotfs.ssdfs -l
cli_first_uuid() {
	"$SNAPSHOTFS" -l max-number=1 "$MNT" | \
		awk '/^[0-9]{4}-[0-9]{2}-[0-9]{2} / { print $3; exit }'
}

echo "kernel: $(uname -r), device: $DEV"
test -b "$DEV" || { echo "SSDFS-TEST: FAIL (no device)"; exit 1; }
test -x "$SNAP_TEST" || { echo "SSDFS-TEST: FAIL (no $SNAP_TEST)"; exit 1; }
test -x "$SNAPSHOTFS" || { echo "SSDFS-TEST: FAIL (no $SNAPSHOTFS)"; exit 1; }
mkdir -p "$MNT" "$LOG_DIR"
dmesg -C

step "create, list, rules"
new_volume
do_mount "fresh volume"
echo data > "$MNT/file1"
sync
snap_test list 0
snap_test rules 0
snap_test create
snap_test list 4
snap_test rules 1
snap_test truncate
do_umount "after create"

step "persistence after remount, modify, remove"
do_mount "remount 1"
snap_test list 4
snap_test truncate
snap_test modify
snap_test remove
do_umount "after modify/remove"

step "remove range, empty tree after remount"
do_mount "remount 2"
snap_test list 3
snap_test rmrange
do_umount "after remove range"
do_mount "remount 3"
snap_test list 0
check "data readable" grep -q data "$MNT/file1"
do_umount "after remount 3"

step "remove all snapshots one by one"
new_volume
do_mount "fresh volume 2"
snap_test create
do_umount "after create 2"
do_mount "remount 4"
snap_test rmeach
do_umount "after rmeach"
do_mount "remount 5"
snap_test list 0
snap_test create
snap_test list 3
do_umount "after create in empty tree"

step "snapshot rules persistence"
new_volume
do_mount "fresh volume (rules)"
snap_test rule 100
snap_test rulecheck 100 1
uuid1=$(rule_uuid)
echo "INFO: rule UUID $uuid1"
check "rule has non-zero UUID" \
	test -n "$uuid1" -a "$uuid1" != "00000000-0000-0000-0000-000000000000"
do_umount "with rule"
do_mount "remount (rules) 1"
snap_test rulecheck 100 2
uuid2=$(rule_uuid)
check "rule UUID is kept after remount ($uuid2)" test "$uuid1" = "$uuid2"
snap_test modrule
snap_test rulecheck 100 2 1
do_umount "after modrule"
do_mount "remount (rules) 2"
snap_test rulecheck 100 3 1
n1=$(snap_count)
snap_test rmrule
sync
sleep 1	# snapshots are added by the snapshots thread
n2=$(snap_count)
check "removed rule doesn't create snapshots ($n1 -> $n2)" test "$n1" -eq "$n2"
do_umount "after rmrule"
do_mount "remount (rules) 3"
snap_test rules 0
do_umount "without rules"

step "snapshot rule with infinite threshold"
new_volume
do_mount "fresh volume (infinite rule)"
snap_test rule 65535
n1=$(snap_count)
for i in 1 2 3; do echo "$i" > "$MNT/file-$i"; sync; done
sleep 1	# snapshots are added by the snapshots thread
n2=$(snap_count)
check "infinite rule creates snapshots on syncfs ($n1 -> $n2)" \
	test "$n2" -ge $((n1 + 3))
snap_test rulecheck 65535 4
do_umount "with infinite rule"
do_mount "remount (infinite rule)"
snap_test rulecheck 65535 5
snap_test rmrule
do_umount "after infinite rule"

step "rolling window of infinite rule"
# SYNCFS frequency is considered as HOUR: WEEK expiration -> 168 snapshots
WINDOW=168
new_volume
do_mount "fresh volume (rolling window)"
snap_test rule 65535 1
sleep 1	# snapshots are added by the snapshots thread
first=$("$SNAP_TEST" "$MNT" rulewindow 1 | \
	awk '/oldest rule.s snapshot uuid/ { print $NF }')
echo "INFO: first rule's snapshot $first"
for i in $(seq 1 $((WINDOW + 12))); do sync; done
sleep 1
sync	# the window could be exceeded by queued snapshots
sleep 1
snap_test rulewindow $WINDOW
oldest=$("$SNAP_TEST" "$MNT" rulewindow $WINDOW | \
	awk '/oldest rule.s snapshot uuid/ { print $NF }')
check "the oldest rule's snapshots are deleted ($first -> $oldest)" \
	test -n "$first" -a "$first" != "$oldest"
snap_test rulecheck 65535 $((WINDOW + 1)) 1
do_umount "with rolling window"
do_mount "remount (rolling window)"
sync
sleep 1
sync
sleep 1
snap_test rulewindow $WINDOW
snap_test rmrule
do_umount "after rolling window"

step "snapshotfs.ssdfs"
new_volume
do_mount "fresh volume 3"
out=$("$SNAPSHOTFS" -l mode=READ_ONLY "$MNT")
check "snapshotfs -l on empty tree" test $? -eq 0
check "snapshotfs -l reports no snapshots" \
	grep -q "no snapshots" <<< "$out"
for i in 1 2 3; do
	check "snapshotfs -c name=cli-$i" \
		"$SNAPSHOTFS" -c "name=cli-$i" "$MNT"
done
"$SNAPSHOTFS" -l mode=READ_ONLY "$MNT"
n=$(cli_count)
check "snapshotfs -l shows 3 snapshots (shown $n)" test "$n" -eq 3
n=$(cli_count max-number=2)
check "snapshotfs -l max-number=2 (shown $n)" test "$n" -eq 2
n=$(cli_count mode=READ_WRITE)
check "snapshotfs -l mode=READ_WRITE (shown $n)" test "$n" -eq 0
uuid=$(cli_first_uuid)
echo "INFO: first snapshot UUID $uuid"
check "snapshotfs -s id=<UUID>" \
	"$SNAPSHOTFS" -s "id=$uuid" "$MNT"
out=$("$SNAPSHOTFS" -s "id=$uuid" "$MNT")
echo "$out"
check "snapshotfs -s shows the requested UUID" \
	grep -q "UUID: *$uuid" <<< "$out"
check "snapshotfs -s with unknown UUID fails" \
	bash -c "! '$SNAPSHOTFS' -s id=00000000-0000-0000-0000-000000000001 '$MNT'"
check "snapshotfs -s with invalid UUID fails" \
	bash -c "! '$SNAPSHOTFS' -s id=not-a-uuid '$MNT' 2>/dev/null"
check "snapshotfs -r id=<UUID>" \
	"$SNAPSHOTFS" -r "id=$uuid" "$MNT"
n=$(cli_count)
check "snapshotfs -l after remove (shown $n)" test "$n" -eq 2
check "removed snapshot is not shown" \
	bash -c "! '$SNAPSHOTFS' -l max-number=100 '$MNT' | grep -q '$uuid'"
check "snapshotfs -R year=$(date +%Y) (remove range)" \
	"$SNAPSHOTFS" -R "year=$(date +%Y)" "$MNT"
n=$(cli_count)
check "snapshotfs -l after remove range (shown $n)" test "$n" -eq 0
do_umount "after snapshotfs"

dmesg > "$LOG_DIR/snapshot-dmesg.log" 2>&1
if grep -qE "BUG:|Oops|WARNING:|Call Trace" "$LOG_DIR/snapshot-dmesg.log"; then
	echo "FAIL: kernel log"
	grep -E "BUG:|Oops|WARNING:|ssdfs.*(fail|corrupt)" \
		"$LOG_DIR/snapshot-dmesg.log" | head -20
	FAILED=1
else
	echo "PASS: kernel log clean"
fi

if [ $FAILED -eq 0 ]; then
	echo "SSDFS-TEST: PASS"
else
	echo "SSDFS-TEST: FAIL"
fi

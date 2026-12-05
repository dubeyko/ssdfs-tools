#!/bin/sh
# SPDX-License-Identifier: BSD-3-Clause-Clear
#
# check-uapi.sh - verify that SSDFS UAPI headers of ssdfs-tools
#                 are identical to the SSDFS driver's ones.
#
# Usage: check-uapi.sh <path to kernel tree or ssdfs-driver tree>
#    or: make check-uapi DRIVER_DIR=<path to kernel or ssdfs-driver tree>
#
# Run it after any change of the UAPI headers (in ssdfs-tools or in
# the driver), before committing such change and before a release.
# Exit code: 0 - headers are identical, 1 - headers differ or absent,
#            2 - usage error.
#
# The include/linux/ssdfs_fs.h and include/linux/ssdfs_ioctl.h are
# copies of include/uapi/linux/ssdfs_fs.h and
# include/uapi/linux/ssdfs_ioctl.h of the driver. The IOCTL interface
# is broken if these copies diverge.

if [ $# -ne 1 ]; then
	echo "Usage: $0 <kernel or ssdfs-driver tree>" >&2
	exit 2
fi

TOOLS_DIR=$(dirname "$0")/../include/linux
DRIVER_DIR=$1/include/uapi/linux
RES=0

for HDR in ssdfs_fs.h ssdfs_ioctl.h; do
	if [ ! -f "$DRIVER_DIR/$HDR" ]; then
		echo "$DRIVER_DIR/$HDR: not found" >&2
		RES=1
	elif ! cmp -s "$TOOLS_DIR/$HDR" "$DRIVER_DIR/$HDR"; then
		echo "$HDR: differs from driver's copy:" >&2
		diff -u "$DRIVER_DIR/$HDR" "$TOOLS_DIR/$HDR" >&2
		RES=1
	else
		echo "$HDR: OK"
	fi
done

exit $RES

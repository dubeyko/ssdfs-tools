## Makefile.am
## SPDX-License-Identifier: BSD-3-Clause-Clear

AM_CFLAGS = -Wall
AM_CPPFLAGS = -I$(top_srcdir)/include

# VM tests are not part of "make check" (see README)
noinst_PROGRAMS = ssdfs-snapshot-test ssdfs-remount-race

ssdfs_snapshot_test_SOURCES = ssdfs-snapshot-test.c
ssdfs_snapshot_test_LDADD = -luuid

ssdfs_remount_race_SOURCES = ssdfs-remount-race.c

EXTRA_DIST = guest-snapshot.sh \
	     guest-ro-deferred.sh \
	     guest-remount-race.sh

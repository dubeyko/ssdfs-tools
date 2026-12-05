## Makefile.am
## SPDX-License-Identifier: BSD-3-Clause-Clear

ACLOCAL_AMFLAGS = -I m4

SUBDIRS = lib sbin include man tests

dist_noinst_SCRIPTS = autogen.sh scripts/check-uapi.sh

EXTRA_DIST = scripts/README

# Check that SSDFS UAPI headers are identical to the driver's ones:
#   make check-uapi DRIVER_DIR=<path to kernel or ssdfs-driver tree>
check-uapi:
	@if [ -z "$(DRIVER_DIR)" ]; then \
		echo "Usage: make check-uapi DRIVER_DIR=<kernel or ssdfs-driver tree>" >&2; \
		exit 2; \
	fi
	$(SHELL) $(top_srcdir)/scripts/check-uapi.sh "$(DRIVER_DIR)"

.PHONY: check-uapi

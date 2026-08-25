#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# Make Standalone Builddir
set -e

if [ $# -ne 1 ]; then
    echo "Usage: $0 <Target Build dir>"
    exit 1
fi

if [ ! -f Makefile ]; then
    echo "Current Dir is NOT a MyOS Source Tree"
fi

OUTDIR="$1"

mkdir -p "$OUTDIR"

cat > "${OUTDIR}/Makefile" << EOF
define main
@\$(MAKE) -C $(pwd) OUT=\$(CURDIR)/ KCONFIG_CONFIG=\$(CURDIR)/.config \$1
endef
.PHONY: __all
__all:
	\$(call main,all)
%:
	\$(call main,\$@)
EOF
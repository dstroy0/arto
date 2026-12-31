#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds krep_disk_check (krep_disk_check.c). It holds the writes and the reads of krep_disk.c to a disk in memory.
# The process stops after each step of a write in turn. The check takes krep_io.c, krep_sections.c and krep_disk.c
# whole. The linker then drops the parts that the check does not reach.
#
#     utils/test/includes/file_defs/krep/krep_disk_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/krep_disk_check"
mkdir -p "$OUT"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
source "$TOP/utils/test/check_program.sh"
# The coder of a construction set. The check codes no set, but the linker of Windows needs each name that krep_io.c
# calls
KCR="$TOP/deps/base/includes/codecs/kcr"
check_program_built "$OUT/krep_disk_check" -I "$TOP/deps/embedded_types/include" "$HERE/krep_disk_check.c" \
    "$FILE_DEFS_SOURCE/ksg/ksg_seal.c" \
    "$TOP/includes/compute/entry/entry_error.c" "$KCR"/kcr_{bytes,range,context,strip,plane}.c \
    "$KCR/compression_context.c" "$TOP/deps/base/includes/codecs/tower/tower_host.c" ||
    { echo "  build failed: krep_disk_check did not compile"; exit 2; }
"$CHECK_PROGRAM"

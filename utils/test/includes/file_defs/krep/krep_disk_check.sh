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
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    -ffunction-sections -fdata-sections -Wl,--gc-sections "${EXACT_TYPES_FLAGS[@]}" \
    -I "$TOP/deps/embedded_types/include" -I "$TOP" -o "$OUT/krep_disk_check" "$HERE/krep_disk_check.c" \
    "$TOP/includes/compute/entry/entry_error.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: krep_disk_check did not compile"; exit 2; }
"$OUT/krep_disk_check"

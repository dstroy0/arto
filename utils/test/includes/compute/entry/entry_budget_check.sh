#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds entry_budget_check and runs it. The check holds the rule that gives a named budget to the device or to the
# host (entry_budget_check.c). It needs no device.
#
#     utils/test/includes/compute/entry/entry_budget_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/entry_budget_check"
mkdir -p "$OUT"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
    -ffunction-sections -fdata-sections -Wl,--gc-sections "${EXACT_TYPES_FLAGS[@]}" \
    -I "$TOP/deps/embedded_types/include" -I "$TOP" -o "$OUT/entry_budget_check" "$HERE/entry_budget_check.c" \
    "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" ||
    { echo "  build failed: entry_budget_check did not compile"; exit 2; }
"$OUT/entry_budget_check"

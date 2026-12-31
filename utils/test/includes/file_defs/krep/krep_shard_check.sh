#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds krep_shard_check and holds the shard of krep_io.c to the rows of
# theory/noise_catalog/NoiseCatalog/Shard.lean (krep_shard_check.c). The check takes krep_io.c and krep_sections.c
# whole. The linker then drops the parts that the rows do not reach.
#
#     utils/test/includes/file_defs/krep/krep_shard_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/krep_shard_check"
mkdir -p "$OUT"
source "$TOP/utils/tools/toolchain_where.sh"
source "$TOP/includes/build_sources.sh"
source "$TOP/utils/test/check_program.sh"
# The coder of a construction set. The check codes no set, but the linker of Windows needs each name that krep_io.c
# calls
KCR="$TOP/deps/base/includes/codecs/kcr"
check_program_built "$OUT/krep_shard_check" -I "$TOP/deps/embedded_types/include" "$HERE/krep_shard_check.c" \
    "$FILE_DEFS_SOURCE/ksg/ksg_seal.c" \
    "$TOP/includes/compute/entry/entry_error.c" "$KCR"/kcr_{bytes,range,context,strip,plane}.c \
    "$KCR/compression_context.c" "$TOP/deps/base/includes/codecs/tower/tower_host.c" ||
    { echo "  build failed: krep_shard_check did not compile"; exit 2; }
"$CHECK_PROGRAM"

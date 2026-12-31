#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds arto for PowerPC of 64 bits in both byte orders, and runs its checks of files under the emulator of QEMU. The arto
# of this machine runs the same checks. Then each crystal, construction set and shard of a PowerPC arto must equal the
# one of this machine byte for byte. An emulator has the memory order of this machine, and so this check proves
# nothing of the order of a real part.
#
#     utils/test/powerpc_check.sh <python of tifffile and zarr-python 2> [ppc64le] [ppc64]
#
# It runs on Linux and needs clang, ld.lld, qemu-user-static, linux-libc-dev-ppc64el-cross and
# linux-libc-dev-ppc64-cross. POWERPC_HEADERS names the folder that holds powerpc64le-linux-gnu/include, /usr where the
# caller sets none.
set -u

if [ "$#" -lt 1 ]; then
    echo "usage: powerpc_check.sh <python of tifffile and zarr-python 2> [ppc64le] [ppc64]"
    exit 2
fi
PYTHON="$1"
shift
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
ENTRY="$HERE/includes/compute/entry"
OUT="$TOP/build/powerpc_check"
HEADERS="${POWERPC_HEADERS:-/usr}"
TARGETS=("$@")
[ "${#TARGETS[@]}" -eq 0 ] && TARGETS=(ppc64le ppc64)
for tool in clang ld.lld; do
    command -v "$tool" > /dev/null || { echo "  powerpc_check: no $tool on the PATH"; exit 2; }
done
rm -rf "$OUT"
mkdir -p "$OUT"

# the arto of the target $1, whose compiler takes the words after it
built()
{
    local target="$1"
    shift
    mkdir -p "$OUT/$target/bin"
    {
        echo '#!/bin/sh'
        echo "exec clang $* \"\$@\" -fno-lto -DMMGR_CALL_CHECKS=0 -Wno-unused-command-line-argument"
    } > "$OUT/$target/bin/cc"
    chmod +x "$OUT/$target/bin/cc"
    PATH="$OUT/$target/bin:$PATH" ARTO_NAME="arto_$target" ARTO_PROGRAM="$TOP/ui/arto/arto.c $TOP/ui/arto/arto_sieve.c" \
        bash "$TOP/ui/arto/build_arto.sh" > "$OUT/$target/build.log" 2>&1 ||
        { echo "  FAIL  $target: the build, build/powerpc_check/$target/build.log"; return 1; }
}

# The checks of files on the program of the target $1, which the words after it start. Their folders then move into the
# folder of the target, as each check clears its own
checked()
{
    local target="$1" failed=0 name
    shift
    {
        echo '#!/bin/sh'
        echo "exec $* \"$TOP/build/arto_${target}_host/arto_$target\" \"\$@\""
    } > "$OUT/$target/arto"
    chmod +x "$OUT/$target/arto"
    bash "$HERE/binary_check.sh" "$OUT/$target/arto" > "$OUT/$target/binary_check.log" 2>&1 &
    local binary=$!
    bash "$ENTRY/entry_splice_check.sh" "$OUT/$target/arto" "$PYTHON" > "$OUT/$target/entry_splice_check.log" 2>&1 &
    local splice=$!
    bash "$ENTRY/entry_zarr_check.sh" "$OUT/$target/arto" "$PYTHON" > "$OUT/$target/entry_zarr_check.log" 2>&1 &
    local zarr=$!
    bash "$ENTRY/entry_tiff_check.sh" "$OUT/$target/arto" "$PYTHON" > "$OUT/$target/entry_tiff_check.log" 2>&1 &
    local tiff=$!
    for name in "binary_check $binary" "entry_splice_check $splice" "entry_zarr_check $zarr" "entry_tiff_check $tiff"; do
        if wait "${name#* }"; then
            echo "  pass  $target: $(tail -n 1 "$OUT/$target/${name% *}.log" | sed 's/^ *//')"
        else
            echo "  FAIL  $target: $(tail -n 1 "$OUT/$target/${name% *}.log" | sed 's/^ *//')"
            failed=1
        fi
        mkdir -p "$OUT/$target/files"
        mv "$TOP/build/${name% *}" "$OUT/$target/files/"
    done
    return "$failed"
}

status=0
built host && checked host || exit 1
(cd "$OUT/host/files" && find . -name '*.kcr' -o -name '*.kcs' -o -name '*.ksh' | sort) > "$OUT/files.txt"
total=$(wc -l < "$OUT/files.txt")
[ "$total" -gt 0 ] || { echo "  FAIL  the arto of this machine wrote no crystal"; exit 1; }
for target in "${TARGETS[@]}"; do
    case "$target" in
        ppc64le) words=(--target=powerpc64le-linux-gnu -fuse-ld=lld -isystem "$HEADERS/powerpc64le-linux-gnu/include") ;;
        ppc64) words=(--target=powerpc64-linux-gnu -mabi=elfv2 -fuse-ld=lld -isystem "$HEADERS/powerpc64-linux-gnu/include") ;;
        *) echo "  powerpc_check: no target $target"; exit 2 ;;
    esac
    emulator="$(command -v "qemu-$target-static" || command -v "qemu-$target")" ||
        { echo "  powerpc_check: no qemu-$target on the PATH"; exit 2; }
    built "$target" "${words[@]}" || { status=1; continue; }
    checked "$target" "$emulator" || status=1
    other=0
    while read -r file; do
        cmp -s "$OUT/host/files/$file" "$OUT/$target/files/$file" || { other=$((other + 1)); echo "  differs  $target: $file"; }
    done < "$OUT/files.txt"
    if [ "$other" -eq 0 ]; then
        echo "  pass  $target: $total files of crystals equal those of this machine byte for byte"
    else
        echo "  FAIL  $target: $other of $total files of crystals differ from those of this machine"
        status=1
    fi
done
exit "$status"

#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds arto into build/arto/arto with cc alone. arto links the crystal's bridges in includes/compute/entry, which are C. It
# also links the readers of every source format, krep, the coder and the host's tower. It reads no header and links no
# file of the engine. In place of the device it links entry_no_device.c, since arto reaches none. It lifts, lowers and
# seals on the host, and links no C library.
#
#     ui/arto/build_arto.sh
#
# A bench links the parts of arto in place of its command line. It names its C in ARTO_PROGRAM and its program in
# ARTO_NAME, and the build then writes build/<ARTO_NAME>_host/<ARTO_NAME>. ARTO_DEVICE names a C file that plays the
# device in place of entry_no_device.c.
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../.." && pwd)"
# base and export are the deps of arto. Where arto is a dep of a program, they are the program's own, beside arto
DEPS="$TOP/deps"
[ "$(basename "$(dirname "$TOP")")" = deps ] && DEPS="$(dirname "$TOP")"
BASE_INCLUDES="$DEPS/base/includes"
EXPORT_INCLUDES="$DEPS/export/includes"
source "$TOP/utils/tools/toolchain_where.sh"
source "$BASE_INCLUDES/file_defs/file_defs.sh"
source "$BASE_INCLUDES/base/exact_types/exact_types.sh"
NAME="${ARTO_NAME:-arto}"
PROGRAM=("$HERE/arto.c" "$HERE/arto_sieve.c")
if [ -n "${ARTO_PROGRAM:-}" ]; then
    # the paths split at each space, and so no path of the bench holds a space
    PROGRAM=($ARTO_PROGRAM)
fi
OUT="$TOP/build/arto"
[ -n "${ARTO_NAME:-}" ] && OUT="$TOP/build/${ARTO_NAME}_host"
mkdir -p "$OUT"

# The folders whose C arto links. They hold the coder and the tower, krep, and the readers of the sources and their
# codecs. The noise catalog that -N sieves by is the last
PORTABLE=(codecs/tower file_defs/kcr codecs/kcr file_defs/krep formats/stack formats/cfg_json formats/zarr codecs/zstd
          codecs/inflate codecs/deflate codecs/lz4 codecs/snappy codecs/blosc formats/tiff formats/hdf5 codecs/zip
          formats/dicom codecs/ljpeg formats/splice formats/npy formats/nrrd formats/nifti formats/parquet formats/fits codecs/rice
          codecs/plio codecs/hcompress compute/instrument/noise_catalog)
INCLUDES=(-I "$TOP/includes" -I "$BASE_INCLUDES/codecs/crc" -I "$BASE_INCLUDES/formats/stack")
SOURCES=("${PROGRAM[@]}" "$TOP/includes/compute/entry"/entry_{files,zarr,source,listing,seal,crystal,change,error}.c
         "${ARTO_DEVICE:-$TOP/includes/compute/entry/entry_no_device.c}")
for portable in "${PORTABLE[@]}"; do
    for includes in "$TOP/includes" "$BASE_INCLUDES" "$EXPORT_INCLUDES"; do
        [ -d "$includes/$portable" ] || continue
        INCLUDES+=(-I "$includes/$portable")
        for source in "$includes/$portable"/*.c; do
            [ -f "$source" ] && SOURCES+=("$source")
        done
    done
done
# krep keeps its k-files on the disk through krep_disk.c, with no part of qry. With -s, whole_file.c writes each
# file's seal beside it. DICOM reads its decimals as exact integers
SOURCES+=("$BASE_INCLUDES/file_defs/krep/disk/krep_disk.c" "$BASE_INCLUDES/file_defs/ksg/ksg_seal.c"
          "$EXPORT_INCLUDES/base/whole_file/whole_file.c" "${EXACT_TYPES_INTEGERS[@]}" "${PLATFORM_MOUNT[@]}")
# The period that the reader of periodic interference reads: the shared C and the host body
SOURCES+=("$TOP/includes/compute/period/period.c" "$TOP/includes/compute/period/period_host.c")
# The revision of the tree that `arto -V` gives: the commit, and a mark where the tree has changes past it
REVISION="$(git -C "$TOP" describe --always --dirty 2> /dev/null || echo unknown)"
INCLUDES+=("-DARTO_REVISION=\"$REVISION\"")
case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*)
    # On Windows arto compiles with clang for the target of MSVC. Then lld optimizes it whole through thin LTO, as it
    # does for the device arto of build_arto_device.sh
    CC=clang
    source "$EXPORT_INCLUDES/program/build_parts/lto_words.sh"
    source "$EXPORT_INCLUDES/program/build_parts/export_sources.sh"
    TARGET=x86_64-pc-windows-msvc
    # The program has no C runtime. export gives its entry and its thread storage. The string shim of MMgr gives the
    # calls of memory that the compiler emits. The two compile with no LTO, which can make such a call after it dropped the shim
    RUNTIME=()
    for source in "$EXPORT_WINDOWS_RUNTIME" "$DEPS/mmgr/src/config/mmgr_string_shim.c"; do
        object="$OUT/$(basename "${source%.c}").o"
        clang --target=$TARGET -std=c11 -O2 -g -Wall -Wextra -ffreestanding -fno-builtin "${EXACT_TYPES_FLAGS[@]}" -c \
            -o "$object" "$source" || exit 1
        RUNTIME+=("$object")
    done
    clang --target=$TARGET "${LTO_WORDS[@]}" "${LINK_WORDS[@]}" -std=c11 -O2 -g -Wall -Wextra \
        -nostdlib -Xlinker -NODEFAULTLIB -Wl,/OPT:REF -Wl,/OPT:ICF "${EXACT_TYPES_FLAGS[@]}" "${INCLUDES[@]}" -I "$TOP" \
        -o "$OUT/$NAME.exe" "${SOURCES[@]}" "${RUNTIME[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" \
        -lkernel32 -lshell32 -ladvapi32 || exit 1
    ;;
*)
    # each linker drops the parts that no call reaches, by a word of its own
    UNREACHED=-Wl,--gc-sections
    [ "$(uname -s)" = Darwin ] && UNREACHED=-Wl,-dead_strip
    cc "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -std=c11 -O2 -Wall -Wextra \
        -ffunction-sections -fdata-sections "$UNREACHED" "${EXACT_TYPES_FLAGS[@]}" "${INCLUDES[@]}" -I "$TOP" \
        -o "$OUT/$NAME" "${SOURCES[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || exit 1
    ;;
esac
echo "  built $OUT/$NAME"

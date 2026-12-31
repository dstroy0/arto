#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# check_program.sh, sourced by the script of a check after includes/build_sources.sh. `check_program_built <program>
# <word>...` builds a check of the platform at <program> on Linux, macOS and Windows. Each word is a source or a word
# of the compiler. CHECK_PROGRAM then holds the path of the program, with .exe on Windows. 0, or 1 where the build
# failed.
#
# The words of each system are those of ui/arto/build_arto.sh. On Windows the check compiles with clang for the target
# of MSVC. It links no C runtime. export gives its entry, and MMgr gives the calls of memory that the compiler emits.
#
#     source utils/test/check_program.sh
#     check_program_built "$OUT/name_check" "$HERE/name_check.c" || exit 2
#     "$CHECK_PROGRAM"
CHECK_PROGRAM_TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

check_program_built()
{
    local program="$1"
    shift
    local deps="$CHECK_PROGRAM_TOP/deps"
    # the script would otherwise run a program that an earlier build made under the other name
    rm -f "$program" "$program.exe"
    mkdir -p "$(dirname "$program")"
    case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*)
        local CC=clang TOP="$CHECK_PROGRAM_TOP" target=x86_64-pc-windows-msvc runtime=() source object
        source "$deps/export/includes/program/build_parts/lto_words.sh"
        source "$deps/export/includes/program/build_parts/export_sources.sh"
        # the runtime compiles with no LTO, since LTO can make a call of memory after it dropped the shim
        for source in "$EXPORT_WINDOWS_RUNTIME" "$deps/mmgr/src/config/mmgr_string_shim.c"; do
            object="$(dirname "$program")/$(basename "${source%.c}").o"
            clang --target=$target -std=c11 -O2 -g -Wall -Wextra -ffreestanding -fno-builtin "${EXACT_TYPES_FLAGS[@]}" \
                -c -o "$object" "$source" || return 1
            runtime+=("$object")
        done
        clang --target=$target "${LTO_WORDS[@]}" "${LINK_WORDS[@]}" -std=c11 -O2 -g -Wall -Wextra -nostdlib \
            -Xlinker -NODEFAULTLIB -Wl,/OPT:REF -Wl,/OPT:ICF "${EXACT_TYPES_FLAGS[@]}" -I "$CHECK_PROGRAM_TOP" \
            -o "$program.exe" "$@" "${runtime[@]}" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" -lkernel32 -lshell32 \
            -ladvapi32 || return 1
        CHECK_PROGRAM="$program.exe"
        ;;
    *)
        # each linker drops the parts that no call reaches, by a word of its own
        local unreached=-Wl,--gc-sections
        [ "$(uname -s)" = Darwin ] && unreached=-Wl,-dead_strip
        cc -std=c11 "${FILE_DEFS_LTO_CC[@]}" "${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra \
            -ffunction-sections -fdata-sections "$unreached" "${EXACT_TYPES_FLAGS[@]}" -I "$CHECK_PROGRAM_TOP" \
            -o "$program" "$@" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" || return 1
        CHECK_PROGRAM="$program"
        ;;
    esac
    return 0
}

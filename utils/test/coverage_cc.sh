#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The cc of a coverage build. coverage.sh puts it first on the PATH, under the name cc.
#
#     cc <argument>...
#
# It compiles each source of the call apart, one for each processor at a time, and then links the objects. Each compile
# takes -O0 after every other word. GCC's manual asks for no optimization, since a line of the report is then a line of
# the source, and each branch counts once. Only a source under the includes of arto, or a check that takes one whole,
# has counters. The report reads no other. A call with no source, or with -c, goes to the real cc as it is.
#
# COVERAGE_CC names the real cc. COVERAGE_FAULTS names the folder that entry_fault_calls.py wrote. Each source under
# the includes of arto then takes entry_fault.h first, and its calls take the names of names.txt. COVERAGE_OBJECTS names a
# folder of objects with no counters. Each one compiles once for all the programs that link it, by the same words.
set -u

REAL="${COVERAGE_CC:?COVERAGE_CC names the real cc}"
TOP="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../.." && pwd)"
export REAL TOP

# one compile: the object, the source, and the words of the call
if [ "${1:-}" = --one ]; then
    object="$2"
    source="$(readlink -f "$3")"
    shift 3
    counted=0
    faulted=0
    case "$source" in
    "$TOP"/includes/*)
        counted=1
        [ -z "${COVERAGE_FAULTS:-}" ] || faulted=1
        ;;
    "$TOP"/utils/test/*) counted=1 ;;
    *) ;;
    esac
    words=()
    for word in "$@"; do
        case "$word" in
        --coverage | -fprofile-*) [ "$counted" -eq 0 ] || words+=("$word") ;;
        *) words+=("$word") ;;
        esac
    done
    [ "$faulted" -eq 0 ] || words+=(-include "$TOP/utils/test/includes/compute/entry/entry_fault.h")
    if [ "$counted" -eq 0 ] && [ -n "${COVERAGE_OBJECTS:-}" ]; then
        kept="$COVERAGE_OBJECTS/$(printf '%s\0' "$source" "${words[@]}" | sha256sum | cut -c1-32).o"
        if [ ! -f "$kept" ]; then
            "$REAL" "${words[@]}" -O0 -c -o "$kept.$$" "$source" || exit 255
            # Two compiles can make one object at once. The first link gives it its name, and no later one replaces it. A
            # replaced object can lose its last name while another compile links it, and that link then fails
            ln "$kept.$$" "$kept" 2> /dev/null || [ -f "$kept" ] || exit 255
            rm -f "$kept.$$"
        fi
        ln -f "$kept" "$object" || exit 255
        exit 0
    fi
    "$REAL" "${words[@]}" -O0 -c -o "$object" "$source" || exit 255
    [ "$faulted" -eq 1 ] || exit 0
    # objcopy renames a definition too, and so the object takes the names that it calls and does not define
    nm -u "$object" | awk 'NR == FNR { called[$2] = 1; next } $1 in called' - "$COVERAGE_FAULTS/names.txt" > "$object.names"
    objcopy --redefine-syms="$object.names" "$object" || exit 255
    exit 0
fi

sources=()
words=()
out=a.out
whole=0
valued=""
for word in "$@"; do
    if [ -n "$valued" ]; then
        [ "$valued" = -o ] && out="$word" || words+=("$valued" "$word")
        valued=""
        continue
    fi
    case "$word" in
    -o | -I | -include | -isystem | -L | -D | -U) valued="$word" ;;
    -c | -E | -S | -M | -MM) whole=1 ;;
    -*) words+=("$word") ;;
    *.c | *.S) sources+=("$word") ;;
    *) words+=("$word") ;;
    esac
done
if [ "$whole" -eq 1 ] || [ "${#sources[@]}" -eq 0 ]; then
    exec "$REAL" "$@"
fi
# The name of an object is the name that cc itself gives the notes of a source: the program, a dash and the source. Two
# sources of one name take a number each
declare -A taken
objects=()
pairs=()
for source in "${sources[@]}"; do
    name="$(basename "${source%.*}")"
    number="${taken[$name]:-0}"
    taken[$name]=$((number + 1))
    [ "$number" -eq 0 ] || name="$name-$number"
    object="$out-$name.o"
    objects+=("$object")
    pairs+=("$object" "$source")
done
printf '%s\0' "${pairs[@]}" |
    xargs -0 -n 2 -P "$(getconf _NPROCESSORS_ONLN)" bash -c \
        'script="$0"; count=$(($# - 2)); exec bash "$script" --one "${@:$((count + 1)):2}" "${@:1:$count}"' \
        "$(readlink -f "${BASH_SOURCE[0]}")" "${words[@]}" || exit 1
"$REAL" "${words[@]}" -O0 -o "$out" "${objects[@]}" "${words[@]}"

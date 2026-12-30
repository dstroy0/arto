#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Puts every file of a corpus through arto: each into a crystal, through -t, and back through -d.
#
#     utils/test/includes/compute/entry/entry_corpus_check.sh <arto> <folder> [<pattern>]
#
# The pattern, a shell glob, picks the files of the folder, and all of them where it names none. A '+' in a file's
# name stands for '/' in the member that arto reads, from the first '+' to the suffix. A file that arto does not
# compress counts and passes, since a corpus holds forms that arto does not read. A run that the platform does not
# start fails, since it read no file.
#
# A file that arto compresses must pass -t. Then -d writes it back byte for byte, or refuses it as a file with no bridge
# and writes no file. Any other answer fails. The report counts the files that arto compressed and those that came
# back, by suffix.
set -u

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "usage: entry_corpus_check.sh <arto> <folder> [<pattern>]"
    exit 2
fi
ARTO="$1"
CORPUS="$2"
PATTERN="${3:-*}"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
# each folder and pattern has an output folder of its own, and so two runs over other patterns do not meet
PICKED="$(printf '%s' "$PATTERN" | tr -c 'A-Za-z0-9_.-' '_')"
OUT="$TOP/build/entry_corpus_check/$(basename "$CORPUS")/$PICKED"
rm -rf "$OUT"
mkdir -p "$OUT"
# Each run lists the result of each file in a file of its own, which no later run removes. The list names arto's
# revision and the time of the run. A line gives the file's name, then its result, then the first line arto said
RUNS="$TOP/build/entry_corpus_check/$(basename "$CORPUS")/$PICKED.runs"
mkdir -p "$RUNS"
RESULTS="$RUNS/$(date -u +%Y%m%dT%H%M%SZ).tsv"
printf 'arto\t%s\nfolder\t%s\npattern\t%s\n' "$("$ARTO" -V 2>&1 | head -1)" "$CORPUS" "$PATTERN" > "$RESULTS"
result() {
    printf '%s\t%s\t%s\n' "$1" "$2" "$(head -1 "$3" 2> /dev/null)" >> "$RESULTS"
}
failed=0
declare -A seen compressed bridged
while IFS= read -r -d '' source; do
    name="$(basename "$source")"
    suffix="${name##*.}"
    label="$(printf '%s' "${source#"$CORPUS"/}" | tr '/' '+')"
    crystal="$OUT/$label.kcr"
    back="$OUT/$label.back"
    seen[$suffix]=$((${seen[$suffix]:-0} + 1))
    # a '+' in a file's name stands for '/' in the member that arto reads, from the first '+' to the suffix
    named=()
    case "$name" in
    *+*) member="${name#*+}"; named=(-m "$(printf '%s' "${member%.*}" | tr '+' '/')") ;;
    esac
    if ! "$ARTO" -k "${named[@]}" -o "$crystal" "$source" > "$OUT/$label.log" 2>&1; then
        # a source whose axes have no names takes the last of t, z, y and x, as many as its rank
        rank="$(sed -n "s/.*the source's \([1-4]\) axes are not all named.*/\1/p" "$OUT/$label.log" | head -1)"
        if [ -z "$rank" ] ||
            ! "$ARTO" -k "${named[@]}" -a "$(printf 'tzyx' | tail -c "$rank")" -o "$crystal" "$source" \
                > "$OUT/$label.log" 2>&1; then
            # a run that the platform did not start read no file, and so it fails and does not count as a form
            if grep -q "FAILED: the platform" "$OUT/$label.log"; then
                failed=$((failed + 1))
                echo "  FAIL  $label: $(head -1 "$OUT/$label.log")"
                result "$label" "FAIL: arto did not start" "$OUT/$label.log"
            else
                result "$label" "not compressed" "$OUT/$label.log"
            fi
            continue
        fi
    fi
    compressed[$suffix]=$((${compressed[$suffix]:-0} + 1))
    if ! "$ARTO" -t "$crystal" > "$OUT/$label.test.log" 2>&1; then
        failed=$((failed + 1))
        echo "  FAIL  $label: -t refuses the crystal"
        result "$label" "FAIL: -t refuses the crystal" "$OUT/$label.test.log"
        continue
    fi
    if "$ARTO" -d -o "$back" "$crystal" > "$OUT/$label.back.log" 2>&1; then
        if cmp -s "$source" "$back/$name"; then
            bridged[$suffix]=$((${bridged[$suffix]:-0} + 1))
            rm -rf "$back"
            result "$label" "back byte for byte" "$OUT/$label.log"
        else
            failed=$((failed + 1))
            echo "  FAIL  $label: the file back differs from the source"
            result "$label" "FAIL: the file back differs from the source" "$OUT/$label.back.log"
        fi
    elif grep -q "has no bridge" "$OUT/$label.back.log" && { [ ! -e "$back" ] || [ -z "$(find "$back" -type f)" ]; }; then
        result "$label" "no bridge" "$OUT/$label.back.log"
    else
        failed=$((failed + 1))
        echo "  FAIL  $label: -d failed: $(head -1 "$OUT/$label.back.log")"
        result "$label" "FAIL: -d failed" "$OUT/$label.back.log"
    fi
    rm -f "$crystal" "${crystal%.kcr}.kcs"
done < <(find "$CORPUS" -type f -name "$PATTERN" -print0 | sort -z)
for suffix in $(printf '%s\n' "${!seen[@]}" | sort); do
    echo "  .$suffix: ${seen[$suffix]} files, ${compressed[$suffix]:-0} compressed, ${bridged[$suffix]:-0} back byte for byte" |
        tee -a "$RESULTS"
done
echo "  entry_corpus_check: $(basename "$CORPUS"), $failed failed" | tee -a "$RESULTS"
echo "  results: $RESULTS"
[ "$failed" -eq 0 ]

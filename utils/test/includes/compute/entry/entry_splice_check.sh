#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Puts the files of entry_splice_files.py through arto: each into a crystal, through -t, and back through -d.
#
#     utils/test/includes/compute/entry/entry_splice_check.sh <arto> <python of numpy>
#
# A file that files.txt marks "bridge" must come back byte for byte. A file marked "none" has no bridge, and -d must
# refuse it and write no file. A file marked "either" must do one of the two. numpy and the zlib of the python write
# the files, outside this tree.
set -u

if [ "$#" -ne 2 ]; then
    echo "usage: entry_splice_check.sh <arto> <python of numpy>"
    exit 2
fi
ARTO="$1"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/entry_splice_check"
rm -rf "$OUT"
mkdir -p "$OUT/files" "$OUT/crystals"
"$2" -I "$HERE/entry_splice_files.py" "$OUT/files" || { echo "  files failed: entry_splice_files.py wrote none"; exit 2; }
passed=0
failed=0
say() {
    if [ "$2" = pass ]; then
        passed=$((passed + 1))
    else
        failed=$((failed + 1))
        echo "  FAIL  $1: $3"
    fi
}
while read -r name member axes answer; do
    source="$OUT/files/$name"
    label="$name"
    named=()
    [ "$member" = - ] || { label="$name.$member"; named=(-m "$member"); }
    [ "$axes" = - ] || named+=(-a "$axes")
    crystal="$OUT/crystals/$label.kcr"
    back="$OUT/crystals/$label.back"
    "$ARTO" -k "${named[@]}" -o "$crystal" "$source" > "$OUT/crystals/$label.said" 2>&1
    made=$?
    [ "$made" -eq 0 ] && [ -s "$crystal" ] && say "$label" pass || say "$label" fail "arto wrote no crystal"
    "$ARTO" -t "$crystal" > /dev/null 2>&1 && say "$label" pass || say "$label" fail "-t refuses the crystal"
    if [ "$answer" = either ]; then
        # a file that has a bridge comes back byte for byte, and a file that has none comes back as no file
        if "$ARTO" -d -o "$back" "$crystal" > "$OUT/crystals/$label.back.said" 2>&1; then
            cmp -s "$source" "$back/$name" && say "$label" pass ||
                say "$label" fail "the file back differs from the source"
        else
            [ ! -e "$back" ] || [ -z "$(find "$back" -type f)" ] && say "$label" pass ||
                say "$label" fail "-d left files of a file with no bridge"
        fi
    elif [ "$answer" = bridge ]; then
        "$ARTO" -d -o "$back" "$crystal" > "$OUT/crystals/$label.back.said" 2>&1 && say "$label" pass ||
            say "$label" fail "-d refuses the crystal"
        cmp -s "$source" "$back/$name" && say "$label" pass || say "$label" fail "the file back differs from the source"
    elif [ "$answer" = none ]; then
        "$ARTO" -d -o "$back" "$crystal" > /dev/null 2>&1 && say "$label" fail "-d wrote a file with no bridge" ||
            say "$label" pass
        [ ! -e "$back" ] || [ -z "$(find "$back" -type f)" ] && say "$label" pass ||
            say "$label" fail "-d left files of a file with no bridge"
    else
        say "$label" fail "files.txt gives the answer '$answer', and only bridge, none and either are answers"
    fi
done < "$OUT/files/files.txt"
echo "  entry_splice_check: $((passed + failed)) checks, $failed failed"
[ "$failed" -eq 0 ]

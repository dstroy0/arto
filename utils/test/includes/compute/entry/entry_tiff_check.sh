#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Puts the TIFFs of entry_tiff_files.py through arto: each into a crystal, through -t, and back through -d.
#
#     utils/test/includes/compute/entry/entry_tiff_check.sh <arto> <python of tifffile>
#
# A file that files.txt marks "bridge" must come back byte for byte. A file marked "none" has no bridge, and -d must
# refuse it and write no file. The files come from tifffile and imagecodecs, outside this tree.
set -u

if [ "$#" -ne 2 ]; then
    echo "usage: entry_tiff_check.sh <arto> <python of tifffile>"
    exit 2
fi
ARTO="$1"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
OUT="$TOP/build/entry_tiff_check"
rm -rf "$OUT"
mkdir -p "$OUT/files" "$OUT/crystals"
"$2" -I "$HERE/entry_tiff_files.py" "$OUT/files" || { echo "  files failed: entry_tiff_files.py wrote none"; exit 2; }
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
while read -r file answer; do
    name="${file%.tif}"
    source="$OUT/files/$file"
    crystal="$OUT/crystals/$name.kcr"
    back="$OUT/crystals/$name.back"
    "$ARTO" -k -o "$crystal" "$source" > "$OUT/crystals/$name.log" 2>&1
    made=$?
    [ "$made" -eq 0 ] && [ -s "$crystal" ] && say "$name" pass || say "$name" fail "arto wrote no crystal"
    "$ARTO" -t "$crystal" > /dev/null 2>&1 && say "$name" pass || say "$name" fail "-t refuses the crystal"
    if [ "$answer" = bridge ]; then
        "$ARTO" -d -o "$back" "$crystal" > /dev/null 2>&1 && say "$name" pass || say "$name" fail "-d refuses the crystal"
        cmp -s "$source" "$back/$file" && say "$name" pass || say "$name" fail "the file back differs from the source"
    else
        "$ARTO" -d -o "$back" "$crystal" > /dev/null 2>&1 && say "$name" fail "-d wrote a file with no bridge" ||
            say "$name" pass
        [ ! -e "$back/$file" ] && say "$name" pass || say "$name" fail "-d left a file with no bridge"
    fi
done < "$OUT/files/files.txt"
echo "  entry_tiff_check: $((passed + failed)) checks, $failed failed"
[ "$failed" -eq 0 ]

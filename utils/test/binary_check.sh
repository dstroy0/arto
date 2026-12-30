#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Starts a program of arto on this system. It compresses a small NRRD file, checks the crystal, and writes the file again.
# The file back must equal the source byte for byte. It exits with 1 where one of them fails.
#
#     utils/test/binary_check.sh <arto>
set -u

if [ "$#" -ne 1 ]; then
    echo "usage: binary_check.sh <arto>"
    exit 2
fi
ARTO="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="$TOP/build/binary_check"
rm -rf "$OUT"
mkdir -p "$OUT" && cd "$OUT" || exit 1
chmod +x "$ARTO"
{
    printf 'NRRD0004\ntype: uint16\ndimension: 3\nsizes: 32 24 4\nendian: little\nencoding: raw\n\n'
    # 3,072 samples of 2 bytes, whose bytes are all letters
    awk 'BEGIN { for (at = 0; at < 6144; at += 1) printf "%c", 65 + ((at * at + int(at / 64)) % 23) }'
} > volume.nrrd
said()
{
    echo "+ $(basename "$ARTO") $*"
    "$ARTO" "$@" || { echo "  FAIL  exit $?"; exit 1; }
}
said -V
said -k -a zyx -o volume.kcr volume.nrrd
said -t volume.kcr
said -d -o back volume.kcr
cmp volume.nrrd back/volume.nrrd || { echo "  FAIL  the file back differs from the source"; exit 1; }
echo "  binary_check: $(basename "$ARTO") starts, and the file comes back byte for byte"

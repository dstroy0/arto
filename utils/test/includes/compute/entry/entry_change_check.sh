#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Writes to the files of a shard through a mount, beside the same writes to a plain folder (entry_change_check.py). It needs
# Linux with /dev/fuse and fusermount3. A machine without one of them has nothing to check, and the script says so.
#
#     utils/test/includes/compute/entry/entry_change_check.sh <arto> <python of tifffile and zarr-python 2>
set -u

if [ "$#" -ne 2 ]; then
    echo "usage: entry_change_check.sh <arto> <python of tifffile and zarr-python 2>"
    exit 2
fi
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
if [ "$(uname -s)" != Linux ] || [ ! -r /dev/fuse ] || ! command -v fusermount3 > /dev/null; then
    echo "  entry_change_check: no FUSE on this machine, and nothing to check"
    exit 0
fi
"$2" -I "$HERE/entry_change_check.py" "$1" "$TOP/build/entry_change_check"

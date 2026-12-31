# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_stop_source.py: the source of entry_stop_check.sh, an npy of 16-bit samples, written with no third library.
#
#     python3 -I entry_stop_source.py <out.npy> <planes> <rows> <columns>
#
# The samples are a smooth field with a fixed noise, as a camera gives. The file is the same on every run.
import struct
import sys

out, planes, rows, columns = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
head = "{'descr': '<u2', 'fortran_order': False, 'shape': (%d, %d, %d), }" % (planes, rows, columns)
# the head ends in a line feed, and the magic, its version, its length and the head fill a multiple of 64 bytes
padded = head + " " * (63 - ((10 + len(head)) % 64)) + "\n"
walk = 0x2545F4914F6CDD1D
with open(out, "wb") as file:
    file.write(b"\x93NUMPY\x01\x00" + struct.pack("<H", len(padded)) + padded.encode("ascii"))
    for plane in range(planes):
        row_bytes = bytearray(2 * columns)
        for row in range(rows):
            for column in range(columns):
                walk ^= (walk << 13) & 0xFFFFFFFFFFFFFFFF
                walk ^= walk >> 7
                walk ^= (walk << 17) & 0xFFFFFFFFFFFFFFFF
                value = 2000 + ((row * 7 + column * 3 + plane * 11) % 4096) + (walk & 63)
                struct.pack_into("<H", row_bytes, 2 * column, value)
            file.write(row_bytes)

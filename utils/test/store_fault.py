# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# store_fault.py: puts one known fault into the writer of krep in this copy of the tree. A run of the store checks then
# shows that each check fails. A person starts it by hand through the workflow store.yml. It never goes to main.
#
#     python3 -I utils/test/store_fault.py <fault>
#
# place: the writer writes each k-file at its own path, and no move puts it there. A stop in the write then leaves a
#        short crystal under its own name. The checks entry_stop_check and krep_disk_check must fail.
# close: the writer never closes the file to the device before the move. krep_disk_check must fail. A stop of the
#        process loses no page of the cache, and so entry_stop_check cannot see this fault.
import os
import sys

TOP = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
KREP_IO = os.path.join(TOP, "deps", "base", "includes", "file_defs", "krep", "krep_io.c")

FAULTS = {
    "place": [
        ("beside->file = platform_file_made(beside->part);", "beside->file = platform_file_made(beside->path);"),
        ("if (platform_file_placed(beside->part, beside->path) == 0)", "if (0)"),
    ],
    "close": [
        ("const int closed = platform_file_closed(beside->file);", "const int closed = 1;"),
    ],
}


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in FAULTS:
        print("usage: store_fault.py <%s>" % "|".join(sorted(FAULTS)))
        return 2
    with open(KREP_IO, "r", encoding="utf-8", newline="") as file:
        text = file.read()
    for old, new in FAULTS[sys.argv[1]]:
        # each text must stand once. The fault then goes where this file names it and nowhere else
        if text.count(old) != 1:
            print("  FAIL  fault %s: '%s' stands %d times in krep_io.c" % (sys.argv[1], old, text.count(old)))
            return 1
        text = text.replace(old, new)
    with open(KREP_IO, "w", encoding="utf-8", newline="") as file:
        file.write(text)
    print("  fault %s is in %s" % (sys.argv[1], KREP_IO))
    return 0


if __name__ == "__main__":
    sys.exit(main())

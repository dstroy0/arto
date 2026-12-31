# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# store_fault.py: puts one known fault into the writer of krep in this copy of the tree. A run of the store checks then
# shows that each check fails. A person starts it by hand through the workflow store.yml. It never goes to main.
#
#     python3 -I utils/test/store_fault.py <fault>
#
# place: the writer writes each k-file at its own path, and no move puts it there. A stop in the write leaves a short
#        crystal under its own name. The check krep_disk_check must fail. The write of a small crystal takes a few
#        milliseconds, and a stop of entry_stop_check seldom falls in it.
#
# close: the writer never closes the file to the device before the move. The check krep_disk_check must fail. A stop
#        of the process loses no page of the cache. The check entry_stop_check thus cannot see this fault.
#
# early: arto removes the source once it read it, before its crystal is on the disk. A stop in the encode then leaves
#        no source and no crystal. The check entry_stop_check must fail.
#
# shard: the walk of a shard takes a first tag of any place as the tag of the part at its place. The check
#        krep_shard_check must fail its row of a tag of another place.
import os
import sys

TOP = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
WHOLE_FILE = os.path.join(TOP, "deps", "export", "includes", "base", "whole_file", "whole_file.c")
KREP_IO = os.path.join(TOP, "deps", "base", "includes", "file_defs", "krep", "krep_io.c")
ENTRY_CRYSTAL = os.path.join(TOP, "includes", "compute", "entry", "entry_crystal.c")
SOURCE_READ = "    record->source_read = ok ? 1ULL : 0ULL;\n    const unsigned long long lanes = ok ? entry_lanes(extent) : 0ULL;"

# each fault: the file, the text that it holds once, and the text that takes its place
FAULTS = {
    "place": [
        (WHOLE_FILE, "writing->file = platform_file_made(writing->part);",
         "writing->file = platform_file_made(writing->path);"),
        (WHOLE_FILE, "ok = platform_file_placed(writing->part, writing->path);", "ok = 1;"),
    ],
    "close": [
        (WHOLE_FILE, "ok = platform_file_closed(writing->file) && ok;", "ok = (writing->file >= 0) && ok;"),
    ],
    "early": [
        (ENTRY_CRYSTAL, SOURCE_READ, SOURCE_READ + "\n    (void)platform_file_removed(ingest->source);"),
    ],
    "shard": [
        (KREP_IO, "(tag[1] != 0ULL) && (tag[2] == at) &&", "(tag[1] != 0ULL) &&"),
    ],
}


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in FAULTS:
        print("usage: store_fault.py <%s>" % "|".join(sorted(FAULTS)))
        return 2
    for path, old, new in FAULTS[sys.argv[1]]:
        with open(path, "r", encoding="utf-8", newline="") as file:
            text = file.read()
        # each text must stand once. The fault then goes where this file names it and nowhere else
        if text.count(old) != 1:
            print("  FAIL  fault %s: '%s' stands %d times in %s" % (sys.argv[1], old, text.count(old), path))
            return 1
        with open(path, "w", encoding="utf-8", newline="") as file:
            file.write(text.replace(old, new))
        print("  fault %s is in %s" % (sys.argv[1], path))
    return 0


if __name__ == "__main__":
    sys.exit(main())

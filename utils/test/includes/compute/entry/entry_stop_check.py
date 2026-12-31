# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_stop_check.py: stops arto at points spread over a compress, with no chance to clean up. On Linux and macOS the
# stop is SIGKILL, and on Windows it is TerminateProcess. After each stop the check holds the folder to the rule of a
# stop. The source is there, or a whole crystal is there that gives the source back byte for byte. A crystal at its
# own name must check under arto -t, and a stop never leaves a crystal that does not. A file in its write (.writing)
# can stay.
#
# Then a compress under -f that fails must leave the crystal that was at its path.
#
#     python3 -I entry_stop_check.py <arto> [stops] [planes rows columns]
#
# The source is an npy of 16-bit samples that the check writes with no third library, the same on every run. The
# check stops the process alone. A loss of power can lose what the device holds in its own cache. No check here makes
# one. A small source gives a short run, and the stops then fall closer together in time.
import os
import shutil
import struct
import subprocess
import sys
import time


def source_written(path, planes, rows, columns):
    """An npy of planes x rows x columns samples of 16 bits: a smooth field with a fixed noise, as a camera gives."""
    head = "{'descr': '<u2', 'fortran_order': False, 'shape': (%d, %d, %d), }" % (planes, rows, columns)
    # the head ends in a line feed. The magic, its version, its length and the head fill a multiple of 64 bytes
    padded = head + " " * (63 - ((10 + len(head)) % 64)) + "\n"
    walk = 0x2545F4914F6CDD1D
    with open(path, "wb") as file:
        file.write(b"\x93NUMPY\x01\x00" + struct.pack("<H", len(padded)) + padded.encode("ascii"))
        row_bytes = bytearray(2 * columns)
        for plane in range(planes):
            for row in range(rows):
                for column in range(columns):
                    walk ^= (walk << 13) & 0xFFFFFFFFFFFFFFFF
                    walk ^= walk >> 7
                    walk ^= (walk << 17) & 0xFFFFFFFFFFFFFFFF
                    value = 2000 + ((row * 7 + column * 3 + plane * 11) % 4096) + (walk & 63)
                    struct.pack_into("<H", row_bytes, 2 * column, value)
                file.write(row_bytes)


def same_bytes(one, other):
    """1 where both files exist and hold the same bytes."""
    if not (os.path.isfile(one) and os.path.isfile(other)):
        return False
    if os.path.getsize(one) != os.path.getsize(other):
        return False
    with open(one, "rb") as first, open(other, "rb") as second:
        while True:
            block = first.read(1 << 20)
            if block != second.read(1 << 20):
                return False
            if not block:
                return True


def folder_cleared(path):
    """The folder at path, empty. Windows can hold a file of a stopped process for a short time."""
    for _ in range(50):
        shutil.rmtree(path, ignore_errors=True)
        if not os.path.exists(path):
            break
        time.sleep(0.1)
    os.makedirs(path)


def arto_ran(arto, folder, *words):
    """arto with the words, in the folder. 1 where it ended with 0."""
    done = subprocess.run([arto, *words], cwd=folder, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return done.returncode == 0


def crystal_whole(arto, folder, crystal, source):
    """1 where the crystal checks under -t, and -d gives the source back byte for byte."""
    back = os.path.join(folder, "back")
    shutil.rmtree(back, ignore_errors=True)
    if not (arto_ran(arto, folder, "-q", "-t", crystal) and arto_ran(arto, folder, "-q", "-d", "-o", "back", crystal)):
        return False
    files = sorted(os.listdir(back)) if os.path.isdir(back) else []
    whole = len(files) == 1 and same_bytes(source, os.path.join(back, files[0]))
    shutil.rmtree(back, ignore_errors=True)
    return whole


def main():
    if len(sys.argv) not in (2, 3, 6):
        print("usage: entry_stop_check.py <arto> [stops] [planes rows columns]")
        return 2
    arto = os.path.abspath(sys.argv[1])
    stops = int(sys.argv[2]) if len(sys.argv) > 2 else 48
    shape = tuple(int(word) for word in sys.argv[3:6]) if len(sys.argv) == 6 else (6, 1024, 1024)
    top = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "..", "..", ".."))
    work = os.path.join(top, "build", "entry_stop_check")
    run = os.path.join(work, "run")
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(run)
    source = os.path.join(work, "source.npy")
    source_written(source, *shape)
    print("        source: %d x %d x %d samples, %d bytes" % (*shape, os.path.getsize(source)))

    # One whole run gives the length of a run, the time of its first k-file and the name of its crystal. The check
    # looks at the folder each millisecond while the run lasts
    shutil.copyfile(source, os.path.join(run, "source.npy"))
    begun = time.perf_counter()
    process = subprocess.Popen(
        [arto, "-q", "-a", "zyx", "source.npy"], cwd=run, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL
    )
    first_write = None
    while process.poll() is None:
        if first_write is None and any(name != "source.npy" for name in os.listdir(run)):
            first_write = time.perf_counter() - begun
        time.sleep(0.001)
    span = time.perf_counter() - begun
    if process.returncode != 0:
        print("  FAIL  a whole run of arto failed")
        return 1
    first_write = span if first_write is None else first_write
    crystals = [name for name in os.listdir(run) if name.endswith(".kcr")]
    if not crystals or os.path.exists(os.path.join(run, "source.npy")):
        print("  FAIL  a whole run left no crystal or kept its source")
        return 1
    crystal = crystals[0]
    print("        a whole run: %.0f us, its first k-file at %.0f us, crystal %s" % (span * 1e6, first_write * 1e6, crystal))

    failed = 0
    # the count of each state: 2 x source there + crystal there
    counts = [0, 0, 0, 0]
    # The stops that found arto still at work, and of those the stops that found a k-file of the run in the folder. A
    # fast machine can put every stop before the write or after the end, and these counts show that
    working = 0
    writing = 0
    for stop in range(1, stops + 1):
        folder_cleared(run)
        shutil.copyfile(source, os.path.join(run, "source.npy"))
        # The first half of the stops lie at even steps over the run. The second half lie at even steps from its first
        # k-file to a little past its end. The writes take a small part of a run
        half = stops // 2
        if stop <= half:
            delay = (span * stop) / half
        else:
            window = span - first_write
            delay = first_write + (window * (stop - half)) / (stops - half) + window / (2 * (stops - half))
        process = subprocess.Popen(
            [arto, "-q", "-a", "zyx", "source.npy"], cwd=run, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL
        )
        time.sleep(delay)
        if process.poll() is None:
            working += 1
            names = os.listdir(run)
            writing += int(any(name.startswith(crystal) or name.endswith(".writing") for name in names))
        process.kill()
        process.wait()
        source_there = same_bytes(source, os.path.join(run, "source.npy"))
        crystal_there = os.path.exists(os.path.join(run, crystal))
        crystal_good = crystal_there and crystal_whole(arto, run, crystal, source)
        counts[2 * int(source_there) + int(crystal_there)] += 1
        if (not source_there and not crystal_good) or (crystal_there and not crystal_good):
            failed = 1
            print(
                "  FAIL  stop %d at %.0f us: source %d, crystal %d, whole %d"
                % (stop, delay * 1e6, source_there, crystal_there, crystal_good)
            )
            print("        " + ", ".join(sorted(os.listdir(run))))
    print(
        "        stops: %d with the source alone, %d with both, %d with the crystal alone, %d with neither"
        % (counts[2], counts[3], counts[1], counts[0])
    )
    print(
        "        stops before arto ended: %d of %d, and %d of them with a k-file of the run in the folder"
        % (working, stops, writing)
    )
    if writing == 0:
        failed = 1
        print("  FAIL  stop: no stop fell in a write, and so the stops checked no write")
    if failed == 0 and counts[0] == 0:
        print("  pass  stop: each of %d stops of a compress left the source or a whole crystal" % stops)
    else:
        print("  FAIL  stop: a stop of a compress lost the source or left a broken crystal")
        failed = 1

    # A compress under -f that fails leaves the crystal that was at the path. The check cuts the source short. Its
    # read then fails before any write
    over = os.path.join(work, "over")
    folder_cleared(over)
    shutil.copyfile(source, os.path.join(over, "source.npy"))
    if not arto_ran(arto, over, "-q", "-k", "-a", "zyx", "source.npy"):
        print("  FAIL  over: the first run failed")
        return 1
    old = os.path.join(work, "old.kcr")
    shutil.copyfile(os.path.join(over, crystal), old)
    with open(source, "rb") as whole, open(os.path.join(over, "source.npy"), "wb") as cut:
        cut.write(whole.read(4096))
    if arto_ran(arto, over, "-q", "-f", "-a", "zyx", "source.npy"):
        failed = 1
        print("  FAIL  over: a compress of a source cut short passed")
    elif same_bytes(old, os.path.join(over, crystal)):
        print("  pass  over: a compress under -f that fails leaves the crystal that was at the path")
    else:
        failed = 1
        print("  FAIL  over: a compress under -f that failed took away the crystal that was at the path")
        print("        " + ", ".join(sorted(os.listdir(over))))
    return failed


if __name__ == "__main__":
    sys.exit(main())

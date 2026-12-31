# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_member_check.py: two members of one source whose names are one file on this system. The source is a zip of DICOM
# slices, since a zip holds any two names. The check asks the file system which names it takes as one.
#
# Where the names are two files, -d must give each slice back. Where they are one file, -d must end with 1, name the
# member and leave no file. A source with a member that cannot come back must stay. A second -d into the same folder
# must write over the files of the first.
#
# A -d that fails must leave each file that was there before it as it was. The check puts files of its own at the paths
# of two members. Then two names meet, or a folder is at the path of the third member.
#
#     python3 -I entry_member_check.py <arto>
import os
import shutil
import struct
import subprocess
import sys
import zipfile

ROWS, COLUMNS = 24, 32


def element(group, number, kind, value):
    """One element of an explicit little-endian DICOM file."""
    if len(value) % 2 != 0:
        value += b"\0" if kind in (b"UI", b"OB") else b" "
    if kind in (b"OB", b"OW"):
        return struct.pack("<HH2sHI", group, number, kind, 0, len(value)) + value
    return struct.pack("<HH2sH", group, number, kind, len(value)) + value


def dicom(position):
    """The slice at `position` of a series, of 16-bit samples."""
    meta = element(2, 1, b"OB", b"\0\1") + element(2, 2, b"UI", b"1.2.840.10008.5.1.4.1.1.4")
    meta += element(2, 3, b"UI", b"1.2.3.%d" % (position + 1)) + element(2, 0x10, b"UI", b"1.2.840.10008.1.2.1")
    body = element(0x20, 0x13, b"IS", b"%d" % (position + 1))
    body += element(0x20, 0x32, b"DS", b"0\\0\\%d" % position)
    body += element(0x20, 0x37, b"DS", b"1\\0\\0\\0\\1\\0")
    body += element(0x28, 2, b"US", struct.pack("<H", 1)) + element(0x28, 4, b"CS", b"MONOCHROME2")
    for number, value in ((0x10, ROWS), (0x11, COLUMNS), (0x100, 16), (0x101, 16), (0x102, 15), (0x103, 0)):
        body += element(0x28, number, b"US", struct.pack("<H", value))
    samples = struct.pack("<%dH" % (ROWS * COLUMNS), *((at * 5 + position * 77) % 4096 for at in range(ROWS * COLUMNS)))
    head = element(2, 0, b"UL", struct.pack("<I", len(meta))) + meta
    return b"\0" * 128 + b"DICM" + head + body + element(0x7FE0, 0x10, b"OW", samples)


def one_file(folder, names):
    """1 where the file system takes two of `names` as one file."""
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    for name in names:
        open(os.path.join(folder, name), "wb").close()
    return len(os.listdir(folder)) != len(names)


def contents(folder):
    """The bytes of each file under `folder`, in a fixed order."""
    return sorted(open(os.path.join(top, name), "rb").read() for top, _, names in os.walk(folder) for name in names)


def tree(folder):
    """Each file under `folder` with its bytes, and each folder."""
    found = {}
    for top, folders, names in os.walk(folder):
        found.update({os.path.relpath(os.path.join(top, name), folder): None for name in folders})
        found.update({os.path.relpath(os.path.join(top, name), folder): open(os.path.join(top, name), "rb").read()
                      for name in names})
    return found


def kept(arto, crystal, back, names, blocked):
    """What a -d that must fail does to files that are there, as a list of results."""
    shutil.rmtree(back, ignore_errors=True)
    os.makedirs(os.path.join(back, "s"))
    for name in names[:1] + names[2:]:
        if name != blocked:
            with open(os.path.join(back, "s", name), "wb") as own:
                own.write(b"a file of the user at " + name.encode("utf-8"))
    if blocked is not None:
        os.makedirs(os.path.join(back, "s", blocked))
    before = tree(back)
    done = subprocess.run([arto, "-d", "-o", back, crystal], capture_output=True, check=False)
    after = tree(back)
    lost = sorted(name for name in before if after.get(name, b"") != before[name])
    return [(done.returncode == 1, "-d over a user's files ended with %d" % done.returncode),
            (not lost, "a -d that failed changed the user's files %s" % lost),
            (sorted(after) == sorted(before), "a -d that failed left %s" % sorted(set(after) - set(before)))]


def main():
    arto = os.path.abspath(sys.argv[1])
    room = os.path.abspath(os.path.join("build", "entry_member_check"))
    shutil.rmtree(room, ignore_errors=True)
    os.makedirs(room)
    failed = checks = 0
    cases = {"plain": ("a.dcm", "b.dcm", "c.dcm"), "case": ("a.dcm", "A.dcm", "b.dcm"),
             "form": ("caf\u00e9.dcm", "cafe\u0301.dcm", "b.dcm"), "same": ("a.dcm", "a.dcm", "b.dcm")}
    for case, names in cases.items():
        meets = one_file(os.path.join(room, "names"), names)
        source, crystal, back = (os.path.join(room, case + end) for end in (".zip", ".kcr", ".back"))
        with zipfile.ZipFile(source, "w", zipfile.ZIP_DEFLATED) as archive:
            for position, name in enumerate(names):
                archive.writestr(zipfile.ZipInfo("s/" + name), dicom(position))
        packed = subprocess.run([arto, "-m", "s", "-o", crystal, source], capture_output=True, check=False)
        results = [(os.path.exists(source), "the source went"), (packed.returncode in (0, 1), "the pack broke")]
        if packed.returncode == 0:
            for turn in (1, 2):
                done = subprocess.run([arto, "-d", "-o", back, crystal], capture_output=True, check=False)
                files = contents(back)
                if meets:
                    said = done.stderr + done.stdout
                    results.append((done.returncode == 1 and not files, "-d ended with %d and %d files in turn %d"
                                    % (done.returncode, len(files), turn)))
                    results.append((b"the member s/" in said or case == "same", "no word names the member"))
                else:
                    results.append((done.returncode == 0 and files == sorted(map(dicom, range(3))),
                                    "-d ended with %d and %d files in turn %d" % (done.returncode, len(files), turn)))
            results += kept(arto, crystal, back, names, None if meets else names[2])
        else:
            results.append((meets, "the pack refused a source that can come back"))
        for passed, what in results:
            checks += 1
            failed += 0 if passed else 1
            if not passed:
                print("  FAIL  %s: %s" % (case, what))
        print("  %s: the names are %s here" % (case, "one file" if meets else "each a file"))
    print("  entry_member_check: %d checks, %d failed" % (checks, failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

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
# A -d writes into a folder that ends in .writing first. A kill leaves that folder, and the next -d must end well and
# take it away. A -d beside one that still runs must leave its folder. The system can also refuse a move after others.
# Each member must then be in its place or whole in that folder. A -d after that must give them all.
#
# A source whose bytes are not those of its crystal must stay. The check changes one byte of a source while the pack
# runs, after the pack read it. That is how a wrong read of the source looks to arto.
#
#     python3 -I entry_member_check.py <arto>
import json
import os
import shutil
import struct
import subprocess
import sys
import time
import zipfile

ROWS, COLUMNS = 24, 32


def element(group, number, kind, value):
    """One element of an explicit little-endian DICOM file."""
    if len(value) % 2 != 0:
        value += b"\0" if kind in (b"UI", b"OB") else b" "
    if kind in (b"OB", b"OW"):
        return struct.pack("<HH2sHI", group, number, kind, 0, len(value)) + value
    return struct.pack("<HH2sH", group, number, kind, len(value)) + value


def dicom(position, rows=ROWS, columns=COLUMNS):
    """The slice at `position` of a series, of 16-bit samples."""
    meta = element(2, 1, b"OB", b"\0\1") + element(2, 2, b"UI", b"1.2.840.10008.5.1.4.1.1.4")
    meta += element(2, 3, b"UI", b"1.2.3.%d" % (position + 1)) + element(2, 0x10, b"UI", b"1.2.840.10008.1.2.1")
    body = element(0x20, 0x13, b"IS", b"%d" % (position + 1))
    body += element(0x20, 0x32, b"DS", b"0\\0\\%d" % position)
    body += element(0x20, 0x37, b"DS", b"1\\0\\0\\0\\1\\0")
    body += element(0x28, 2, b"US", struct.pack("<H", 1)) + element(0x28, 4, b"CS", b"MONOCHROME2")
    for number, value in ((0x10, rows), (0x11, columns), (0x100, 16), (0x101, 16), (0x102, 15), (0x103, 0)):
        body += element(0x28, number, b"US", struct.pack("<H", value))
    samples = struct.pack("<%dH" % (rows * columns), *((at * 5 + position * 77) % 4096 for at in range(rows * columns)))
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


def stages(back):
    """The folders of a write under `back`."""
    return sorted(name for name in os.listdir(back) if name.endswith(".writing")) if os.path.isdir(back) else []


def series(arto, room, name, members):
    """The crystal of a zip of the slices `members`."""
    source, crystal = os.path.join(room, name + ".zip"), os.path.join(room, name + ".kcr")
    with zipfile.ZipFile(source, "w", zipfile.ZIP_DEFLATED) as archive:
        for member, data in members.items():
            archive.writestr(zipfile.ZipInfo("s/" + member), data)
    subprocess.run([arto, "-m", "s", "-o", crystal, source], capture_output=True, check=True)
    return crystal


def begun(arto, back, crystal):
    """A -d that runs, once its folder is there, or that ended before."""
    running = subprocess.Popen([arto, "-d", "-o", back, crystal], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    while running.poll() is None and not stages(back):
        time.sleep(0.0005)
    return running


def stopped(arto, room):
    """Kills of a -d, and two of them at one time."""
    members = {"%d.dcm" % at: dicom(at, 512, 512) for at in range(12)}
    crystal, back = series(arto, room, "large", members), os.path.join(room, "large.back")
    small = series(arto, room, "small", {"small.dcm": dicom(40)})
    whole, results, killed, beside = sorted(members.values()), [], 0, 0
    for turn in range(8):
        shutil.rmtree(back, ignore_errors=True)
        os.makedirs(os.path.join(back, "s"))
        with open(os.path.join(back, "s", "0.dcm"), "wb") as own:
            own.write(b"a file of the user")
        running = begun(arto, back, crystal)
        time.sleep(0.002 * turn)
        running.kill()
        running.wait()
        left = stages(back)
        with open(os.path.join(back, "s", "0.dcm"), "rb") as own:
            results.append((own.read() in (b"a file of the user", members["0.dcm"]), "a kill broke a file of the user"))
        done = subprocess.run([arto, "-d", "-o", back, crystal], capture_output=True, check=False)
        results.append((done.returncode == 0 and contents(back) == whole and not stages(back),
                        "the -d after a kill ended with %d and left %s" % (done.returncode, stages(back))))
        if left:
            killed += 1
            results.append((left[0].encode() in done.stderr + done.stdout, "no word names the folder of the kill"))
    for _ in range(8):
        shutil.rmtree(back, ignore_errors=True)
        os.makedirs(back)
        running = begun(arto, back, crystal)
        other = subprocess.run([arto, "-d", "-o", back, small], capture_output=True, check=False)
        beside += 1 if running.poll() is None else 0
        results.append((other.returncode == 0 and running.wait() == 0 and not stages(back) and
                        contents(back) == sorted(whole + [dicom(40)]), "two at one time did not both end well"))
    print("  stops: %d of 8 kills left a folder, and %d of 8 pairs ran at one time" % (killed, beside))
    return results


def unlocked(arto, room):
    """The folders of a kill before the lock is there: one with no file goes away, and one with a file stays."""
    crystal, back = os.path.join(room, "small.kcr"), os.path.join(room, "unlocked.back")
    os.makedirs(os.path.join(back, ".1.0.writing", "files"))
    os.makedirs(os.path.join(back, ".2.0.writing"))
    os.makedirs(os.path.join(back, ".3.0.writing", "files"))
    with open(os.path.join(back, ".3.0.writing", "files", "own.txt"), "wb") as own:
        own.write(b"a file of the user")
    done = subprocess.run([arto, "-d", "-o", back, crystal], capture_output=True, check=False)
    return [(done.returncode == 0, "a -d beside such folders ended with %d" % done.returncode),
            (stages(back) == [".3.0.writing"], "the folders with no lock are now %s" % stages(back)),
            (b"a file of the user" in contents(back), "a folder with no lock lost its file")]


def refused(arto, room):
    """A move that the system refuses after another one. The check holds a file on Windows, and a folder elsewhere."""
    if os.name != "nt" and os.geteuid() == 0:
        print("  moves: root moves each file, and so no move is refused here")
        return []
    # a zarr store of two chunks, each in a folder of its own
    store, crystal, back = (os.path.join(room, "moves" + end) for end in (".zarr", ".ksh", ".back"))
    head = {"zarr_format": 3, "node_type": "array", "shape": [8, 24, 32], "data_type": "uint16", "fill_value": 0,
            "chunk_grid": {"name": "regular", "configuration": {"chunk_shape": [4, 24, 32]}},
            "chunk_key_encoding": {"name": "default", "configuration": {"separator": "/"}},
            "codecs": [{"name": "bytes", "configuration": {"endian": "little"}}], "attributes": {}}
    members = {"zarr.json": json.dumps(head).encode("ascii")}
    members.update({"c/%d/0/0" % chunk: struct.pack("<3072H", *((at * 5 + chunk * 77) % 4096 for at in range(3072)))
                    for chunk in range(2)})
    for name, data in members.items():
        os.makedirs(os.path.dirname(os.path.join(store, name)), exist_ok=True)
        with open(os.path.join(store, name), "wb") as member:
            member.write(data)
    subprocess.run([arto, "-k", "-a", "zyx", "-o", crystal, store], capture_output=True, check=True)
    place = os.path.join(back, "c", "1", "0", "0")
    os.makedirs(os.path.dirname(place))
    with open(place, "wb") as own:
        own.write(b"a file of the user")
    held = open(place, "rb") if os.name == "nt" else None
    if held is None:
        os.chmod(os.path.dirname(place), 0o555)
    done = subprocess.run([arto, "-d", "-o", back, crystal], capture_output=True, check=False)
    said = done.stderr + done.stdout
    if held is None:
        os.chmod(os.path.dirname(place), 0o755)
    else:
        held.close()
    left = stages(back)
    with open(place, "rb") as own:
        kept_own = own.read() == b"a file of the user"
    results = [(done.returncode == 1, "a refused move ended with %d" % done.returncode),
               (kept_own, "a refused move changed the file of the user"),
               (len(left) == 1 and left[0].encode() in said, "no word names the folder that holds the rest"),
               # the folder holds an empty file for its lock too
               (contents(back) == sorted(list(members.values()) + [b"", b"a file of the user"]),
                "a member is neither in its place nor in the folder")]
    done = subprocess.run([arto, "-d", "-o", back, crystal], capture_output=True, check=False)
    results.append((done.returncode == 0 and contents(back) == sorted(members.values()) and not stages(back),
                    "the -d after a refused move ended with %d" % done.returncode))
    return results


def changed(arto, room):
    """A byte of a source changed after the pack read it: of one file, and of a chunk of a store."""
    results, caught = [], 0
    samples = struct.pack("<8192H", *((at * 40503) % 65521 for at in range(8192))) * 128
    head = "{'descr': '<u2', 'fortran_order': False, 'shape': (4, 512, 512), }"
    head = (head + " " * (63 - (10 + len(head)) % 64) + "\n").encode("ascii")
    layout = {"zarr_format": 3, "node_type": "array", "shape": [4, 512, 512], "data_type": "uint16", "fill_value": 0,
              "chunk_grid": {"name": "regular", "configuration": {"chunk_shape": [4, 512, 512]}},
              "chunk_key_encoding": {"name": "default", "configuration": {"separator": "/"}},
              "codecs": [{"name": "bytes", "configuration": {"endian": "little"}}], "attributes": {}}
    for kind in ("npy", "zarr"):
        folder = os.path.join(room, "changed_" + kind)
        source = os.path.join(folder, "volume." + kind)
        data = source if kind == "npy" else os.path.join(source, "c", "0", "0", "0")
        os.makedirs(os.path.dirname(data))
        with open(data, "wb") as file:
            file.write((b"\x93NUMPY\x01\x00" + struct.pack("<H", len(head)) + head if kind == "npy" else b"") + samples)
        if kind == "zarr":
            with open(os.path.join(source, "zarr.json"), "wb") as file:
                file.write(json.dumps(layout).encode("ascii"))
        running = subprocess.Popen([arto, "-a", "zyx", "-P", "encode", source], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        # a file beside the source shows that the pack has the samples in its memory
        while running.poll() is None and len(os.listdir(folder)) == 1:
            time.sleep(0.0005)
        wrote = False
        while running.poll() is None and not wrote:
            try:
                with open(data, "r+b") as file:
                    file.seek(1000001)
                    file.write(b"\xA5")
                wrote = True
            except OSError:
                time.sleep(0.0005)
        said = running.communicate()[0]
        if wrote:
            caught += 1
            results.append((os.path.exists(data), "the pack of a %s removed a source that is not in its crystal" % kind))
            results.append((b"kept" in said or b"not compressed" in said, "no word says that the %s stays" % kind))
    # the same source with no change goes
    source = os.path.join(room, "changed_npy", "whole.npy")
    with open(source, "wb") as file:
        file.write(b"\x93NUMPY\x01\x00" + struct.pack("<H", len(head)) + head + samples)
    subprocess.run([arto, "-a", "zyx", "-P", "encode", source], capture_output=True, check=True)
    results.append((not os.path.exists(source), "a source with no change stayed"))
    print("  changes: %d of 2 sources changed while a pack ran" % caught)
    return results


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
    for passed, what in stopped(arto, room) + unlocked(arto, room) + refused(arto, room) + changed(arto, room):
        checks += 1
        failed += 0 if passed else 1
        if not passed:
            print("  FAIL  %s" % what)
    print("  entry_member_check: %d checks, %d failed" % (checks, failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

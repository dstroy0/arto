# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""Writes through a mount of a shard (arto -F -W), beside the same writes to a plain folder.

    entry_change_check.py <arto> <work folder>

Every read of the shard after them must give the files of the plain folder: the mount, a mount with no -W, and -d. The
crystals and the construction set of the shard must stay as they were, byte for byte.
"""

import os
import random
import shutil
import signal
import subprocess
import sys
import time

import numcodecs
import numpy
import tifffile
import zarr

arto, work = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
passed = failed = 0
draw = random.Random(11)


def check(what, holds):
    global passed, failed
    passed += bool(holds)
    failed += not holds
    print("  %s  %s" % ("pass" if holds else "FAIL", what), flush=True)


def run(*words):
    done = subprocess.run([arto, *words], capture_output=True, text=True, timeout=120, check=False)
    return done.returncode, done.stdout + done.stderr


def files_of(folder):
    found = {}
    for place, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(place, name)
            with open(path, "rb") as file:
                found[os.path.relpath(path, folder)] = file.read()
    return found


class Mount:
    """The files of the shard at `shard`, mounted until ended."""

    def __init__(self, shard, *words):
        self.folder = shard + ".mount"
        os.makedirs(self.folder, exist_ok=True)
        self.process = subprocess.Popen([arto, "-F", self.folder, *words, shard], stdout=subprocess.PIPE,
                                        stderr=subprocess.STDOUT, text=True)
        self.up = False
        for _ in range(400):
            if os.path.ismount(self.folder):
                self.up = True
                break
            if self.process.poll() is not None:
                break
            time.sleep(0.02)
        self.files = os.path.join(self.folder, os.path.basename(shard) + ".parent")

    def ended(self):
        if self.up:
            subprocess.run(["fusermount3", "-u", self.folder], check=True)
        out = self.process.communicate(timeout=60)[0]
        return self.process.returncode, out

    def killed(self):
        self.process.send_signal(signal.SIGKILL)
        self.process.communicate()
        for _ in range(400):
            if not os.path.ismount(self.folder):
                return
            time.sleep(0.02)


def changed(sides, steps, sync=False):
    """Drawn writes and resizes, the same in the folder of each side."""
    names = sorted(files_of(sides[1]))
    for _ in range(steps):
        name = draw.choice(names)
        paths = [os.path.join(side, name) for side in sides]
        size = os.path.getsize(paths[1])
        kind = draw.randrange(8)
        if kind == 0:
            bytes_now = draw.randrange(2 * size + 100)
            for path in paths:
                os.truncate(path, bytes_now)
        elif kind == 1:
            data = draw.randbytes(draw.randrange(1, 300000))
            for path in paths:
                with open(path, "wb") as file:
                    file.write(data)
        else:
            data, at = draw.randbytes(draw.choice([1, 9, 700, 4096, 70000])), draw.randrange(size + 5000)
            for path in paths:
                with open(path, "r+b") as file:
                    file.seek(at)
                    file.write(data)
                    if sync:
                        file.flush()
                        os.fsync(file.fileno())


def tiff_made(folder):
    path = os.path.join(folder, "image.tif")
    rows, columns = numpy.mgrid[0:1000, 0:1200]
    noise = numpy.random.default_rng(3).integers(0, 30, (1000, 1200))
    tifffile.imwrite(path, (rows * 9 + columns * 5 + noise).astype(numpy.uint16), tile=(256, 256), compression=None)
    return path, ("-M", "6000000")


def zarr_made(folder):
    path = os.path.join(folder, "store.zarr")
    # one chunk for each plane, as the images of a microscope have them, each a frame of LZ4
    group = zarr.open_group(path, mode="w")
    codec = numcodecs.Blosc(cname="lz4", clevel=5, shuffle=numcodecs.Blosc.SHUFFLE)
    rows, columns = numpy.mgrid[0:96, 0:128]
    noise = numpy.random.default_rng(4)
    for name, planes in (("0", 6), ("1", 2)):
        field = 1000 + 300 * numpy.sin(columns / 9.0) * numpy.cos(rows / 7.0)
        values = (field + noise.integers(0, 8, (planes, 96, 128))).astype(numpy.uint16)
        group.create_dataset(name, data=values.reshape(1, 1, planes, 96, 128), chunks=(1, 1, 1, 96, 128), compressor=codec,
                             fill_value=0, write_empty_chunks=True)
    group.attrs["multiscales"] = [{"version": "0.4", "datasets": [{"path": "0"}, {"path": "1"}],
                                  "axes": [{"name": name, "type": "space"} for name in "tczyx"]}]
    return path, ()


shutil.rmtree(work, ignore_errors=True)
for kind, made in (("tiff", tiff_made), ("zarr", zarr_made)):
    folder = os.path.join(work, kind)
    os.makedirs(folder)
    source, words = made(folder)
    shard = os.path.join(folder, "source.ksh")
    code, said = run("-k", *words, "-o", shard, source)
    crystals = b""
    if os.path.isfile(shard):
        with open(shard, "rb") as file:
            crystals = file.read()
    # a source that fits the memory gives a crystal under any name, and the type of the file tells the two apart
    check("%s: the source goes into a shard" % kind, code == 0 and crystals[8:12] == b"KSH\0")
    if crystals[8:12] != b"KSH\0":
        print(said)
        continue
    plain = os.path.join(folder, "plain")
    code, said = run("-d", "-o", plain, shard)
    original = files_of(plain)

    mount = Mount(shard, "-W")
    check("%s: a mount with writes gives the files as they are" % kind, mount.up and files_of(mount.files) == original)
    other = os.path.join(folder, "other")
    os.makedirs(other)
    code, said = run("-F", other, "-W", "-o", other + ".cache", shard)
    check("%s: a second mount with writes is refused" % kind, code != 0)
    changed([mount.files, plain], 60)
    check("%s: 60 drawn writes read back through the mount" % kind, files_of(mount.files) == files_of(plain))
    code, said = mount.ended()
    check("%s: the mount ends with its writes on the shard" % kind, code == 0)
    now = files_of(plain)
    with open(shard, "rb") as file:
        check("%s: the crystals and the construction set stay byte for byte" % kind, file.read(len(crystals)) == crystals)

    code, said = run("-t", shard)
    check("%s: -t verifies the crystals and each write" % kind, code == 0 and "writes on top" in said)
    code, said = run("-l", shard)
    check("%s: -l lists the writes" % kind, code == 0 and said.count("a write on top") >= 60)
    back = os.path.join(folder, "back")
    code, said = run("-d", "-o", back, shard)
    check("%s: -d gives the files with every write in them" % kind, code == 0 and files_of(back) == now)
    mount = Mount(shard)
    sizes = all(os.path.getsize(os.path.join(mount.files, name)) == len(content) for name, content in now.items())
    check("%s: a mount with no -W gives the same files and sizes" % kind, sizes and files_of(mount.files) == now)
    mount.ended()

    # a second round on top of the first, which a kill ends. What a sync sent must be there
    mount = Mount(shard, "-W")
    check("%s: a later mount with writes goes on from there" % kind, mount.up and files_of(mount.files) == now)
    changed([mount.files, plain], 12, sync=True)
    now = files_of(plain)
    seen = files_of(mount.files) == now
    first = sorted(now)[0]
    with open(os.path.join(mount.files, first), "r+b") as file:
        os.fsync(file.fileno())
    mount.killed()
    shutil.rmtree(back)
    code, said = run("-d", "-o", back, shard)
    check("%s: a kill of the mount loses no write that a sync sent" % kind, seen and code == 0 and files_of(back) == now)

    # a push that stopped: the bytes of a tag and of a body, with no end
    whole = os.path.getsize(shard)
    mount = Mount(shard, "-W")
    with open(os.path.join(mount.files, first), "r+b") as file:
        file.write(b"a write that stops")
    mount.ended()
    with open(shard, "r+b") as file:
        file.truncate(os.path.getsize(shard) - 20)
    code, said = run("-t", shard)
    check("%s: a shard whose last write stopped is refused by -t" % kind, code != 0)
    mount = Mount(shard, "-W")
    check("%s: a mount with writes takes the stopped write off" % kind,
          mount.up and files_of(mount.files) == now and os.path.getsize(shard) == whole)
    mount.ended()

    # one byte of a write changed, with its tags as they were
    with open(shard, "r+b") as file:
        file.seek(whole - 32 - 32 - 1)
        byte = file.read(1)
        file.seek(whole - 32 - 32 - 1)
        file.write(bytes([byte[0] ^ 1]))
    code, said = run("-t", shard)
    mount = Mount(shard, "-W")
    check("%s: a write with one bit changed fails -t and mounts nowhere" % kind, code != 0 and not mount.up)
    mount.ended()

tiny = os.path.join(work, "tiny.tif")
tifffile.imwrite(tiny, numpy.arange(400, dtype=numpy.uint16).reshape(20, 20))
code, said = run("-k", "-o", os.path.join(work, "tiny.kcr"), tiny)
mount = Mount(os.path.join(work, "tiny.kcr"), "-W")
code, said = mount.ended()
check("a crystal that is no shard takes no writes, and arto says so", code != 0 and "one shard" in said)
print("  entry_change_check: %d checks, %d failed" % (passed + failed, failed))
sys.exit(1 if failed else 0)

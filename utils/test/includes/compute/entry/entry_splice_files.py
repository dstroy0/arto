# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_splice_files.py: files whose samples lie in one run of their bytes, for entry_splice_check to put through arto.
#
#     python3 -I entry_splice_files.py <folder>
#
# numpy writes the npy and npz files, and this script writes the NRRD, NIfTI and .stack files byte by byte. The file
# files.txt in <folder> names each file and the member that arto reads, or a dash. Then come the axes that arto takes,
# or a dash where the file names its own, and what arto must do with the file. The word bridge means that the file
# must come back byte for byte. The word none means that the file has no bridge, and either means one of the two.
import gzip
import os
import struct
import sys
import zlib

import numpy as np

folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)
rng = np.random.default_rng(1872)
files = []
# The bridge writes a stream of Deflate as zlib writes it. zlib-ng writes other streams. Only some of them are
# streams that zlib writes too. A file of its Deflate has a bridge or none, and the word either says so
deflated = "either" if "zlib-ng" in zlib.ZLIB_RUNTIME_VERSION else "bridge"


def smooth(shape, dtype):
    # a smooth field with a little noise, in the range of the type
    grids = np.meshgrid(*[np.arange(n) for n in shape], indexing="ij")
    field = 1000 + 300 * np.sin(grids[-1] / 9.0) * np.cos(grids[-2] / 7.0) + 40 * grids[0]
    field = field + rng.integers(0, 8, size=shape)
    kind = np.dtype(dtype)
    if kind.kind == "f":
        return field.astype(kind)
    top = np.iinfo(kind).max
    return np.clip(field % (top + 1), 0, top).astype(kind)


def axes(data):
    # an npy file names no axes, and arto takes the last three as z, y and x
    return "tzyx"[4 - data.ndim:]


def npy(name, data, answer="bridge"):
    path = os.path.join(folder, name + ".npy")
    np.save(path, data)
    files.append((name + ".npy", "-", axes(data), answer))


# C order in each type that arto reads, one to eight bytes an element
npy("u1", smooth((3, 40, 50), np.uint8))
npy("u2", smooth((4, 64, 48), np.uint16))
npy("i2", smooth((2, 33, 47), np.int16))
npy("u4", smooth((2, 30, 30), np.uint32))
npy("f4", smooth((2, 32, 32), np.float32))
npy("f8", smooth((32, 32), np.float64))
# the high byte first, and the first axis fastest
npy("u2_big", smooth((3, 40, 40), np.uint16).astype(">u2"))
npy("u2_fortran", np.asfortranarray(smooth((3, 40, 50), np.uint16)))
npy("i4_big_fortran", np.asfortranarray(smooth((5, 20, 30), np.int32).astype(">i4")))
# a header of version 2, which numpy writes where the dictionary passes 65535 bytes
header_v2 = os.path.join(folder, "u2_v2.npy")
with open(header_v2, "wb") as out:
    np.lib.format.write_array(out, smooth((2, 16, 16), np.uint16), version=(2, 0))
files.append(("u2_v2.npy", "-", "zyx", "bridge"))

# an archive of members stored, and one of members of Deflate, each of three members
members = {"a": smooth((2, 32, 32), np.uint16), "b": smooth((40, 40), np.uint8), "c": smooth((3, 20, 20), np.int32)}
np.savez(os.path.join(folder, "stored.npz"), **members)
np.savez_compressed(os.path.join(folder, "deflated.npz"), **members)
for member, data in members.items():
    files.append(("stored.npz", member, axes(data), "bridge"))
    files.append(("deflated.npz", member, axes(data), deflated))



def nrrd(name, data, encoding="raw", detached=False, skip=0, answer="bridge"):
    # an NRRD file of format 4: its sizes run from the fastest axis, and a blank line ends the header (NRRD0004)
    kind = {"u1": "uint8", "u2": "uint16", "i2": "int16", "u4": "uint32", "f4": "float", "f8": "double"}
    endian = "big" if data.dtype.byteorder == ">" else "little"
    lines = ["NRRD0004", "type: %s" % kind[data.dtype.kind + str(data.dtype.itemsize)], "dimension: %d" % data.ndim,
             "sizes: %s" % " ".join(str(size) for size in reversed(data.shape)), "endian: %s" % endian,
             "encoding: %s" % encoding]
    payload = b"\0" * skip + data.tobytes()
    if encoding == "gzip":
        payload = gzip.compress(payload, mtime=0)
    if skip != 0:
        lines.append("byte skip: %d" % skip)
    if detached:
        lines.append("data file: %s.raw" % name)
        with open(os.path.join(folder, name + ".raw"), "wb") as out:
            out.write(payload)
        payload = b""
    with open(os.path.join(folder, name + ".nrrd"), "wb") as out:
        out.write(("\n".join(lines) + "\n\n").encode("ascii") + payload)
    files.append((name + ".nrrd", "-", axes(data), answer))


nrrd("nrrd_u2", smooth((3, 40, 50), np.uint16))
nrrd("nrrd_i2_big", smooth((2, 30, 40), np.int16).astype(">i2"))
nrrd("nrrd_f4_skip", smooth((2, 20, 30), np.float32), skip=64)
nrrd("nrrd_u2_gzip", smooth((3, 40, 50), np.uint16), encoding="gzip", answer=deflated)
nrrd("nrrd_u1_gzip_skip", smooth((2, 32, 32), np.uint8), encoding="gzip", skip=16, answer=deflated)
# a detached data file makes the parent two files, and the bridge writes one
nrrd("nrrd_detached", smooth((2, 16, 16), np.uint16), detached=True, answer="none")


def nifti_header(data, single):
    # a NIfTI-1 header of 348 bytes: dim from the fastest axis, the datatype, its bits, vox_offset and the magic
    codes = {"u1": 2, "i2": 4, "i4": 8, "f4": 16, "f8": 64, "u2": 512, "u4": 768}
    order = ">" if data.dtype.byteorder == ">" else "<"
    header = bytearray(348)
    struct.pack_into(order + "i", header, 0, 348)
    dims = [data.ndim] + list(reversed(data.shape)) + [1] * (7 - data.ndim)
    struct.pack_into(order + "8h", header, 40, *dims)
    struct.pack_into(order + "hh", header, 70, codes[data.dtype.kind + str(data.dtype.itemsize)],
                     8 * data.dtype.itemsize)
    struct.pack_into(order + "8f", header, 76, *([1.0] * 8))
    struct.pack_into(order + "fff", header, 108, 352.0 if single else 0.0, 1.0, 0.0)
    header[344:348] = b"n+1\0" if single else b"ni1\0"
    return bytes(header)


def nifti(name, data, gzipped=False, paired=False, answer="bridge"):
    if paired:
        with open(os.path.join(folder, name + ".hdr"), "wb") as out:
            out.write(nifti_header(data, False))
        with open(os.path.join(folder, name + ".img"), "wb") as out:
            out.write(data.tobytes())
        files.append((name + ".hdr", "-", "-", answer))
        return
    whole = nifti_header(data, True) + b"\0\0\0\0" + data.tobytes()
    suffix = ".nii.gz" if gzipped else ".nii"
    with open(os.path.join(folder, name + suffix), "wb") as out:
        out.write(gzip.compress(whole, compresslevel=6, mtime=0) if gzipped else whole)
    files.append((name + suffix, "-", "-", answer))


nifti("nifti_i2", smooth((3, 40, 50), np.int16))
nifti("nifti_u2_big", smooth((2, 30, 40), np.uint16).astype(">u2"))
nifti("nifti_f4", smooth((4, 20, 20), np.float32))
nifti("nifti_i2_gzip", smooth((3, 40, 50), np.int16), gzipped=True, answer=deflated)
# a pair of .hdr and .img makes the parent two files, and the bridge writes one
nifti("nifti_pair", smooth((2, 16, 16), np.int16), paired=True, answer="none")

# a .stack: five words of the host's order, its t, z, y and x and one word more, then its voxels of 16 bits
stack = smooth((2, 3, 40, 50), np.uint16)
with open(os.path.join(folder, "volume.stack"), "wb") as out:
    out.write(struct.pack("<5I", *stack.shape, 0) + stack.astype("<u2").tobytes())
files.append(("volume.stack", "-", "-", "bridge"))

# the listing ends each line with a line feed alone, as the shell reads it
with open(os.path.join(folder, "files.txt"), "w", newline="\n") as listing:
    for name, member, named, answer in files:
        listing.write("%s %s %s %s\n" % (name, member, named, answer))
print("  %d files from numpy %s and zlib %s" % (len(files), np.__version__, zlib.ZLIB_RUNTIME_VERSION))

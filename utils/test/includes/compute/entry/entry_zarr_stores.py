# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_zarr_stores.py: zarr v2 and N5 stores that zarr-python 2 itself writes, for entry_zarr_check to put through
# arto.
#
#     python3 -I entry_zarr_stores.py <folder>
#
# Each zarr store is an OME-NGFF image in <folder>/<name>.zarr, and each N5 store is in <folder>/<name>.n5. The file
# stores.txt there names the folder of each with what arto must do with it. The word bridge means that every file
# must come back byte for byte, and none that the store has no bridge. The words after it go to arto as they are.
#
# The chunks come from the c-blosc that numcodecs carries, and the zstd ones from numcodecs and imagecodecs, outside
# this tree.
import os
import sys

import imagecodecs
import numcodecs
import numpy as np
import zarr

if not zarr.__version__.startswith("2."):
    print("  FAIL: zarr-python is %s, and the stores need zarr-python 2" % zarr.__version__)
    sys.exit(3)

folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)
rng = np.random.default_rng(1872)


def smooth(shape, dtype):
    # a smooth field with a little noise, as a microscope's planes hold, in the range of the type
    grids = np.meshgrid(*[np.arange(n) for n in shape], indexing="ij")
    field = 1000 + 300 * np.sin(grids[-1] / 9.0) * np.cos(grids[-2] / 7.0) + 40 * grids[0]
    field = field + rng.integers(0, 8, size=shape)
    top = np.iinfo(dtype).max
    return np.clip(field % (top + 1), 0, top).astype(dtype)


def image(name, data, chunks, compressor, version="0.4", levels=1, separator=".", empty_chunks=True):
    # one OME-NGFF image: its levels halve y and x, and each level is a child array of the root group
    root = zarr.open_group(os.path.join(folder, name + ".zarr"), mode="w")
    datasets = []
    level_data = data
    for level in range(levels):
        root.create_dataset(str(level), data=level_data, chunks=chunks, compressor=compressor, fill_value=0,
                            dimension_separator=separator, write_empty_chunks=empty_chunks)
        datasets.append({"path": str(level)})
        level_data = level_data[..., ::2, ::2]
    multiscale = {"version": version, "datasets": datasets}
    if version not in ("0.1", "0.2"):
        names = "tczyx"[5 - data.ndim:]
        multiscale["axes"] = [{"name": axis, "type": "channel" if axis == "c" else "time" if axis == "t" else "space"}
                              for axis in names]
    root.attrs["multiscales"] = [multiscale]


def blosc(cname, clevel, shuffle):
    return numcodecs.Blosc(cname=cname, clevel=clevel, shuffle=shuffle)


stores = []
# chunks that overhang the edge on y and x, two levels, lz4 at Blosc's default level and byte shuffle
image("lz4_overhang", smooth((2, 3, 5, 70, 90), np.uint16), (1, 1, 2, 32, 40), blosc("lz4", 5, 1), levels=2)
stores.append(("lz4_overhang", "bridge"))
# every level of lz4 and every shuffle, one store each
for clevel in (1, 9):
    for shuffle in (0, 1, 2):
        name = "lz4_l%d_s%d" % (clevel, shuffle)
        image(name, smooth((1, 2, 3, 64, 64), np.uint16), (1, 1, 1, 64, 64), blosc("lz4", clevel, shuffle))
        stores.append((name, "bridge"))
# lz4hc, whose streams keep their sequences in the parse
image("lz4hc", smooth((1, 2, 3, 64, 64), np.uint16), (1, 1, 1, 32, 64), blosc("lz4hc", 9, 1))
stores.append(("lz4hc", "bridge"))
# one byte and four bytes a sample
image("lz4_u1", smooth((1, 3, 1, 100, 100), np.uint8), (1, 1, 1, 50, 50), blosc("lz4", 5, 1))
stores.append(("lz4_u1", "bridge"))
image("lz4_u4", smooth((1, 1, 2, 60, 60), np.uint32), (1, 1, 1, 30, 60), blosc("lz4", 5, 1))
stores.append(("lz4_u4", "bridge"))
# chunks of fill that zarr does not write, and a reader takes as the fill value
sparse = smooth((1, 2, 1, 128, 128), np.uint16)
sparse[:, :, :, :64, :] = 0
image("lz4_missing", sparse, (1, 1, 1, 32, 32), blosc("lz4", 5, 1), empty_chunks=False)
stores.append(("lz4_missing", "bridge"))


def claimed(name, shape, chunks, places, dtype=np.uint16):
    # one array that claims `shape` and holds a chunk at each of `places` alone, counted in chunks
    root = zarr.open_group(os.path.join(folder, name + ".zarr"), mode="w")
    array = root.create_dataset("0", shape=shape, chunks=chunks, dtype=dtype, compressor=blosc("lz4", 5, 1),
                                fill_value=0, dimension_separator="/")
    data = smooth(chunks, dtype) + 1
    for place in places:
        array[tuple(slice(at * chunk, min((at + 1) * chunk, size))
                    for at, chunk, size in zip(place, chunks, shape))] = data[
                        tuple(slice(0, min(chunk, size - at * chunk)) for at, chunk, size in zip(place, chunks, shape))]
    names = "tczyx"[5 - len(shape):]
    root.attrs["multiscales"] = [{"version": "0.4", "datasets": [{"path": "0"}],
                                  "axes": [{"name": axis, "type": "channel" if axis == "c" else "space"}
                                           for axis in names]}]


# arrays that claim far more than their chunks hold: past 2^64 bytes, with the last chunk over each edge
claimed("claimed_far", (3, 2**40 + 5, 2**40 + 7), (1, 64, 64), [(0, 0, 0), (1, 9, 2**33), (2, 2**34, 2**34)])
stores.append(("claimed_far", "bridge -M 200000"))
# two channels of a million, and a channel between them has no chunk
claimed("claimed_channels", (10**6, 2, 128, 128), (1, 1, 64, 64), [(3, 0, 0, 1), (999999, 1, 1, 0)])
stores.append(("claimed_channels", "bridge"))
# an array with no chunk
claimed("claimed_empty", (2, 2**40, 2**40), (1, 64, 64), [])
stores.append(("claimed_empty", "bridge"))
# chunk keys in folders
image("lz4_slash", smooth((1, 2, 2, 64, 64), np.uint16), (1, 1, 1, 32, 32), blosc("lz4", 5, 1), separator="/")
stores.append(("lz4_slash", "bridge"))
# noise that Blosc keeps whole, a copied chunk
noise = rng.integers(0, 65536, size=(1, 1, 1, 64, 64)).astype(np.uint16)
image("lz4_copied", noise, (1, 1, 1, 64, 64), blosc("lz4", 5, 0))
stores.append(("lz4_copied", "bridge"))
# OME-NGFF 0.1 names no axes, and its arrays are (t, c, z, y, x)
image("ngff_01", smooth((1, 2, 3, 48, 48), np.uint16), (1, 1, 1, 48, 48), blosc("lz4", 5, 1), version="0.1")
stores.append(("ngff_01", "bridge"))
# blosc of zstd at Blosc's levels 1 and 9, zstd's 1 and 22, of zlib, and of blosclz, whose streams keep their matches
for cname, clevel in (("zstd", 1), ("zstd", 9), ("zlib", 5), ("blosclz", 5)):
    name = "blosc_%s_l%d" % (cname, clevel)
    image(name, smooth((1, 2, 1, 64, 64), np.uint16), (1, 1, 1, 64, 32), blosc(cname, clevel, 1))
    stores.append((name, "bridge"))
# plain zstd chunks from two releases of libzstd: that in numcodecs, and that in imagecodecs. The shard finds the
# release that wrote a store. At levels 1 and 3 the two releases code this field in other frames, and at 19 in the same
y, x = np.meshgrid(np.arange(512), np.arange(512), indexing="ij")
field = 1000 + 300 * np.sin(x / 9.0) * np.cos(y / 7.0) + rng.integers(0, 2, size=(1, 1, 2, 512, 512))
for clevel in (1, 3, 19):
    for library in ("numcodecs", "imagecodecs"):
        name = "zstd_%s_l%d" % (library, clevel)
        image(name, field.astype(np.uint16), (1, 1, 1, 512, 512), numcodecs.Zstd(level=clevel))
        stores.append((name, "bridge"))
    # the second store takes its chunks from the other library
    level_folder = os.path.join(folder, name + ".zarr", "0")
    other_frames = 0
    for chunk in sorted(os.listdir(level_folder)):
        if chunk.startswith("."):
            continue
        with open(os.path.join(level_folder, chunk), "rb") as handle:
            frame = handle.read()
        other = imagecodecs.zstd_encode(bytes(numcodecs.Zstd().decode(frame)), level=clevel)
        other_frames += other != frame
        with open(os.path.join(level_folder, chunk), "wb") as handle:
            handle.write(other)
    if clevel < 19 and other_frames == 0:
        print("  FAIL: numcodecs and imagecodecs write the same zstd frames at level %d, and the stores need two "
              "releases" % clevel)
        sys.exit(3)
# an array in F order, which the bridge does not code
root = zarr.open_group(os.path.join(folder, "order_f.zarr"), mode="w")
root.create_dataset("0", data=smooth((1, 2, 1, 64, 64), np.uint16), chunks=(1, 1, 1, 64, 64),
                    compressor=blosc("lz4", 5, 1), fill_value=0, order="F")
root.attrs["multiscales"] = [{"version": "0.4", "datasets": [{"path": "0"}],
                              "axes": [{"name": axis, "type": "channel" if axis == "c" else "time" if axis == "t"
                                        else "space"} for axis in "tczyx"]}]
stores.append(("order_f", "none"))
# an N5 dataset of raw blocks in a group, whose blocks overhang the edge on each axis. Its axes attribute names x first
n5_root = zarr.group(store=zarr.n5.N5Store(os.path.join(folder, "n5_raw.n5")), overwrite=True)
n5_data = n5_root.create_dataset("s0", data=smooth((21, 70, 90), np.uint16), chunks=(8, 32, 40), compressor=None)
n5_data.attrs["axes"] = ["x", "y", "z"]
stores.append(("n5_raw.n5", "bridge"))
# N5 datasets of blosc blocks: a Blosc1 chunk of the big-endian elements of each block's box, after its header
for cname in ("lz4", "zstd", "zlib"):
    name = "n5_blosc_%s.n5" % cname
    n5_root = zarr.group(store=zarr.n5.N5Store(os.path.join(folder, name)), overwrite=True)
    n5_data = n5_root.create_dataset("s0", data=smooth((21, 70, 90), np.uint16), chunks=(8, 32, 40),
                                     compressor=blosc(cname, 5, 1))
    n5_data.attrs["axes"] = ["x", "y", "z"]
    stores.append((name, "bridge"))

with open(os.path.join(folder, "stores.txt"), "w", newline="\n") as listing:
    for name, answer in stores:
        listing.write("%s %s\n" % (name if name.endswith(".n5") else name + ".zarr", answer))
print("  %d stores from zarr-python %s and c-blosc %s" % (len(stores), zarr.__version__,
                                                          numcodecs.blosc.VERSION_STRING))

# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_tiff_files.py: TIFFs that tifffile itself writes, for entry_tiff_check to put through arto.
#
#     python3 -I entry_tiff_files.py <folder>
#
# Each sample type from 8 to 64 bits goes into a file of each layout: strips, tiles, and strips of the other byte
# order. Each type also goes under LZW, PackBits, zstd and Deflate, and each integer type under LZW and Deflate with
# Predictor 2. One type goes under Deflate at each level from 2 to 9. The file
# files.txt names each file with what arto must do with it. The word bridge means that the file must come back byte
# for byte. The chunks come from the imagecodecs that tifffile calls, outside this tree.
import os
import sys

import imagecodecs
import numpy as np
import tifffile

folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)
rng = np.random.default_rng(6517)

TYPES = (np.uint8, np.int8, np.uint16, np.int16, np.float16, np.uint32, np.int32, np.float32, np.uint64, np.int64,
         np.float64)


def field(dtype, shape=(45, 61)):
    # a smooth field with a little noise, in the range of the type, and a run of the type's extremes in its first row
    rows, columns = np.meshgrid(np.arange(shape[0]), np.arange(shape[1]), indexing="ij")
    smooth = 300 * np.sin(columns / 9.0) * np.cos(rows / 7.0) + 4 * rows + rng.integers(0, 8, size=shape)
    if np.dtype(dtype).kind == "f":
        data = (smooth / 7.0).astype(dtype)
        data[0, :3] = (np.finfo(dtype).max, np.finfo(dtype).tiny, -0.0)
        return data
    info = np.iinfo(dtype)
    data = np.clip(smooth + (info.min + info.max) // 2, info.min, info.max).astype(dtype)
    data[0, :2] = (info.min, info.max)
    return data


files = []


def written(name, data, answer="bridge", **options):
    tifffile.imwrite(os.path.join(folder, name + ".tif"), data, **options)
    files.append((name + ".tif", answer))


for dtype in TYPES:
    kind = np.dtype(dtype).name
    data = field(dtype)
    written(kind + "_strips", data, rowsperstrip=8)
    written(kind + "_tiles", data, tile=(16, 32))
    written(kind + "_strips_be", data, rowsperstrip=8, byteorder=">")
    written(kind + "_lzw", data, rowsperstrip=8, compression="lzw")
    written(kind + "_packbits", data, rowsperstrip=8, compression="packbits")
    written(kind + "_zstd_tiles", data, tile=(16, 32), compression="zstd")
    # Deflate of the libdeflate of imagecodecs, at the level 6 of tifffile, in strips and in tiles
    written(kind + "_deflate", data, rowsperstrip=8, compression="deflate")
    written(kind + "_deflate_tiles", data, tile=(16, 32), compression="deflate")
    if np.dtype(dtype).kind != "f":
        written(kind + "_lzw_predictor2", data, rowsperstrip=8, compression="lzw", predictor=2)
        written(kind + "_lzw_predictor2_be", data, rowsperstrip=8, compression="lzw", predictor=2, byteorder=">")
        written(kind + "_deflate_predictor2", data, rowsperstrip=8, compression="deflate", predictor=2)
    else:
        written(kind + "_deflate_predictor3", data, rowsperstrip=8, compression="deflate", predictor=3)
        # Predictor 3, the planes of the bytes of each sample, in strips, in tiles and in the other byte order
        written(kind + "_lzw_predictor3", data, rowsperstrip=8, compression="lzw", predictor=3)
        written(kind + "_zstd_predictor3_tiles", data, tile=(16, 32), compression="zstd", predictor=3)
        written(kind + "_lzw_predictor3_be", data, rowsperstrip=8, compression="lzw", predictor=3, byteorder=">")
        written(kind + "_predictor3_rgb", np.stack([data] * 3, axis=-1), photometric="rgb", rowsperstrip=8,
                compression="lzw", predictor=3)
        written(kind + "_predictor3_planes", np.stack([data] * 3), photometric="minisblack",
                planarconfig="separate", rowsperstrip=8, compression="lzw", predictor=3)
# each level of libdeflate from 2 to 9: greedy, lazy and lazy2, in one strip of the whole image and in strips of 8 rows
for level in range(2, 10):
    written("uint16_deflate_level%d" % level, field(np.uint16, (300, 200)), compression="deflate",
            compressionargs={"level": level})
    written("uint16_deflate_level%d_strips" % level, field(np.uint16), rowsperstrip=8, compression="deflate",
            compressionargs={"level": level})
# the levels of libdeflate 1.26 that arto does not write: level 1, and the near-optimal levels 10 to 12
for level in (1, 10, 11, 12):
    written("uint16_deflate_level%d" % level, field(np.uint16, (300, 200)), "none", compression="deflate",
            compressionargs={"level": level})
# three samples a pixel, in one plane and in three
written("uint64_rgb", np.stack([field(np.uint64)] * 3, axis=-1), photometric="rgb", rowsperstrip=8)
written("float64_planes", np.stack([field(np.float64)] * 3), photometric="minisblack", planarconfig="separate",
        rowsperstrip=8)

with open(os.path.join(folder, "files.txt"), "w", newline="\n") as listing:
    for name, answer in files:
        listing.write("%s %s\n" % (name, answer))
print("  %d files from tifffile %s and imagecodecs %s" % (len(files), tifffile.__version__, imagecodecs.__version__))

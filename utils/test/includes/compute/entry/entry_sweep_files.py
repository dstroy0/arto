# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_sweep_files.py: small sources of every format that arto reads, for entry_sweep_check to put through arto.
#
#     python3 -I entry_sweep_files.py <folder>
#
# astropy writes the FITS files, tifffile the TIFFs, h5py the HDF5 files and pyarrow the parquet files. This script
# writes the DICOM files, the .stack files and the zarr v3 stores byte by byte.
#
# The file cases.tsv in the folder has a row for each case: its name, its source, the words that arto takes, and its
# answer. The word back says that the parent must come back byte for byte. The word kept says that the crystal has no
# bridge, and either is one of the two. The word refused says that arto must refuse the source and write no crystal. Any
# answer without a crash holds for the word any. A row with the word sweep also gives its source to the faults.
import gzip
import json
import os
import shutil
import struct
import sys
import warnings
import zipfile
import zlib

import h5py
import imagecodecs
import numpy as np
import pyarrow
import pyarrow.parquet as parquet
import tifffile
from astropy.io import fits

warnings.simplefilter("ignore")
folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)
rng = np.random.default_rng(1872)
cases = []
# zlib-ng writes other streams than the bridge does, and its streams then have a bridge or none
deflated = "either" if "zlib-ng" in zlib.ZLIB_RUNTIME_VERSION else "back"


def case(name, source, words="-", answer="back", sweep=False):
    cases.append((name, source, words, answer, "sweep" if sweep else "-"))


def at(name):
    return os.path.join(folder, name)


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


def written(name, data):
    os.makedirs(os.path.dirname(at(name)), exist_ok=True)
    with open(at(name), "wb") as out:
        out.write(data)


# ---- npy, npz and .stack ----
for name, dtype in (("u1", np.uint8), ("u2", np.uint16), ("i1", np.int8), ("i2", np.int16), ("i4", np.int32),
                    ("u8", np.uint64), ("i8", np.int64), ("f4", np.float32), ("f8", np.float64)):
    np.save(at("npy_%s.npy" % name), smooth((3, 12, 14), dtype))
    case("npy_" + name, "npy_%s.npy" % name, "-a zyx", sweep=name in ("u2", "f4"))
np.save(at("npy_channels.npy"), smooth((3, 2, 12, 14), np.uint16))
case("npy_channel", "npy_channels.npy", "-a zcyx -n 1", "kept", sweep=True)
case("npy_channel_past", "npy_channels.npy", "-a zcyx -n 2", "refused")
case("npy_swapped", "npy_u2.npy", "-a xyz")
case("npy_axis_twice", "npy_u2.npy", "-a zyy", "refused")
case("npy_axis_unknown", "npy_u2.npy", "-a zyw", "refused")
case("npy_axes_short", "npy_u2.npy", "-a yx", "refused")
case("npy_no_axes", "npy_u2.npy", "-", "refused")
np.save(at("npy_few.npy"), (smooth((4, 20, 24), np.uint16) % 3) * 21000)
case("npy_few_values", "npy_few.npy", "-a zyx", sweep=True)
np.save(at("npy_few_f8.npy"), (smooth((2, 20, 24), np.uint16) % 5).astype(np.float64) * 0.1)
case("npy_few_f8", "npy_few_f8.npy", "-a zyx")
np.save(at("npy_few_i4.npy"), (smooth((2, 20, 24), np.uint16) % 5).astype(np.int32) - 2)
case("npy_few_i4", "npy_few_i4.npy", "-a zyx")
np.save(at("npy_same.npy"), np.full((2, 16, 16), 77, np.uint16))
case("npy_one_value", "npy_same.npy", "-a zyx")
np.save(at("npy_noise.npy"), rng.integers(0, 65536, size=(2, 32, 32)).astype(np.uint16))
case("npy_noise", "npy_noise.npy", "-a zyx")
np.save(at("npy_bool.npy"), np.zeros((3, 8, 8), np.complex64))
case("npy_complex", "npy_bool.npy", "-a zyx", "refused")
for goal in ("size", "encode", "decode"):
    for form in ("", ",words", ",ranks", ",flat", ",bytes", ",raw", ",flat,bytes", ",words,ranks"):
        case("goal_%s%s" % (goal, form.replace(",", "_")), "npy_u2.npy", "-a zyx -P " + goal + form)
        case("goal_few_%s%s" % (goal, form.replace(",", "_")), "npy_few_f8.npy", "-a zyx -P " + goal + form)
case("sealed", "npy_u2.npy", "-a zyx -s")
case("timed", "npy_u2.npy", "-a zyx -p")
np.savez(at("zipped.npz"), a=smooth((2, 12, 12), np.uint16), b=smooth((2, 12, 12), np.uint16))
case("npz_member", "zipped.npz", "-a zyx -m a", sweep=True)
case("npz_member_npy", "zipped.npz", "-a zyx -m b.npy", "either")
case("npz_no_member", "zipped.npz", "-a zyx -m zz", "refused")
case("npz_unnamed", "zipped.npz", "-a zyx", "refused")
stack = smooth((2, 3, 12, 14), np.uint16)
written("volume.stack", struct.pack("<5I", *stack.shape, 2) + stack.tobytes())
case("stack", "volume.stack", sweep=True)
written("short.stack", struct.pack("<5I", 2, 3, 12, 14, 2) + stack.tobytes()[:100])
case("stack_short", "short.stack", "-", "refused")
written("nothing.bin", b"")
case("empty_file", "nothing.bin", "-", "refused")
written("text.bin", b"no format of any reader starts with these bytes\n" * 9)
case("unknown_format", "text.bin", "-", "refused")
case("absent", "no_such_file.npy", "-", "refused")

# ---- NRRD and NIfTI ----
volume = smooth((3, 12, 14), np.uint16)
written("volume.nrrd", b"NRRD0004\ntype: uint16\ndimension: 3\nsizes: 14 12 3\nendian: little\nencoding: raw\n\n"
        + volume.tobytes())
case("nrrd", "volume.nrrd", "-a zyx", sweep=True)
for name, order, size in (("nifti_little", "<", 348), ("nifti_big", ">", 348)):
    header = bytearray(348)
    struct.pack_into(order + "i", header, 0, size)
    struct.pack_into(order + "8h", header, 40, 3, 14, 12, 3, 1, 1, 1, 1)
    struct.pack_into(order + "hh", header, 70, 512, 16)
    struct.pack_into(order + "8f", header, 76, *([1.0] * 8))
    struct.pack_into(order + "fff", header, 108, 352.0, 1.0, 0.0)
    header[344:348] = b"n+1\0"
    written(name + ".img1", bytes(header) + b"\0\0\0\0" + volume.astype(order + "u2").tobytes())
    case(name, name + ".img1", sweep=name == "nifti_little")
second = bytearray(540)
for name, order in (("nifti2_little", "<"), ("nifti2_big", ">")):
    header = bytearray(540)
    struct.pack_into(order + "i", header, 0, 540)
    header[4:12] = b"n+2\0\r\n\x1a\n"
    struct.pack_into(order + "hh", header, 12, 512, 16)
    struct.pack_into(order + "8q", header, 16, 3, 14, 12, 3, 1, 1, 1, 1)
    struct.pack_into(order + "8d", header, 104, *([1.0] * 8))
    struct.pack_into(order + "q", header, 168, 544)
    struct.pack_into(order + "dd", header, 176, 1.0, 0.0)
    written(name + ".img2", bytes(header) + b"\0\0\0\0" + volume.astype(order + "u2").tobytes())
    case(name, name + ".img2", "-", "either")

# ---- HDF5 ----
with h5py.File(at("volume.h5"), "w", libver="latest") as out:
    out.create_dataset("plain", data=volume)
    out.create_dataset("chunked", data=volume, chunks=(1, 12, 14), compression="gzip", shuffle=True)
    out.create_dataset("fill", shape=volume.shape, chunks=(1, 12, 14), dtype="u2")
case("hdf5_plain", "volume.h5", "-a zyx -m plain", "either", sweep=True)
case("hdf5_chunked", "volume.h5", "-a zyx -m chunked", "either", sweep=True)
case("hdf5_no_member", "volume.h5", "-a zyx -m absent", "refused")
written("broken.h5", b"these bytes are no HDF5 file" * 20)
written("broken.hdf5", b"these bytes are no HDF5 file" * 20)
written("broken.ims", b"these bytes are no HDF5 file" * 20)
written("broken.nii", b"these bytes are no NIfTI file" * 20)
for name in ("h5", "hdf5", "ims", "nii"):
    case("broken_" + name, "broken." + name, "-", "refused")


# ---- DICOM ----
def element(group, number, kind, value):
    if len(value) % 2 != 0:
        value += b"\0" if kind in (b"UI", b"OB") else b" "
    if kind in (b"OB", b"OW"):
        return struct.pack("<HH2sHI", group, number, kind, 0, len(value)) + value
    return struct.pack("<HH2sH", group, number, kind, len(value)) + value


def dicom(frames, position=0):
    meta = element(2, 1, b"OB", b"\0\1") + element(2, 2, b"UI", b"1.2.840.10008.5.1.4.1.1.4")
    meta += element(2, 3, b"UI", b"1.2.3.%d" % (position + 1)) + element(2, 0x10, b"UI", b"1.2.840.10008.1.2.1")
    head = element(2, 0, b"UL", struct.pack("<I", len(meta))) + meta
    count, rows, columns = frames.shape
    body = element(0x20, 0x13, b"IS", b"%d" % (position + 1))
    body += element(0x20, 0x32, b"DS", b"0\\0\\%d" % position) + element(0x20, 0x37, b"DS", b"1\\0\\0\\0\\1\\0")
    body += element(0x28, 2, b"US", struct.pack("<H", 1)) + element(0x28, 4, b"CS", b"MONOCHROME2")
    if count != 1:
        body += element(0x28, 8, b"IS", b"%d" % count)
    for number, value in ((0x10, rows), (0x11, columns), (0x100, 16), (0x101, 16), (0x102, 15), (0x103, 0)):
        body += element(0x28, number, b"US", struct.pack("<H", value))
    return b"\0" * 128 + b"DICM" + head + body + element(0x7FE0, 0x10, b"OW", frames.tobytes())


written("frames.dcm", dicom(volume))
case("dicom_frames", "frames.dcm", "-", "either", sweep=True)
written("frame.dcm", dicom(volume[:1]))
case("dicom_frame", "frame.dcm", "-", "either")
with zipfile.ZipFile(at("series.zip"), "w", zipfile.ZIP_DEFLATED) as archive:
    for index in range(3):
        archive.writestr("scan/%d.dcm" % index, dicom(volume[index:index + 1], index))
    archive.writestr("notes/read.txt", b"no slice\n")
case("dicom_series", "series.zip", "-m scan", "either", sweep=True)

# ---- FITS ----
flat = smooth((90, 110), np.int16)
fits.PrimaryHDU(flat).writeto(at("image.fits"), overwrite=True)
case("fits_image", "image.fits", "-", sweep=True)
units = [fits.PrimaryHDU(flat[:20, :24])]
units += [fits.ImageHDU(smooth((16, 20), kind)) for kind in (np.uint8, np.int32, np.float32)]
fits.HDUList(units).writeto(at("images.fits"), overwrite=True)
case("fits_images", "images.fits", "-", sweep=True)
case("fits_images_member", "images.fits", "-m 1", "either")
case("fits_images_no_member", "images.fits", "-m 9", "refused")
fits.HDUList([fits.PrimaryHDU(), fits.CompImageHDU(flat, compression_type="RICE_1")]).writeto(
    at("rice.fits"), overwrite=True)
case("fits_rice", "rice.fits", "-", "either", sweep=True)
fits.HDUList([fits.PrimaryHDU()]).writeto(at("no_image.fits"), overwrite=True)
case("fits_no_image", "no_image.fits", "-", "back")
wide = smooth((900, 1000), np.int16)
wide[:450, :500] = 7
fits.HDUList([fits.PrimaryHDU(wide), fits.ImageHDU(flat)]).writeto(at("wide.fits"), overwrite=True)
case("fits_tiles", "wide.fits", "-M 6000000", sweep=True)
fits.PrimaryHDU(np.full((900, 1000), 5, np.int16)).writeto(at("wide_same.fits"), overwrite=True)
case("fits_tiles_of_one_value", "wide_same.fits", "-M 6000000")

# ---- TIFF ----
tifffile.imwrite(at("page.tif"), volume[0])
case("tiff_page", "page.tif", sweep=True)
tifffile.imwrite(at("pages.tif"), volume, compression="deflate", photometric="minisblack")
case("tiff_pages", "pages.tif", "-a zyx", "either")
tifffile.imwrite(at("big.tif"), volume, bigtiff=True, byteorder=">", photometric="minisblack")
case("tiff_big", "big.tif", "-a zyx", "either")
colors = np.stack([smooth((20, 24), np.uint8)] * 3, axis=-1)
tifffile.imwrite(at("colors.tif"), colors, photometric="rgb")
case("tiff_colors", "colors.tif", "-", "either", sweep=True)
case("tiff_color", "colors.tif", "-n 1", "either")
sheet = smooth((900, 1000), np.uint16)
sheet[:512, :512] = 9
tifffile.imwrite(at("sheet.tif"), sheet, tile=(256, 256), compression="deflate")
case("tiff_tiles", "sheet.tif", "-M 6000000", "either", sweep=True)
case("tiff_tiles_named", "sheet.tif", "-M 6000000 -a yx", "either")
case("tiff_tiles_misnamed", "sheet.tif", "-M 6000000 -a yy", "refused")
tifffile.imwrite(at("sheet_rows.tif"), sheet, rowsperstrip=16)
case("tiff_strips", "sheet_rows.tif", "-M 6000000", "either")
color_sheet = np.stack([sheet // 256] * 3, axis=-1).astype(np.uint8)
tifffile.imwrite(at("color_sheet.tif"), color_sheet, photometric="rgb", tile=(256, 256))
case("tiff_color_tiles", "color_sheet.tif", "-M 6000000", "either")

# ---- parquet ----
rows = 400
words = ["alpha", "beta", "gamma", "delta"]
table = pyarrow.table({
    "count": pyarrow.array([None if row % 11 == 0 else row * 7 % 101 for row in range(rows)], pyarrow.int64()),
    "level": pyarrow.array([row % 7 for row in range(rows)], pyarrow.int32()),
    "mass": pyarrow.array([1000.0 + row * 0.25 for row in range(rows)], pyarrow.float64()),
    "word": pyarrow.array([words[row * 3 % 4] for row in range(rows)], pyarrow.string()),
})
parquet.write_table(table, at("table.parquet"))
case("parquet", "table.parquet", "-", "either", sweep=True)
case("parquet_leaf", "table.parquet", "-m level", "refused")
case("parquet_no_leaf", "table.parquet", "-m absent", "refused")
parquet.write_table(table, at("table_brotli.parquet"), compression="brotli")
case("parquet_brotli", "table_brotli.parquet", "-", "refused")


# ---- zarr v3 ----
def crc32c(data):
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82F63B78 if crc & 1 else 0)
    return struct.pack("<I", crc ^ 0xFFFFFFFF)


BYTES = {"name": "bytes", "configuration": {"endian": "little"}}
CODERS = {
    "gzip": lambda data: gzip.compress(data, 5, mtime=0),
    "zstd": lambda data: imagecodecs.zstd_encode(data, level=3),
    "blosc": lambda data: imagecodecs.blosc_encode(data, level=5, compressor="lz4", shuffle=1, typesize=2),
    "crc32c": lambda data: data + crc32c(data),
}


def coded(data, codecs):
    for codec in codecs:
        name = codec["name"]
        if name == "transpose":
            data = np.transpose(data, codec["configuration"]["order"])
        elif name == "bytes":
            big = codec.get("configuration", {}).get("endian") == "big"
            data = data.astype(data.dtype.newbyteorder(">" if big else "<")).tobytes()
        else:
            data = CODERS[name](data)
    return data


def sharded(chunk, codec):
    shape = codec["configuration"]["chunk_shape"]
    index = []
    body = b""
    index_big = codec["configuration"]["index_codecs"][0].get("configuration", {}).get("endian") == "big"
    at_start = codec["configuration"].get("index_location") == "start"
    count = int(np.prod([outer // inner for outer, inner in zip(chunk.shape, shape)]))
    base = (16 * count + 4) if at_start else 0
    for place in np.ndindex(*[outer // inner for outer, inner in zip(chunk.shape, shape)]):
        inner = chunk[tuple(slice(p * s, (p + 1) * s) for p, s in zip(place, shape))]
        if not inner.any():
            index += [2 ** 64 - 1, 2 ** 64 - 1]
            continue
        data = coded(inner, codec["configuration"]["codecs"])
        index += [base + len(body), len(data)]
        body += data
    table_bytes = struct.pack((">" if index_big else "<") + "%dQ" % len(index), *index)
    table_bytes += crc32c(table_bytes)
    return table_bytes + body if at_start else body + table_bytes


def v3_meta(shape, chunks, codecs, kind="uint16", **more):
    meta = {"zarr_format": 3, "node_type": "array", "shape": list(shape), "data_type": kind,
            "chunk_grid": {"name": "regular", "configuration": {"chunk_shape": list(chunks)}},
            "chunk_key_encoding": {"name": "default", "configuration": {"separator": "/"}},
            "fill_value": 0, "codecs": codecs, "attributes": {}, "dimension_names": ["z", "y", "x"]}
    meta.update(more)
    return meta


def v3(name, codecs, data=volume, chunks=(1, 12, 14), key="c/%d/%d/%d", answer="either", sweep=False, member=None, **more):
    root = name + ".zarr" + ("/" + member if member else "")
    written(root + "/zarr.json", json.dumps(v3_meta(data.shape, chunks, codecs, data.dtype.name, **more)).encode())
    for place in np.ndindex(*[-(-size // chunk) for size, chunk in zip(data.shape, chunks)]):
        chunk = np.zeros(chunks, data.dtype)
        part = data[tuple(slice(p * c, (p + 1) * c) for p, c in zip(place, chunks))]
        chunk[tuple(slice(0, n) for n in part.shape)] = part
        body = sharded(chunk, codecs[0]) if codecs[0]["name"] == "sharding_indexed" else coded(chunk, codecs)
        written(root + "/" + key % place, body)
    if member is None:
        case("v3_" + name, name + ".zarr", "-a zyx", answer, sweep)


BIG = {"name": "bytes", "configuration": {"endian": "big"}}
v3("raw", [BYTES], sweep=True)
v3("raw_big", [BIG])
v3("gzip", [BYTES, {"name": "gzip", "configuration": {"level": 5}}])
v3("zstd", [BYTES, {"name": "zstd", "configuration": {"level": 3, "checksum": False}}], sweep=True)
v3("zstd_crc", [BYTES, {"name": "zstd", "configuration": {"level": 3, "checksum": False}}, {"name": "crc32c"}])
v3("blosc", [BYTES, {"name": "blosc", "configuration": {"cname": "lz4", "clevel": 5, "shuffle": "shuffle",
                                                       "typesize": 2, "blocksize": 0}}])
v3("transposed", [{"name": "transpose", "configuration": {"order": [2, 1, 0]}}, BYTES])
v3("dots", [BYTES], key="%d.%d.%d", chunk_key_encoding={"name": "v2", "configuration": {"separator": "."}})
v3("dots_default", [BYTES], key="c.%d.%d.%d",
   chunk_key_encoding={"name": "default", "configuration": {"separator": "."}})


def shard(codecs, index, **more):
    configuration = {"chunk_shape": [1, 6, 7], "codecs": codecs, "index_codecs": index}
    configuration.update(more)
    return {"name": "sharding_indexed", "configuration": configuration}


v3("sharded", [shard([BYTES], [BYTES, {"name": "crc32c"}], index_location="end")], sweep=True)
v3("sharded_start", [shard([BYTES, {"name": "zstd", "configuration": {"level": 1}}], [BYTES, {"name": "crc32c"}],
                           index_location="start")])
holes = volume.copy()
holes[:, :6, :7] = 0
v3("sharded_holes", [shard([BIG], [BIG, {"name": "crc32c"}])], data=holes)

GZIP = {"name": "gzip", "configuration": {"level": 1}}
bad = {
    "no_codecs": {"codecs": "bytes"},
    "codec_unnamed": {"codecs": [{"configuration": {}}]},
    "codec_after_crc": {"codecs": [BYTES, {"name": "crc32c"}, GZIP]},
    "codec_unknown": {"codecs": [BYTES, {"name": "wavelet"}]},
    "codec_early": {"codecs": [GZIP, BYTES]},
    "codecs_many": {"codecs": [BYTES] + [GZIP] * 9},
    "codecs_none": {"codecs": []},
    "endian_number": {"codecs": [{"name": "bytes", "configuration": {"endian": 1}}]},
    "transpose_late": {"codecs": [BYTES, {"name": "transpose", "configuration": {"order": [2, 1, 0]}}]},
    "transpose_word": {"codecs": [{"name": "transpose", "configuration": {"order": "F"}}, BYTES]},
    "transpose_short": {"codecs": [{"name": "transpose", "configuration": {"order": [1, 0]}}, BYTES]},
    "shard_late": {"codecs": [BYTES, shard([BYTES], [BYTES])]},
    "shard_in_shard": {"codecs": [shard([shard([BYTES], [BYTES])], [BYTES])]},
    "shard_no_shape": {"codecs": [shard([BYTES], [BYTES], chunk_shape="x")]},
    "shard_short": {"codecs": [shard([BYTES], [BYTES], chunk_shape=[6, 7])]},
    "shard_index_unnamed": {"codecs": [shard([BYTES], [{"configuration": {}}])]},
    "shard_index_coded": {"codecs": [shard([BYTES], [BYTES, GZIP])]},
    "shard_location": {"codecs": [shard([BYTES], [BYTES], index_location=4)]},
    "zstd_level": {"codecs": [BYTES, {"name": "zstd", "configuration": {"level": "high"}}]},
    "zstd_checksum": {"codecs": [BYTES, {"name": "zstd", "configuration": {"level": 3, "checksum": "no"}}]},
    "zstd_bare": {"codecs": [BYTES, {"name": "zstd"}]},
    "shape_none": {"shape": []},
    "shape_word": {"shape": "big"},
    "shape_deep": {"shape": [1] * 12},
    "shape_text": {"shape": [3, "12", 14]},
    "type_none": {"data_type": 7},
    "type_unknown": {"data_type": "complex64"},
    "type_long": {"data_type": "u" * 90},
    "grid_other": {"chunk_grid": {"name": "rectangular", "configuration": {"chunk_shape": [1, 12, 14]}}},
    "grid_none": {"chunk_grid": 0},
    "grid_short": {"chunk_grid": {"name": "regular", "configuration": {"chunk_shape": [12, 14]}}},
    "grid_zero": {"chunk_grid": {"name": "regular", "configuration": {"chunk_shape": [0, 12, 14]}}},
    "key_other": {"chunk_key_encoding": {"name": "hilbert"}},
    "key_separator": {"chunk_key_encoding": {"name": "default", "configuration": {"separator": "-"}}},
    "format_other": {"zarr_format": 4},
    "node_other": {"node_type": "tree"},
}
for name, change in bad.items():
    meta = v3_meta((3, 12, 14), (1, 12, 14), [BYTES])
    meta.update(change)
    written("bad_%s.zarr/zarr.json" % name, json.dumps(meta).encode())
    case("bad_" + name, "bad_%s.zarr" % name, "-a zyx", "any")
for name, text in (("json_cut", b'{"zarr_format": 3, "shape": [1,'), ("json_list", b"[1, 2]"), ("json_empty", b"")):
    written("bad_%s.zarr/zarr.json" % name, text)
    case("bad_" + name, "bad_%s.zarr" % name, "-a zyx", "refused")
for kind, value in (("float32", "NaN"), ("float32", 1.5), ("int16", -3), ("uint16", True), ("float64", "Infinity"),
                    ("uint8", 3), ("uint32", 9), ("int64", 5), ("float32", "0x7fc00000")):
    name = "fill_%s_%s" % (kind, str(value).replace("-", "minus").replace(".", "_").lower())
    v3(name, [BYTES], data=smooth((3, 12, 14), kind), fill_value=value)
    shutil.rmtree(at(name + ".zarr/c/1"))

# groups of OME-NGFF: the axes as objects and as names, a member, and a second level
for name, axes in (("ome_objects", [{"name": axis, "type": "space"} for axis in "zyx"]), ("ome_names", list("zyx"))):
    group = {"zarr_format": 3, "node_type": "group", "attributes": {"ome": {"version": "0.5", "multiscales": [
        {"axes": axes, "datasets": [{"path": "0"}, {"path": "1"}]}]}}}
    written(name + ".zarr/zarr.json", json.dumps(group).encode())
    v3(name, [BYTES], member="0")
    v3(name, [BYTES], data=volume[:, ::2, ::2].copy(), chunks=(1, 6, 7), member="1")
    case("v3_" + name, name + ".zarr", "-", "either", name == "ome_objects")
    case("v3_%s_member" % name, name + ".zarr", "-m 1", "either")
    case("v3_%s_no_member" % name, name + ".zarr", "-m 7", "refused")
large = smooth((4, 128, 128), np.uint16)
for name, chunks, codecs in (("tiled", (1, 64, 64), [BYTES]),
                             ("tiled_zstd", (2, 64, 64), [BYTES, {"name": "zstd", "configuration": {
                                 "level": 3, "checksum": False}}])):
    group = {"zarr_format": 3, "node_type": "group", "attributes": {"ome": {"version": "0.5", "multiscales": [
        {"axes": list("zyx"), "datasets": [{"path": "0"}]}]}}}
    written(name + ".zarr/zarr.json", json.dumps(group).encode())
    v3(name, codecs, data=large, chunks=chunks, member="0")
    case("v3_" + name, name + ".zarr", "-M 800000", "either", True)
    case("v3_%s_named" % name, name + ".zarr", "-a zyx -M 800000", "refused")

# A chunk past the budget goes as slabs of itself: a run of planes on its first axis that does not fit. A zstd chunk
# streams from one slab to the next. The store with a c axis has a chunk for each channel
deep = np.stack([large, large[::-1]])
for name, data, chunks, axes, codecs in (
        ("slab", large, (4, 128, 128), "zyx", [BYTES]),
        ("slab_zstd", large, (4, 128, 128), "zyx", [BYTES, {"name": "zstd", "configuration": {
            "level": 3, "checksum": False}}]),
        ("slab_zstd_streamed", smooth((8, 256, 256), np.uint16), (8, 256, 256), "zyx", [BYTES, {
            "name": "zstd", "configuration": {"level": 3, "checksum": False}}]),
        ("slab_channels", deep, (1, 4, 128, 128), "czyx", [BYTES]),
        ("tiled_channels", deep, (1, 1, 64, 64), "czyx", [BYTES])):
    group = {"zarr_format": 3, "node_type": "group", "attributes": {"ome": {"version": "0.5", "multiscales": [
        {"axes": list(axes), "datasets": [{"path": "0"}]}]}}}
    written(name + ".zarr/zarr.json", json.dumps(group).encode())
    v3(name, codecs, data=data, chunks=chunks, member="0", key="c" + "/%d" * data.ndim, dimension_names=list(axes))
    case("v3_" + name, name + ".zarr", "-M 6000000" if "streamed" in name else "-M 400000", "back")

# a group in a group, and a group that names no image
for path in ("nested.zarr", "nested.zarr/plate", "nested.zarr/plate/well"):
    written(path + "/zarr.json", json.dumps({"zarr_format": 3, "node_type": "group", "attributes": {}}).encode())
v3("nested", [BYTES], member="plate/well/0")
v3("nested", [BYTES], member="plate/1")
case("v3_nested", "nested.zarr", "-a zyx", "back")
case("v3_nested_member", "nested.zarr", "-m plate/1 -a zyx", "either")
case("v3_nested_no_member", "nested.zarr", "-m plate", "refused")

# sources that arto refuses with a reason: complex elements, and TIFF tiles of a JPEG process that it does not decode
np.save(at("npy_complex64.npy"), smooth((3, 12, 14), np.float32).astype(np.complex64))
case("npy_complex64", "npy_complex64.npy", "-a zyx", "refused")
lossy = np.dstack([smooth((128, 128), np.uint8)] * 3)
tifffile.imwrite(at("lossy_channels.tif"), lossy, photometric="rgb", tile=(64, 64), compression="jpeg")
case("tiff_lossy_channels", "lossy_channels.tif", "-", "refused")
tifffile.imwrite(at("lossy.tif"), lossy[..., 0], tile=(64, 64), compression="jpeg")
case("tiff_lossy", "lossy.tif", "-", "refused")
case("tiff_lossy_tiled", "lossy.tif", "-M 100000", "refused")

# the sieve of the noise catalog, over an image whole and over the tiles of a TIFF and of a FITS image
sieved = smooth((160, 200), np.uint16)
tifffile.imwrite(at("sieve.tif"), sieved, tile=(32, 32))
fits.PrimaryHDU(sieved.astype(np.int16)).writeto(at("sieve.fits"), overwrite=True)
for name, source, words in (("tiff", "sieve.tif", "-"), ("tiff_tiled", "sieve.tif", "-M 200000"),
                            ("tiff_tiled_axes", "sieve.tif", "-a yx -M 200000"),
                            ("fits_tiled", "sieve.fits", "-M 200000"),
                            ("fits_tiled_decode", "sieve.fits", "-M 200000 -P decode"),
                            ("zarr_tiled", "tiled.zarr", "-m 0 -M 800000")):
    case("sieve_" + name, source, words, "sieve")

# sizes that pass 64 bits: the chunk with its image, and the image alone. No record holds such a chunk, and arto refuses
# it. An image goes by the chunks that it holds. A store with none comes back, and one with an axis of 0 does too
for name, shape, chunks, answer in (("wrapped", (1, 2 ** 32, 2 ** 32), (1, 2 ** 32, 2 ** 32), "refused"),
                                    ("wrapped_chunk", (1, 2 ** 32 + 3, 2 ** 32 + 3), (1, 2 ** 32, 2 ** 32), "refused"),
                                    ("wrapped_image", (4, 2 ** 33, 2 ** 33), (1, 64, 64), "back"),
                                    ("empty", (3, 0, 14), (1, 1, 14), "back")):
    group = {"zarr_format": 3, "node_type": "group", "attributes": {"ome": {"version": "0.5", "multiscales": [
        {"axes": list("zyx"), "datasets": [{"path": "0"}]}]}}}
    written("size_%s.zarr/zarr.json" % name, json.dumps(group).encode())
    written("size_%s.zarr/0/zarr.json" % name, json.dumps(v3_meta(shape, chunks, [BYTES])).encode())
    case("size_" + name, "size_%s.zarr" % name, "-", answer)
    case("size_%s_tiled" % name, "size_%s.zarr" % name, "-M 3000000", answer)

# Sizes whose bytes pass a signed word, read as one array. arto refuses each
for name, shape, kind in (("most", (1, 3, (2 ** 64 - 1) // 3), "uint8"), ("signed", (1, 2, 2 ** 62), "uint8"),
                          ("words", (1, 1, 2 ** 63 - 1), "uint16")):
    written("read_%s.zarr/zarr.json" % name, json.dumps({"zarr_format": 3, "node_type": "group"}).encode())
    written("read_%s.zarr/0/zarr.json" % name, json.dumps(v3_meta(shape, (1, 1, 64), [BYTES], kind)).encode())
    case("read_" + name, "read_%s.zarr" % name, "-m 0 -a zyx", "refused")
for name, shape in (("most", (1, 3, (2 ** 64 - 1) // 3)), ("wrapped", (2 ** 32, 2 ** 32, 4)), ("few", (1, 2 ** 40, 2 ** 24))):
    head = ("{'descr': '|u1', 'fortran_order': False, 'shape': %s, }" % (shape,)).encode()
    head += b" " * (63 - (len(head) + 10) % 64) + b"\n"
    written("read_%s.npy" % name, b"\x93NUMPY\x01\x00" + struct.pack("<H", len(head)) + head + bytes(64))
    case("read_npy_" + name, "read_%s.npy" % name, "-a zyx", "refused")
    sizes = " ".join(str(size) for size in shape[::-1])
    written("read_%s.nrrd" % name, ("NRRD0004\ntype: uint8\ndimension: 3\nsizes: %s\nencoding: raw\n\n" % sizes).encode()
            + bytes(64))
    case("read_nrrd_" + name, "read_%s.nrrd" % name, "-a zyx", "refused")

# ---- zarr v2 and N5, by their metadata ----
def v2_store(name, answer="any", chunks_written=True, **more):
    meta = {"zarr_format": 2, "shape": [3, 12, 14], "chunks": [1, 12, 14], "dtype": "<u2", "compressor": None,
            "fill_value": 0, "order": "C", "filters": None}
    meta.update(more)
    written("v2_%s.zarr/.zarray" % name, json.dumps({k: v for k, v in meta.items() if v != "absent"}).encode())
    if chunks_written:
        for index in range(3):
            written("v2_%s.zarr/%d.0.0" % (name, index), volume[index].tobytes())
    case("v2_" + name, "v2_%s.zarr" % name, "-a zyx", answer)


v2_store("raw", "back")
v2_store("no_chunks", "either", chunks_written=False)
for name, change in {
        "order_f": {"order": "F"}, "order_none": {"order": "absent"}, "order_other": {"order": "Z"},
        "type_big": {"dtype": ">u2"}, "type_float": {"dtype": "<f2"}, "type_i1": {"dtype": "|i1"},
        "type_plain": {"dtype": "u2"}, "type_text": {"dtype": "<U4"}, "type_width": {"dtype": "<u3"},
        "type_equal": {"dtype": "=u2"}, "type_none": {"dtype": 3}, "type_bare": {"dtype": "<u"},
        "type_tail": {"dtype": "<u2x"},
        "shape_none": {"shape": "absent"}, "chunks_none": {"chunks": "absent"}, "chunks_short": {"chunks": [12, 14]},
        "chunks_zero": {"chunks": [0, 12, 14]}, "separator_slash": {"dimension_separator": "/"},
        "separator_other": {"dimension_separator": "+"}, "separator_number": {"dimension_separator": 4},
        "filters": {"filters": [{"id": "delta", "dtype": "<u2"}]}, "filters_empty": {"filters": []},
        "coder_unknown": {"compressor": {"id": "bz2", "level": 1}}, "coder_unnamed": {"compressor": {"level": 1}},
        "coder_text": {"compressor": "zlib"}, "fill_nan": {"dtype": "<f4", "fill_value": "NaN"},
        "fill_none": {"fill_value": None}, "format_other": {"zarr_format": 9},
        "zstd": {"compressor": {"id": "zstd", "level": 3}}, "zlib": {"compressor": {"id": "zlib", "level": 1}},
        "gzip": {"compressor": {"id": "gzip", "level": 1}}, "lz4": {"compressor": {"id": "lz4", "acceleration": 1}},
        "blosc_bit": {"compressor": {"id": "blosc", "cname": "lz4", "clevel": 5, "shuffle": 2, "blocksize": 0}},
        "blosc_other": {"compressor": {"id": "blosc", "cname": "snappy", "clevel": 5, "shuffle": 0}},
}.items():
    v2_store(name, **change)


def n5_store(name, answer="any", **more):
    meta = {"dimensions": [14, 12, 3], "blockSize": [14, 12, 1], "dataType": "uint16", "compression": {"type": "raw"}}
    meta.update(more)
    written("n5_%s.n5/attributes.json" % name, json.dumps({k: v for k, v in meta.items() if v != "absent"}).encode())
    for index in range(3):
        written("n5_%s.n5/0/0/%d" % (name, index),
                struct.pack(">HHIII", 0, 3, 14, 12, 1) + volume[index].astype(">u2").tobytes())
    case("n5_" + name, "n5_%s.n5" % name, "-a zyx", answer)


n5_store("raw", "either")
for name, change in {
        "coder_text": {"compression": "raw"}, "coder_old": {"compression": "absent", "compressionType": "raw"},
        "coder_none": {"compression": "absent"}, "coder_unknown": {"compression": {"type": "xz"}},
        "gzip": {"compression": {"type": "gzip", "level": 1, "useZlib": False}},
        "zlib": {"compression": {"type": "gzip", "level": 1, "useZlib": True}},
        "type_float": {"dataType": "float32"}, "type_unknown": {"dataType": "string"}, "type_none": {"dataType": 4},
        "shape_none": {"dimensions": "absent"}, "block_none": {"blockSize": "absent"}, "block_short": {"blockSize": [14]},
        "block_zero": {"blockSize": [0, 12, 1]}, "axes": {"axes": ["x", "y", "z"]}, "axes_other": {"axes": ["x", "q", 4]},
}.items():
    n5_store(name, **change)
written("group.n5/attributes.json", b'{"n5": "2.0.0"}')
case("n5_group", "group.n5", "-", "refused")
written("group.zarr/.zgroup", b'{"zarr_format": 2}')
case("v2_group", "group.zarr", "-", "refused")

# ---- the sources of entry_calls_check alone ----
np.save(at("npy_none.npy"), np.zeros((3, 0, 14), np.uint16))
with zipfile.ZipFile(at("spans.zip"), "w", zipfile.ZIP_STORED) as archive:
    for index, name in enumerate(("one", "two", "three")):
        for part in range(2):
            archive.writestr("%s/%d.bin" % (name, part), smooth((40, 50 + index), np.uint16).tobytes())


def graph_array(root, leaf, values, kind="<u8", shape=None):
    values = np.asarray(values, kind)
    shape = list(shape or values.shape)
    meta = {"zarr_format": 2, "shape": shape, "chunks": [max(1, size) for size in shape], "dtype": kind,
            "compressor": None, "fill_value": 0, "order": "C", "filters": None}
    written(root + "/" + leaf + "/.zarray", json.dumps(meta).encode())
    if values.size:
        written(root + "/" + leaf + "/" + ".".join("0" for _ in shape), values.tobytes())


def graph(name, ids=(10, 11, 12), places=("t", "z", "y", "x"), rows=3, edges=((10, 11), (11, 12)), kind="<i8", ids_kind="<u8",
          edges_shape=None):
    root = name + ".geff"
    graph_array(root, "nodes/ids", ids, ids_kind)
    for index, axis in enumerate(places):
        graph_array(root, "nodes/props/%s/values" % axis, [index * 10 + row for row in range(rows)], kind)
    graph_array(root, "edges/ids", np.asarray(edges, "<u8").reshape(edges_shape or (-1, 2)))


graph("graph")
graph("graph_no_edges", edges=())
graph("graph_no_place", places=("t", "z", "y"))
graph("graph_rows", rows=2)
graph("graph_float", kind="<f8")
graph("graph_narrow", kind="<i4")
graph("graph_rank", ids=((10, 11, 12),))
graph("graph_edges_rank", edges_shape=(-1,))

with open(at("cases.tsv"), "w", encoding="ascii", newline="\n") as listing:
    for row in cases:
        listing.write("\t".join(row) + "\n")
print("  %d cases" % len(cases))

# Arto

[![build](https://github.com/dstroy0/arto/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/dstroy0/arto/actions/workflows/build.yml)
[![bounds](https://github.com/dstroy0/arto/actions/workflows/bounds.yml/badge.svg?branch=main)](https://github.com/dstroy0/arto/actions/workflows/bounds.yml)
[![codeql](https://github.com/dstroy0/arto/actions/workflows/codeql.yml/badge.svg?branch=main)](https://github.com/dstroy0/arto/actions/workflows/codeql.yml)
[![docs](https://github.com/dstroy0/arto/actions/workflows/docs.yml/badge.svg?branch=main)](https://github.com/dstroy0/arto/actions/workflows/docs.yml)
[![sonarcloud](https://github.com/dstroy0/arto/actions/workflows/sonarcloud.yml/badge.svg?branch=main)](https://github.com/dstroy0/arto/actions/workflows/sonarcloud.yml)
[![quality gate](https://sonarcloud.io/api/project_badges/measure?project=dstroy0_arto&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=dstroy0_arto)

Arto is a lossless compressor for scientific images and volumes. It compresses a source into its crystal, `.kcr`, and checks the crystal before it reports success.

```sh
build/arto/arto volume.fits                     # writes volume.fits.kcr and volume.fits.kcs
build/arto/arto -t volume.fits.kcr              # checks the crystal against its seal
build/arto/arto -d -o out volume.fits.kcr       # writes volume.fits again, in the folder out
```

Keep the two files together. The crystal holds the samples, and the construction set, `.kcs`, holds the rest of the source file.

**The format can still change.** Until it settles, a new version of arto does not have to read the crystals of an earlier one. Keep the program that wrote your crystals, or keep each source with the flag `-k`.

### The number of a layout

The head of each crystal, construction set and shard holds the number of its layout. This arto writes 2, and it reads 1 and 2 in the layout of today. Where the form of a file or its seal stops `-t` and `-d`, arto names the file from its head. The name follows the words of the refusal, and `-d` writes no file:

| the head holds | arto says of a crystal |
| --- | --- |
| a number above 2 | a crystal of a later version than this reader (its head holds 3, and this reader takes 1 to 2) |
| 0 | a crystal in a layout that this reader does not know (its head holds 0, and this reader takes 1 to 2) |
| 1 | a crystal of version 1 in a layout that this reader does not know, or a damaged one (its head holds 1, and this reader takes 1 to 2) |
| 2 | a damaged crystal (its head holds 2, and this reader takes 1 to 2) |

For example: `arto: old.kcr: did not verify against its seal: a crystal of version 1 in a layout that this reader does not know, or a damaged one (its head holds 1, and this reader takes 1 to 2) (error type 3, part 10, site 814, status 0)`. The words of a construction set and of a shard are the same, with their names. A fault of the disk or of memory gets no name.

The number in the head tells only how the file is laid out. A shard of a zarr store also holds the version of the rule that cut the store into crystals. Where that version is another one, arto refuses the shard after its head passes. Its note then names both versions.

The files that this arto writes hold 2, and arto 05119d3 and each earlier arto refuse them, since an arto that writes 1 reads 1 alone. Of a crystal or a shard of number 2 it says `did not verify against its seal (error type 2, part 10, site 515, status 0)` under `-t`, and `did not load against its seal` under `-d`, with site 828 for a construction set. It writes no file. Read each crystal with the arto that wrote it, or with a later one.

## What it reads

Arto reads zarr, OME-zarr and N5, TIFF and OME-TIFF, HDF5 and IMS, npy and npz, NRRD, NIfTI, DICOM, `.stack`, FITS and Parquet. An npy file does not name its axes, and `-a zyx` names them. A TIFF of more than one sample at each point, as a color file is, gives each sample a plane of a c axis. A TIFF sample holds 8, 16, 32 or 64 bits, and the file can take Predictor 2 or, for floating-point samples, Predictor 3.

**Not every format comes back as a file yet.** Every crystal keeps each sample. The call `-d` also writes the source file again, byte for byte, for these formats:

| source | what comes back |
| --- | --- |
| FITS and DICOM | the file |
| TIFF | the file, where arto can write each of its chunks again: raw, Deflate of zlib 1.3.1, of libdeflate 1.0 to 1.8 at a level from 1 to 12, or of libdeflate 1.19 to 1.26 at a level from 2 to 9, LZW, PackBits, or zstd of libzstd 1.5.2, 1.5.4, 1.5.5, 1.5.6 or 1.5.7 at a level from -7 to 22, or of libzstd 1.4.5 at a level whose search is greedy, lazy or lazy2. A zstd chunk that libtiff writes comes back where it fits in the window of its level and one block more |
| zarr | the store, where arto can write each of its chunks again: raw, zstd, zlib, gzip, or blosc of lz4, blosclz, zstd or zlib |
| N5 | the store, where arto can write each of its blocks again: raw, zlib, gzip, or blosc of lz4, blosclz, zstd or zlib |
| HDF5 and IMS, npy and npz, NRRD, NIfTI, `.stack` | the file, where arto can write each of its chunks again |
| Parquet | the file, where arto can write each of its pages again |

For any other source, `-d` stops with an error and writes no file.

Before a source goes, arto reads the crystal back from the disk. Its seal must agree, and the crystal must give the source again byte for byte. Then arto reads the source a second time, past the cache of the system. The source stays where a byte differs from the crystal. A source with no bridge stays, and the flag `-k` keeps each source.

### A stop in a compress

A source goes only after its crystal and its construction set are on the device, each in its place. Each file goes beside its place first, as `<path>.<process>.writing`. It then goes to the device and into its place, and its folder goes to the device last. A stop of arto at any time thus leaves the source, or a whole crystal that gives the source back. A file that ends in `.writing` can stay after a stop, and arto never reads it.

The workflow [store](https://github.com/dstroy0/arto/actions/workflows/store.yml) shows this on each push, on each system below. One check stops each write of a k-file after each of its steps, on a disk in memory. The other check stops arto 48 times in a compress, with SIGKILL or TerminateProcess, and then reads the folder.

| system | file system | where |
| --- | --- | --- |
| Linux | ext4 | the runner ubuntu-latest of GitHub, and WSL 2 on a PC |
| macOS | APFS | the runner macos-latest of GitHub |
| Windows | NTFS | the runner windows-latest of GitHub, and a PC |

**No check cuts the power.** A loss of power can lose what the device holds in its own cache, and no check here makes one. No check writes through a network drive or to a USB stick. Where a loss of power is a risk, or the crystal goes to such a drive, keep each source with `-k`.

## Commands

| call | what it does |
| --- | --- |
| `arto <source>...` | compresses each file, or each folder that is one store |
| `arto -d [-o <folder>] <in.kcr>...` | writes each source again, with its modify time and its mode |
| `arto -t <in.kcr>...` | checks each crystal |
| `arto -l <in.kcr>...` | lists the size and the root of each crystal |
| `arto -F <folder> <in.kcr>...` | mounts the sources at the folder, read only, on Linux |
| `arto -N <source>` | reports what the noise catalog can take out of the source, and writes no file |

The flag `-r` walks each folder for the sources, or for the crystals under `-d`, `-t` and `-l`. The flag `-q` writes no line of a path that passes, and `--tsv` writes `-t` and `-l` as a table. A run ends with 0 where each path passes, 1 where one fails, and 2 where arto cannot read the words.

The flag `-P size` is the default and keeps the fewest bytes. `-P encode` and `-P decode` favor speed. The flag `-M` gives the bytes of memory that arto works in. A FITS, TIFF or zarr image that does not fit goes into a shard, `.ksh`, in parts.

Run `arto` with no words for every flag. [The manual](docs/arto.md) describes each one, and the [ledger](theory/workbooks/compression/ledger.md) gives the bytes and the times of each measured run.

## Build

```sh
git clone --recurse-submodules https://github.com/dstroy0/arto.git && cd arto
ui/arto/build_arto.sh               # the host program, build/arto/arto
ui/arto/build_arto_device.sh        # the program that codes on an NVIDIA GPU, build/arto_device/arto
```

The host build needs a C11 compiler, and the program links no C library. The device build also needs nvcc. The two programs write the same crystal from the same source.

The submodules are MMgr, embedded_types, export and base.

### Platforms

The workflow [binaries](https://github.com/dstroy0/arto/actions/workflows/binaries.yml) builds the host program on each of these systems. It then starts the program there, compresses a file, and writes that file again byte for byte.

| system | processor |
| --- | --- |
| Linux | x86-64 |
| Linux | ARM64 |
| macOS | ARM64 |
| Windows | x86-64 |

The host program also passes its checks of files on these processors under the emulator QEMU, and not on the hardware. Its crystals there equal those of x86-64 byte for byte. [`utils/test/powerpc_check.sh`](utils/test/powerpc_check.sh) builds it and runs the checks.

| system | processor |
| --- | --- |
| Linux | PowerPC of 64 bits, little-endian (ppc64le) |
| Linux | PowerPC of 64 bits, big-endian (ppc64, ELFv2) |

## In this repository

- **The program** ([`ui/arto/`](ui/arto)). It holds the command line and the sieve of the noise catalog.
- **The bridges** ([`includes/compute/entry/`](includes/compute/entry)). They read a source, write and seal its crystal, and write the source again. The engine of [orior](https://github.com/dstroy0/orior) calls them too.
- **The period** ([`includes/compute/period/`](includes/compute/period)). It finds the period of each axis of a lattice from exact counts.
- **The noise catalog** ([`includes/compute/instrument/noise_catalog/`](includes/compute/instrument/noise_catalog)). It holds 45 categories of noise.
- **The proofs** ([`theory/noise_catalog/`](theory/noise_catalog)). A Lean 4 project states the catalog and the coder, and the checks in [`utils/test/`](utils/test) hold the C to it.

## Licensing

Arto is free to use under the AGPL, always. The commercial contract and the educator's license each bind the signer to each condition of use. [Licensing](docs/licensing.md) says which one governs a use.

**Author:** dstroy0 (Douglas Quigg) <dquigg123@gmail.com>

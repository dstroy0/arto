# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""What arto does with a crystal for each number of layout in its head (krep_head.h).

    python utils/test/layout_check.py <arto>

Each case takes the same invented volume: an NRRD of uint16 samples, 16 by 12 by 8, little endian. Byte i of its samples is
(i * 7) % 251, for i from 0 to 3071.

The check holds two pairs of a crystal and its construction set, each of that volume, with 1 at byte 12 of each head.
The pair of today holds the stream of the byte coder of today. The old pair holds the stream of the byte coder before
its tokens changed. The two coders write other bytes for the same samples, and a head of 1 is in both.

1. arto compresses the volume. The crystal and the set hold 2 in their heads. Then -t verifies the crystal, and -d gives
   the volume back byte for byte.
2. The pair of today holds 1 in its heads. Then -t verifies its crystal, and -d gives the volume back byte for byte.
3. arto refuses the old pair under -t and under -d. It also refuses the old pair with one changed byte in the
   crystal. Each refusal gives the words of the seal. It also gives the name of the crystal from its head. arto then
   exits with 1 and writes no file.

The check works in build/layout_check and exits with 0 where each line passes."""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.dirname(os.path.dirname(HERE))
WORK = os.path.join(TOP, "build", "layout_check")

# the pair of today: a crystal and its set of the volume, in the stream of the byte coder of today, at 1
TODAY_CRYSTAL = (
    bytes.fromhex("4b524550000000004b43520001000000df2f01080c109010010502faf2e1030180048a31a5864744d79b98b3e9529d6670c3a8e6")
    + bytes.fromhex("ba8060d90d5fe9c56d9ae4ca546ef172db6331d76e51d2697cd3efd284bf90b57890e17683f391e38b0d4ac17594871fc5081f5c")
    + bytes.fromhex("ff4b0a71915fe8cb715a6c2fe7a32cae7548ddcc4b22e29f546966628217e1c367b8e3d7b53d49cf99a960b7c763848e749065bb")
    + bytes.fromhex("8326018a1746001560a7d7338480ab1f41502c12cb0e8bfbe657b8ecbbca357dce58caa4e581887ad794e8df1f523d1e7542053d")
    + bytes.fromhex("ec0ffd636c83139d201b712048ea8599262c1a84f966c39cf94dd19517118539699741678aa9c5ddf304929da4a8a8a4c37b2edf")
    + bytes.fromhex("8cb65c7084233ed6ebfc4a858c4f8f4bcdd085bf36a3b6fd2c18c42e563c2fb171702c26dfd78d67b94916a2ed7581f19414d3d1")
    + bytes.fromhex("0c863e34695c0cfc29953fa7ce335637573525e0da11883c2edf4e38048f21b81c9f60601d99ba93d48b003324d4423d38333c84")
    + bytes.fromhex("8a4ec667fe95338faa839729ff31313ceb7b0751da2126517c7dc82744a03a00c80ec3b7695987ea4d2f91fb2308ac8b6a49f816")
    + bytes.fromhex("325727a00000")
)
TODAY_SET = (
    bytes.fromhex("4b524550000000004b435300010000000201d0010b7427ffd794c80033987bb835f66b187c245b4f67dcf67dccf61baf5112858a")
    + bytes.fromhex("836119980e0ec3897d91334939921d4e5651a51301b584bac6a8ee73d72d9aee9af42ee37ec99117556ede50a90cdcffb5512749")
    + bytes.fromhex("24e290e6b50b72904a2ba425b76dd5f500ce7a81ca186558b72f15e62b3610a73c32")
)
# the old pair: a crystal and its set of the volume, in the stream of the byte coder before its tokens changed, at 1
OLD_CRYSTAL = (
    bytes.fromhex("4b524550000000004b43520001000000df2f01080c10e010010502faf2e1030180048a31a5864744d79b98b3e9529d6670c3a8e6")
    + bytes.fromhex("ba8060d90d5fe9c56d9ae4ca546ef172db6331d76e51d2697cd3efd284bf90b57890e17683f391e38b0d4ac17594871fc5081f5c")
    + bytes.fromhex("ff4b0a71915fe8cb715a6c2fe7a32cae7548ddcc4b22e29f546966628217e1c367b8e3d7b53d49cf99a960b7c763848e749065bb")
    + bytes.fromhex("8326018a1746001560a7d7338480ab1f41502c12cb0e8bfbe657b8ecbbca357dce58caa4e581887ad794e8df1f523d1e7542053d")
    + bytes.fromhex("ec0ffd636c83139d201b712048ea8599262c1a84f966c39cf94dd19517118539699741678aa9c5ddf304929da4a8a8a4c37b2edf")
    + bytes.fromhex("8cb65c7084233ed6ebfc4a858c4f8f4bcdd085bf36a3b6fd2c18c42e563c2fb171702c26dfd78d67b94916a2ed7581f19414d3d1")
    + bytes.fromhex("0c863e34695c0cfc29953fa7ce335637573525e0da11883c2edf4e38048f21b81c9f60601d99ba93d48b003324d4423d38333c84")
    + bytes.fromhex("8a4ec667fe95338faa839729ff31313ceb7b0751da2126517c7dc82744a03a00c80ec3b7695987ea4d2f91fb2308ac8b6a49f80f")
    + bytes.fromhex("17f1ea1d88106556ec6f76433462")
)
OLD_SET = (
    bytes.fromhex("4b524550000000004b435300010000000201d0010b7527ffd790c85504a073edeed4317f241e2871577a761d291d08d40fcc8f9d")
    + bytes.fromhex("e55ac6615f53dca2d801c46d8c6c7d6cfe44df81557ab6400c4a82ee77373f850cc3d3af49815cb69455904bbdca0478c75840fb")
    + bytes.fromhex("9e4c6c55d98d1d877e9dfd0fa41a146efb4f880a5f03fa4379fe1a55a3011cd64c17df")
)
# the byte of the old crystal that the second refusal changes, a byte of its stream, and the bit that it turns
CHANGED_AT = 215
CHANGED_BIT = 0x01

# the name that arto gives to a crystal of 1 that its seal refuses (krep_layout_said)
OLD_NAME = (
    "a crystal of version 1 in a layout that this reader does not know, or a damaged one "
    "(its head holds 1, and this reader takes 1 to 2)"
)

s_failed = 0


def checked(what, passed):
    """One line of the check, and the count of the lines that fail."""
    global s_failed
    s_failed += 0 if passed else 1
    print("  %s  %s" % ("pass" if passed else "FAIL", what), flush=True)


def volume():
    """The bytes of the invented volume, its NRRD head and its samples."""
    head = b"NRRD0004\ntype: uint16\ndimension: 3\nsizes: 16 12 8\nencoding: raw\nendian: little\n\n"
    return head + bytes((at * 7) % 251 for at in range(16 * 12 * 8 * 2))


def number(path):
    """The number of layout at byte 12 of the head of the k-file at `path`."""
    with open(path, "rb") as kept:
        return int.from_bytes(kept.read(16)[12:16], "little")


def run(arto, folder, *words):
    """arto run in `folder` with `words`: its exit code and the text of its error stream."""
    ran = subprocess.run([arto, *words], cwd=folder, capture_output=True, timeout=120)
    return ran.returncode, ran.stderr.decode("utf-8", "replace")


def folder_of(name, files):
    """A new folder in the work folder that holds `files`, a map of names to bytes."""
    folder = os.path.join(WORK, name)
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    for file_name, data in files.items():
        with open(os.path.join(folder, file_name), "wb") as kept:
            kept.write(data)
    return folder


def read_back(arto, name, folder, crystal):
    """The crystal `crystal` in `folder` verifies under -t, and -d gives the volume back byte for byte."""
    code, said = run(arto, folder, "-t", crystal)
    checked("%s: -t verifies the crystal" % name, code == 0)
    code, said = run(arto, folder, "-d", "-k", "-o", "back", crystal)
    out = os.path.join(folder, "back", "volume.nrrd")
    with open(out, "rb") if os.path.exists(out) else open(os.devnull, "rb") as back:
        checked("%s: -d gives the volume back byte for byte" % name, (code == 0) and (back.read() == volume()))


def refused(arto, name, folder, crystal):
    """arto refuses the crystal `crystal` in `folder` under -t and under -d by its seal, with its name. No file comes."""
    before = sorted(os.listdir(folder))
    for words, seal in (("-t", "did not verify against its seal"), ("-d", "did not load against its seal")):
        code, said = run(arto, folder, words, "-k", crystal)
        checked("%s: %s exits with 1" % (name, words), code == 1)
        checked("%s: %s gives the words of the seal" % (name, words), seal in said)
        checked("%s: %s names the crystal from its head" % (name, words), OLD_NAME in said)
        checked("%s: %s writes no file" % (name, words), sorted(os.listdir(folder)) == before)
        if (code != 1) or (OLD_NAME not in said):
            print("        arto said: %s" % said.strip(), flush=True)


def main():
    if len(sys.argv) != 2:
        print("usage: layout_check.py <arto>")
        return 2
    arto = os.path.abspath(sys.argv[1])
    os.makedirs(WORK, exist_ok=True)

    folder = folder_of("written", {"volume.nrrd": volume()})
    code, said = run(arto, folder, "-k", "-a", "zyx", "-o", "volume.kcr", "volume.nrrd")
    checked("written: arto compresses the volume", code == 0)
    for file_name in ("volume.kcr", "volume.kcs"):
        path = os.path.join(folder, file_name)
        checked("written: %s holds 2 in its head" % file_name, os.path.exists(path) and (number(path) == 2))
    read_back(arto, "written", folder, "volume.kcr")

    pairs = (("today", TODAY_CRYSTAL, TODAY_SET), ("old", OLD_CRYSTAL, OLD_SET))
    for name, crystal, construction in pairs:
        checked("%s: the crystal and the set hold 1 in their heads" % name,
                (crystal[12:16] == b"\x01\x00\x00\x00") and (construction[12:16] == b"\x01\x00\x00\x00"))
    read_back(arto, "today", folder_of("today", {"volume.kcr": TODAY_CRYSTAL, "volume.kcs": TODAY_SET}), "volume.kcr")
    refused(arto, "old", folder_of("old", {"volume.kcr": OLD_CRYSTAL, "volume.kcs": OLD_SET}), "volume.kcr")
    changed = bytearray(OLD_CRYSTAL)
    changed[CHANGED_AT] ^= CHANGED_BIT
    refused(arto, "old, one byte changed", folder_of("changed", {"volume.kcr": bytes(changed), "volume.kcs": OLD_SET}),
            "volume.kcr")

    print("  layout_check: %d failed" % s_failed, flush=True)
    return 0 if s_failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())

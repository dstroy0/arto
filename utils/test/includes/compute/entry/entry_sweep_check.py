# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_sweep_check.py: the cases of entry_sweep_files.py through arto, and each call of includes failed in turn.
#
#     python3 -I entry_sweep_check.py <arto> <arto of the faults> <arto of the host's device> <entry_calls_check>
#                                     <folder of the cases> <out>
#
# Each case runs -k, -t, -l and -d, and the answer of cases.tsv must hold. A case of the answer sieve runs -N alone,
# which must end with 0 and write no file. A case that arto refuses must leave no
# crystal. No run may end on a signal. The arto of the host's device (entry_host_device.c) codes its tiles in batches. Its
# crystal of each case with the word sweep must equal the crystal of arto byte for byte.
#
# The faults then run on the cases with the word sweep. A first run of each command lists the sites that it reaches
# (entry_fault.c). The program entry_calls_check goes through them too. Each site fails in a run of its own, in up to
# CONTEXTS commands.
#
# A failed call may end the run with a refusal, and the run then leaves no crystal and no part of a parent. It may also
# change no answer, and then the crystal or the parent must be whole. The answer 0 over a file that is not whole is a
# fault of arto.
import concurrent.futures
import filecmp
import os
import shutil
import subprocess
import sys
import zipfile

CONTEXTS = 3
SECONDS = 300
# A case whose tiles must stay large ends in a second or two. With tiles of one lane it takes minutes, and so the time
# of each of its runs is a part of its answer
LIMITS = {"v3_slab_zstd": 60}

arto, arto_fault, arto_batch, calls_check, cases_folder, out = [os.path.abspath(path) for path in sys.argv[1:7]]
failures = []
checks = 0


def ran(program, words, cwd, seconds=SECONDS, **settings):
    environment = dict(os.environ)
    environment.update(settings)
    try:
        done = subprocess.run([program] + words, cwd=cwd, env=environment, capture_output=True, timeout=seconds,
                              check=False)
    except subprocess.TimeoutExpired:
        return -1, "the run did not end in %d seconds" % seconds
    return done.returncode, done.stderr.decode("utf-8", "replace")


def files_under(folder):
    return [os.path.join(top, name) for top, _, names in os.walk(folder) for name in names]


def same(source, back):
    # A store comes back file for file under the folder. A series of an archive comes back as its members, and any other
    # file by its name
    if os.path.isdir(source):
        wanted = {os.path.relpath(path, source): path for path in files_under(source)}
        given = {os.path.relpath(path, back): path for path in files_under(back)}
        return wanted.keys() == given.keys() and all(
            filecmp.cmp(wanted[name], given[name], shallow=False) for name in wanted)
    if source.endswith(".zip"):
        with zipfile.ZipFile(source) as archive:
            given = files_under(back)
            return bool(given) and all(
                archive.read(os.path.relpath(path, back).replace(os.sep, "/")) == open(path, "rb").read() for path in given)
    target = os.path.join(back, os.path.basename(source))
    return os.path.isfile(target) and filecmp.cmp(source, target, shallow=False)


def held(name, condition, reason):
    global checks
    checks += 1
    if not condition:
        failures.append("%s: %s" % (name, reason))
    return condition


def crystals(folder):
    return [path for path in files_under(folder) if path.endswith((".kcr", ".ksh", ".kcs"))]


def whole_crystals(folder):
    return [path for path in crystals(folder) if not path.endswith(".kcs")]


def case_run(row):
    name, source, words, answer, swept = row
    place = os.path.join(out, "cases", name)
    os.makedirs(place)
    source = os.path.join(cases_folder, source)
    words = [] if words == "-" else words.split()
    results = []
    if answer == "sieve":
        code, said = ran(arto, ["-N"] + words + [source], place)
        results.append((code == 0, "-N ended with %d: %s" % (code, said[-300:])))
        results.append((not files_under(place), "-N wrote a file"))
        return name, results, None
    limit = LIMITS.get(name, SECONDS)
    code, said = ran(arto, ["-k"] + words + ["-o", "made.kcr", source], place, limit)
    results.append((code in (0, 1, 2), "-k ended with %d: %s" % (code, said[-300:])))
    if code != 0:
        results.append((answer in ("refused", "any"), "arto refused it: %s" % said[-300:]))
        results.append((not crystals(place), "a refused source left a crystal"))
        return name, results, None
    results.append((answer != "refused", "arto took a source that it must refuse"))
    made = whole_crystals(place)
    results.append((len(made) == 1, "%d crystals" % len(made)))
    if len(made) != 1:
        return name, results, None
    memory = words[words.index("-M"):words.index("-M") + 2] if "-M" in words else []
    for flags in (["-t"], ["-t", "--tsv"], ["-l"], ["-l", "--tsv"], ["-t", "-p"]):
        code, said = ran(arto, flags + memory + made, place)
        results.append((code == 0, "%s ended with %d: %s" % (" ".join(flags), code, said[-300:])))
    back = os.path.join(place, "back")
    code, said = ran(arto, ["-d"] + memory + ["-o", back] + made, place)
    bridged = code == 0
    if bridged:
        results.append((answer in ("back", "either", "any"), "-d wrote a parent with no bridge"))
        results.append((same(source, back), "the parent back differs"))
    else:
        results.append((code == 1 and answer in ("kept", "either", "any"), "-d ended with %d: %s" % (code, said[-300:])))
        results.append((not files_under(back), "a refused -d left files"))
    if swept == "sweep":
        results += batch_run(place, source, words, memory, made[0], bridged)
    return name, results, (source, words, memory, made[0], bridged)


def batch_run(place, source, words, memory, crystal, bridged):
    # the device with all its room, and then with room for one tile alone, over the same source
    results = []
    floors = os.path.join(place, "floors")
    os.makedirs(floors)
    for room in ("", "2000000", "1"):
        folder = os.path.join(place, "batch" + room)
        os.makedirs(folder)
        settings = {"ENTRY_DEVICE_FLOORS": floors}
        if room:
            settings["ENTRY_DEVICE_ROOM"] = room
        code, said = ran(arto_batch, ["-k"] + words + ["-o", "made.kcr", source], folder, **settings)
        made = whole_crystals(folder)
        results.append((code == 0 and len(made) == 1, "-k of the batches ended with %d: %s" % (code, said[-300:])))
        if len(made) != 1:
            continue
        results.append((filecmp.cmp(crystal, made[0], shallow=False), "the crystal of the batches differs"))
        code, said = ran(arto_batch, ["-t"] + memory + made, folder, **settings)
        results.append((code == 0, "-t of the batches ended with %d: %s" % (code, said[-300:])))
        if bridged:
            code, said = ran(arto_batch, ["-d"] + memory + ["-o", "back"] + made, folder, **settings)
            results.append((code == 0 and same(source, os.path.join(folder, "back")),
                            "-d of the batches ended with %d: %s" % (code, said[-300:])))
    return results


def commands(name, made):
    # The commands of one case that the faults go through. Each has its kind, its program and its words, and what its
    # answer 0 must leave
    source, words, memory, crystal, bridged = made
    listed = []
    for mark, program in (("", arto_fault), (" on the device", arto_batch)):
        listed.append((name, "-k" + mark, program, ["-k"] + words + ["-o", "made.kcr", source], ("crystal", crystal)))
        listed.append((name, "-t" + mark, program, ["-t"] + memory + [crystal], None))
        if bridged:
            listed.append((name, "-d" + mark, program, ["-d"] + memory + ["-o", "back", crystal], ("parent", source)))
    listed.append((name, "-l", arto_fault, ["-l"] + memory + [crystal], None))
    return listed


def settings_of(program, crystal_place):
    return {"ENTRY_DEVICE_FLOORS": os.path.join(out, "cases", crystal_place, "floors")} if program == arto_batch else {}


def crystal_put(place, program):
    # entry_calls_check takes a folder with the crystal of one case in it
    if program == calls_check:
        for suffix in (".kcr", ".kcs"):
            shutil.copy(os.path.join(out, "cases", "npy_u2", "made" + suffix), os.path.join(place, "made" + suffix))


def fault_run(at, job):
    (name, kind, program, words, whole), site, call = job
    place = os.path.join(out, "faults", str(at))
    os.makedirs(place)
    label = name + " " + kind
    crystal_put(place, program)
    code, said = ran(program, words, place, ENTRY_FAULT_SITE=str(site), ENTRY_FAULT_CALL=str(call),
                     **settings_of(program, name))
    fired = [line for line in said.splitlines() if line.startswith("fault ")]
    spoken = "%s, call %d" % (fired[0] if fired else "site %d" % site, call)
    results = [(code in (0, 1, 2), "%s ended with %d" % (spoken, code))]
    if whole is not None and code == 0:
        if whole[0] == "crystal":
            made = whole_crystals(place)
            results.append((len(made) == 1 and ran(program, ["-t"] + made, place, **settings_of(program, name))[0] == 0,
                            "%s ended with 0, and its crystal is not whole" % spoken))
        else:
            results.append((same(whole[1], os.path.join(place, "back")),
                            "%s ended with 0, and the parent differs" % spoken))
    if whole is not None and code != 0:
        left = crystals(place) if whole[0] == "crystal" else files_under(os.path.join(place, "back"))
        results.append((not left, "%s was refused and left %s" % (spoken, [os.path.basename(path) for path in left])))
    shutil.rmtree(place, ignore_errors=True)
    return label, results


def sites_listed(at, command):
    name, _, program, words, _ = command
    place = os.path.join(out, "lists", str(at))
    os.makedirs(place)
    crystal_put(place, program)
    _, said = ran(program, words, place, ENTRY_FAULT_LIST="1", **settings_of(program, name))
    shutil.rmtree(place, ignore_errors=True)
    return list(dict.fromkeys(int(line.split()[1]) for line in said.splitlines() if line.startswith("site ")))


def failures_shown(first):
    for line in failures[first:first + 200]:
        print("  FAIL  " + line.replace("\n", " | "), flush=True)


def main():
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    with open(os.path.join(cases_folder, "cases.tsv"), encoding="ascii") as listing:
        rows = [line.rstrip("\n").split("\t") for line in listing]
    swept = []
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 1) as pool:
        for row, (name, results, made) in zip(rows, pool.map(case_run, rows)):
            for condition, reason in results:
                held(name, condition, reason)
            if made is not None and row[4] == "sweep":
                swept += commands(name, made)
        swept.append(("calls", "alone", calls_check, [cases_folder, "."], None))
        place = os.path.join(out, "calls")
        os.makedirs(place)
        crystal_put(place, calls_check)
        done = subprocess.run([calls_check, cases_folder, "."], cwd=place, capture_output=True, timeout=SECONDS, check=False)
        held("calls", done.returncode == 0, "ended with %d: %s" % (done.returncode, done.stdout.decode("utf-8", "replace")))
        print("  %d cases, %d checks, %d failed" % (len(rows), checks, len(failures)), flush=True)
        failures_shown(0)
        shown = len(failures)
        # A site is an address of its program. It fails in the first command of each kind that reaches it, and its second
        # call fails in the first command alone
        seen = {}
        jobs = []
        for command, sites in zip(swept, pool.map(lambda pair: sites_listed(*pair), enumerate(swept))):
            for site in sites:
                kinds = seen.setdefault((command[2], site), [])
                if len(kinds) < CONTEXTS and command[1] not in kinds:
                    jobs.append((command, site, 1))
                    if not kinds:
                        jobs.append((command, site, 2))
                    kinds.append(command[1])
        print("  %d commands, %d sites, %d runs of a fault" % (len(swept), len(seen), len(jobs)), flush=True)
        for label, results in pool.map(lambda pair: fault_run(*pair), enumerate(jobs)):
            for condition, reason in results:
                held(label, condition, reason)
    failures_shown(shown)
    print("  entry_sweep_check: %d checks, %d failed" % (checks, len(failures)))
    return 1 if failures else 0


sys.exit(main())

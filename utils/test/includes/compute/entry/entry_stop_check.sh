#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Stops arto with SIGKILL at points spread over a compress. After each stop it holds the folder to the rule of a stop.
# The source is there, or a whole crystal is there that gives the source back byte for byte. A crystal at its own name
# must check under arto -t, and a stop never leaves a crystal that does not. A file in its write (.writing) may stay.
# Then a compress under -f that fails leaves the crystal that was at its path.
#
#     utils/test/includes/compute/entry/entry_stop_check.sh <arto> [stops]
#
# The check stops the process alone. A loss of power can lose what the device holds in its own cache, and no check
# here makes one. Linux runs it.
set -u

ARTO="$(readlink -f "${1:?usage: entry_stop_check.sh <arto> [stops]}")"
STOPS="${2:-48}"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
WORK="$TOP/build/entry_stop_check"
rm -rf "$WORK"
mkdir -p "$WORK/run"
python3 -I "$HERE/entry_stop_source.py" "$WORK/source.npy" 6 1024 1024 || exit 2

# one whole run gives the length of a run, and the names of the files that it writes
cp "$WORK/source.npy" "$WORK/run/source.npy"
begun=$(date +%s%N)
"$ARTO" -q -a zyx "$WORK/run/source.npy" || { echo "  FAIL  a whole run of arto failed"; exit 1; }
span=$((($(date +%s%N) - begun) / 1000))
crystal="$(cd "$WORK/run" && ls ./*.kcr | head -1)"
[ -n "$crystal" ] && [ ! -e "$WORK/run/source.npy" ] || { echo "  FAIL  a whole run left no crystal or kept its source"; exit 1; }
crystal="$(basename "$crystal")"
echo "        a whole run: ${span} us, crystal $crystal"

failed=0
counts=(0 0 0 0)
for stop in $(seq 1 "$STOPS"); do
    rm -rf "$WORK/run"
    mkdir -p "$WORK/run"
    cp "$WORK/source.npy" "$WORK/run/source.npy"
    # the stops lie at even steps over the run, and a little past its end
    delay=$(((span * stop) / STOPS + (span / (2 * STOPS))))
    "$ARTO" -q -a zyx "$WORK/run/source.npy" &
    pid=$!
    sleep "$(printf '%d.%06d' $((delay / 1000000)) $((delay % 1000000)))"
    kill -9 "$pid" 2> /dev/null
    wait "$pid" 2> /dev/null
    source_there=0
    [ -e "$WORK/run/source.npy" ] && cmp -s "$WORK/source.npy" "$WORK/run/source.npy" && source_there=1
    crystal_there=0
    [ -e "$WORK/run/$crystal" ] && crystal_there=1
    crystal_good=0
    if [ "$crystal_there" -eq 1 ]; then
        mkdir -p "$WORK/back"
        rm -rf "$WORK/back"/*
        "$ARTO" -q -t "$WORK/run/$crystal" > /dev/null 2>&1 &&
            "$ARTO" -q -d -o "$WORK/back" "$WORK/run/$crystal" > /dev/null 2>&1 &&
            cmp -s "$WORK/source.npy" "$WORK/back/$(ls "$WORK/back" | head -1)" && crystal_good=1
    fi
    counts[$((source_there * 2 + crystal_there))]=$((counts[$((source_there * 2 + crystal_there))] + 1))
    if { [ "$source_there" -eq 0 ] && [ "$crystal_good" -eq 0 ]; } || { [ "$crystal_there" -eq 1 ] && [ "$crystal_good" -eq 0 ]; }; then
        failed=1
        echo "  FAIL  stop $stop at ${delay} us: source $source_there, crystal $crystal_there, whole $crystal_good"
        ls -la "$WORK/run"
    fi
done
echo "        stops: ${counts[2]} with the source alone, ${counts[3]} with both, ${counts[1]} with the crystal alone, ${counts[0]} with neither"
if [ "$failed" -eq 0 ] && [ "${counts[0]}" -eq 0 ]; then
    echo "  pass  stop: each of $STOPS stops of a compress left the source or a whole crystal"
else
    echo "  FAIL  stop: a stop of a compress lost the source or left a broken crystal"
    failed=1
fi

# A compress under -f that fails leaves the crystal that was at the path. The check cuts the source short. Its read
# then fails before any write
rm -rf "$WORK/over"
mkdir -p "$WORK/over"
cp "$WORK/source.npy" "$WORK/over/source.npy"
"$ARTO" -q -k -a zyx "$WORK/over/source.npy" > /dev/null 2>&1 || { echo "  FAIL  over: the first run failed"; exit 1; }
cp "$WORK/over/$crystal" "$WORK/old.kcr"
head -c 4096 "$WORK/source.npy" > "$WORK/over/source.npy"
if "$ARTO" -q -f -a zyx "$WORK/over/source.npy" > /dev/null 2>&1; then
    failed=1
    echo "  FAIL  over: a compress of a source cut short passed"
elif [ -e "$WORK/over/$crystal" ] && cmp -s "$WORK/old.kcr" "$WORK/over/$crystal"; then
    echo "  pass  over: a compress under -f that fails leaves the crystal that was at the path"
else
    failed=1
    echo "  FAIL  over: a compress under -f that failed took away the crystal that was at the path"
    ls -la "$WORK/over"
fi
exit "$failed"

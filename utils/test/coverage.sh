#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds arto and each check that links a source of includes, with the counters of GCC. It runs them, and writes their
# coverage to build/sonarqube/coverage.xml in the format of SonarQube. It exits with 1 where a check fails.
#
#     utils/test/coverage.sh <python>
#
# The python holds gcovr, numpy, tifffile, imagecodecs, zarr-python 2, h5py, astropy and pyarrow. Linux on x86-64 alone
# runs it, and cc is GCC. coverage_cc.sh compiles each source, and only the sources of includes have counters.
#
# Four programs link the sources of arto. The first is arto itself. In the second, arto_fault, each call of includes can
# fail (entry_fault.c). The third, arto_batch, also has a device that the host plays (entry_host_device.c). The last,
# entry_calls_check, makes the calls that arto does not make.
set -u

if [ "$#" -ne 1 ]; then
    echo "usage: coverage.sh <python>"
    exit 2
fi
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
# a check runs in a folder of its own, and so the python keeps the folder that it has here
case "$1" in
*/*) PYTHON="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")" ;;
*) PYTHON="$1" ;;
esac
CHECKS="$TOP/utils/test/includes/compute"
ENTRY="$CHECKS/entry"
LOGS="$TOP/build/coverage_logs"
SWEEP="$TOP/build/entry_sweep"
COVERAGE_CC="$(type -P cc)" || exit 1
export COVERAGE_CC
export COVERAGE_OBJECTS="$TOP/build/coverage_objects"
# harness_unity.py merges the streams of this folder
export ORIOR_COVERAGE=1
export ORIOR_GCOV_STREAMS="$TOP/build/coverage_streams"
rm -rf "$ORIOR_GCOV_STREAMS" "$COVERAGE_OBJECTS" "$LOGS" "$SWEEP"
mkdir -p "$ORIOR_GCOV_STREAMS" "$COVERAGE_OBJECTS" "$LOGS" "$SWEEP" "$TOP/build/coverage_bin"
ln -sf "$TOP/utils/test/coverage_cc.sh" "$TOP/build/coverage_bin/cc"
export PATH="$TOP/build/coverage_bin:$PATH"
# the counts of an earlier run do not add to the counts of this run
find "$TOP/build" -name '*.gcda' -delete

names=()
jobs=()
started()
{
    names+=("$1")
    shift
    "$@" > "$LOGS/${names[-1]}.log" 2>&1 &
    jobs+=("$!")
}
failed=0
ended()
{
    local at
    for at in "${!jobs[@]}"; do
        if wait "${jobs[$at]}"; then
            echo "  pass  ${names[$at]}"
        else
            failed=1
            echo "  FAIL  ${names[$at]}"
            tail -n 60 "$LOGS/${names[$at]}.log"
        fi
    done
    names=()
    jobs=()
}

# each build runs a compile on every processor, and so the builds go one after another
started build_arto bash "$TOP/ui/arto/build_arto.sh"
ended
export COVERAGE_FAULTS="$TOP/build/entry_fault"
"$PYTHON" -I "$ENTRY/entry_fault_calls.py" "$COVERAGE_FAULTS" || exit 1
FAULTS="$ENTRY/entry_fault.c $COVERAGE_FAULTS/calls.S"
MAIN="$TOP/ui/arto/arto.c $TOP/ui/arto/arto_sieve.c"
started build_arto_fault env ARTO_NAME=arto_fault ARTO_PROGRAM="$MAIN $FAULTS" bash "$TOP/ui/arto/build_arto.sh"
ended
started build_arto_batch env ARTO_NAME=arto_batch ARTO_PROGRAM="$MAIN $FAULTS" \
    ARTO_DEVICE="$ENTRY/entry_host_device.c" bash "$TOP/ui/arto/build_arto.sh"
ended
started build_entry_calls_check env ARTO_NAME=entry_calls_check ARTO_PROGRAM="$ENTRY/entry_calls_check.c $FAULTS" \
    bash "$TOP/ui/arto/build_arto.sh"
ended
unset COVERAGE_FAULTS
[ "$failed" -eq 0 ] || exit 1

started period_host_test bash "$CHECKS/period/period_host_test.sh"
started noise_catalog_test bash "$CHECKS/instrument/noise_catalog/noise_catalog_test.sh"
started noise_periodic_test bash "$CHECKS/instrument/noise_catalog/noise_periodic_test.sh"
started entry_names_check bash "$ENTRY/entry_names_check.sh"
started rank_form_check bash "$ENTRY/rank_form_check.sh"
started entry_budget_check bash "$ENTRY/entry_budget_check.sh"
ended
ARTO="$TOP/build/arto/arto"
started entry_splice_check bash "$ENTRY/entry_splice_check.sh" "$ARTO" "$PYTHON"
started entry_tiff_check bash "$ENTRY/entry_tiff_check.sh" "$ARTO" "$PYTHON"
started entry_zarr_check bash "$ENTRY/entry_zarr_check.sh" "$ARTO" "$PYTHON"
started entry_change_check bash "$ENTRY/entry_change_check.sh" "$ARTO" "$PYTHON"
started entry_member_check "$PYTHON" -I "$ENTRY/entry_member_check.py" "$ARTO"
started entry_sweep_files "$PYTHON" -I "$ENTRY/entry_sweep_files.py" "$SWEEP/files"
ended
started entry_sweep_check "$PYTHON" -I "$ENTRY/entry_sweep_check.py" "$ARTO" "$TOP/build/arto_fault_host/arto_fault" \
    "$TOP/build/arto_batch_host/arto_batch" "$TOP/build/entry_calls_check_host/entry_calls_check" "$SWEEP/files" "$SWEEP/out"
ended

cd "$TOP" || exit 1
"$PYTHON" -c "import sys; sys.path.insert(0, '.'); from utils.test import harness_unity as unity; sys.exit(unity.gcc_streams_merged('.') or unity.coverage_report('.'))" ||
    failed=1
exit "$failed"

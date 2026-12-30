#!/usr/bin/env bash
# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds arto and each check that links a source of includes, with the counters of GCC. It runs them, and writes their
# coverage to build/sonarqube/coverage.xml in the format of SonarQube. It exits with 1 where a check fails.
#
#     utils/test/coverage.sh <python>
#
# The python holds gcovr, numpy, tifffile, imagecodecs and zarr-python 2. Linux alone runs it, and cc is GCC.
set -u

if [ "$#" -ne 1 ]; then
    echo "usage: coverage.sh <python>"
    exit 2
fi
PYTHON="$1"
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CHECKS="$TOP/utils/test/includes/compute"
LOGS="$TOP/build/coverage_logs"
# harness_unity.py merges the streams of this folder
export ORIOR_COVERAGE=1
export ORIOR_GCOV_STREAMS="$TOP/build/coverage_streams"
rm -rf "$ORIOR_GCOV_STREAMS" "$LOGS"
mkdir -p "$ORIOR_GCOV_STREAMS" "$LOGS"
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
            tail -n 40 "$LOGS/${names[$at]}.log"
        fi
    done
    names=()
    jobs=()
}

started build_arto bash "$TOP/ui/arto/build_arto.sh"
started period_host_test bash "$CHECKS/period/period_host_test.sh"
started noise_catalog_test bash "$CHECKS/instrument/noise_catalog/noise_catalog_test.sh"
started noise_periodic_test bash "$CHECKS/instrument/noise_catalog/noise_periodic_test.sh"
started entry_names_check bash "$CHECKS/entry/entry_names_check.sh"
started rank_form_check bash "$CHECKS/entry/rank_form_check.sh"
ended
ARTO="$TOP/build/arto/arto"
[ -x "$ARTO" ] || exit 1
started entry_splice_check bash "$CHECKS/entry/entry_splice_check.sh" "$ARTO" "$PYTHON"
started entry_tiff_check bash "$CHECKS/entry/entry_tiff_check.sh" "$ARTO" "$PYTHON"
started entry_zarr_check bash "$CHECKS/entry/entry_zarr_check.sh" "$ARTO" "$PYTHON"
ended

cd "$TOP" || exit 1
"$PYTHON" -c "import sys; sys.path.insert(0, '.'); from utils.test import harness_unity as unity; sys.exit(unity.gcc_streams_merged('.') or unity.coverage_report('.'))" ||
    failed=1
exit "$failed"

// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_budget_check.c: the part of a named budget that crystals take on the device (entry_device_budget). The part
// and the staging region make the budget, and the part is at least half of it. Any other budget goes to the host.
//
//     utils/test/includes/compute/entry/entry_budget_check.sh
#include "compute/entry/entry_crystal.h"
#include "platform/platform.h"

// a staging region of 1 MB and a page, and the budgets on each side of twice its bytes
#define CHECK_STAGE 1052672ULL
#define CHECK_BUDGETS (4ULL * CHECK_STAGE)
#define CHECK_STEP 61ULL

static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    int whole = 1;
    int half = 1;
    int host = 1;
    for (unsigned long long memory = 1ULL; memory < CHECK_BUDGETS; memory += CHECK_STEP)
    {
        const unsigned long long part = entry_device_budget(memory, CHECK_STAGE);
        whole = whole && ((part == 0ULL) || ((part + CHECK_STAGE) == memory));
        half = half && ((part == 0ULL) || (part >= (memory - part)));
        host = host && ((part != 0ULL) || (memory < (2ULL * CHECK_STAGE)));
    }
    check_line("the part and the staging region make the budget", whole);
    check_line("the part is at least half of the budget", half);
    check_line("a budget of twice the region or more goes to the device", host);
    check_line("a budget less than the region goes to the host", entry_device_budget(400000ULL, CHECK_STAGE) == 0ULL);
    check_line("a budget of the region alone goes to the host", entry_device_budget(CHECK_STAGE, CHECK_STAGE) == 0ULL);
    check_line("a budget of twice the region goes to the device",
               entry_device_budget(2ULL * CHECK_STAGE, CHECK_STAGE) == CHECK_STAGE);
    check_line("the largest budget does not wrap", entry_device_budget(~0ULL, CHECK_STAGE) == (~0ULL - CHECK_STAGE));

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  entry_budget_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}

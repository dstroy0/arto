// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_fault.c: the decision of which call fails. Each place in the code of includes that calls a function of
// entry_fault_calls.tsv, or that checks a condition, is a site. A site is the count of bytes from the start of the
// program to the return of its call. It is thus the same in each run of one program.
//
// With ENTRY_FAULT_LIST=1 the run writes "site <site> <name>" to its error stream as it first reaches each site, and
// no call fails. ENTRY_FAULT_SITE names the site that fails. Its first call alone fails, or the call that
// ENTRY_FAULT_CALL counts. The run writes "fault <site> <name>" as the call fails
#include "entry_fault.h"
#include "platform/platform.h"

// the sites that a run can list. A run past the bound writes a site more than once, which harms no reader
#define ENTRY_FAULT_SITES 8192u
#define ENTRY_FAULT_DIGITS 24u

typedef struct
{
    int lock;
    int read;
    int listed;
    unsigned long long wanted_site;
    unsigned long long wanted_call;
    unsigned long long calls;
    unsigned int count;
    unsigned long long sites[ENTRY_FAULT_SITES];
} EntryFaultState;

static EntryFaultState s_fault;

static unsigned long long entry_fault_setting(const char *name, unsigned long long absent)
{
    char text[ENTRY_FAULT_DIGITS];
    const unsigned long long length = platform_environment(name, text, sizeof(text));
    unsigned long long value = 0ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        value = (value * 10ULL) + (unsigned long long)(text[at] - '0');
    }
    return (length != 0ULL) ? value : absent;
}

static void entry_fault_said(const char *word, unsigned long long site, const char *name)
{
    char line[128];
    unsigned int at = 0u;
    for (const char *from = word; *from != '\0'; from += 1)
    {
        line[at] = *from;
        at += 1u;
    }
    unsigned long long scale = 1ULL;
    while ((site / scale) >= 10ULL)
    {
        scale *= 10ULL;
    }
    for (; scale != 0ULL; scale /= 10ULL)
    {
        line[at] = (char)('0' + ((site / scale) % 10ULL));
        at += 1u;
    }
    line[at] = ' ';
    at += 1u;
    for (const char *from = name; (*from != '\0') && (at < (sizeof(line) - 1u)); from += 1)
    {
        line[at] = *from;
        at += 1u;
    }
    line[at] = '\n';
    platform_terminal_write(1, line, at + 1u);
}

// 1 where the run has not listed `site` before
static int entry_fault_first(unsigned long long site)
{
    for (unsigned int at = 0u; at < s_fault.count; at += 1u)
    {
        if (s_fault.sites[at] == site)
        {
            return 0;
        }
    }
    if (s_fault.count < ENTRY_FAULT_SITES)
    {
        s_fault.sites[s_fault.count] = site;
        s_fault.count += 1u;
    }
    return 1;
}

int entry_fault_due(const void *from, const char *name)
{
    const unsigned long long site = (unsigned long long)((const char *)from - &__ehdr_start);
    while (__atomic_exchange_n(&s_fault.lock, 1, __ATOMIC_ACQUIRE) != 0)
    {
        __builtin_ia32_pause();
    }
    if (s_fault.read == 0)
    {
        s_fault.listed = entry_fault_setting("ENTRY_FAULT_LIST", 0ULL) != 0ULL;
        s_fault.wanted_site = entry_fault_setting("ENTRY_FAULT_SITE", 0ULL);
        s_fault.wanted_call = entry_fault_setting("ENTRY_FAULT_CALL", 1ULL);
        s_fault.read = 1;
    }
    const int first = (s_fault.listed != 0) && (entry_fault_first(site) != 0);
    s_fault.calls += (site == s_fault.wanted_site) ? 1ULL : 0ULL;
    const int due = (site == s_fault.wanted_site) && (s_fault.calls == s_fault.wanted_call);
    __atomic_store_n(&s_fault.lock, 0, __ATOMIC_RELEASE);
    if ((first != 0) || (due != 0))
    {
        entry_fault_said((due != 0) ? "fault " : "site ", site, name);
    }
    return due;
}

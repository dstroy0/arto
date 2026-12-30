// arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_fault.h: the checks of the sources under includes, each one a site that a run can refuse. The build of the
// faults includes this file ahead of each of those sources (coverage_cc.sh). The refusal of a site sets the error as
// a check that fails does. The other calls of the sources come here through entry_fault_calls.tsv
#ifndef ENTRY_FAULT_H
#define ENTRY_FAULT_H

#include "base/error_frame/error_frame.h"

// 1 where the call from `site` to `name` must fail. The program that has no fault to give answers 0
int entry_fault_due(const void *site, const char *name);

static __attribute__((noinline, unused)) int entry_fault_error_check(int condition, EngineErrorType type,
                                                                     EngineModule module, unsigned int line,
                                                                     const void *evacaddr, EngineError *error)
{
    const int held = (condition != 0) && (entry_fault_due(__builtin_return_address(0), "engine_error_check") == 0);
    return engine_error_check(held, type, module, line, evacaddr, error);
}

static __attribute__((noinline, unused)) int entry_fault_status_check(int status, EngineModule module,
                                                                      unsigned int line, const void *evacaddr,
                                                                      EngineError *error)
{
    const int due = (status == 0) && (entry_fault_due(__builtin_return_address(0), "engine_status_check") != 0);
    return engine_status_check(due ? 1 : status, module, line, evacaddr, error);
}

static __attribute__((noinline, unused)) int entry_fault_io_check(int condition, EngineModule module, unsigned int line,
                                                                  const void *evacaddr, EngineError *error)
{
    const int held = (condition != 0) && (entry_fault_due(__builtin_return_address(0), "engine_io_check") == 0);
    return engine_io_check(held, module, line, evacaddr, error);
}

#define engine_error_check entry_fault_error_check
#define engine_status_check entry_fault_status_check
#define engine_io_check entry_fault_io_check

#endif

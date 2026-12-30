# arto - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# entry_fault_calls.py: the calls of entry_fault_calls.tsv, each as a function that can refuse the call.
#
#     python3 -I entry_fault_calls.py <folder>
#
# Each row of the table names a function and the answer that it gives where it fails. The script writes calls.S and
# names.txt into the folder. calls.S holds one function a row. It asks entry_fault_due, and then goes to the function
# itself or gives the answer of the row. A row with the word late names a function that fills its output on a failure too.
# Its call goes to the function first, and the answer then changes. names.txt gives objcopy the new name of each call.
# Only x86-64 runs calls.S.
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SAVED = ("%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9", "%rax")

folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)
with open(os.path.join(HERE, "entry_fault_calls.tsv"), encoding="ascii") as table:
    rows = [line.split() for line in table if line.strip()]
with open(os.path.join(folder, "calls.S"), "w", encoding="ascii", newline="\n") as out:
    out.write('.section .note.GNU-stack,"",@progbits\n')
    for name, answer, *late in rows:
        # each function has a section of its own, and the link drops the calls that no source of the program makes
        out.write('.section .text.fault_%s,"ax",@progbits\n' % name)
        out.write(".globl fault_%s\n.type fault_%s,@function\nfault_%s:\n" % (name, name, name))
        if late:
            out.write("    sub $8, %%rsp\n    call %s@PLT\n    add $8, %%rsp\n" % name)
            out.write("    mov (%%rsp), %%rdi\n    push %%rax\n    lea 2f(%%rip), %%rsi\n" % ())
            out.write("    call entry_fault_due@PLT\n    test %%eax, %%eax\n    pop %%rax\n    jnz 1f\n    ret\n" % ())
            out.write('1:  mov $%s, %%rax\n    ret\n2:  .asciz "%s"\n' % (answer, name))
            continue
        # seven words saved leave the stack at 16 bytes for the call, and the return address lies above them
        out.write("".join("    push %s\n" % word for word in SAVED))
        out.write("    mov 56(%%rsp), %%rdi\n    lea 2f(%%rip), %%rsi\n    call entry_fault_due@PLT\n    test %%eax, %%eax\n" % ())
        out.write("".join("    pop %s\n" % word for word in reversed(SAVED)))
        out.write('    jnz 1f\n    jmp %s@PLT\n1:  mov $%s, %%rax\n    ret\n2:  .asciz "%s"\n' % (name, answer, name))
with open(os.path.join(folder, "names.txt"), "w", encoding="ascii", newline="\n") as out:
    out.write("".join("%s fault_%s\n" % (row[0], row[0]) for row in rows))
print("  %d calls that can fail" % len(rows))

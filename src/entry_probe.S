/* SPDX-License-Identifier: GPL-3.0-or-later
 * Enter the kernel-API-only diagnostic before musl's environment/auxv startup.
 * No constructors, allocation, stdio or thread-local libc functions may be used
 * by main_smoke.cpp on this path. Preserve normal crt startup for the main app.
 */
.text
.globl overdrive_entry_probe
.type overdrive_entry_probe, @function
overdrive_entry_probe:
    xor %rbp, %rbp
    andq $-16, %rsp
    call main
    movl %eax, %edi
    call _exit
1:  jmp 1b
.size overdrive_entry_probe, .-overdrive_entry_probe
.section .note.GNU-stack,"",@progbits

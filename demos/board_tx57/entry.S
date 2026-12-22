/* QEMU virt startup for ThreadX 5.7 (adapted from TX 5.7 entry.S with norelax gp init) */
#include "encoding.h"

    .section .text.entry, "ax"
    .align 4
    .globl __start
    .extern _tx_exception_handler
    .extern main
    .extern __global_pointer$
    .extern _stack_top
    .extern _bss_start
    .extern _bss_end

__start:
    /* Only hart 0 boots; park secondary harts if any */
    csrr    t0, mhartid
    bnez    t0, _park_hart

    la      t0, _tx_exception_handler
    csrw    mtvec, t0
    csrwi   mstatus, 0
    csrwi   mie, 0

.option push
.option norelax
    la      gp, __global_pointer$
.option pop

    la      sp, _stack_top

    la      t0, _bss_start
    la      t1, _bss_end
_zero_bss:
    bgeu    t0, t1, _zero_bss_done
    sb      zero, 0(t0)
    addi    t0, t0, 1
    j       _zero_bss
_zero_bss_done:

    li      a0, 0
    li      a1, 0
    call    main

_park_hart:
    wfi
    j       _park_hart

    .syntax unified
    .arm

    .section .text.crash, "ax", %progbits

    .balign 4
    .global crash_vec_template
crash_vec_template:
    ldr     pc, [pc, #0x18]
    ldr     pc, [pc, #0x18]
    ldr     pc, [pc, #0x18]
    ldr     pc, [pc, #0x18]
    ldr     pc, [pc, #0x18]
    ldr     pc, [pc, #0x18]
    ldr     pc, [pc, #0x18]
    ldr     pc, [pc, #0x18]
    .word   crash_reset_entry
    .word   crash_undef_entry
    .word   crash_swi_entry
    .word   crash_pabt_entry
    .word   crash_dabt_entry
    .word   crash_reset_entry
    .word   crash_irq_entry
    .word   crash_fiq_entry
    .global crash_vec_template_end
crash_vec_template_end:

#define K_UNDEF 1
#define K_PABT  2
#define K_DABT  3
#define K_IRQ   4
#define K_RESET 5
#define K_SWI   7

.macro EXC name, kind, adj
    .global \name
\name:
    sub     lr, lr, #\adj
    stmdb   sp!, {r0-r12, lr}
    mov     r0, sp
    mov     r1, #\kind
    mrs     r2, spsr
    bl      crash_enter
9:  b       9b
.endm

    EXC crash_undef_entry, K_UNDEF, 4
    EXC crash_pabt_entry,  K_PABT,  4
    EXC crash_dabt_entry,  K_DABT,  8
    EXC crash_irq_entry,   K_IRQ,   4
    EXC crash_swi_entry,   K_SWI,   4
    EXC crash_reset_entry, K_RESET, 0

    .global crash_fiq_entry
crash_fiq_entry:
    sub     lr, lr, #4
    stmdb   sp!, {r0-r3, r12, lr}
    bl      crash_fiq_tick
    cmp     r0, #0
    ldmeq   sp!, {r0-r3, r12, pc}^
    ldmia   sp!, {r0-r3, r12, lr}
    stmdb   sp!, {r0-r12, lr}
    mov     r0, sp
    mov     r1, #6
    mrs     r2, spsr
    bl      crash_enter
9:  b       9b

    .global crash_set_stacks
crash_set_stacks:
    mrs     r3, cpsr
    orr     r2, r3, #0xC0
    bic     r2, r2, #0x1F
    orr     r1, r2, #0x17
    msr     cpsr_c, r1
    mov     sp, r0
    sub     r0, r0, #0x4000
    orr     r1, r2, #0x1B
    msr     cpsr_c, r1
    mov     sp, r0
    sub     r0, r0, #0x4000
    orr     r1, r2, #0x12
    msr     cpsr_c, r1
    mov     sp, r0
    sub     r0, r0, #0x4000
    orr     r1, r2, #0x11
    msr     cpsr_c, r1
    mov     sp, r0
    msr     cpsr_c, r3
    bx      lr

    .global crash_banked
crash_banked:
    cmp     r0, #0x10
    moveq   r0, #0x1F
    mrs     r2, cpsr
    orr     r3, r0, #0xC0
    msr     cpsr_c, r3
    str     sp, [r1]
    str     lr, [r1, #4]
    msr     cpsr_c, r2
    bx      lr

    .global crash_cp15_far
crash_cp15_far:
    mrc     p15, 0, r0, c6, c0, 0
    bx      lr
    .global crash_cp15_fsr
crash_cp15_fsr:
    mrc     p15, 0, r0, c5, c0, 0
    bx      lr

    .global crash_cache_sync
crash_cache_sync:
1:  mrc     p15, 0, APSR_nzcv, c7, c10, 3
    bne     1b
    mov     r0, #0
    mcr     p15, 0, r0, c7, c10, 4
    mcr     p15, 0, r0, c7, c5, 0
    nop
    nop
    nop
    nop
    bx      lr

    .balign 32
    .global crash_reloc_start
crash_reloc_start:
    msr     cpsr_c, #0xD3
1:  ldmia   r0!, {r4-r11}
    stmia   r1!, {r4-r11}
    subs    r2, r2, #32
    bhi     1b
2:  mrc     p15, 0, APSR_nzcv, c7, c10, 3
    bne     2b
    mov     r4, #0
    mcr     p15, 0, r4, c7, c10, 4
    mcr     p15, 0, r4, c7, c5, 0
    nop
    nop
    nop
    nop
    bx      r3
    .global crash_reloc_end
crash_reloc_end:

    .syntax unified
    .arm

    .section .text.start, "ax", %progbits
    .global _start
    .type _start, %function
_start:
    ldr     r0, =saved_lr
    str     lr, [r0]
    ldr     r0, =saved_sp
    str     sp, [r0]

    ldr     sp, =_stack_top

    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
1:
    cmp     r0, r1
    strlo   r2, [r0], #4
    blo     1b

    bl      main

    b       payload_bail
    .size _start, . - _start

    .text
    .global payload_bail
    .type payload_bail, %function
payload_bail:
    cpsid   if

    ldr     r0, =saved_sp
    ldr     sp, [r0]
    ldr     r0, =saved_lr
    ldr     lr, [r0]

    mov     r0, #0
    bx      lr
    .size payload_bail, . - payload_bail

    .bss
    .align 2
saved_lr:
    .space 4
saved_sp:
    .space 4

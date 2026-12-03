OUTPUT_FORMAT(elf32-littlearm)
ENTRY(_start)

MEMORY
{
    IMAGE (rwx) : ORIGIN = 0x08000000, LENGTH = 0x800000
    FTLRAM (rw) : ORIGIN = 0x09F00000, LENGTH = 0xFC000
}

SECTIONS
{
    . = 0x08000000;
    .text : {
        KEEP(*(.text.start))
        *(.text*)
    } > IMAGE
    .rodata : ALIGN(4) {
        *(.rodata*)
        . = ALIGN(4);
    } > IMAGE
    .data : ALIGN(4) {
        *(.data*)
        . = ALIGN(4);
    } > IMAGE
    .bss : ALIGN(4) {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > IMAGE

    .ftlbss (NOLOAD) : ALIGN(64) {
        __ftlbss_start = .;
        *(.ftlbss*)
        . = ALIGN(64);
        __ftlbss_end = .;
    } > FTLRAM

    _stack_top = 0x09F00000;
    ASSERT(__bss_end <= 0x08800000, "image overlaps the heap at 0x08800000")

    /DISCARD/ : {
        *(.ARM.exidx*)
        *(.ARM.extab*)
        *(.comment)
        *(.note*)
        *(.ARM.attributes)
        *(.llvm_addrsig*)
        *(.eh_frame*)
    }
}

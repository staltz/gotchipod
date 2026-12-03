OUTPUT_FORMAT(elf32-littlearm)
ENTRY(_start)

MEMORY
{
    SDRAM (rwx) : ORIGIN = 0x08000000, LENGTH = 0x100000
}

SECTIONS
{
    . = 0x08000000;

    .text : {
        KEEP(*(.text.start))
        *(.text*)
    } > SDRAM

    .rodata : ALIGN(4) {
        *(.rodata*)
        . = ALIGN(4);
    } > SDRAM

    .data : ALIGN(4) {
        *(.data*)
        . = ALIGN(4);
    } > SDRAM

    .bss : ALIGN(4) {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > SDRAM

    _stack_top = 0x080FFFF8;

    ASSERT(_stack_top <= 0x08100000, "stack top left 1 MB SDRAM window")
    ASSERT(SIZEOF(.text) + SIZEOF(.rodata) + SIZEOF(.data) + SIZEOF(.bss) < 0xF0000,
           "payload leaves under 64 KB of stack")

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

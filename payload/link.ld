OUTPUT_FORMAT(elf32-littlearm)
ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = 0x22000000, LENGTH = 0x20000
}

SECTIONS
{
    . = 0x22000000;

    .text : {
        KEEP(*(.text.start))
        *(.text*)
    } > RAM

    .rodata : ALIGN(4) {
        *(.rodata*)
        . = ALIGN(4);
    } > RAM

    .data : ALIGN(4) {
        *(.data*)
        . = ALIGN(4);
    } > RAM

    .bss : ALIGN(4) {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM

    _stack_top = 0x2201FFF8;

    ASSERT(_stack_top <= 0x22020000, "stack top left the DFU image buffer")
    ASSERT(SIZEOF(.text) + SIZEOF(.rodata) + SIZEOF(.data) + SIZEOF(.bss) < 0x1E000,
           "payload would leave under 8 KB of stack; shrink it or move _stack_top")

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

ENTRY(_start)
SECTIONS
{
    . = 0x40200000;
    .vectors . : { *(.vectors) }
    .text . : { *(.text) *(.text.*)}
    .rodata : {
        *(.rodata)
        *(.rodata.*)
    }
    .data : {
        *(.data)
        *(.data.*)
    }
    .bss : {
        __bss_start = .;
        *(.bss)
        *(.bss.*)
        *(COMMON)
        __bss_end = .;
    }
    . = ALIGN(8);
    . = . + 0x10000;        /* 64 KiB IRQ-mode stack */
    irq_stack_top = .;
    . = ALIGN(8);
    . = . + 0xF4240;        /* ~1 MiB SVC-mode (main) stack */
    stack_top = .;
}

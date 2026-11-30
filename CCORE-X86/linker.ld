ENTRY(_start)
SECTIONS
{
    . = 0x10000;
    .text   : { *(.text.entry) *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    /* registries filled by the linker: every driver source adds a Driver, every third-party source adds a TpApp */
    .drivers : { . = ALIGN(4); __drivers_start = .; KEEP(*(.drivers)) __drivers_end = .; }
    .tpapps  : { . = ALIGN(4); __tp_start = .; KEEP(*(.tpapps)) __tp_end = .; }
    .data   : { *(.data .data.*) }
    . = ALIGN(4);
    __bss_start = .;
    .bss    : { *(.bss .bss.*) *(COMMON) }
    . = ALIGN(4);
    __bss_end = .;
    /DISCARD/ : { *(.eh_frame) *(.comment) *(.note*) }
}

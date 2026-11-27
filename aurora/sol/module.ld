OUTPUT_FORMAT(elf32-i386)
ENTRY(sol_entry)
SECTIONS {
    .text 0 : { KEEP(*(.text.sol.entry)) *(.text .text.*) }
    .unsupported : { *(.rodata* .data* .bss* .got* .plt* COMMON) }
    /DISCARD/ : { *(.comment .note* .eh_frame*) }
    ASSERT(sol_entry == 0, "Sol module entry must be at byte zero")
    ASSERT(SIZEOF(.text) > 0 && SIZEOF(.text) <= 4096, "Sol module must fit in one page")
    ASSERT(SIZEOF(.unsupported) == 0, "Sol module must be code only")
}

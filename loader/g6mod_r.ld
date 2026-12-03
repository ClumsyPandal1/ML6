/* Relocatable linker script for ML6 (.g6mod) plugins.
 * Merges per-function/data sections cleanly into canonical ET_REL sections so
 * ML6 Core places .text in XOM DMAP cave and .rodata/.data/.bss in RW BSS.
 */
SECTIONS
{
    .text        : { *(.text.g6mod_entry) *(.text .text.*) }
    .rodata      : { *(.rodata .rodata.*) }
    .data.rel.ro : { *(.data.rel.ro .data.rel.ro.*) }
    .data        : { *(.data .data.*) }
    .bss         : { *(.bss .bss.*) *(COMMON) }
    /DISCARD/    : {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
        *(.llvm_addrsig*)
        *(.llvm_jump_table_sizes*)
    }
}

/* Linker script for ML6 Hub freestanding XOM runtime (Hub v7) (0x04790000..0x04794000). */
SECTIONS
{
    . = 0x0;
    .text : {
        KEEP(*(.text.entry))
        ASSERT(. <= 0xA0, "pad entry overflow")

        . = 0xA0;
        KEEP(*(.text.str_get))
        ASSERT(. <= 0xC0, "str_get overflow")

        . = 0xC0;
        KEEP(*(.text.script_entry))
        ASSERT(. <= 0x100, "script entry overflow")

        . = 0x100;
        KEEP(*(.text.text_find))
        ASSERT(. <= 0x180, "text_find entry overflow")

        . = 0x180;
        KEEP(*(.text.settings_pop))
        ASSERT(. <= 0x1C0, "settings_pop entry overflow")

        . = 0x1C0;
        KEEP(*(.text.row_vt80))
        ASSERT(. <= 0x200, "row_vt80 entry overflow")

        . = 0x200;
        KEEP(*(.text.if40_vt10))
        ASSERT(. <= 0x240, "if40_vt10 entry overflow")

        . = 0x240;
        KEEP(*(.text.settings_tab))
        ASSERT(. <= 0x280, "settings_tab entry overflow")

        . = 0x280;
        KEEP(*(.text.slider_vt80))
        ASSERT(. <= 0x2C0, "slider_vt80 entry overflow")

        . = 0x2C0;
        KEEP(*(.text.if60_vt10))
        ASSERT(. <= 0x300, "if60_vt10 entry overflow")

        . = 0x300;
        *(.text .text.*)
    }

    .forbidden : {
        *(.rodata .rodata.* .srodata .srodata.*)
        *(.data .data.* .sdata .sdata.*)
        *(.bss .bss.* .sbss .sbss.*)
        *(.got .got.* .igot .igot.*)
        *(.tdata .tdata.* .tbss .tbss.*)
        *(COMMON)
    }

    /DISCARD/ : {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}

/* Entry offsets hardcoded in include/gta6/memory_map.h */
ASSERT(g6_hub_pad_entry == 0x0, "pad entry moved")
ASSERT(g6_hub_str_get == 0xA0, "str_get moved")
ASSERT(g6_hub_script_entry == 0xC0, "script entry moved")
ASSERT(g6_hub_text_find_entry == 0x100, "text_find entry moved")
ASSERT(g6_hub_settings_pop_entry == 0x180, "settings_pop entry moved")
ASSERT(g6_hub_row_vt80 == 0x1C0, "row_vt80 moved")
ASSERT(g6_hub_if40_vt10 == 0x200, "if40_vt10 moved")
ASSERT(g6_hub_settings_tab_entry == 0x240, "settings_tab entry moved")
ASSERT(g6_hub_slider_vt80 == 0x280, "slider_vt80 moved")
ASSERT(g6_hub_if60_vt10 == 0x2C0, "if60_vt10 moved")

ASSERT(SIZEOF(.text) <= 0x4000, "Hub exceeds 16 KiB XOM cave")
ASSERT(SIZEOF(.forbidden) == 0, "Hub contains non-text data (strict XOM violation)")

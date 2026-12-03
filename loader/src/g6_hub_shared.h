/* SPDX-License-Identifier: MIT
 * Internal shared Hub v7 state between gta6_modloader.elf (host) and g6_hub_rt.c (in-game XOM hub).
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>
#include <gta6/memory_map.h>
#include <gta6/settings_bridge.h>

#define G6_HUB_MAGIC            0x47364842u /* "G6HB" */
#define G6_HUB_VERSION          7u
#define G6_LOG_BUF_SIZE         2048u       /* 2 KiB circular live debug log ring buffer */

/* Per-slot lifecycle state machine (hot-reload and Settings toggles do not use SIGSTOP) */
#define G6_SLOT_EMPTY           0u
#define G6_SLOT_PENDING_INIT    1u
#define G6_SLOT_ACTIVE          2u
#define G6_SLOT_PENDING_UNLOAD  3u
#define G6_SLOT_UNLOADED        4u
#define G6_SLOT_FAILED          5u
#define G6_SLOT_DISABLED        6u
#define G6_SLOT_PENDING_DISABLE 7u
#define G6_SLOT_INITIALIZING    8u
#define G6_SLOT_STOPPING        9u

#define G6_INIT_NOT_RUN         (-2147483647 - 1)

/* Native Settings TextDb::Find reserved hash window (64 entries: 0x66473600..0x6647363F) */
#define G6_TEXT_HASH_BASE       0x66473600u
#define G6_TEXT_HASH_COUNT      64u
#define G6_TEXT_IDX_GROUP       0u   /* "MOD LOADER" */
#define G6_TEXT_IDX_TAB         1u   /* "MODS" (also == G6_SETTINGS_PAGE_MODS!) */
#define G6_TEXT_IDX_EMPTY_LBL   2u   /* "No mods loaded" */
#define G6_TEXT_IDX_EMPTY_DESC  3u   /* "Copy .g6mod or .g6patch files to /data/gta6_mods" */
#define G6_TEXT_IDX_ROW_LBL0    4u   /* 4..31  (28 row labels) */
#define G6_TEXT_IDX_ROW_DESC0   32u  /* 32..59 (28 row descriptions) */
#define G6_TEXT_IDX_CTRL_GROUP  60u  /* "MOD OPTIONS" (also == G6_SETTINGS_PAGE_OPTIONS; 61..63 public) */

#define G6_UI_MAX_ROWS          28u  /* 16 plugin slots + 12 G6SB controls */
#define G6_UI_ROW_SIZE          0x90u
#define G6_UI_KIND_INFO         0u
#define G6_UI_KIND_PLUGIN       1u
#define G6_UI_KIND_EXT          2u

/* Native Settings row constants (disassembly-verified for PPSA38500 v01.002.001) */
#define G6_UI_WIDGET_BOOL       0x21FD55A2u
#define G6_UI_WIDGET_F32        0x80F3187Au
#define G6_UI_WIDGET_S32        0xE87016BDu
#define G6_UI_FMT_F32           0x0D2A5170u
#define G6_UI_NOTIFY_HASH       0x18872D8Fu
#define G6_UI_ROW_CONST_48      0x471B54F1u
#define G6_UI_DEFAULT_PAGE      G6_SETTINGS_PAGE_MODS /* Dedicated MODS tab (0x66473601) */

typedef struct {
    volatile uint32_t state;
    int32_t           init_rc;
    uint32_t          code_rva;
    uint32_t          code_size;
    uint32_t          bss_rva;
    uint32_t          bss_size;
    uint32_t          fnv_hash;
    uint32_t          ticks_run;
    const g6mod_desc_t *desc;
    void             *ctx;
    char              slug[32];
} g6_slot_t;

typedef struct {
    void       *vtbl;
    const char *text;
} g6_str_inner_t;

typedef struct {
    uint64_t        pad[3];
    g6_str_inner_t *inner;
} g6_str_obj_t;

typedef struct {
    uint64_t pad0[3];
    uint32_t type_hash;
    uint32_t pad1;
    void    *parent;
} g6_ui_type_desc_t;

typedef struct {
    g6_ui_type_desc_t *type_desc;
    uint8_t            data[0x40];
} g6_ui_toast_obj_t;

/* Host-populated strings copied into Hub BSS (so Hub .text stays strict-XOM: 0 B .rodata) */
typedef struct {
    char title[16];          /* "MOD LOADER" */
    char tab_title[16];      /* "MODS" */
    char ctrl_title[28];     /* "MOD OPTIONS" */
    char soundset[24];       /* "FRONTEND_MENU_SOUNDS" */
    char empty_lbl[24];      /* "No mods loaded" */
    char empty_desc[80];     /* "Copy .g6mod or .g6patch files to /data/gta6_mods" */
    char no_opt_lbl[24];     /* "No active mod options" */
    char no_opt_desc[64];    /* "Enable a mod in MODS to see its sliders & toggles here" */
    char panic_msg[40];      /* "All mods turned OFF (Panic Reset)" */
    char st_active[12];      /* "Active" */
    char st_off[12];         /* "Disabled" */
    char st_pend[16];        /* "Updating..." */
    char by_pfx[8];          /* " by " */
    char sep_pfx[8];         /* " - " */
    char err_pfx[16];        /* "Init failed: " */
    char patch_pfx[12];      /* "[Patch] " */
} g6_hub_strings_t;

/* 8 KiB Hub state at G6_HUB_BSS_RVA (0x0E0AC000, inside 496 KiB static BSS arena) */
typedef struct {
    uint32_t          magic;                /* +0x00: G6_HUB_MAGIC */
    uint32_t          version;              /* +0x04: G6_HUB_VERSION (7) */
    volatile uint32_t enabled;              /* +0x08 */
    volatile uint32_t arena_ready;          /* +0x0C */

    volatile uint32_t pad_frames;           /* +0x10 */
    uint32_t          script_frames;        /* +0x14 */
    uint32_t          last_script_pad_f;    /* +0x18 */
    volatile uint32_t in_script_tick;       /* +0x1C */

    uint32_t          prev_buttons;         /* +0x20 */
    uint32_t          last_buttons;         /* +0x24 */
    uint32_t          pad_connected;        /* +0x28 */
    uint32_t          game_paused;          /* +0x2C */

    uint64_t          eboot_base;           /* +0x30 */
    uint64_t          last_local_ped;       /* +0x38 */

    /* UI focus arbitration @ fixed offset +0x40 (public via G6_HUB_UI_OWNER_OFF) */
    volatile uint32_t ui_owner_slot;        /* +0x40 */
    uint32_t          suppress_latch;       /* +0x44 */

    uint32_t          toast_channel;
    uint32_t          toast_handle;
    uint32_t          toast_dur_off;
    uint32_t          toast_auto_ticks;
    volatile uint32_t toast_req;
    uint32_t          toast_req_dur_bits;
    uint32_t          toast_posted_count;
    volatile uint32_t pad_inflight;

    gta6_api_t        api;

    void             *str_vtbl[9];
    g6_str_inner_t    title_inner;
    g6_str_obj_t      title_obj;
    g6_str_inner_t    body_inner;
    g6_str_obj_t      body_obj;
    g6_ui_type_desc_t toast_parent;
    g6_ui_type_desc_t toast_type;
    g6_ui_toast_obj_t toast_obj;

    char              active_title[64];
    char              active_body[512];
    char              host_title[48];
    char              host_body[256];

    uint32_t          panic_frames;
    uint32_t          panic_latched;
    volatile uint32_t in_pause_menu;
    uint32_t          reserved_pad0;
    g6_hub_strings_t  str;

    g6_slot_t         slots[G6_MAX_SLOTS];

    volatile uint32_t log_lock;
    volatile uint32_t log_write_pos;
    uint32_t          log_total_lines;
    uint32_t          log_wrapped;
    char              log_buf[G6_LOG_BUF_SIZE];
} g6_hub_state_t;

typedef struct {
    volatile uint32_t generation;
    volatile uint32_t desired_on;
    volatile uint32_t retiring;
    uint32_t          reserved;
    char              name[32];
    char              version[12];
    char              author[24];
    char              desc[108];
} g6_slot_meta_t; /* 192 bytes */

typedef struct {
    void       *vtbl;
    const char *text;
} g6_text_entry_t; /* 16 bytes */

/* 16 KiB Native Settings UI + Shared Settings Bridge block at G6_SETTINGS_UI_RVA (0x0E0A8000) */
typedef struct {
    /* +0x0000: Public Shared Settings Bridge ABI v2 ("G6SB", 0x7C0 bytes, 12 slots) */
    g6_settings_bridge_t bridge;

    /* Cloned toggle row vtables (copied from -0x10 to preserve C++ offset-to-top) */
    uint64_t          vt_primary[20];
    uint64_t          vt_sub08[10];
    uint64_t          vt_sub10[14];
    uint64_t          vt_sub40[6];

    /* Cloned s32 & f32 slider vtables (copied from -0x10; listener offset-to-top -0x60) */
    uint64_t          vt_s32[20];
    uint64_t          vt_s32_60[6];
    uint64_t          vt_f32[20];
    uint64_t          vt_f32_60[6];

    /* TextDb::Find fake entries (64 * 16 = 1024 bytes) */
    g6_text_entry_t   text_entries[G6_TEXT_HASH_COUNT];

    /* 28 static native row objects (16 plugins + 12 G6SB controls, 0x90 each, align 16) */
    uint8_t           rows[G6_UI_MAX_ROWS][G6_UI_ROW_SIZE] __attribute__((aligned(16)));

    uint8_t           row_kind[G6_UI_MAX_ROWS];
    uint8_t           row_target[G6_UI_MAX_ROWS];
    uint8_t           row_shadow[G6_UI_MAX_ROWS];
    uint8_t           row_pad[G6_UI_MAX_ROWS];
    uint32_t          row_gen[G6_UI_MAX_ROWS];

    char              row_label[G6_UI_MAX_ROWS][48];
    char              plugin_desc[G6_MAX_SLOTS][164];
    char              ext_desc[G6_MAX_EXT_TOGGLES][68];

    g6_slot_meta_t    slot_meta[G6_MAX_SLOTS];
    g6_hub_strings_t  str;
} g6_settings_ui_t;

_Static_assert(sizeof(gta6_api_t) == 136, "gta6_api_t changed: bump G6MOD_ABI_VERSION");
_Static_assert(sizeof(g6mod_desc_t) == 72, "g6mod_desc_t changed: update loader min-size check");
_Static_assert(__builtin_offsetof(g6_hub_state_t, ui_owner_slot) == G6_HUB_UI_OWNER_OFF,
               "ui_owner_slot offset drifted from G6_HUB_UI_OWNER_OFF");
_Static_assert(sizeof(g6_hub_state_t) <= G6_HUB_BSS_MAX,
               "g6_hub_state_t must fit inside 6 KiB boot-faulted BSS");
_Static_assert(__builtin_offsetof(g6_settings_ui_t, bridge) == 0u,
               "g6_settings_bridge_t must sit at G6_SETTINGS_UI_RVA + 0");
_Static_assert(G6_SETTINGS_PAGE_MODS == G6_TEXT_HASH_BASE + G6_TEXT_IDX_TAB,
               "MODS page hash must match TextDb::Find tab title slot");
_Static_assert(G6_SETTINGS_PAGE_OPTIONS == G6_TEXT_HASH_BASE + G6_TEXT_IDX_CTRL_GROUP,
               "MOD OPTIONS page hash must match TextDb::Find ctrl group slot");
_Static_assert(sizeof(g6_slot_meta_t) == 192u, "g6_slot_meta_t size mismatch");
_Static_assert(sizeof(g6_text_entry_t) == 16u, "g6_text_entry_t size mismatch");
_Static_assert(__builtin_offsetof(g6_settings_ui_t, text_entries) == 0xAF0u,
               "text_entries offset drifted from G6_TEXT_ENTRIES_OFF in <gta6/weapons.h>");
_Static_assert(sizeof(g6_settings_ui_t) <= G6_SETTINGS_UI_MAX,
               "g6_settings_ui_t must fit inside 16 KiB G6_SETTINGS_UI_RVA block");

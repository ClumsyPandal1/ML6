/* SPDX-License-Identifier: MIT
 * ML6 SDK — Shared Native Settings Bridge (G6SB ABI v2) for GTA VI PS5.
 *
 * Lives at a fixed offset inside GTA VI's writable memory:
 *   eboot_base + G6_SETTINGS_UI_RVA (0x0E0A8000, PPSA38500 v01.002.001)
 *
 * Purpose:
 *   Allows BOTH .g6mod plugins AND standalone external PS5 payloads (e.g. FPS
 *   unlockers, frame-generation payloads like LPZ-Framegen, or host-managed
 *   .g6patch files) to register native Rockstar Settings controls directly inside
 *   GTA VI's dedicated Pause -> Settings -> MODS tab:
 *     - G6_CTRL_BOOL   : Native ON/OFF switch
 *     - G6_CTRL_INT    : Native signed integer slider (min, max, step)
 *     - G6_CTRL_FLOAT  : Native float slider (min, max, step)
 *     - G6_CTRL_ACTION : One-click action trigger (self-resetting switch)
 *
 * Self-contained: requires only <stdint.h> and <gta6/memory_map.h>; no libc or
 * gta6_api_t dependency, safe in C11 and C++17 and usable over DMAP as plain POD.
 */
#pragma once
#include <stdint.h>
#include <gta6/memory_map.h>

#define G6_SETTINGS_BRIDGE_MAGIC    0x42533647u /* bytes "G6SB" */
#define G6_SETTINGS_BRIDGE_ABI      2u
#define G6_MAX_EXT_TOGGLES          12u         /* 0..7 in-process plugins (CAS), 8..11 external/daemon */
#define G6_EXT_PLUGIN_SLOTS         8u          /* exclusive range [0..7] for in-process .g6mod plugins */
#define G6_EXT_EXTERNAL_FIRST       8u          /* exclusive range [8..11] for daemon .g6patch & external payloads */

/* Dedicated MODS & MOD OPTIONS tab page hashes (resolve via TextDb::Find custom slots 1 & 60) */
#define G6_SETTINGS_PAGE_MODS          0x66473601u /* resolves to "MODS" */
#define G6_SETTINGS_MODS_DEEPLINK      0xBF340AABu /* JOAAT("mods") */
#define G6_SETTINGS_PAGE_OPTIONS       0x6647363Cu /* resolves to "MOD OPTIONS" */
#define G6_SETTINGS_OPTIONS_DEEPLINK   0xC7A82E1Du /* JOAAT("mod_options") */

/* Control widget types */
#define G6_CTRL_BOOL                0u /* ON/OFF switch */
#define G6_CTRL_INT                 1u /* int32 slider */
#define G6_CTRL_FLOAT               2u /* float32 slider (IEEE-754 bits) */
#define G6_CTRL_ACTION              3u /* one-shot action button (auto-resets to OFF) */

/* Per-entry lifecycle states */
#define G6_EXT_FREE                 0u
#define G6_EXT_CLAIMING             1u
#define G6_EXT_ACTIVE               2u

/* Applied feedback states (written by owner / daemon) */
#define G6_EXT_APPLIED_OFF          0u
#define G6_EXT_APPLIED_ON           1u
#define G6_EXT_APPLIED_PENDING      2u
#define G6_EXT_APPLIED_ERROR        3u

/* Entry flags */
#define G6_EXT_FLAG_READONLY        (1u << 0) /* grayed / non-interactive row in Settings */
#define G6_EXT_FLAG_G6PATCH         (1u << 1) /* managed by host .g6patch engine */
#define G6_EXT_FLAG_PLUGIN          (1u << 2) /* registered by a .g6mod plugin */
#define G6_EXT_FLAG_EXTERNAL        (1u << 3) /* registered by a standalone PS5 payload */

/* Helper to build a readable 4-character owner_tag (e.g. G6_TAG4('L','P','Z','F')) */
#define G6_TAG4(a, b, c, d) \
    (((uint32_t)(uint8_t)(a)) | ((uint32_t)(uint8_t)(b) << 8) | \
     ((uint32_t)(uint8_t)(c) << 16) | ((uint32_t)(uint8_t)(d) << 24))

typedef struct {
    volatile uint32_t state;        /* +0x00: G6_EXT_* */
    volatile uint32_t value;        /* +0x04: bool 0/1, i32, f32 bits, or action click count */
    volatile uint32_t applied;      /* +0x08: G6_EXT_APPLIED_* (optional owner status) */
    volatile uint32_t change_seq;   /* +0x0C: incremented by Hub every time user changes control */
    uint32_t          flags;        /* +0x10: G6_EXT_FLAG_* */
    uint32_t          owner_tag;    /* +0x14: caller-chosen 4CC tag */
    volatile uint32_t generation;   /* +0x18: bumped on claim/release to reject stale UI rows */
    uint32_t          kind;         /* +0x1C: G6_CTRL_* (BOOL / INT / FLOAT / ACTION) */
    uint32_t          min_bits;     /* +0x20: i32 or f32 bits (sliders) */
    uint32_t          max_bits;     /* +0x24: i32 or f32 bits (sliders) */
    uint32_t          step_bits;    /* +0x28: i32 or f32 bits (sliders) */
    uint32_t          init_off_bits;/* +0x2C: initial (value - min) precomputed by caller */
    uint32_t          range_bits;   /* +0x30: (max - min) precomputed by caller */
    uint32_t          last_off_bits;/* +0x34: telemetry: last row+0x78 observed by slider callback */
    char              name[40];     /* +0x38: NUL-terminated UTF-8 row label */
    char              desc[64];     /* +0x60: NUL-terminated UTF-8 row description */
} g6_ext_toggle_t;                  /* 0xA0 (160) bytes */

typedef struct {
    uint32_t          magic;          /* +0x00: G6_SETTINGS_BRIDGE_MAGIC ("G6SB") */
    uint32_t          abi_version;    /* +0x04: G6_SETTINGS_BRIDGE_ABI (2) */
    volatile uint32_t ready;          /* +0x08: 1 once Hub Settings UI is live */
    uint32_t          max_toggles;    /* +0x0C: G6_MAX_EXT_TOGGLES (12) */
    uint32_t          page_hash;      /* +0x10: target Settings page (0x66473601 = MODS tab) */
    volatile uint32_t pop_hits;       /* +0x14: telemetry: CSettingsPage::Populate hits */
    volatile uint32_t pop_injected;   /* +0x18: telemetry: MODS page injections */
    volatile uint32_t text_hits;      /* +0x1C: telemetry: TextDb::Find custom string hits */
    volatile uint32_t toggle_hits;    /* +0x20: telemetry: total toggle/action callbacks */
    volatile uint32_t last_page_hash; /* +0x24: telemetry: last page hash seen in Populate */
    volatile uint32_t last_rcx_diff;  /* +0x28: telemetry: last toggle rcx-row (0xFFFFFFFF if NULL) */
    volatile uint32_t panic_req;      /* +0x2C: 1 while Panic All-OFF request is pending */
    volatile uint32_t active_rows;    /* +0x30: row count published in current MODS page */
    volatile uint32_t ext_dirty_seq;  /* +0x34: bumped when any ext control changes */
    volatile uint32_t tab_hits;       /* +0x38: telemetry: MODS tab insertions in Settings OnOpen */
    volatile uint32_t slider_hits;    /* +0x3C: telemetry: total slider change callbacks */

    g6_ext_toggle_t   ext[G6_MAX_EXT_TOGGLES]; /* +0x40..+0x7BF (12 * 160 = 1920 bytes) */
} g6_settings_bridge_t;                        /* 0x7C0 (1984) bytes */

#ifdef __cplusplus
static_assert(sizeof(g6_ext_toggle_t) == 0xA0u, "g6_ext_toggle_t ABI size changed");
static_assert(sizeof(g6_settings_bridge_t) == 0x7C0u, "g6_settings_bridge_t ABI size changed");
#else
_Static_assert(sizeof(g6_ext_toggle_t) == 0xA0u, "g6_ext_toggle_t ABI size changed");
_Static_assert(sizeof(g6_settings_bridge_t) == 0x7C0u, "g6_settings_bridge_t ABI size changed");
#endif

static inline uint32_t g6_sb_f2u(float f) {
    uint32_t u = 0u;
    __builtin_memcpy(&u, &f, sizeof(u));
    return u;
}

static inline float g6_sb_u2f(uint32_t u) {
    float f = 0.0f;
    __builtin_memcpy(&f, &u, sizeof(f));
    return f;
}

static inline int g6_sb_f32_finite(float f) {
    return ((g6_sb_f2u(f) >> 23) & 0xFFu) != 0xFFu;
}

static inline void g6_sb_copy_str(char *dst, uint32_t cap, const char *src) {
    if (cap == 0u) return;
    uint32_t i = 0u;
    if (src) {
        for (; i + 1u < cap && src[i] != '\0'; ++i) {
            uint8_t c = (uint8_t)src[i];
            if (c < 0x20u || c == 0x7Fu) c = ' ';
            dst[i] = (char)c;
        }
    }
    dst[i] = '\0';
}

/* Returns pointer to live Shared Settings Bridge if Hub v7+ is ready, else NULL. */
static inline g6_settings_bridge_t *g6_settings_bridge_get(uint64_t eboot_base) {
    if (eboot_base < 0x400000ULL || eboot_base >= 0x0000800000000000ULL) return (g6_settings_bridge_t *)0;
    const volatile uint32_t *hub_hdr = (const volatile uint32_t *)(uintptr_t)(eboot_base + G6_HUB_BSS_RVA);
    if (hub_hdr[0] != 0x47364842u /* "G6HB" */ || hub_hdr[1] < 7u) return (g6_settings_bridge_t *)0;
    if (__atomic_load_n(&hub_hdr[3], __ATOMIC_ACQUIRE) == 0u /* arena_ready */) return (g6_settings_bridge_t *)0;

    g6_settings_bridge_t *sb = (g6_settings_bridge_t *)(uintptr_t)(eboot_base + G6_SETTINGS_UI_RVA);
    if (__atomic_load_n(&sb->ready, __ATOMIC_ACQUIRE) == 0u) return (g6_settings_bridge_t *)0;
    if (sb->magic != G6_SETTINGS_BRIDGE_MAGIC || sb->abi_version != G6_SETTINGS_BRIDGE_ABI)
        return (g6_settings_bridge_t *)0;
    return sb;
}

static inline int g6_settings_claim_slot(uint64_t eboot_base, uint32_t owner_tag, uint32_t kind,
                                         const char *name, const char *desc,
                                         uint32_t init_bits, uint32_t min_bits, uint32_t max_bits,
                                         uint32_t step_bits, uint32_t off_bits, uint32_t range_bits,
                                         uint32_t flags) {
    g6_settings_bridge_t *sb = g6_settings_bridge_get(eboot_base);
    if (!sb) return -1;
    /* In-process plugins CAS exclusively over [0..7]; [8..11] are reserved for external/daemon payloads */
    uint32_t lim = sb->max_toggles;
    if (lim > G6_EXT_PLUGIN_SLOTS) lim = G6_EXT_PLUGIN_SLOTS;

    for (uint32_t i = 0u; i < lim; ++i) {
        g6_ext_toggle_t *e = &sb->ext[i];
        uint32_t exp = G6_EXT_FREE;
        if (!__atomic_compare_exchange_n(&e->state, &exp, G6_EXT_CLAIMING,
                                         0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED))
            continue;
        __atomic_fetch_add(&e->generation, 1u, __ATOMIC_ACQ_REL);
        e->owner_tag     = owner_tag;
        e->flags         = flags;
        e->kind          = kind;
        e->min_bits      = min_bits;
        e->max_bits      = max_bits;
        e->step_bits     = step_bits;
        e->init_off_bits = off_bits;
        e->range_bits    = range_bits;
        e->last_off_bits = off_bits;
        __atomic_store_n(&e->value,      init_bits, __ATOMIC_RELAXED);
        __atomic_store_n(&e->applied,    (kind == G6_CTRL_BOOL) ? (init_bits & 1u) : G6_EXT_APPLIED_ON, __ATOMIC_RELAXED);
        __atomic_store_n(&e->change_seq, 0u, __ATOMIC_RELAXED);
        g6_sb_copy_str(e->name, sizeof(e->name), name);
        g6_sb_copy_str(e->desc, sizeof(e->desc), desc);
        __atomic_store_n(&e->state, G6_EXT_ACTIVE, __ATOMIC_RELEASE);
        __atomic_fetch_add(&sb->ext_dirty_seq, 1u, __ATOMIC_RELEASE);
        return (int)i;
    }
    return -1;
}

/* Register a native ON/OFF toggle switch in the Settings -> MODS tab. Returns [0..7] or -1. */
static inline int g6_settings_register_toggle(uint64_t eboot_base, uint32_t owner_tag,
                                              const char *name, const char *desc,
                                              int initial_on, uint32_t flags) {
    return g6_settings_claim_slot(eboot_base, owner_tag, G6_CTRL_BOOL, name, desc,
                                  initial_on ? 1u : 0u, 0u, 1u, 1u, 0u, 1u, flags);
}

/* Register a native signed integer slider (min..max, step) in Settings -> MODS. Returns [0..7] or -1. */
static inline int g6_settings_register_int_slider(uint64_t eboot_base, uint32_t owner_tag,
                                                  const char *name, const char *desc,
                                                  int32_t initial_val, int32_t min_val,
                                                  int32_t max_val, int32_t step_val, uint32_t flags) {
    if (max_val <= min_val || step_val <= 0) return -1;
    if ((int64_t)max_val - (int64_t)min_val > 0x7FFFFFFFLL) return -1;
    if (initial_val < min_val) initial_val = min_val;
    if (initial_val > max_val) initial_val = max_val;
    uint32_t init_off = (uint32_t)initial_val - (uint32_t)min_val;
    uint32_t range    = (uint32_t)max_val - (uint32_t)min_val;
    return g6_settings_claim_slot(eboot_base, owner_tag, G6_CTRL_INT, name, desc,
                                  (uint32_t)initial_val, (uint32_t)min_val, (uint32_t)max_val,
                                  (uint32_t)step_val, init_off, range, flags);
}

/* Register a native float slider (min..max, step) in Settings -> MODS. Returns [0..7] or -1. */
static inline int g6_settings_register_float_slider(uint64_t eboot_base, uint32_t owner_tag,
                                                    const char *name, const char *desc,
                                                    float initial_val, float min_val,
                                                    float max_val, float step_val, uint32_t flags) {
    if (!g6_sb_f32_finite(initial_val) || !g6_sb_f32_finite(min_val) ||
        !g6_sb_f32_finite(max_val) || !g6_sb_f32_finite(step_val))
        return -1;
    if (!(max_val > min_val) || !(step_val > 0.0f) || !g6_sb_f32_finite(max_val - min_val))
        return -1;
    if (initial_val < min_val) initial_val = min_val;
    if (initial_val > max_val) initial_val = max_val;
    return g6_settings_claim_slot(eboot_base, owner_tag, G6_CTRL_FLOAT, name, desc,
                                  g6_sb_f2u(initial_val), g6_sb_f2u(min_val), g6_sb_f2u(max_val),
                                  g6_sb_f2u(step_val), g6_sb_f2u(initial_val - min_val),
                                  g6_sb_f2u(max_val - min_val), flags);
}

/* Register a one-click action trigger row in Settings -> MODS. Returns [0..7] or -1. */
static inline int g6_settings_register_action(uint64_t eboot_base, uint32_t owner_tag,
                                              const char *name, const char *desc, uint32_t flags) {
    return g6_settings_claim_slot(eboot_base, owner_tag, G6_CTRL_ACTION, name, desc,
                                  0u, 0u, 1u, 1u, 0u, 1u, flags);
}

/* Read current bool toggle (0 or 1), or -1 if invalid/inactive. */
static inline int g6_settings_read_toggle(uint64_t eboot_base, int idx, uint32_t *out_seq) {
    if (idx < 0 || idx >= (int)G6_MAX_EXT_TOGGLES) return -1;
    g6_settings_bridge_t *sb = g6_settings_bridge_get(eboot_base);
    if (!sb) return -1;
    g6_ext_toggle_t *e = &sb->ext[idx];
    if (__atomic_load_n(&e->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE) return -1;
    if (out_seq) *out_seq = __atomic_load_n(&e->change_seq, __ATOMIC_ACQUIRE);
    return (int)(__atomic_load_n(&e->value, __ATOMIC_ACQUIRE) & 1u);
}

/* Read current int32 slider value into *out_val. Returns 0 on success, -1 if inactive. */
static inline int g6_settings_read_int(uint64_t eboot_base, int idx, int32_t *out_val, uint32_t *out_seq) {
    if (idx < 0 || idx >= (int)G6_MAX_EXT_TOGGLES || !out_val) return -1;
    g6_settings_bridge_t *sb = g6_settings_bridge_get(eboot_base);
    if (!sb) return -1;
    g6_ext_toggle_t *e = &sb->ext[idx];
    if (__atomic_load_n(&e->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE) return -1;
    if (out_seq) *out_seq = __atomic_load_n(&e->change_seq, __ATOMIC_ACQUIRE);
    *out_val = (int32_t)__atomic_load_n(&e->value, __ATOMIC_ACQUIRE);
    return 0;
}

/* Read current float32 slider value into *out_val. Returns 0 on success, -1 if inactive. */
static inline int g6_settings_read_float(uint64_t eboot_base, int idx, float *out_val, uint32_t *out_seq) {
    if (idx < 0 || idx >= (int)G6_MAX_EXT_TOGGLES || !out_val) return -1;
    g6_settings_bridge_t *sb = g6_settings_bridge_get(eboot_base);
    if (!sb) return -1;
    g6_ext_toggle_t *e = &sb->ext[idx];
    if (__atomic_load_n(&e->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE) return -1;
    if (out_seq) *out_seq = __atomic_load_n(&e->change_seq, __ATOMIC_ACQUIRE);
    *out_val = g6_sb_u2f(__atomic_load_n(&e->value, __ATOMIC_ACQUIRE));
    return 0;
}

/* Poll a one-click action trigger. Returns 1 if triggered since *last_seq (updating *last_seq), else 0. */
static inline int g6_settings_poll_action(uint64_t eboot_base, int idx, uint32_t *last_seq) {
    if (idx < 0 || idx >= (int)G6_MAX_EXT_TOGGLES || !last_seq) return 0;
    g6_settings_bridge_t *sb = g6_settings_bridge_get(eboot_base);
    if (!sb) return 0;
    g6_ext_toggle_t *e = &sb->ext[idx];
    if (__atomic_load_n(&e->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE) return 0;
    uint32_t cur = __atomic_load_n(&e->change_seq, __ATOMIC_ACQUIRE);
    if (cur != *last_seq) {
        *last_seq = cur;
        return 1;
    }
    return 0;
}

/* Programmatically update a toggle's value & applied status.
 * NOTE: Updates value/applied/ext_dirty_seq WITHOUT incrementing change_seq, so plugins
 * can safely sync controller hotkeys back to Settings -> MODS without triggering a self-poll loop. */
static inline int g6_settings_set_toggle(uint64_t eboot_base, int idx, int on, uint32_t applied_state) {
    if (idx < 0 || idx >= (int)G6_MAX_EXT_TOGGLES) return -1;
    g6_settings_bridge_t *sb = g6_settings_bridge_get(eboot_base);
    if (!sb) return -1;
    g6_ext_toggle_t *e = &sb->ext[idx];
    if (__atomic_load_n(&e->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE) return -1;
    __atomic_store_n(&e->value, on ? 1u : 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&e->applied, applied_state, __ATOMIC_RELEASE);
    __atomic_fetch_add(&sb->ext_dirty_seq, 1u, __ATOMIC_RELEASE);
    return 0;
}

/* Update a control's description text without bumping generation (refreshes on next MODS tab open). */
static inline int g6_settings_update_desc(uint64_t eboot_base, int idx, uint32_t owner_tag, const char *desc) {
    if (idx < 0 || idx >= (int)G6_MAX_EXT_TOGGLES) return -1;
    g6_settings_bridge_t *sb = g6_settings_bridge_get(eboot_base);
    if (!sb) return -1;
    g6_ext_toggle_t *e = &sb->ext[idx];
    if (__atomic_load_n(&e->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE) return -1;
    if (owner_tag != 0u && e->owner_tag != owner_tag) return -1;
    g6_sb_copy_str(e->desc, sizeof(e->desc), desc);
    return 0;
}

/* Release any previously registered control slot (toggle, int/float slider, or action).
 * Initialize slot handles to -1 before registration and call this in on_unload(). */
static inline void g6_settings_unregister_toggle(uint64_t eboot_base, int idx, uint32_t owner_tag) {
    if (idx < 0 || idx >= (int)G6_MAX_EXT_TOGGLES) return;
    g6_settings_bridge_t *sb = g6_settings_bridge_get(eboot_base);
    if (!sb) return;
    g6_ext_toggle_t *e = &sb->ext[idx];
    if (__atomic_load_n(&e->state, __ATOMIC_ACQUIRE) != G6_EXT_ACTIVE) return;
    if (owner_tag != 0u && e->owner_tag != owner_tag) return;
    __atomic_fetch_add(&e->generation, 1u, __ATOMIC_ACQ_REL);
    __atomic_store_n(&e->state, G6_EXT_FREE, __ATOMIC_RELEASE);
    __atomic_fetch_add(&sb->ext_dirty_seq, 1u, __ATOMIC_RELEASE);
}

/* Generic alias for releasing any Settings -> MODS control (bool toggle, slider, or action). */
static inline void g6_settings_unregister(uint64_t eboot_base, int idx, uint32_t owner_tag) {
    g6_settings_unregister_toggle(eboot_base, idx, owner_tag);
}

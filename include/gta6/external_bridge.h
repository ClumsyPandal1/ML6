/* SPDX-License-Identifier: MIT
 * ML6 SDK — Standalone External Payload Settings Bridge Client (G6SB ABI v2).
 *
 * Designed specifically for out-of-process PS5 payloads (e.g. GPU Frame Generation like
 * LPZ-Framegen, FPS Unlockers like HSgod, VI-Patch, or standalone ImGui overlays) that
 * cannot run inside a 16 KiB .g6mod slot but still want native toggles, int/float sliders,
 * and action buttons inside GTA VI's Pause -> Settings -> MODS tab!
 *
 * Zero dependencies: requires ONLY <stdint.h> (and <stddef.h> for size_t).
 * Uses user-supplied read/write/sleep callbacks (e.g. mdbg_copyout / mdbg_copyin / usleep)
 * and claims exclusively from external slots [8..11] using a nonce-verify claim protocol
 * so in-process .g6mod plugins (which CAS slots [0..7]) can NEVER collide with you.
 *
 * Rules for standalone payloads:
 *   1. Do NOT touch slots [0..7] (owned by in-process .g6mod plugins).
 *   2. Only one payload should write the FPS globals (0x0E3BE220 / 0x0E7BBB08) at a time.
 *   3. Always call g6_ext_unregister() when your payload exits cleanly.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* Mirror of public G6SB v2 constants (kept self-contained so payloads need only this 1 file) */
#ifndef G6_SETTINGS_UI_RVA
#define G6_SETTINGS_UI_RVA          0x0E0A8000u
#endif
#ifndef G6_HUB_BSS_RVA
#define G6_HUB_BSS_RVA              0x0E0AC000u
#endif
#ifndef G6_SETTINGS_BRIDGE_MAGIC
#define G6_SETTINGS_BRIDGE_MAGIC    0x42533647u /* "G6SB" */
#endif
#ifndef G6_SETTINGS_BRIDGE_ABI
#define G6_SETTINGS_BRIDGE_ABI      2u
#endif
#ifndef G6_MAX_EXT_TOGGLES
#define G6_MAX_EXT_TOGGLES          12u
#endif
#ifndef G6_EXT_EXTERNAL_FIRST
#define G6_EXT_EXTERNAL_FIRST       8u
#endif
#ifndef G6_CTRL_BOOL
#define G6_CTRL_BOOL                0u
#define G6_CTRL_INT                 1u
#define G6_CTRL_FLOAT               2u
#define G6_CTRL_ACTION              3u
#endif
#ifndef G6_EXT_FREE
#define G6_EXT_FREE                 0u
#define G6_EXT_CLAIMING             1u
#define G6_EXT_ACTIVE               2u
#endif
#ifndef G6_EXT_APPLIED_OFF
#define G6_EXT_APPLIED_OFF          0u
#define G6_EXT_APPLIED_ON           1u
#define G6_EXT_APPLIED_PENDING      2u
#define G6_EXT_APPLIED_ERROR        3u
#endif
#ifndef G6_EXT_FLAG_EXTERNAL
#define G6_EXT_FLAG_READONLY        (1u << 0)
#define G6_EXT_FLAG_G6PATCH         (1u << 1)
#define G6_EXT_FLAG_PLUGIN          (1u << 2)
#define G6_EXT_FLAG_EXTERNAL        (1u << 3)
#endif
#ifndef G6_TAG4
#define G6_TAG4(a, b, c, d) \
    (((uint32_t)(uint8_t)(a)) | ((uint32_t)(uint8_t)(b) << 8) | \
     ((uint32_t)(uint8_t)(c) << 16) | ((uint32_t)(uint8_t)(d) << 24))
#endif

/* Wire-compatible POD mirror of g6_ext_toggle_t (0xA0 bytes) */
typedef struct {
    uint32_t state;         /* +0x00 */
    uint32_t value;         /* +0x04 */
    uint32_t applied;       /* +0x08 */
    uint32_t change_seq;    /* +0x0C */
    uint32_t flags;         /* +0x10 */
    uint32_t owner_tag;     /* +0x14 */
    uint32_t generation;    /* +0x18 */
    uint32_t kind;          /* +0x1C */
    uint32_t min_bits;      /* +0x20 */
    uint32_t max_bits;      /* +0x24 */
    uint32_t step_bits;     /* +0x28 */
    uint32_t init_off_bits; /* +0x2C */
    uint32_t range_bits;    /* +0x30 */
    uint32_t last_off_bits; /* +0x34 */
    char     name[40];      /* +0x38 */
    char     desc[64];      /* +0x60 */
} g6_ext_wire_entry_t;

typedef struct {
    uint32_t magic;
    uint32_t abi_version;
    uint32_t ready;
    uint32_t max_toggles;
    uint32_t page_hash;
    uint32_t pop_hits;
    uint32_t pop_injected;
    uint32_t text_hits;
    uint32_t toggle_hits;
    uint32_t last_page_hash;
    uint32_t last_rcx_diff;
    uint32_t panic_req;
    uint32_t active_rows;
    uint32_t ext_dirty_seq;
    uint32_t tab_hits;
    uint32_t slider_hits;
} g6_ext_wire_hdr_t;

#ifdef __cplusplus
static_assert(sizeof(g6_ext_wire_entry_t) == 0xA0u, "g6_ext_wire_entry_t size mismatch");
static_assert(sizeof(g6_ext_wire_hdr_t) == 0x40u, "g6_ext_wire_hdr_t size mismatch");
#else
_Static_assert(sizeof(g6_ext_wire_entry_t) == 0xA0u, "g6_ext_wire_entry_t size mismatch");
_Static_assert(sizeof(g6_ext_wire_hdr_t) == 0x40u, "g6_ext_wire_hdr_t size mismatch");
#endif

/* Caller-supplied process memory I/O callbacks (return 0 on success, non-zero on error). */
typedef int  (*g6_ext_read_fn)(void *ctx, uint64_t va, void *dst, size_t len);
typedef int  (*g6_ext_write_fn)(void *ctx, uint64_t va, const void *src, size_t len);
typedef void (*g6_ext_sleep_ms_fn)(void *ctx, uint32_t ms);

typedef struct {
    void              *ctx;
    uint64_t           eboot_base;
    g6_ext_read_fn     read_mem;
    g6_ext_write_fn    write_mem;
    g6_ext_sleep_ms_fn sleep_ms; /* optional; recommended (20 ms nonce settle) */
} g6_ext_io_t;

typedef struct {
    int32_t  slot;          /* [8..11], or -1 if unregistered */
    uint32_t owner_tag;     /* unique 4CC or nonce tag */
    uint32_t generation;    /* expected generation for stale detection */
    uint32_t last_seq;      /* last observed change_seq */
    uint32_t kind;          /* G6_CTRL_* */
} g6_ext_handle_t;

static inline uint32_t g6_ext_f2u(float f) {
    uint32_t u = 0u;
    __builtin_memcpy(&u, &f, sizeof(u));
    return u;
}

static inline float g6_ext_u2f(uint32_t u) {
    float f = 0.0f;
    __builtin_memcpy(&f, &u, sizeof(f));
    return f;
}

static inline int g6_ext_f32_finite(float f) {
    return ((g6_ext_f2u(f) >> 23) & 0xFFu) != 0xFFu;
}

static inline void g6_ext_copy_ascii(char *dst, uint32_t cap, const char *src) {
    if (cap == 0u) return;
    uint32_t i = 0u;
    if (src) {
        for (; i + 1u < cap && src[i] != '\0'; ++i) {
            uint8_t c = (uint8_t)src[i];
            if (c < 0x20u || c == 0x7Fu) c = ' ';
            dst[i] = (char)c;
        }
    }
    for (; i < cap; ++i) dst[i] = '\0';
}

static inline uint64_t g6_ext_entry_va(uint64_t eboot_base, uint32_t slot) {
    return eboot_base + (uint64_t)G6_SETTINGS_UI_RVA + 0x40ULL + (uint64_t)slot * 0xA0ULL;
}

/* Check whether Hub v7+ G6SB v2 bridge with >=12 slots is live in GTA VI. Returns 1 if ready. */
static inline int g6_ext_is_ready(const g6_ext_io_t *io, g6_ext_wire_hdr_t *out_hdr) {
    if (!io || !io->read_mem || io->eboot_base < 0x400000ULL) return 0;
    uint32_t hub_hdr[4] = { 0, 0, 0, 0 };
    if (io->read_mem(io->ctx, io->eboot_base + G6_HUB_BSS_RVA, hub_hdr, sizeof(hub_hdr)) != 0)
        return 0;
    if (hub_hdr[0] != 0x47364842u || hub_hdr[1] < 7u || hub_hdr[3] == 0u) return 0;
    g6_ext_wire_hdr_t hdr;
    if (io->read_mem(io->ctx, io->eboot_base + G6_SETTINGS_UI_RVA, &hdr, sizeof(hdr)) != 0)
        return 0;
    if (hdr.magic != G6_SETTINGS_BRIDGE_MAGIC || hdr.abi_version != G6_SETTINGS_BRIDGE_ABI ||
        hdr.ready == 0u || hdr.max_toggles <= G6_EXT_EXTERNAL_FIRST)
        return 0;
    if (out_hdr) *out_hdr = hdr;
    return 1;
}

/* Internal nonce-verify claim exclusively over external slots [8..max_toggles-1].
 * Greatly narrows multi-process races without requiring cross-process CAS. */
static inline int g6_ext_claim(const g6_ext_io_t *io, uint32_t owner_tag, uint32_t kind,
                               const char *name, const char *desc,
                               uint32_t init_bits, uint32_t min_bits, uint32_t max_bits,
                               uint32_t step_bits, uint32_t off_bits, uint32_t range_bits,
                               uint32_t flags, g6_ext_handle_t *out) {
    if (!out) return -1;
    out->slot = -1;
    out->owner_tag = owner_tag;
    out->generation = 0u;
    out->last_seq = 0u;
    out->kind = kind;
    if (!io || !io->read_mem || !io->write_mem || owner_tag == 0u) return -1;

    g6_ext_wire_hdr_t hdr;
    if (!g6_ext_is_ready(io, &hdr)) return -1;
    uint32_t lim = hdr.max_toggles;
    if (lim > G6_MAX_EXT_TOGGLES) lim = G6_MAX_EXT_TOGGLES;

    for (uint32_t s = G6_EXT_EXTERNAL_FIRST; s < lim; ++s) {
        uint64_t va = g6_ext_entry_va(io->eboot_base, s);
        g6_ext_wire_entry_t cur;
        if (io->read_mem(io->ctx, va, &cur, sizeof(cur)) != 0) continue;
        if (cur.state != G6_EXT_FREE) continue;

        /* Step 1: Write owner_tag + state=CLAIMING */
        uint32_t claim_tag = owner_tag;
        uint32_t claim_st  = G6_EXT_CLAIMING;
        uint32_t free_st   = G6_EXT_FREE;
        if (io->write_mem(io->ctx, va + 0x14ULL, &claim_tag, 4u) != 0) continue;
        if (io->write_mem(io->ctx, va + 0x00ULL, &claim_st,  4u) != 0) continue;

        /* Step 2: Settle 20 ms and re-verify we still own the claim nonce */
        if (io->sleep_ms) io->sleep_ms(io->ctx, 20u);
        g6_ext_wire_entry_t chk;
        if (io->read_mem(io->ctx, va, &chk, sizeof(chk)) != 0) {
            (void)io->write_mem(io->ctx, va + 0x00ULL, &free_st, 4u);
            continue;
        }
        if (chk.state != G6_EXT_CLAIMING || chk.owner_tag != owner_tag) continue;

        /* Step 3: Populate entry payload (still CLAIMING) using post-sleep chk.generation */
        g6_ext_wire_entry_t ent;
        for (size_t i = 0; i < sizeof(ent); ++i) ((uint8_t *)&ent)[i] = 0u;
        ent.state         = G6_EXT_CLAIMING;
        ent.value         = init_bits;
        ent.applied       = (kind == G6_CTRL_BOOL) ? (init_bits & 1u) : G6_EXT_APPLIED_ON;
        ent.change_seq    = 0u;
        ent.flags         = flags | G6_EXT_FLAG_EXTERNAL;
        ent.owner_tag     = owner_tag;
        ent.generation    = chk.generation + 1u;
        ent.kind          = kind;
        ent.min_bits      = min_bits;
        ent.max_bits      = max_bits;
        ent.step_bits     = step_bits;
        ent.init_off_bits = off_bits;
        ent.range_bits    = range_bits;
        ent.last_off_bits = off_bits;
        g6_ext_copy_ascii(ent.name, (uint32_t)sizeof(ent.name), name);
        g6_ext_copy_ascii(ent.desc, (uint32_t)sizeof(ent.desc), desc);

        if (io->write_mem(io->ctx, va, &ent, sizeof(ent)) != 0) {
            (void)io->write_mem(io->ctx, va + 0x00ULL, &free_st, 4u);
            continue;
        }

        /* Step 4: Re-check nonce, then arm ACTIVE last */
        if (io->read_mem(io->ctx, va, &chk, sizeof(chk)) != 0) {
            (void)io->write_mem(io->ctx, va + 0x00ULL, &free_st, 4u);
            continue;
        }
        if (chk.state != G6_EXT_CLAIMING || chk.owner_tag != owner_tag) continue;
        uint32_t act = G6_EXT_ACTIVE;
        if (io->write_mem(io->ctx, va + 0x00ULL, &act, 4u) != 0) {
            (void)io->write_mem(io->ctx, va + 0x00ULL, &free_st, 4u);
            continue;
        }

        /* Re-read fresh ext_dirty_seq right before incrementing to avoid rewinding concurrent changes */
        uint32_t dseq = hdr.ext_dirty_seq;
        (void)io->read_mem(io->ctx, io->eboot_base + G6_SETTINGS_UI_RVA + 0x34ULL, &dseq, 4u);
        dseq++;
        (void)io->write_mem(io->ctx, io->eboot_base + G6_SETTINGS_UI_RVA + 0x34ULL, &dseq, 4u);

        out->slot       = (int32_t)s;
        out->owner_tag  = owner_tag;
        out->generation = ent.generation;
        out->last_seq   = 0u;
        out->kind       = kind;
        return 0;
    }
    return -1;
}

static inline int g6_ext_register_toggle(const g6_ext_io_t *io, uint32_t owner_tag,
                                         const char *name, const char *desc,
                                         int initial_on, uint32_t flags, g6_ext_handle_t *out) {
    return g6_ext_claim(io, owner_tag, G6_CTRL_BOOL, name, desc,
                        initial_on ? 1u : 0u, 0u, 1u, 1u, 0u, 1u, flags, out);
}

static inline int g6_ext_register_int_slider(const g6_ext_io_t *io, uint32_t owner_tag,
                                             const char *name, const char *desc,
                                             int32_t initial_val, int32_t min_val, int32_t max_val,
                                             int32_t step_val, uint32_t flags, g6_ext_handle_t *out) {
    if (max_val <= min_val || step_val <= 0) return -1;
    if ((int64_t)max_val - (int64_t)min_val > 0x7FFFFFFFLL) return -1;
    if (initial_val < min_val) initial_val = min_val;
    if (initial_val > max_val) initial_val = max_val;
    uint32_t init_off = (uint32_t)initial_val - (uint32_t)min_val;
    uint32_t range    = (uint32_t)max_val - (uint32_t)min_val;
    return g6_ext_claim(io, owner_tag, G6_CTRL_INT, name, desc,
                        (uint32_t)initial_val, (uint32_t)min_val, (uint32_t)max_val,
                        (uint32_t)step_val, init_off, range, flags, out);
}

static inline int g6_ext_register_float_slider(const g6_ext_io_t *io, uint32_t owner_tag,
                                               const char *name, const char *desc,
                                               float initial_val, float min_val, float max_val,
                                               float step_val, uint32_t flags, g6_ext_handle_t *out) {
    if (!g6_ext_f32_finite(initial_val) || !g6_ext_f32_finite(min_val) ||
        !g6_ext_f32_finite(max_val) || !g6_ext_f32_finite(step_val))
        return -1;
    if (!(max_val > min_val) || !(step_val > 0.0f) || !g6_ext_f32_finite(max_val - min_val))
        return -1;
    if (initial_val < min_val) initial_val = min_val;
    if (initial_val > max_val) initial_val = max_val;
    return g6_ext_claim(io, owner_tag, G6_CTRL_FLOAT, name, desc,
                        g6_ext_f2u(initial_val), g6_ext_f2u(min_val), g6_ext_f2u(max_val),
                        g6_ext_f2u(step_val), g6_ext_f2u(initial_val - min_val),
                        g6_ext_f2u(max_val - min_val), flags, out);
}

static inline int g6_ext_register_action(const g6_ext_io_t *io, uint32_t owner_tag,
                                         const char *name, const char *desc,
                                         uint32_t flags, g6_ext_handle_t *out) {
    return g6_ext_claim(io, owner_tag, G6_CTRL_ACTION, name, desc,
                        0u, 0u, 1u, 1u, 0u, 1u, flags, out);
}

/* Poll a registered control. Returns 1 if changed since last poll (updating h->last_seq and *out_bits),
 * 0 if unchanged, or -1 if slot was invalidated/reclaimed (generation mismatch). */
static inline int g6_ext_poll_raw(const g6_ext_io_t *io, g6_ext_handle_t *h, uint32_t *out_bits) {
    if (!io || !io->read_mem || !h || h->slot < (int32_t)G6_EXT_EXTERNAL_FIRST ||
        h->slot >= (int32_t)G6_MAX_EXT_TOGGLES)
        return -1;
    uint64_t va = g6_ext_entry_va(io->eboot_base, (uint32_t)h->slot);
    g6_ext_wire_entry_t cur;
    if (io->read_mem(io->ctx, va, &cur, sizeof(cur)) != 0) return -1;
    if (cur.state != G6_EXT_ACTIVE || cur.generation != h->generation || cur.owner_tag != h->owner_tag)
        return -1;
    if (out_bits) *out_bits = cur.value;
    if (cur.change_seq != h->last_seq) {
        h->last_seq = cur.change_seq;
        return 1;
    }
    return 0;
}

/* Update status description (refreshes next time user opens Settings -> MODS). */
static inline int g6_ext_update_desc(const g6_ext_io_t *io, const g6_ext_handle_t *h, const char *desc) {
    if (!io || !io->read_mem || !io->write_mem || !h ||
        h->slot < (int32_t)G6_EXT_EXTERNAL_FIRST || h->slot >= (int32_t)G6_MAX_EXT_TOGGLES)
        return -1;
    uint64_t va = g6_ext_entry_va(io->eboot_base, (uint32_t)h->slot);
    g6_ext_wire_entry_t cur;
    if (io->read_mem(io->ctx, va, &cur, sizeof(cur)) != 0) return -1;
    if (cur.state != G6_EXT_ACTIVE || cur.generation != h->generation || cur.owner_tag != h->owner_tag)
        return -1;
    char buf[64];
    g6_ext_copy_ascii(buf, (uint32_t)sizeof(buf), desc);
    return io->write_mem(io->ctx, va + 0x60ULL, buf, sizeof(buf));
}

static inline void g6_ext_unregister(const g6_ext_io_t *io, g6_ext_handle_t *h) {
    if (!io || !io->read_mem || !io->write_mem || !h ||
        h->slot < (int32_t)G6_EXT_EXTERNAL_FIRST || h->slot >= (int32_t)G6_MAX_EXT_TOGGLES)
        return;
    uint64_t va = g6_ext_entry_va(io->eboot_base, (uint32_t)h->slot);
    g6_ext_wire_entry_t cur;
    if (io->read_mem(io->ctx, va, &cur, sizeof(cur)) == 0 &&
        cur.state == G6_EXT_ACTIVE && cur.generation == h->generation && cur.owner_tag == h->owner_tag) {
        uint32_t next_gen = cur.generation + 1u;
        uint32_t st_free  = G6_EXT_FREE;
        (void)io->write_mem(io->ctx, va + 0x18ULL, &next_gen, 4u);
        (void)io->write_mem(io->ctx, va + 0x00ULL, &st_free,  4u);
        uint32_t dseq = 0u;
        if (io->read_mem(io->ctx, io->eboot_base + G6_SETTINGS_UI_RVA + 0x34ULL, &dseq, 4u) == 0) {
            dseq++;
            (void)io->write_mem(io->ctx, io->eboot_base + G6_SETTINGS_UI_RVA + 0x34ULL, &dseq, 4u);
        }
    }
    h->slot = -1;
}

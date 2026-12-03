/* SPDX-License-Identifier: MIT
 * ML6 SDK — RAGE 9 Live Vehicle Handling, FPS/Video Globals & Tier-1 fiDevice Mounts
 * for GTA VI PS5 (PPSA38500 v01.002.001).
 *
 * Disassembly-verified statically from PPSA38500 v01.002.001 eboot.bin (pending live console
 * verification of write effects). Always save & restore original values on plugin on_unload().
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>

/* ==================== Live Vehicle Handling (CHandlingDataMgr) ==================== */
#define G6_HANDLING_TABLE_RVA       0x0C57EE48u /* CHandlingData** */
#define G6_HANDLING_COUNT_RVA       0x0C57EE50u /* uint16_t count */
#define G6_HANDLING_DEFAULT_RVA     0x0C57EEE8u /* default CHandlingData object itself (NOT a pointer!) */
#define G6_FN_VEH_HANDLING_COMP_RVA 0x0065A6C0u /* void* (uint32_t fullEntityId) -> per-vehicle handling map */

/* Verified handling component type hashes */
#define G6_HANDLING_COMP_CORE       0xB4E0F8B0u /* 0xD0 B: +0x08 mass, +0x0C drag, +0x20 CoM, +0x30 inertia, +0xA0 flags, +0xA8 topSpeed */
#define G6_HANDLING_COMP_DRIVE      0xEDF48412u /* 0x210 B: drive/accel parameters */

/* Core component (0xB4E0F8B0) verified field offsets */
#define G6_HCORE_OFF_MASS           0x08u /* float (default 1.0; pushed to physics at spawn) */
#define G6_HCORE_OFF_DRAG           0x0Cu /* float (drag coeff) */
#define G6_HCORE_OFF_COM_VEC        0x20u /* float[3] center-of-mass offset */
#define G6_HCORE_OFF_INERTIA_VEC    0x30u /* float[3] inertia multiplier */
#define G6_HCORE_OFF_FLAGS          0xA0u /* uint32_t bitflags */
#define G6_HCORE_OFF_TOP_SPEED      0xA8u /* float max speed (strongest live-editable knob) */

/* ==================== Verified Video / FPS Limiter Globals ==================== */
#define G6_VIDEO_OUT_HANDLE_RVA     0x0E3BD530u /* int32_t sceVideoOut handle */
#define G6_VIDEO_FRAME_PERIOD_RVA   0x0E3BE220u /* uint32_t frame period in us (Hz = 1000000 / val) */
#define G6_VIDEO_FLIP_INTERVAL_RVA  0x0E7BBB08u /* uint8_t requested flip interval (0xFF=auto, 1, 2, 3) */
#define G6_VIDEO_APPLIED_HZ_RVA     0x0E3BF2D8u /* uint32_t last applied Hz */
#define G6_VIDEO_APPLIED_INT_RVA    0x0E3BF2D4u /* uint32_t last applied interval */

/* ==================== Experimental Tier-1 RAGE 9 fiDevice Stacking (Zero Code Hook) ==================== */
#define G6_FN_ENGINE_ALLOC_RVA      0x0006B700u /* void* (size_t bytes) — engine heap allocator */
#define G6_FN_FIDEV_GET_RVA         0x01C9D9E0u /* void* (const char *path, uint8_t readOnly) */
#define G6_FN_FIDEV_MOUNT_RVA       0x008D3CA0u /* uint8_t (const char *prefix, void *dev, uint8_t readOnly) */
#define G6_FN_FIDEV_UNMOUNT_DEV_RVA 0x083FD890u /* void (void *dev) — ALWAYS use device form, never prefix form! */
#define G6_FN_FIDEV_REL_INIT_RVA    0x083FBAB0u /* void (void *dev, const char *path, uint8_t readOnly, void *parent) */
#define G6_FIDEV_LOCAL_RVA          0x0DF5FF40u /* static fiDeviceLocal instance */
#define G6_FIDEV_REL_VTBL_RVA       0x0A34BCA0u /* fiDeviceRelative vtable */
#define G6_FIDEV_MOUNT_COUNT_RVA    0x0DF5FF54u /* uint32_t current mount count */
#define G6_FIDEV_MOUNT_ARR_RVA      0x0DF5FF58u /* mount array pointer */
#define G6_FIDEV_REL_SIZE           0x118u      /* sizeof(fiDeviceRelative) */
#define G6_FIDEV_REL_PREFIX_LEN_OFF 0x110u      /* uint32_t strlen(prefix) - 1 (REQUIRED by Stat 0x0135C990!) */

typedef struct {
    uint32_t frame_period_us;
    uint8_t  flip_interval;
    uint8_t  pad[3];
} g6_video_fps_state_t;

static inline int g6_h_ptr_ok(uint64_t p) {
    return (p >= 0x400000ULL && p < 0x0000800000000000ULL) ? 1 : 0;
}

/* Murmur3 32-bit finalizer used by RAGE 9's Swiss-table component maps (0x053EDC8A / 0x00270FA4). */
static inline uint32_t g6_h_fmix32(uint32_t h) {
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}

/* Bounded Swiss-table lookup (0x90-byte groups: 16 ctrl bytes + 16 * {u32 key, u32 idx}).
 * Shared CHandlingData container uses ptr_off=0x18, cap_off=0x20, grp_off=0x28.
 * Per-vehicle handling map (0x0065A6C0) uses ptr_off=0x28, cap_off=0x30, grp_off=0x38. */
static inline uint64_t g6_handling_swiss_find(uint64_t map_obj, uint32_t key_hash,
                                              uint32_t ptr_off, uint32_t cap_off, uint32_t grp_off) {
    if (!g6_h_ptr_ok(map_obj)) return 0ULL;
    uint64_t ptr_arr    = *(const volatile uint64_t *)(uintptr_t)(map_obj + ptr_off);
    uint32_t num_groups = *(const volatile uint32_t *)(uintptr_t)(map_obj + cap_off);
    uint64_t groups     = *(const volatile uint64_t *)(uintptr_t)(map_obj + grp_off);
    if (!g6_h_ptr_ok(ptr_arr) || !g6_h_ptr_ok(groups)) return 0ULL;
    /* num_groups must be a sane power of two (typically 1..64) */
    if (num_groups == 0u || num_groups > 256u || (num_groups & (num_groups - 1u)) != 0u) return 0ULL;

    uint32_t h    = g6_h_fmix32(key_hash);
    uint8_t  h2   = (uint8_t)(h & 0x7Fu);
    uint32_t mask = num_groups - 1u;
    uint32_t g    = (h >> 7) & mask;

    for (uint32_t probe = 0u; probe < num_groups; ++probe) {
        uint64_t grp = groups + (uint64_t)g * 0x90ULL;
        const volatile uint8_t *ctrl = (const volatile uint8_t *)(uintptr_t)grp;
        int saw_empty = 0;
        for (uint32_t s = 0u; s < 16u; ++s) {
            uint8_t c = ctrl[s];
            if (c == h2) {
                uint32_t k = *(const volatile uint32_t *)(uintptr_t)(grp + 0x10ULL + (uint64_t)s * 8ULL);
                if (k == key_hash) {
                    uint32_t idx = *(const volatile uint32_t *)(uintptr_t)(grp + 0x14ULL + (uint64_t)s * 8ULL);
                    if (idx > 4096u) return 0ULL;
                    uint64_t comp = *(const volatile uint64_t *)(uintptr_t)(ptr_arr + (uint64_t)idx * 8ULL);
                    return g6_h_ptr_ok(comp) ? comp : 0ULL;
                }
            } else if (c == 0x80u) {
                saw_empty = 1;
            }
        }
        if (saw_empty) break;
        g = (g + 1u) & mask;
    }
    return 0ULL;
}

/* Resolve a vehicle CEntity*'s per-vehicle handling component map via 0x0065A6C0.
 * CRITICAL: Passes the FULL UNMASKED uint32_t entity id at veh_ptr + 0x9C
 * (0x0065A6C0 checks (id & 0x3E0000) == 0x40000; masking & 0x1FFFF always returns NULL!). */
static inline uint64_t g6_vehicle_get_handling_map(const gta6_api_t *api, uint64_t veh_ptr) {
    if (!g6_h_ptr_ok(veh_ptr)) return 0ULL;
    uint32_t full_id = *(const volatile uint32_t *)(uintptr_t)(veh_ptr + 0x9Cu);
    if ((full_id & 0x3E0000u) != 0x40000u) return 0ULL;
    typedef void *(*fn_t)(uint32_t);
    void *m = ((fn_t)(uintptr_t)(api->eboot_base + G6_FN_VEH_HANDLING_COMP_RVA))(full_id);
    uint64_t addr = (uint64_t)(uintptr_t)m;
    return g6_h_ptr_ok(addr) ? addr : 0ULL;
}

/* Resolve a specific handling component (e.g. G6_HANDLING_COMP_CORE) for a live vehicle CEntity*.
 * Uses the per-vehicle map (0x0065A6C0 -> +0x28/+0x30/+0x38) exactly as engine readers do. */
static inline uint64_t g6_vehicle_get_handling_comp(const gta6_api_t *api, uint64_t veh_ptr, uint32_t comp_hash) {
    uint64_t map = g6_vehicle_get_handling_map(api, veh_ptr);
    if (!map) return 0ULL;
    return g6_handling_swiss_find(map, comp_hash, 0x28u, 0x30u, 0x38u);
}

/* Convenience helper: return live core handling component (0xB4E0F8B0) for a vehicle CEntity*. */
static inline uint64_t g6_vehicle_get_core_handling(const gta6_api_t *api, uint64_t veh_ptr) {
    return g6_vehicle_get_handling_comp(api, veh_ptr, G6_HANDLING_COMP_CORE);
}

/* Resolve a vehicle CEntity*'s shared CHandlingData container pointer (model+0x3C8 -> table).
 * Falls back to the default CHandlingData object itself at eboot_base + G6_HANDLING_DEFAULT_RVA. */
static inline uint64_t g6_vehicle_get_handling_container(const gta6_api_t *api, uint64_t veh_ptr) {
    if (!g6_h_ptr_ok(veh_ptr)) return 0ULL;
    uint64_t model = *(const volatile uint64_t *)(uintptr_t)(veh_ptr + 0x20u);
    if (!g6_h_ptr_ok(model)) return 0ULL;
    int16_t  idx   = *(const volatile int16_t *)(uintptr_t)(model + 0x3C8u);
    uint64_t tbl   = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + G6_HANDLING_TABLE_RVA);
    uint16_t cnt   = *(const volatile uint16_t *)(uintptr_t)(api->eboot_base + G6_HANDLING_COUNT_RVA);
    if (!g6_h_ptr_ok(tbl) || cnt == 0u) return api->eboot_base + G6_HANDLING_DEFAULT_RVA;
    uint32_t u = (idx > 0 && (uint32_t)idx < (uint32_t)cnt) ? (uint32_t)idx : 0u;
    uint64_t h = *(const volatile uint64_t *)(uintptr_t)(tbl + (uint64_t)u * 8u);
    return g6_h_ptr_ok(h) ? h : (api->eboot_base + G6_HANDLING_DEFAULT_RVA);
}

/* Lookup a component inside a shared CHandlingData container (+0x18/+0x20/+0x28). */
static inline uint64_t g6_handling_container_find_comp(uint64_t container, uint32_t comp_hash) {
    return g6_handling_swiss_find(container, comp_hash, 0x18u, 0x20u, 0x28u);
}

/* ==================== Video / FPS Limiter Helpers ==================== */

static inline uint32_t g6_video_get_frame_period_us(const gta6_api_t *api) {
    return *(const volatile uint32_t *)(uintptr_t)(api->eboot_base + G6_VIDEO_FRAME_PERIOD_RVA);
}

static inline g6_video_fps_state_t g6_video_save_fps_state(const gta6_api_t *api) {
    g6_video_fps_state_t st;
    st.frame_period_us = *(const volatile uint32_t *)(uintptr_t)(api->eboot_base + G6_VIDEO_FRAME_PERIOD_RVA);
    st.flip_interval   = *(const volatile uint8_t  *)(uintptr_t)(api->eboot_base + G6_VIDEO_FLIP_INTERVAL_RVA);
    st.pad[0] = st.pad[1] = st.pad[2] = 0u;
    return st;
}

static inline int g6_video_flip_interval_valid(uint8_t flip_interval) {
    return (flip_interval == 0xFFu || flip_interval == 1u || flip_interval == 2u || flip_interval == 3u) ? 1 : 0;
}

/* Request a frame rate cap (15..240 Hz) and flip interval (ONLY 0xFF=auto, 1, 2, or 3 accepted).
 * Returns 0 on success, -1 if arguments are out of range. Always save/restore original state! */
static inline int g6_video_set_fps_hint(const gta6_api_t *api, uint32_t target_hz, uint8_t flip_interval) {
    if (target_hz < 15u || target_hz > 240u || !g6_video_flip_interval_valid(flip_interval))
        return -1;
    *(volatile uint32_t *)(uintptr_t)(api->eboot_base + G6_VIDEO_FRAME_PERIOD_RVA)  = 1000000u / target_hz;
    *(volatile uint8_t  *)(uintptr_t)(api->eboot_base + G6_VIDEO_FLIP_INTERVAL_RVA) = flip_interval;
    return 0;
}

static inline void g6_video_restore_fps_state(const gta6_api_t *api, g6_video_fps_state_t saved) {
    if (saved.frame_period_us >= 4000u && saved.frame_period_us <= 100000u)
        *(volatile uint32_t *)(uintptr_t)(api->eboot_base + G6_VIDEO_FRAME_PERIOD_RVA) = saved.frame_period_us;
    if (g6_video_flip_interval_valid(saved.flip_interval))
        *(volatile uint8_t  *)(uintptr_t)(api->eboot_base + G6_VIDEO_FLIP_INTERVAL_RVA) = saved.flip_interval;
}

/* ==================== Experimental Tier-1 Loose-File Mount (Zero Code Hook) ====================
 * Allocates a 0x118-byte fiDeviceRelative on GTA VI's OWN engine heap (0x0006B700), sets its
 * vtable (0x0A34BCA0), initializes it against `sandbox_dir` (MUST be under /download0/ —
 * sandboxed PS5 titles cannot read /data!), sets dev+0x110 = strlen(prefix) - 1 (required by
 * Stat 0x0135C990!), and stacks it over `prefix` (e.g. "common:/") via Mount (0x008D3CA0).
 *
 * WARNING:
 *   - Experimental (pending live PS5 test on a disposable session).
 *   - Story Mode mounts happen AFTER boot, so only post-boot loose lookups can match.
 *   - Do NOT unmount mid-session; return value is the engine-allocated fiDeviceRelative* or NULL. */
static inline void *g6_fidev_mount_override_alloc(const gta6_api_t *api,
                                                  const char *prefix,
                                                  const char *sandbox_dir,
                                                  uint8_t read_only) {
    if (!prefix || !sandbox_dir) return (void *)0;

    /* Validate prefix: exact existing prefix ending in '/', length 2..253 */
    uint32_t plen = 0u;
    while (prefix[plen] != '\0' && plen < 256u) plen++;
    if (plen < 2u || plen > 253u || prefix[plen - 1u] != '/') return (void *)0;

    /* Require PS5-sandbox-visible /download0/ path (refuse /data/ which fails in sandbox) */
    static const char PFX[] = "/download0/";
    for (uint32_t i = 0u; i < 11u; ++i) {
        if (sandbox_dir[i] != PFX[i]) return (void *)0;
    }

    /* Guard against full mount table (engine executes int 0x41 if full) */
    uint32_t mcnt = *(const volatile uint32_t *)(uintptr_t)(api->eboot_base + G6_FIDEV_MOUNT_COUNT_RVA);
    if (mcnt >= 60u) return (void *)0;

    typedef void *(*alloc_fn_t)(uint64_t);
    typedef void  (*rel_init_fn_t)(void *, const char *, uint8_t, void *);
    typedef uint8_t (*mount_fn_t)(const char *, void *, uint8_t);

    uint8_t *dev = (uint8_t *)((alloc_fn_t)(uintptr_t)(api->eboot_base + G6_FN_ENGINE_ALLOC_RVA))(G6_FIDEV_REL_SIZE);
    if (!g6_h_ptr_ok((uint64_t)(uintptr_t)dev)) return (void *)0;

    api->memset_fn(dev, 0, G6_FIDEV_REL_SIZE);
    *(uint64_t *)(void *)dev = api->eboot_base + G6_FIDEV_REL_VTBL_RVA;

    void *parent_local = (void *)(uintptr_t)(api->eboot_base + G6_FIDEV_LOCAL_RVA);
    ((rel_init_fn_t)(uintptr_t)(api->eboot_base + G6_FN_FIDEV_REL_INIT_RVA))(dev, sandbox_dir, read_only, parent_local);

    /* CRITICAL (verified @ 0x0135C990, 0x0670EC46): REL_INIT does NOT write prefix_len - 1! */
    *(uint32_t *)(void *)(dev + G6_FIDEV_REL_PREFIX_LEN_OFF) = plen - 1u;

    uint8_t ok = ((mount_fn_t)(uintptr_t)(api->eboot_base + G6_FN_FIDEV_MOUNT_RVA))(prefix, dev, read_only);
    return ok ? (void *)dev : (void *)0;
}

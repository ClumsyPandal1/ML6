/* SPDX-License-Identifier: MIT
 * ML6 SDK — RAGE 9 Entity Pools, fwScriptGuid Handles & Per-Program Script Globals
 * for GTA VI PS5 (PPSA38500 v01.002.001).
 *
 * Disassembly-verified statically from PPSA38500 v01.002.001 eboot.bin (pending live console
 * verification of every helper). Call handle/global helpers from the script thread (on_tick).
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>
#include <gta6/natives.h>

/* ==================== Verified RAGE 9 Entity Pool Globals ==================== */
#define G6_ENTITY_POOL_TABLE_RVA    0x0E799500u /* g6_pool_t* [32] indexed by entity type */
#define G6_POOL_VEHICLE_RVA         0x0D827180u /* Type 2: CVehicle shell pool (item_size=0x100) */
#define G6_POOL_PED_RVA             0x0DCECE80u /* Type 3: CPed shell pool     (item_size=0x100) */
#define G6_POOL_OBJECT_RVA          0x0DCEBCB0u /* Type 4: CObject shell pool  (item_size=0x110) */

#define G6_ENTITY_TYPE_VEHICLE      2u
#define G6_ENTITY_TYPE_PED          3u
#define G6_ENTITY_TYPE_OBJECT       4u

/* Verified fwScriptGuid (128-bit handle <-> CEntity*) engine helpers */
#define G6_FN_HANDLE_TO_ENTITY_RVA  0x006CCC70u /* void* (const gta6_handle_t *h) */
#define G6_FN_ENTITY_TO_HANDLE_RVA  0x008962F0u /* void  (void *ent, gta6_handle_t *out, int mode) */
#define G6_GUID_MODE_LOOKUP_ONLY    0           /* zero if no GUID yet (allocates nothing) */
#define G6_GUID_MODE_CREATE_OWNED   1           /* create only under per-type ownership rules */
#define G6_GUID_MODE_CREATE         2           /* create GUID in fwScriptGuid pool (*0x0E758108) if absent */

/* Verified ECS Component Managers (id = *(u32*)(ent + 0x9C) & 0x1FFFF) */
#define G6_ECS_VEHICLE_MGR_RVA      0x0DCDBC60u
#define G6_ECS_PED_MGR_RVA          0x0DCECE38u
#define G6_ECS_OBJECT_MGR_RVA       0x0D79FC20u

/* Verified RAGE 9 Rendering Camera global (camInterface::ms_RenderingCamera) */
#ifndef G6_RENDER_CAM_RVA
#define G6_RENDER_CAM_RVA           0x0ADB8DD0u /* camBaseCamera* */
#endif

/* Verified RAGE 9 Script Program Store (per-program globals; RAGE 9 has no GTA V sm_Globals[64]) */
#define G6_SCRIPT_PROG_STORE_RVA    0x0AB70CD0u /* pointer to program store object */
#define G6_FN_SCRIPT_PROG_GET_RVA   0x06E3E750u /* void* (void *store, uint32_t program_id) */

typedef struct {
    uint8_t  *base;        /* +0x00: packed entity array */
    uint32_t  item_size;   /* +0x08 */
    uint32_t  max_size;    /* +0x0C */
    uint32_t  used;        /* +0x10: atomic live count */
    uint32_t  pad14;       /* +0x14 */
    uint64_t  free_head;   /* +0x18: low32 next free idx, high32 ABA tag */
    uint32_t *state;       /* +0x20: per-slot u32 state; in-use iff (state[i] & in_use_mask) == in_use_mask */
    uint32_t  in_use_mask; /* +0x28: 0x1FFFF for entity pools */
    uint32_t  pad2c;       /* +0x2C */
} g6_pool_t;

#ifdef __cplusplus
static_assert(sizeof(g6_pool_t) == 0x30u, "g6_pool_t size mismatch");
#else
_Static_assert(sizeof(g6_pool_t) == 0x30u, "g6_pool_t size mismatch");
#endif

static inline int g6_pool_ptr_valid(uint64_t p) {
    return (p >= 0x400000ULL && p < 0x0000800000000000ULL) ? 1 : 0;
}

/* Return the live CEntity* for a 128-bit RAGE 9 script handle, or 0 if invalid/destroyed. */
static inline uint64_t g6_handle_to_entity(const gta6_api_t *api, const gta6_handle_t *h) {
    if (!h || h->lo == 0ULL) return 0ULL;
    typedef void *(*fn_t)(const gta6_handle_t *);
    void *ent = ((fn_t)(uintptr_t)(api->eboot_base + G6_FN_HANDLE_TO_ENTITY_RVA))(h);
    return (uint64_t)(uintptr_t)ent;
}

/* Obtain the 128-bit RAGE 9 script handle for a live CEntity*.
 * Pass create_if_absent = 0 to look up without allocating in the fwScriptGuid pool,
 * or 1 (mode 2) to allocate a handle if the entity does not already have one.
 * Returns 1 if a non-zero handle was written to *out, 0 otherwise. */
static inline int g6_entity_to_handle(const gta6_api_t *api, uint64_t entity_ptr,
                                      gta6_handle_t *out, int create_if_absent) {
    if (!out) return 0;
    out->lo = 0ULL;
    out->hi = 0ULL;
    if (!g6_pool_ptr_valid(entity_ptr)) return 0;
    typedef void (*fn_t)(void *, gta6_handle_t *, int);
    ((fn_t)(uintptr_t)(api->eboot_base + G6_FN_ENTITY_TO_HANDLE_RVA))(
        (void *)(uintptr_t)entity_ptr, out,
        create_if_absent ? G6_GUID_MODE_CREATE : G6_GUID_MODE_LOOKUP_ONLY);
    return (out->lo != 0ULL) ? 1 : 0;
}

static inline uint8_t g6_entity_type(uint64_t entity_ptr) {
    if (!g6_pool_ptr_valid(entity_ptr)) return 0u;
    return *(const volatile uint8_t *)(uintptr_t)(entity_ptr + 0x30u);
}

static inline uint32_t g6_entity_pool_id(uint64_t entity_ptr) {
    if (!g6_pool_ptr_valid(entity_ptr)) return 0u;
    return *(const volatile uint32_t *)(uintptr_t)(entity_ptr + 0x9Cu);
}

/* Decode RAGE 9 16-byte packed sector world position (fwVec3Packed @ CEntity+0x70 & camFrame+0x30).
 * Verified from GET_ENTITY_COORDS (0x06B5D375):
 *   world.x = (float)(int16_t)sector_x * 32.0f + local_x
 *   world.y = (float)(int16_t)sector_y * 32.0f + local_y
 *   world.z = local_z */
static inline g6_vec4_t g6_unpack_world_pos(uint64_t packed16_addr) {
    g6_vec4_t out = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (!g6_pool_ptr_valid(packed16_addr)) return out;
    const volatile float   *fl = (const volatile float   *)(uintptr_t)packed16_addr;
    const volatile int16_t *sc = (const volatile int16_t *)(uintptr_t)(packed16_addr + 0x0Cu);
    out.x = (float)sc[0] * 32.0f + fl[0];
    out.y = (float)sc[1] * 32.0f + fl[1];
    out.z = fl[2];
    out.w = 0.0f;
    return out;
}

/* Zero-allocation, zero-mutex world position read directly from a live CEntity* (+0x70). */
static inline g6_vec4_t g6_entity_get_pos_fast(uint64_t entity_ptr) {
    if (!g6_pool_ptr_valid(entity_ptr)) {
        g6_vec4_t z = { 0.0f, 0.0f, 0.0f, 0.0f };
        return z;
    }
    return g6_unpack_world_pos(entity_ptr + 0x70u);
}

/* Read live rendering camera world position and orthonormal basis (right, forward, up) from
 * camInterface::ms_RenderingCamera (0x0ADB8DD0; verified @ 0x06A9A93D & 0x06D1146D).
 * Returns 1 on success, 0 if camera pointer is unavailable. */
static inline int g6_cam_get_basis(const gta6_api_t *api, g6_vec4_t *out_pos,
                                   g6_vec4_t *out_fwd, g6_vec4_t *out_right, g6_vec4_t *out_up) {
    uint64_t cam = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + G6_RENDER_CAM_RVA);
    if (!g6_pool_ptr_valid(cam)) return 0;
    uint8_t flags = *(const volatile uint8_t *)(uintptr_t)(cam + 0x29Cu);
    uint64_t fr = cam + ((flags & 2u) ? 0xD0u : 0x20u);
    if (out_right) {
        const volatile float *r = (const volatile float *)(uintptr_t)(fr + 0x00u);
        out_right->x = r[0]; out_right->y = r[1]; out_right->z = r[2]; out_right->w = 0.0f;
    }
    if (out_fwd) {
        const volatile float *f = (const volatile float *)(uintptr_t)(fr + 0x10u);
        out_fwd->x = f[0]; out_fwd->y = f[1]; out_fwd->z = f[2]; out_fwd->w = 0.0f;
    }
    if (out_up) {
        const volatile float *u = (const volatile float *)(uintptr_t)(fr + 0x20u);
        out_up->x = u[0]; out_up->y = u[1]; out_up->z = u[2]; out_up->w = 0.0f;
    }
    if (out_pos) {
        *out_pos = g6_unpack_world_pos(fr + 0x30u);
    }
    return 1;
}

/* Generic bounded entity-pointer snapshot (ZERO fwScriptGuid pool allocations!).
 * Returns the number of live entity pointers written to out_ptrs (up to max_out). */
static inline uint32_t g6_pool_get_all_ptrs(const gta6_api_t *api, uint32_t pool_global_rva,
                                            uint8_t expect_type, uint64_t *out_ptrs, uint32_t max_out) {
    if (!out_ptrs || max_out == 0u) return 0u;
    uint64_t p_addr = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + pool_global_rva);
    if (!g6_pool_ptr_valid(p_addr)) return 0u;
    const volatile g6_pool_t *pool = (const volatile g6_pool_t *)(uintptr_t)p_addr;
    uint64_t base_addr  = (uint64_t)(uintptr_t)pool->base;
    uint64_t state_addr = (uint64_t)(uintptr_t)pool->state;
    uint32_t item_sz    = pool->item_size;
    uint32_t max_sz     = pool->max_size;
    uint32_t mask       = pool->in_use_mask;
    if (!g6_pool_ptr_valid(base_addr) || !g6_pool_ptr_valid(state_addr) ||
        item_sz < 0xA0u || item_sz > 0x2000u || max_sz == 0u || max_sz > 65536u || mask == 0u)
        return 0u;

    const volatile uint32_t *st = (const volatile uint32_t *)(uintptr_t)state_addr;
    uint32_t n = 0u;
    for (uint32_t i = 0u; i < max_sz && n < max_out; ++i) {
        if ((st[i] & mask) != mask) continue;
        uint64_t ent = base_addr + (uint64_t)i * (uint64_t)item_sz;
        uint64_t vtbl = *(const volatile uint64_t *)(uintptr_t)ent;
        if (!g6_pool_ptr_valid(vtbl)) continue;
        if (*(const volatile uint8_t *)(uintptr_t)(ent + 0x30u) != expect_type) continue;
        out_ptrs[n++] = ent;
    }
    return n;
}

static inline uint32_t g6_pool_used_count(const gta6_api_t *api, uint32_t pool_global_rva) {
    uint64_t p_addr = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + pool_global_rva);
    if (!g6_pool_ptr_valid(p_addr)) return 0u;
    const volatile g6_pool_t *pool = (const volatile g6_pool_t *)(uintptr_t)p_addr;
    uint32_t used = pool->used;
    uint32_t max_sz = pool->max_size;
    return (max_sz > 0u && max_sz <= 65536u && used <= max_sz) ? used : 0u;
}

/* Zero-allocation full-pool iterator (scans all live slots without fixed-array truncation or
 * fwScriptGuid allocations; the game world routinely has 600+ live vehicles and 6,000+ objects).
 * Return 0 from `cb` to continue scanning, or non-zero to stop early.
 * Returns the number of live entities visited. */
typedef int (*g6_pool_iter_fn_t)(uint64_t entity_ptr, uint32_t slot_idx, void *user);

static inline uint32_t g6_pool_for_each(const gta6_api_t *api, uint32_t pool_global_rva,
                                        uint8_t expect_type, g6_pool_iter_fn_t cb, void *user) {
    if (!api || !cb) return 0u;
    uint64_t p_addr = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + pool_global_rva);
    if (!g6_pool_ptr_valid(p_addr)) return 0u;
    const volatile g6_pool_t *pool = (const volatile g6_pool_t *)(uintptr_t)p_addr;
    uint64_t base_addr  = (uint64_t)(uintptr_t)pool->base;
    uint64_t state_addr = (uint64_t)(uintptr_t)pool->state;
    uint32_t item_sz    = pool->item_size;
    uint32_t max_sz     = pool->max_size;
    uint32_t mask       = pool->in_use_mask;
    if (!g6_pool_ptr_valid(base_addr) || !g6_pool_ptr_valid(state_addr) ||
        item_sz < 0xA0u || item_sz > 0x2000u || max_sz == 0u || max_sz > 65536u || mask == 0u)
        return 0u;

    const volatile uint32_t *st = (const volatile uint32_t *)(uintptr_t)state_addr;
    uint32_t visited = 0u;
    for (uint32_t i = 0u; i < max_sz; ++i) {
        if ((st[i] & mask) != mask) continue;
        uint64_t ent = base_addr + (uint64_t)i * (uint64_t)item_sz;
        uint64_t vtbl = *(const volatile uint64_t *)(uintptr_t)ent;
        if (!g6_pool_ptr_valid(vtbl)) continue;
        if (*(const volatile uint8_t *)(uintptr_t)(ent + 0x30u) != expect_type) continue;
        visited++;
        if (cb(ent, i, user) != 0) break;
    }
    return visited;
}

static inline uint32_t g6_world_for_each_vehicle(const gta6_api_t *api, g6_pool_iter_fn_t cb, void *user) {
    return g6_pool_for_each(api, G6_POOL_VEHICLE_RVA, G6_ENTITY_TYPE_VEHICLE, cb, user);
}

static inline uint32_t g6_world_for_each_ped(const gta6_api_t *api, g6_pool_iter_fn_t cb, void *user) {
    return g6_pool_for_each(api, G6_POOL_PED_RVA, G6_ENTITY_TYPE_PED, cb, user);
}

static inline uint32_t g6_world_for_each_object(const gta6_api_t *api, g6_pool_iter_fn_t cb, void *user) {
    return g6_pool_for_each(api, G6_POOL_OBJECT_RVA, G6_ENTITY_TYPE_OBJECT, cb, user);
}

/* ScriptHookV-style pool enumeration returning raw CEntity* pointers (zero GUID allocations). */
static inline uint32_t g6_world_get_all_vehicle_ptrs(const gta6_api_t *api, uint64_t *out, uint32_t cap) {
    return g6_pool_get_all_ptrs(api, G6_POOL_VEHICLE_RVA, G6_ENTITY_TYPE_VEHICLE, out, cap);
}

static inline uint32_t g6_world_get_all_ped_ptrs(const gta6_api_t *api, uint64_t *out, uint32_t cap) {
    return g6_pool_get_all_ptrs(api, G6_POOL_PED_RVA, G6_ENTITY_TYPE_PED, out, cap);
}

static inline uint32_t g6_world_get_all_object_ptrs(const gta6_api_t *api, uint64_t *out, uint32_t cap) {
    return g6_pool_get_all_ptrs(api, G6_POOL_OBJECT_RVA, G6_ENTITY_TYPE_OBJECT, out, cap);
}

/* ScriptHookV-style pool enumeration returning 128-bit gta6_handle_t script handles.
 * Note: Passing create_guid=1 allocates fwScriptGuid pool entries for ambient entities;
 * avoid calling with create_guid=1 on every tick across all world entities — prefer
 * g6_world_get_all_*_ptrs() to filter first, then g6_entity_to_handle(..., 1) on matches. */
static inline uint32_t g6_pool_get_all_handles(const gta6_api_t *api, uint32_t pool_global_rva,
                                               uint8_t expect_type, gta6_handle_t *out,
                                               uint32_t cap, int create_guid) {
    if (!out || cap == 0u) return 0u;
    uint64_t p_addr = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + pool_global_rva);
    if (!g6_pool_ptr_valid(p_addr)) return 0u;
    const volatile g6_pool_t *pool = (const volatile g6_pool_t *)(uintptr_t)p_addr;
    uint64_t base_addr  = (uint64_t)(uintptr_t)pool->base;
    uint64_t state_addr = (uint64_t)(uintptr_t)pool->state;
    uint32_t item_sz    = pool->item_size;
    uint32_t max_sz     = pool->max_size;
    uint32_t mask       = pool->in_use_mask;
    if (!g6_pool_ptr_valid(base_addr) || !g6_pool_ptr_valid(state_addr) ||
        item_sz < 0xA0u || item_sz > 0x2000u || max_sz == 0u || max_sz > 65536u || mask == 0u)
        return 0u;

    const volatile uint32_t *st = (const volatile uint32_t *)(uintptr_t)state_addr;
    uint32_t n = 0u;
    for (uint32_t i = 0u; i < max_sz && n < cap; ++i) {
        if ((st[i] & mask) != mask) continue;
        uint64_t ent = base_addr + (uint64_t)i * (uint64_t)item_sz;
        uint64_t vtbl = *(const volatile uint64_t *)(uintptr_t)ent;
        if (!g6_pool_ptr_valid(vtbl)) continue;
        if (*(const volatile uint8_t *)(uintptr_t)(ent + 0x30u) != expect_type) continue;
        gta6_handle_t h;
        if (g6_entity_to_handle(api, ent, &h, create_guid)) {
            out[n++] = h;
        }
    }
    return n;
}

static inline uint32_t g6_world_get_all_vehicles(const gta6_api_t *api, gta6_handle_t *out, uint32_t cap, int create_guid) {
    return g6_pool_get_all_handles(api, G6_POOL_VEHICLE_RVA, G6_ENTITY_TYPE_VEHICLE, out, cap, create_guid);
}

static inline uint32_t g6_world_get_all_peds(const gta6_api_t *api, gta6_handle_t *out, uint32_t cap, int create_guid) {
    return g6_pool_get_all_handles(api, G6_POOL_PED_RVA, G6_ENTITY_TYPE_PED, out, cap, create_guid);
}

static inline uint32_t g6_world_get_all_objects(const gta6_api_t *api, gta6_handle_t *out, uint32_t cap, int create_guid) {
    return g6_pool_get_all_handles(api, G6_POOL_OBJECT_RVA, G6_ENTITY_TYPE_OBJECT, out, cap, create_guid);
}

/* ==================== RAGE 9 Per-Program Script Globals ==================== */

/* Resolve a bounds-checked pointer into a loaded RAGE 9 script program's global block.
 * Unlike GTA V's flat sm_Globals[64], GTA VI stores globals per program (prog+0x158, size prog+0x128).
 * WARNING:
 *   - Re-resolve on every use (script programs can unload).
 *   - Only write plain scalar values (int/float/bool); NEVER overwrite GC-managed object references
 *     without RAGE 9's generational card-table write barrier. */
static inline void *g6_get_script_global_ptr(const gta6_api_t *api, uint32_t program_id,
                                             uint32_t byte_offset, uint32_t access_size) {
    if (access_size == 0u) return (void *)0;
    uint64_t store = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + G6_SCRIPT_PROG_STORE_RVA);
    if (!g6_pool_ptr_valid(store)) return (void *)0;
    typedef void *(*get_fn_t)(void *, uint32_t);
    void *prog = ((get_fn_t)(uintptr_t)(api->eboot_base + G6_FN_SCRIPT_PROG_GET_RVA))(
        (void *)(uintptr_t)store, program_id);
    uint64_t p_addr = (uint64_t)(uintptr_t)prog;
    if (!g6_pool_ptr_valid(p_addr)) return (void *)0;
    uint32_t gsize = *(const volatile uint32_t *)(uintptr_t)(p_addr + 0x128u);
    uint64_t gptr  = *(const volatile uint64_t *)(uintptr_t)(p_addr + 0x158u);
    if (!g6_pool_ptr_valid(gptr) || byte_offset > gsize || access_size > gsize - byte_offset)
        return (void *)0;
    return (void *)(uintptr_t)(gptr + byte_offset);
}

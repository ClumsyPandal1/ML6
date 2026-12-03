/* SPDX-License-Identifier: MIT
 * ML6 Mesh — Experimental Runtime Custom 3D Mesh (.g6mesh) Importer for GTA VI PS5
 * (PPSA38500 v01.002.001).
 *
 * Replaces a live-streamed GTA VI drawable's PS5 RAGE 9 Meshlet (MSLT) & 64-bit
 * Quantized Vertex Buffer (VB) in PS5 unified CPU+GPU memory (SCE_KERNEL_MTYPE_C_SHARED,
 * prot=0xF3) using GTA VI's native GPU buffer allocator (0x0E7911C0) and bindless V#
 * descriptor allocator (0x0011FFF0).
 *
 * STATUS — EXPERIMENTAL:
 *   - Unified GPU allocation (0x0E7911C0), fresh bindless V# slot swaps (0x0011FFF0),
 *     verbatim stock-drawable cloning, and 1-meshlet custom swaps are live-tested on
 *     PS5 FW 11.60 with zero crashes.
 *   - Multi-meshlet custom .g6mesh swaps currently trigger an RDNA2 GPU wavefront hang
 *     under active investigation (external shader-pack / BVH invariants). Do not ship
 *     multi-meshlet .g6mesh swaps as stable until resolved.
 *
 * Compile any Wavefront .obj on PC with:
 *   python3 tools/gta6_mesh.py compile my_model.obj -o my_model.g6mesh --donor speargun
 * Push live to PS5 with:
 *   python3 tools/gta6_push.py <PS5_IP> mesh my_model.g6mesh
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <gta6/plugin.h>
#include <gta6/pools.h>

#define G6_MESH_MAGIC               0x534D3647u /* "G6MS" */
#define G6_MESH_VERSION             1u
#define G6_MESH_FLAG_SINGLE_GEOM    0x00000001u /* hide extra donor sub-geometries (gcnt=1) */

/* Disassembly- & live-PS5-verified RAGE 9 asset & GPU allocator RVAs (PPSA38500 v01.002.001) */
#define G6_ARCHETYPE_MAP_RVA        0x0E561800u /* fwArchetypeManager hash buckets */
#define G6_ARCHETYPE_POOL_BASE_RVA  0x0E758058u /* fwArchetype** pool array */
#define G6_ARCHETYPE_POOL_STR_RVA   0x0E758060u /* uint32_t item stride */
#define G6_ARCHETYPE_POOL_BMP_RVA   0x0E758078u /* uint8_t* valid bitmap */

#define G6_DRAWABLE_STORE_RVA       0x0E792598u /* g_DrawableStore (.pdr) */
#define G6_DWD_STORE_RVA            0x0E7924D0u /* g_DwdStore (.pdd) */
#define G6_FRAGMENT_STORE_RVA       0x0E799630u /* g_FragmentStore (.pft) */

#define G6_GPU_ALLOC_GARLIC_RVA     0x0E7911B0u /* grcBuffer GAME_VIRTUAL GPU heap (mtype=0xB, prot=0xF3) */
#define G6_GPU_ALLOC_ONION_RVA      0x0E7911C0u /* grcBuffer GAME_PHYSICAL GPU heap (mtype=0xB, prot=0xF3, vtbl[0]=Alloc, vtbl[2]=Free) */
#define G6_FN_GPU_FREE_RVA          0x003A4CA0u /* DEPRECATED: CPU TLS operator delete (g6_gpu_free uses vtbl[2] on 0x0E7911C0) */
#define G6_FN_STR_SET_REF_RVA       0x011B5490u /* void CStreaming_SetRef(u32* handle_slot, u32 str_idx, u32 flags) */
#define G6_STR_REF_INVALID          0x0FFFFFFFu /* sentinel unpinned CStreaming handle value */
#define G6_VSHARP_HEAP_BASE_RVA     0x0E7911A0u /* global bindless 16-byte V# descriptor heap base */
#define G6_VSHARP_POOL_CAP_RVA      0x0E3BEC94u /* bindless V# free-list capacity */
#define G6_VSHARP_POOL_HEAD_RVA     0x0E3BECA0u /* bindless V# free-list head (== cap => full) */
#define G6_FN_VSHARP_ALLOC_RVA      0x0011FFF0u /* void *grcBindlessVSharpAlloc(void) (mutex 0x0E3BECB0) */

#define G6_VTBL_GTA_DRAWABLE_RVA    0x0A3DBD88u
#define G6_VTBL_RMC_DRAWABLE_RVA    0x0A3DBF88u
#define G6_VTBL_GRM_MODEL_RVA       0x0A295B00u
#define G6_VTBL_GRM_GEOM_RVA        0x0A398958u
#define G6_VTBL_GRC_VB_RVA          0x0A3DB230u

/* grcFvf layout (eboot 0x002F2F7A..0x002F2FE8 binder + 0x0012A336..0x0012A387 stream V# build):
 *   u32 offset[52] @ +0x00   (byte offset of channel ch inside the VB data)
 *   u8  stride[52] @ +0xD0   (-> V# word1 STRIDE; 0 => raw V#, OOB_SELECT=3)
 *   u8  present[52]@ +0x104  (channel bound only if != 0)
 * Classic stream V#: base = vb->data + offset[ch], num_records = u32[vb+0x08] (ELEMENT count,
 * OOB_SELECT=0) -> there is NO byte-size bound, so every present channel's
 * offset + num_verts*stride MUST fit inside our allocation or the GPU reads past it! */
#define G6_FVF_NUM_CH               52u
#define G6_FVF_STRIDE_OFF           0xD0u
#define G6_FVF_PRESENT_OFF          0x104u
#define G6_MESH_MAX_SCAN_MODELS     16u
#define G6_MESH_MAX_SCAN_GEOMS      64u

/* .g6mesh binary header (0x90 = 144 bytes, followed by vb_data[vb_bytes] + mslt_data[mslt_bytes]) */
typedef struct {
    uint32_t magic;            /* +0x00: G6_MESH_MAGIC */
    uint32_t version;          /* +0x04: G6_MESH_VERSION (1) */
    uint64_t donor_hash;       /* +0x08: 64-bit Murmur3 target donor model hash */
    uint32_t num_verts;        /* +0x10 */
    uint32_t num_tris;         /* +0x14 */
    uint32_t num_meshlets;     /* +0x18 */
    uint32_t flags;            /* +0x1C: G6_MESH_FLAG_* */
    uint32_t vb_bytes;         /* +0x20: RAGE 9 VB byte size (multiple of 32) */
    uint32_t mslt_bytes;       /* +0x24: RAGE 9 MSLT byte size (multiple of 16) */
    uint32_t fvf_off[6];       /* +0x28: byte offsets of [pos, nrm, bw, bi, col, uv0] */
    float    cull_sphere[4];   /* +0x40: { cx, cy, cz, radius } */
    float    bb_min[4];        /* +0x50: { minX, minY, minZ, 0 } */
    float    bb_max[4];        /* +0x60: { maxX, maxY, maxZ, 0 } */
    char     name[32];         /* +0x70 */
} g6_mesh_hdr_t;

#ifdef __cplusplus
static_assert(sizeof(g6_mesh_hdr_t) == 0x90u, "g6_mesh_hdr_t size mismatch");
#else
_Static_assert(sizeof(g6_mesh_hdr_t) == 0x90u, "g6_mesh_hdr_t size mismatch");
#endif

/* Saved donor drawable state for 100% clean revert on unload or unmesh */
typedef struct {
    uint32_t active;
    uint32_t str_ref_handle;     /* CStreaming pin handle (0x0FFFFFFF = unpinned, bit 28 = pinned) */
    uint64_t donor_hash;
    uint64_t arch_ptr;
    uint64_t drw_ptr;
    uint64_t mdl_ptr;
    uint64_t geom_ptr;
    uint64_t vb_ptr;
    uint64_t vb_view_ptr;
    uint64_t fvf_ptr;
    uint64_t vb_vsharp_ptr;      /* original untouched stock bindless V# slot pointer */
    uint64_t mslt_ptr;
    uint64_t mbuf_ptr;
    uint64_t mbuf_view_ptr;
    uint64_t mbuf_vsharp_ptr;    /* original untouched stock bindless V# slot pointer */

    /* Allocated custom PS5 GPU buffers (freed via g6_gpu_free() / 0x0E7911C0 vtbl+0x10 on restore) */
    void    *alloc_vb;
    void    *alloc_mslt;

    /* Saved originals */
    uint64_t orig_vb_data;
    uint32_t orig_vb_cnt;
    uint32_t orig_vb_vsharp[4];
    uint32_t orig_fvf_all[G6_FVF_NUM_CH]; /* ALL 52 grcFvf channel offsets (we redirect unsupplied ones) */

    uint64_t orig_mslt_data;
    uint32_t orig_mslt_cnt;
    uint32_t orig_mslt_08;
    uint32_t orig_mslt_0c;
    uint32_t orig_mbuf_vsharp[4];

    uint16_t orig_vb_flags;
    uint16_t orig_mbuf_flags;
    uint16_t orig_gcnt10;
    uint16_t orig_gcnt36;
    float    orig_cull_sphere[4];
    float    orig_drw_min[4];
    float    orig_drw_max[4];
    float    orig_lod_thr0;
    float    orig_arch_min[4];
    float    orig_arch_max[4];
    float    orig_mdl_aabb[8];
    uint64_t orig_mdl_aabb_ptr;
    char     name[32];
} g6_mesh_backup_t;

/* Cross-process daemon <-> plugin mailbox for unlimited-size .g6mesh hot-loading!
 * Protocol:
 *   1. Loader writes hdr + cmd = G6_MMBOX_CMD_ALLOC (1) -> script thread allocates
 *      (vb_gpu_ptr, mslt_gpu_ptr) via GTA VI's unified GPU allocator and sets status = READY_COPY (1).
 *   2. Loader copies vb_data -> vb_gpu_ptr and mslt_data -> mslt_gpu_ptr via proc_write_rw,
 *      then sets cmd = G6_MMBOX_CMD_COMMIT (2).
 *   3. Script thread ensures donor model is resident (calls REQUEST_MODEL if needed), applies the
 *      live swap atomically, and sets status = DONE (2) (or ERROR < 0).
 *   4. Loader can also send cmd = G6_MMBOX_CMD_RESTORE (3) with hdr.donor_hash (or 0 = all). */
#define G6_MMBOX_MAGIC0             0x4D4D3647u /* "G6MM" */
#define G6_MMBOX_MAGIC1             0x424F5831u /* "BOX1" */
#define G6_MMBOX_CMD_NONE           0u
#define G6_MMBOX_CMD_ALLOC          1u
#define G6_MMBOX_CMD_COMMIT         2u
#define G6_MMBOX_CMD_RESTORE        3u

#define G6_MMBOX_ST_IDLE            0
#define G6_MMBOX_ST_READY_COPY      1
#define G6_MMBOX_ST_DONE            2
#define G6_MMBOX_ST_WAIT_MODEL      3
#define G6_MMBOX_ST_ERR_ALLOC      -1
#define G6_MMBOX_ST_ERR_DONOR      -2
#define G6_MMBOX_ST_ERR_SLOTS      -3
#define G6_MMBOX_ST_ERR_FORMAT     -4

typedef struct {
    uint32_t          magic0;
    uint32_t          magic1;
    volatile uint32_t cmd;
    volatile int32_t  status;
    volatile uint32_t seq;
    uint32_t          active_swaps;
    uint64_t          vb_gpu_ptr;
    uint64_t          mslt_gpu_ptr;
    g6_mesh_hdr_t     hdr;
} g6_mesh_mailbox_t;

/* ==================== GPU Unified Memory Allocator Helpers ==================== */

static inline void *g6_gpu_alloc(const gta6_api_t *api, size_t bytes) {
    if (!api || bytes == 0u || bytes > (16u * 1024u * 1024u)) return (void *)0;
    size_t sz = (bytes + 0x7Fu) & ~(size_t)0x7Fu;
    /* Use GTA VI's GAME_PHYSICAL unified CPU+GPU allocator (0x0E7911C0, mtype=0xB, prot=0xF3),
     * matching standard grcVertexBuffer allocations (~grcBuffer at 0x002F215B frees via 0x0E7911C0
     * normally, and via 0x0E7911B0 GAME_VIRTUAL only when buffer flags bit 1 is set). */
    uint64_t alloc = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + G6_GPU_ALLOC_ONION_RVA);
    if (!g6_pool_ptr_valid(alloc)) return (void *)0;
    uint64_t vtbl = *(const volatile uint64_t *)(uintptr_t)alloc;
    if (!g6_pool_ptr_valid(vtbl)) return (void *)0;
    typedef void *(*alloc_fn_t)(void *, size_t, size_t);
    alloc_fn_t fn = *(const volatile alloc_fn_t *)(uintptr_t)vtbl;
    if (!g6_pool_ptr_valid((uint64_t)(uintptr_t)fn)) return (void *)0;
    void *p = fn((void *)(uintptr_t)alloc, sz, 0x80u);
    return g6_pool_ptr_valid((uint64_t)(uintptr_t)p) ? p : (void *)0;
}

static inline void g6_gpu_free(const gta6_api_t *api, void *ptr) {
    if (!api || !g6_pool_ptr_valid((uint64_t)(uintptr_t)ptr)) return;
    /* Buffers from g6_gpu_alloc() live in the 0x0E7911C0 Onion GPU heap and MUST be freed
     * via alloc->vtbl[2](alloc, ptr) (+0x10), matching ~grcVertexBuffer (0x002F2180). */
    uint64_t alloc = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + G6_GPU_ALLOC_ONION_RVA);
    if (!g6_pool_ptr_valid(alloc)) return;
    uint64_t vtbl = *(const volatile uint64_t *)(uintptr_t)alloc;
    if (!g6_pool_ptr_valid(vtbl)) return;
    typedef void (*free_fn_t)(void *, void *);
    free_fn_t fn = *(const volatile free_fn_t *)(uintptr_t)(vtbl + 0x10u);
    if (!g6_pool_ptr_valid((uint64_t)(uintptr_t)fn)) return;
    fn((void *)(uintptr_t)alloc, ptr);
}

static inline uint32_t g6_get_streaming_index(const gta6_api_t *api, uint64_t arch) {
    if (!api || !g6_pool_ptr_valid(arch)) return G6_STR_REF_INVALID;
    uint32_t slot  = (*(const volatile uint32_t *)(uintptr_t)(arch + 0x58u)) & 0x3FFFFFu;
    uint32_t dtype = (*(const volatile uint16_t *)(uintptr_t)(arch + 0x84u)) & 7u;
    if (slot == 0x3FFFFFu) return G6_STR_REF_INVALID;
    uint64_t store_rva = (dtype == 2u) ? G6_DRAWABLE_STORE_RVA
                       : (dtype == 1u) ? G6_FRAGMENT_STORE_RVA
                       : (dtype == 3u) ? G6_DWD_STORE_RVA : 0ULL;
    if (!store_rva) return G6_STR_REF_INVALID;
    uint32_t base_idx = *(const volatile uint32_t *)(uintptr_t)(api->eboot_base + store_rva + 0x08u);
    return (base_idx + slot) & G6_STR_REF_INVALID;
}

static inline void g6_streaming_set_ref(const gta6_api_t *api, uint32_t *handle_slot,
                                        uint32_t str_idx, uint32_t flags) {
    if (!api || !handle_slot) return;
    typedef void (*set_ref_fn_t)(uint32_t *, uint32_t, uint32_t);
    ((set_ref_fn_t)(uintptr_t)(api->eboot_base + G6_FN_STR_SET_REF_RVA))(handle_slot, str_idx, flags);
}

/* ==================== Archetype & Drawable Resolution ==================== */

static inline uint64_t g6_find_archetype(const gta6_api_t *api, uint64_t model_hash) {
    uint64_t base = api->eboot_base;
    uint32_t nb = *(const volatile uint32_t *)(uintptr_t)(base + G6_ARCHETYPE_MAP_RVA + 4u);
    if (nb == 0u || nb > 65536u) return 0ULL;
    uint64_t entry = base + G6_ARCHETYPE_MAP_RVA + (model_hash % (uint64_t)nb) * 0x58ULL;

    uint32_t mid = 0x3FFFFFu;
    uint32_t cnt = *(const volatile uint32_t *)(uintptr_t)(entry + 0x0Cu);
    uint64_t keys = *(const volatile uint64_t *)(uintptr_t)(entry + 0x10u);
    uint64_t ids  = *(const volatile uint64_t *)(uintptr_t)(entry + 0x20u);
    if (cnt > 0u && cnt <= 4096u && g6_pool_ptr_valid(keys) && g6_pool_ptr_valid(ids)) {
        const volatile uint64_t *ka = (const volatile uint64_t *)(uintptr_t)keys;
        const volatile uint32_t *ia = (const volatile uint32_t *)(uintptr_t)ids;
        for (uint32_t i = 0u; i < cnt; ++i) {
            if (ka[i] == model_hash) { mid = ia[i]; break; }
        }
    }
    if ((mid & 0x3FFFFFu) == 0x3FFFFFu) return 0ULL;
    uint32_t idx = mid & 0x3FFFFFu;

    uint64_t bmp  = *(const volatile uint64_t *)(uintptr_t)(base + G6_ARCHETYPE_POOL_BMP_RVA);
    uint64_t pool = *(const volatile uint64_t *)(uintptr_t)(base + G6_ARCHETYPE_POOL_BASE_RVA);
    uint32_t str  = *(const volatile uint32_t *)(uintptr_t)(base + G6_ARCHETYPE_POOL_STR_RVA);
    if (!g6_pool_ptr_valid(bmp) || !g6_pool_ptr_valid(pool) || str < 8u || str > 256u) return 0ULL;
    uint8_t b = *(const volatile uint8_t *)(uintptr_t)(bmp + (idx >> 3));
    if (((b >> (idx & 7u)) & 1u) == 0u) return 0ULL;
    uint64_t arch = *(const volatile uint64_t *)(uintptr_t)(pool + (uint64_t)idx * (uint64_t)str);
    return g6_pool_ptr_valid(arch) ? arch : 0ULL;
}

static inline uint64_t g6_resolve_drawable(const gta6_api_t *api, uint64_t arch) {
    if (!g6_pool_ptr_valid(arch)) return 0ULL;
    uint64_t base = api->eboot_base;
    uint32_t slot  = (*(const volatile uint32_t *)(uintptr_t)(arch + 0x58u)) & 0x3FFFFFu;
    uint16_t flags = *(const volatile uint16_t *)(uintptr_t)(arch + 0x84u);
    uint8_t  didx  = *(const volatile uint8_t  *)(uintptr_t)(arch + 0x82u);
    uint32_t dtype = flags & 7u;
    if (slot == 0x3FFFFFu) return 0ULL;

    uint64_t store_rva = 0ULL;
    if (dtype == 2u) store_rva = G6_DRAWABLE_STORE_RVA;
    else if (dtype == 1u) store_rva = G6_FRAGMENT_STORE_RVA;
    else if (dtype == 3u) store_rva = G6_DWD_STORE_RVA;
    else return 0ULL;

    uint64_t pbase = *(const volatile uint64_t *)(uintptr_t)(base + store_rva + 0x38u);
    uint32_t isz   = *(const volatile uint32_t *)(uintptr_t)(base + store_rva + 0x40u);
    uint64_t vbmp  = *(const volatile uint64_t *)(uintptr_t)(base + store_rva + 0x58u);
    if (!g6_pool_ptr_valid(pbase) || !g6_pool_ptr_valid(vbmp) || isz < 8u || isz > 512u) return 0ULL;
    if (((*(const volatile uint8_t *)(uintptr_t)(vbmp + (slot >> 3)) >> (slot & 7u)) & 1u) == 0u)
        return 0ULL;

    uint64_t obj = *(const volatile uint64_t *)(uintptr_t)(pbase + (uint64_t)slot * (uint64_t)isz);
    if (!g6_pool_ptr_valid(obj)) return 0ULL;

    uint64_t drw = 0ULL;
    if (dtype == 2u) {
        drw = obj;
    } else if (dtype == 1u) {
        drw = *(const volatile uint64_t *)(uintptr_t)(obj + 0x18u);
    } else if (dtype == 3u) {
        uint64_t arr = *(const volatile uint64_t *)(uintptr_t)(obj + 0x30u);
        if (g6_pool_ptr_valid(arr))
            drw = *(const volatile uint64_t *)(uintptr_t)(arr + (uint64_t)didx * 8ULL);
    }
    if (!g6_pool_ptr_valid(drw)) return 0ULL;
    uint64_t vt = *(const volatile uint64_t *)(uintptr_t)drw;
    if (vt != base + G6_VTBL_GTA_DRAWABLE_RVA && vt != base + G6_VTBL_RMC_DRAWABLE_RVA)
        return 0ULL;
    return drw;
}

static inline int g6_mesh_f32_finite(float f) {
    uint32_t u = 0u;
    __builtin_memcpy(&u, &f, sizeof(u));
    return ((u >> 23) & 0xFFu) != 0xFFu;
}

static inline int g6_mesh_validate_hdr(const g6_mesh_hdr_t *hdr) {
    if (!hdr || hdr->magic != G6_MESH_MAGIC || hdr->version != G6_MESH_VERSION ||
        hdr->vb_bytes < 0xA0u || hdr->vb_bytes > (16u * 1024u * 1024u) || (hdr->vb_bytes & 0x1Fu) != 0u ||
        hdr->mslt_bytes < 0x20u || hdr->mslt_bytes > (16u * 1024u * 1024u) || (hdr->mslt_bytes & 3u) != 0u ||
        hdr->num_verts == 0u || hdr->num_verts > 65535u ||
        hdr->num_tris == 0u  || hdr->num_tris > 65535u ||
        hdr->num_meshlets == 0u || hdr->num_meshlets > 2048u)
        return G6_MMBOX_ST_ERR_FORMAT;
    static const uint32_t STREAM_STRIDES[6] = { 8u, 4u, 4u, 4u, 4u, 4u };
    for (int i = 0; i < 6; ++i) {
        /* VB header word = ((fvf_off >> 1) << 8) | fmt: 24-bit field -> fvf_off must be < 0x2000000 */
        uint64_t end_off = (uint64_t)hdr->fvf_off[i] + (uint64_t)hdr->num_verts * (uint64_t)STREAM_STRIDES[i];
        if ((hdr->fvf_off[i] & 0x1Fu) != 0u || hdr->fvf_off[i] < 0x80u ||
            hdr->fvf_off[i] >= 0x2000000u || end_off > (uint64_t)hdr->vb_bytes)
            return G6_MMBOX_ST_ERR_FORMAT;
    }
    uint64_t min_mslt = 12ULL + (uint64_t)hdr->num_meshlets * 16ULL +
                        (uint64_t)hdr->num_tris * 4ULL + (uint64_t)hdr->num_verts * 2ULL;
    if ((uint64_t)hdr->mslt_bytes < min_mslt)
        return G6_MMBOX_ST_ERR_FORMAT;
    for (int i = 0; i < 4; ++i) {
        if (!g6_mesh_f32_finite(hdr->cull_sphere[i])) return G6_MMBOX_ST_ERR_FORMAT;
    }
    if (hdr->cull_sphere[3] < 0.0f) return G6_MMBOX_ST_ERR_FORMAT;
    for (int i = 0; i < 3; ++i) {
        if (!g6_mesh_f32_finite(hdr->bb_min[i]) || !g6_mesh_f32_finite(hdr->bb_max[i]) ||
            hdr->bb_min[i] > hdr->bb_max[i])
            return G6_MMBOX_ST_ERR_FORMAT;
    }
    return 0;
}

/* Allocate a fresh 16-byte bindless V# descriptor slot from GTA VI's global descriptor heap
 * ([0x0E7911A0]) via 0x0011FFF0 (mutex-protected on 0x0E3BECB0). Editing an existing live V#
 * slot in place races against in-flight GPU frames that already baked its bindless index with
 * the donor's triangle/meshlet counts (causing hard RDNA2 GPU hangs). Always write a fresh slot
 * and atomically swap view+0x18 instead! */
static inline uint64_t g6_vsharp_alloc(const gta6_api_t *api) {
    if (!api) return 0ULL;
    uint64_t base = api->eboot_base;
    uint32_t head = *(const volatile uint32_t *)(uintptr_t)(base + G6_VSHARP_POOL_HEAD_RVA);
    uint32_t cap  = *(const volatile uint32_t *)(uintptr_t)(base + G6_VSHARP_POOL_CAP_RVA);
    if (cap == 0u || head == cap) return 0ULL;
    typedef void *(*vs_alloc_fn_t)(void);
    void *p = ((vs_alloc_fn_t)(uintptr_t)(base + G6_FN_VSHARP_ALLOC_RVA))();
    uint64_t addr = (uint64_t)(uintptr_t)p;
    if (!g6_pool_ptr_valid(addr)) return 0ULL;
    uint64_t heap_base = *(const volatile uint64_t *)(uintptr_t)(base + G6_VSHARP_HEAP_BASE_RVA);
    if (!g6_pool_ptr_valid(heap_base) || addr < heap_base) return 0ULL;
    uint64_t delta = addr - heap_base;
    if ((delta & 0xFu) != 0u || (delta >> 4) >= 0x00FFFFFFULL) return 0ULL;
    return addr;
}

/* Write back + invalidate every CPU cache line of [p, p+len) and wait for completion.
 * The loader fills our buffers through the KERNEL's write-back direct-map alias
 * (mdbg_copyin / kernel_proc_copyin), so dirty lines can sit in the Zen 2 caches under a
 * different virtual alias than GTA VI's 0x0E7911C0 mapping. CLFLUSH acts on the PHYSICAL line
 * regardless of which alias dirtied it, and "the memory attribute of the page has no effect"
 * (Intel SDM / AMD APM), so it is correct for WB, WC and UC mappings alike and is unprivileged.
 * Never use a volatile read-modify-write instead: through a WC/UC alias that READ can hit
 * stale DRAM and write the stale bytes back over the loader's data!
 * Inline asm (not __builtin_ia32_clflush) so no target-feature flags are required. */
static inline void g6_cpu_flush_range(const void *p, size_t len) {
    if (!p || len == 0u) return;
    uintptr_t a   = (uintptr_t)p & ~(uintptr_t)63u;
    uintptr_t end = (uintptr_t)p + len;
    __asm__ __volatile__("mfence" ::: "memory");
    for (; a < end; a += 64u) {
        __asm__ __volatile__("clflush (%0)" :: "r"(a) : "memory");
    }
    __asm__ __volatile__("mfence" ::: "memory");
}

/* Write a 16-byte RDNA2 V# descriptor and flush its cache line so the GPU sees all 4 words. */
static inline void g6_write_vsharp_raw(uint64_t vsharp_ptr, uint32_t w0, uint32_t w1,
                                       uint32_t w2, uint32_t w3) {
    volatile uint32_t *vs = (volatile uint32_t *)(uintptr_t)vsharp_ptr;
    vs[0] = w0;
    vs[1] = w1;
    vs[2] = w2;
    vs[3] = w3;
    g6_cpu_flush_range((const void *)(uintptr_t)vsharp_ptr, 16u);
}

static inline void g6_write_vsharp_preserve(uint64_t vsharp_ptr, uint64_t buf_addr,
                                            uint32_t byte_len, uint32_t orig_w1, uint32_t orig_w3) {
    /* GTA VI's own convention (eboot 0x002F3FD0 / 0x0012A387): OOB_SELECT (w3[29:28]) == 3 is a
     * RAW V# whose num_records is in BYTES (game writes count*es with w3=0x30005004); otherwise
     * it is a structured V# whose num_records is an element count. Never over-report either. */
    uint32_t stride  = (orig_w1 >> 16) & 0x3FFFu;
    uint32_t raw     = ((orig_w3 >> 28) & 3u) == 3u;
    uint32_t num_rec = (stride > 1u && !raw) ? (byte_len / stride) : byte_len;
    uint32_t w0      = (uint32_t)(buf_addr & 0xFFFFFFFFULL);
    uint32_t w1      = (orig_w1 & 0xFFFF0000u) | (uint32_t)((buf_addr >> 32) & 0xFFFFULL);
    g6_write_vsharp_raw(vsharp_ptr, w0, w1, num_rec, orig_w3);
}

static inline void g6_write_vsharp(uint64_t vsharp_ptr, uint64_t buf_addr, uint32_t byte_len) {
    g6_write_vsharp_preserve(vsharp_ptr, buf_addr, byte_len, 0x00010000u, 0x30005004u);
}

/* ==================== Live Mesh Swap & Clean Restore ==================== */

/* Restore a previously swapped donor drawable to its exact original Rockstar state and free GPU buffers. */
static inline int g6_mesh_buf_elem_count(uint64_t buf_ptr, uint32_t byte_len, uint32_t *out_cnt) {
    uint32_t es = (uint32_t)(*(const volatile uint16_t *)(uintptr_t)(buf_ptr + 0x0Cu)) & 0xFFFu;
    if (es == 0u || (byte_len % es) != 0u) return -1;
    *out_cnt = byte_len / es;
    return 0;
}

static inline void g6_mesh_restore(const gta6_api_t *api, g6_mesh_backup_t *bk) {
    if (!bk || !bk->active) return;

    /* Re-verify the drawable is still resident before patching back */
    uint64_t cur_drw = g6_resolve_drawable(api, bk->arch_ptr);
    if (cur_drw == bk->drw_ptr && g6_pool_ptr_valid(bk->vb_ptr) && g6_pool_ptr_valid(bk->mbuf_ptr)) {
        /* Atomically switch view+0x18 back to the UNTOUCHED stock bindless V# slots first
         * (never mutate a live V# slot in place: in-flight GPU frames keep reading valid data). */
        if (g6_pool_ptr_valid(bk->vb_view_ptr) && g6_pool_ptr_valid(bk->vb_vsharp_ptr)) {
            *(volatile uint64_t *)(uintptr_t)(bk->vb_view_ptr + 0x18u) = bk->vb_vsharp_ptr;
        }
        if (g6_pool_ptr_valid(bk->mbuf_view_ptr) && g6_pool_ptr_valid(bk->mbuf_vsharp_ptr)) {
            *(volatile uint64_t *)(uintptr_t)(bk->mbuf_view_ptr + 0x18u) = bk->mbuf_vsharp_ptr;
        }
        __atomic_thread_fence(__ATOMIC_SEQ_CST);

        if (g6_pool_ptr_valid(bk->fvf_ptr)) {
            volatile uint32_t *offs = (volatile uint32_t *)(uintptr_t)bk->fvf_ptr;
            for (uint32_t ch = 0u; ch < G6_FVF_NUM_CH; ++ch) offs[ch] = bk->orig_fvf_all[ch];
        }
        *(volatile uint32_t *)(uintptr_t)(bk->vb_ptr + 0x08u) = bk->orig_vb_cnt;
        *(volatile uint64_t *)(uintptr_t)(bk->vb_ptr + 0x18u) = bk->orig_vb_data;

        *(volatile uint32_t *)(uintptr_t)(bk->mbuf_ptr + 0x08u) = bk->orig_mslt_cnt;
        *(volatile uint64_t *)(uintptr_t)(bk->mbuf_ptr + 0x18u) = bk->orig_mslt_data;
        *(volatile uint32_t *)(uintptr_t)(bk->mslt_ptr + 0x08u) = bk->orig_mslt_08;
        *(volatile uint32_t *)(uintptr_t)(bk->mslt_ptr + 0x0Cu) = bk->orig_mslt_0c;

        *(volatile uint16_t *)(uintptr_t)(bk->mdl_ptr + 0x10u) = bk->orig_gcnt10;
        if (g6_pool_ptr_valid(bk->orig_mdl_aabb_ptr)) {
            api->memcpy_fn((void *)(uintptr_t)bk->orig_mdl_aabb_ptr, bk->orig_mdl_aabb, sizeof(bk->orig_mdl_aabb));
        }

        api->memcpy_fn((void *)(uintptr_t)(bk->drw_ptr + 0x20u), bk->orig_cull_sphere, 16u);
        api->memcpy_fn((void *)(uintptr_t)(bk->drw_ptr + 0x30u), bk->orig_drw_min, 16u);
        api->memcpy_fn((void *)(uintptr_t)(bk->drw_ptr + 0x40u), bk->orig_drw_max, 16u);
        *(volatile float *)(uintptr_t)(bk->drw_ptr + 0x70u) = bk->orig_lod_thr0;

        api->memcpy_fn((void *)(uintptr_t)(bk->arch_ptr + 0x30u), bk->orig_arch_min, 16u);
        api->memcpy_fn((void *)(uintptr_t)(bk->arch_ptr + 0x40u), bk->orig_arch_max, 16u);
    }

    /* Swap back pointers FIRST, fence, THEN release CStreaming pin so eviction can only ever
     * destroy stock Rockstar buffers (never our Onion GPU buffers!). */
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if ((bk->str_ref_handle & 0x10000000u) != 0u) {
        g6_streaming_set_ref(api, &bk->str_ref_handle, G6_STR_REF_INVALID, 0u);
    }
    bk->active = 0u;
}

static inline void g6_mesh_restore_and_take_bufs(const gta6_api_t *api, g6_mesh_backup_t *bk,
                                                 void **out_vb, void **out_mslt) {
    if (out_vb)   *out_vb   = (void *)0;
    if (out_mslt) *out_mslt = (void *)0;
    if (!api || !bk || !bk->active) return;
    /* ~grcBuffer only frees +0x18 when flags bit 2 (0x4) is set; stock resource VBs have 0x1601
     * (bit 2 == 0), so we still own alloc_vb/alloc_mslt even if evicted. */
    uint64_t cur_drw = g6_resolve_drawable(api, bk->arch_ptr);
    if (cur_drw == bk->drw_ptr || (bk->orig_vb_flags & 4u) == 0u) {
        if (out_vb) *out_vb = bk->alloc_vb;
    }
    if (cur_drw == bk->drw_ptr || (bk->orig_mbuf_flags & 4u) == 0u) {
        if (out_mslt) *out_mslt = bk->alloc_mslt;
    }
    bk->alloc_vb   = (void *)0;
    bk->alloc_mslt = (void *)0;
    g6_mesh_restore(api, bk);
}

/* Returns 1 if ANY other geometry of ANY lod0 model shares the grmGeometry, grcVertexBuffer,
 * grcFvf, MSLT or MSLT grcBuffer object we are about to mutate. grmModel::Draw 0x084E2CB0 walks
 * geoms[0..u16(mdl+0x36)) WITHOUT checking mdl+0x10, so every sibling geometry keeps drawing
 * with its own buffers; if it shared one of ours it would read OUR offsets/counts against ITS
 * buffer (or vice versa) -> out-of-bounds GPU fetch. */
static inline int g6_mesh_donor_shares_objects(const gta6_api_t *api, uint64_t models_ptr,
                                               uint16_t model_cnt, uint64_t geom, uint64_t vb,
                                               uint64_t fvf, uint64_t mslt, uint64_t mbuf) {
    uint64_t base = api->eboot_base;
    uint32_t nm = model_cnt < G6_MESH_MAX_SCAN_MODELS ? model_cnt : G6_MESH_MAX_SCAN_MODELS;
    for (uint32_t m = 0u; m < nm; ++m) {
        uint64_t md = *(const volatile uint64_t *)(uintptr_t)(models_ptr + (uint64_t)m * 8u);
        if (!g6_pool_ptr_valid(md) || *(const volatile uint64_t *)(uintptr_t)md != base + G6_VTBL_GRM_MODEL_RVA)
            continue;
        uint64_t gp = *(const volatile uint64_t *)(uintptr_t)(md + 0x08u);
        uint32_t ng = *(const volatile uint16_t *)(uintptr_t)(md + 0x36u); /* never mutated by us */
        if (!g6_pool_ptr_valid(gp)) continue;
        if (ng > G6_MESH_MAX_SCAN_GEOMS) ng = G6_MESH_MAX_SCAN_GEOMS;
        for (uint32_t j = 0u; j < ng; ++j) {
            uint64_t g = *(const volatile uint64_t *)(uintptr_t)(gp + (uint64_t)j * 8u);
            if (g == geom) {
                if (m == 0u && j == 0u) continue;
                return 1;
            }
            if (!g6_pool_ptr_valid(g) || *(const volatile uint64_t *)(uintptr_t)g != base + G6_VTBL_GRM_GEOM_RVA)
                continue;
            uint64_t gvb   = *(const volatile uint64_t *)(uintptr_t)(g + 0x08u);
            uint64_t gmslt = *(const volatile uint64_t *)(uintptr_t)(g + 0x40u);
            if (gvb == vb || gmslt == mslt) return 1;
            if (g6_pool_ptr_valid(gvb) && *(const volatile uint64_t *)(uintptr_t)(gvb + 0x40u) == fvf) return 1;
            if (g6_pool_ptr_valid(gmslt) && *(const volatile uint64_t *)(uintptr_t)gmslt == mbuf) return 1;
        }
    }
    return 0;
}

/* Apply a custom pre-uploaded (vb_gpu, mslt_gpu) RAGE 9 mesh onto donor model `hdr->donor_hash`.
 * If replacing an already-active slot, the old GPU buffers are returned in out_old_vb/out_old_mslt
 * so the caller can defer g6_gpu_free() by >= 8 frames after GPU completion.
 * Returns 0 on success, <0 on error (caller frees vb_gpu/mslt_gpu on failure). */
static inline int g6_mesh_apply_buffers(const gta6_api_t *api, const g6_mesh_hdr_t *hdr,
                                        void *vb_gpu, void *mslt_gpu, g6_mesh_backup_t *bk,
                                        void **out_old_vb, void **out_old_mslt) {
    if (out_old_vb)   *out_old_vb   = (void *)0;
    if (out_old_mslt) *out_old_mslt = (void *)0;
    if (!api || !bk || !g6_pool_ptr_valid((uint64_t)(uintptr_t)vb_gpu) ||
        !g6_pool_ptr_valid((uint64_t)(uintptr_t)mslt_gpu))
        return G6_MMBOX_ST_ERR_FORMAT;
    if (g6_mesh_validate_hdr(hdr) != 0)
        return G6_MMBOX_ST_ERR_FORMAT;
    if (bk->active && bk->donor_hash != hdr->donor_hash)
        return G6_MMBOX_ST_ERR_SLOTS;

    uint64_t base = api->eboot_base;
    uint64_t arch = g6_find_archetype(api, hdr->donor_hash);
    uint64_t drw  = g6_resolve_drawable(api, arch);
    if (!drw) return G6_MMBOX_ST_ERR_DONOR;

    uint64_t lod0 = *(const volatile uint64_t *)(uintptr_t)(drw + 0x50u);
    if (!g6_pool_ptr_valid(lod0)) return G6_MMBOX_ST_ERR_DONOR;
    uint64_t models_ptr = *(const volatile uint64_t *)(uintptr_t)lod0;
    uint16_t model_cnt  = *(const volatile uint16_t *)(uintptr_t)(lod0 + 8u);
    if (!g6_pool_ptr_valid(models_ptr) || model_cnt == 0u) return G6_MMBOX_ST_ERR_DONOR;
    uint64_t mdl = *(const volatile uint64_t *)(uintptr_t)models_ptr;
    if (!g6_pool_ptr_valid(mdl) || *(const volatile uint64_t *)(uintptr_t)mdl != base + G6_VTBL_GRM_MODEL_RVA)
        return G6_MMBOX_ST_ERR_DONOR;

    uint64_t geoms_ptr = *(const volatile uint64_t *)(uintptr_t)(mdl + 0x08u);
    uint16_t gcnt10    = *(const volatile uint16_t *)(uintptr_t)(mdl + 0x10u);
    if (!g6_pool_ptr_valid(geoms_ptr) || gcnt10 == 0u) return G6_MMBOX_ST_ERR_DONOR;
    uint64_t geom = *(const volatile uint64_t *)(uintptr_t)geoms_ptr;
    if (!g6_pool_ptr_valid(geom) || *(const volatile uint64_t *)(uintptr_t)geom != base + G6_VTBL_GRM_GEOM_RVA)
        return G6_MMBOX_ST_ERR_DONOR;

    uint64_t vb   = *(const volatile uint64_t *)(uintptr_t)(geom + 0x08u);
    uint64_t mslt = *(const volatile uint64_t *)(uintptr_t)(geom + 0x40u);
    if (!g6_pool_ptr_valid(vb) || !g6_pool_ptr_valid(mslt) ||
        *(const volatile uint64_t *)(uintptr_t)vb != base + G6_VTBL_GRC_VB_RVA)
        return G6_MMBOX_ST_ERR_DONOR;

    uint64_t orig_vdata = *(const volatile uint64_t *)(uintptr_t)(vb + 0x18u);
    uint64_t vb_view    = *(const volatile uint64_t *)(uintptr_t)(vb + 0x28u);
    uint64_t fvf        = *(const volatile uint64_t *)(uintptr_t)(vb + 0x40u);
    uint64_t mbuf       = *(const volatile uint64_t *)(uintptr_t)(mslt + 0x00u);
    if (!g6_pool_ptr_valid(orig_vdata) || !g6_pool_ptr_valid(fvf) || !g6_pool_ptr_valid(mbuf))
        return G6_MMBOX_ST_ERR_DONOR;
    uint64_t mbuf_view  = *(const volatile uint64_t *)(uintptr_t)(mbuf + 0x28u);

    uint64_t vb_vsharp = g6_pool_ptr_valid(vb_view)
        ? *(const volatile uint64_t *)(uintptr_t)(vb_view + 0x18u) : 0ULL;
    uint64_t mb_vsharp = g6_pool_ptr_valid(mbuf_view)
        ? *(const volatile uint64_t *)(uintptr_t)(mbuf_view + 0x18u) : 0ULL;

    /* Compute exact element counts from each donor buffer's +0x0C element stride BEFORE any writes! */
    uint32_t new_vb_cnt = 0u, new_mslt_cnt = 0u;
    if (g6_mesh_buf_elem_count(vb, hdr->vb_bytes, &new_vb_cnt) != 0 ||
        g6_mesh_buf_elem_count(mbuf, hdr->mslt_bytes, &new_mslt_cnt) != 0)
        return G6_MMBOX_ST_ERR_FORMAT;

    if (g6_mesh_donor_shares_objects(api, models_ptr, model_cnt, geom, vb, fvf, mslt, mbuf))
        return G6_MMBOX_ST_ERR_DONOR;

    static const uint8_t FVF_CHS[6]   = { 0u, 4u, 16u, 20u, 24u, 28u };

    /* Plan EVERY present grcFvf channel's new offset BEFORE any write, bounds-checked against the
     * donor's real per-channel stride (fvf+0xD0+ch). Channels the .g6mesh does not supply
     * (tangent, uv1, ...) are redirected to an in-bounds stream instead of keeping the donor's
     * stock offset, which can lie far past our (smaller) allocation -> GPU page fault. */
    uint32_t new_fvf[G6_FVF_NUM_CH];
    {
        const volatile uint8_t *f8 = (const volatile uint8_t *)(uintptr_t)fvf;
        for (uint32_t ch = 0u; ch < G6_FVF_NUM_CH; ++ch) {
            new_fvf[ch] = 0u;
            if (f8[G6_FVF_PRESENT_OFF + ch] == 0u) continue;
            uint32_t s    = f8[G6_FVF_STRIDE_OFF + ch];
            uint64_t need = s ? (uint64_t)hdr->num_verts * (uint64_t)s : 16ULL;
            int sup = -1;
            for (int i = 0; i < 6; ++i) {
                if (FVF_CHS[i] == ch) { sup = i; break; }
            }
            if (sup >= 0) {
                if ((uint64_t)hdr->fvf_off[sup] + need > (uint64_t)hdr->vb_bytes)
                    return G6_MMBOX_ST_ERR_FORMAT;
                new_fvf[ch] = hdr->fvf_off[sup];
            } else {
                int found = 0;
                for (int i = 0; i < 6 && !found; ++i) {
                    if ((uint64_t)hdr->fvf_off[i] + need <= (uint64_t)hdr->vb_bytes) {
                        new_fvf[ch] = hdr->fvf_off[i];
                        found = 1;
                    }
                }
                if (!found) return G6_MMBOX_ST_ERR_FORMAT;
            }
        }
    }

    /* Preserve EVERY non-zero donor shader channel slot (0..22) in the 128-byte VB header!
     * Supplied slots (0=pos, 1=col, 2=nrm, 3=uv0, 6=bw, 8=bi) take our exact stream offsets;
     * extra donor channels (UV1-3 fmt 0x28, Col1-2 fmt 0x26, Tangent0-1 fmt 0x27, etc.) are
     * redirected to a matching in-bounds 4-byte stream instead of zeroed, preserving fmt tags! */
    const volatile uint32_t *orig_hdr = (const volatile uint32_t *)(uintptr_t)orig_vdata;
    volatile uint32_t *new_hdr = (volatile uint32_t *)vb_gpu;
    for (int s = 0; s < 23; ++s) {
        uint32_t oh = orig_hdr[s];
        if (oh == 0u) {
            new_hdr[s] = 0u;
            continue;
        }
        uint32_t fmt = oh & 0xFFu;
        uint32_t off = hdr->fvf_off[1]; /* safe 4B default: normal */
        if      (s == 0)                     off = hdr->fvf_off[0]; /* pos */
        else if (s == 2)                     off = hdr->fvf_off[1]; /* nrm */
        else if (s == 6)                     off = hdr->fvf_off[2]; /* bw  */
        else if (s == 8)                     off = hdr->fvf_off[3]; /* bi  */
        else if (s == 1 || fmt == 0x26u)     off = hdr->fvf_off[4]; /* col / extra col */
        else if (s == 3 || fmt == 0x28u)     off = hdr->fvf_off[5]; /* uv0 / extra uv  */
        /* Verified live on PS5 (cone, speargun, launcher): word = ((byte_offset >> 1) << 8) | fmt_byte */
        new_hdr[s] = ((off >> 1) << 8) | fmt;
    }
    /* Push the loader's kernel-alias writes AND our header writes out of every CPU cache level
     * before any V#/pointer can expose vb_gpu/mslt_gpu to the GPU (no-op cost if Onion-snooped). */
    g6_cpu_flush_range(vb_gpu, hdr->vb_bytes);
    g6_cpu_flush_range(mslt_gpu, hdr->mslt_bytes);

    /* Allocate BRAND-NEW 16-byte bindless V# slots from GTA VI's descriptor heap (0x0011FFF0)
     * BEFORE mutating any live drawable state! Never edit an existing live V# slot in place. */
    uint64_t new_vb_vsharp = g6_pool_ptr_valid(vb_vsharp) ? g6_vsharp_alloc(api) : 0ULL;
    uint64_t new_mb_vsharp = g6_pool_ptr_valid(mb_vsharp) ? g6_vsharp_alloc(api) : 0ULL;
    if ((g6_pool_ptr_valid(vb_vsharp) && !new_vb_vsharp) ||
        (g6_pool_ptr_valid(mb_vsharp) && !new_mb_vsharp))
        return G6_MMBOX_ST_ERR_ALLOC;

    /* Save donor state for clean restore (re-capture fresh backup if drawable evicted & re-streamed!) */
    if (bk->active && bk->drw_ptr == drw && bk->vb_ptr == vb && bk->mbuf_ptr == mbuf) {
        /* Hand previous GPU buffers back for deferred free after GPU finishes current frames */
        if (out_old_vb)   *out_old_vb   = bk->alloc_vb;
        if (out_old_mslt) *out_old_mslt = bk->alloc_mslt;
        bk->alloc_vb   = vb_gpu;
        bk->alloc_mslt = mslt_gpu;
    } else {
        if (bk->active) {
            /* If previous instance had resource flags (bit 2 == 0), ~grcBuffer did not free our
             * GPU buffers on eviction -> return them for deferred free so they don't leak. */
            if ((bk->orig_vb_flags & 4u) == 0u && out_old_vb)     *out_old_vb   = bk->alloc_vb;
            if ((bk->orig_mbuf_flags & 4u) == 0u && out_old_mslt) *out_old_mslt = bk->alloc_mslt;
            if ((bk->str_ref_handle & 0x10000000u) != 0u) {
                g6_streaming_set_ref(api, &bk->str_ref_handle, G6_STR_REF_INVALID, 0u);
            }
        }
        api->memset_fn(bk, 0, sizeof(*bk));
        bk->active          = 1u;
        bk->str_ref_handle  = G6_STR_REF_INVALID;
        bk->donor_hash      = hdr->donor_hash;
        bk->arch_ptr        = arch;
        bk->drw_ptr         = drw;
        bk->mdl_ptr         = mdl;
        bk->geom_ptr        = geom;
        bk->vb_ptr          = vb;
        bk->vb_view_ptr     = vb_view;
        bk->fvf_ptr         = fvf;
        bk->vb_vsharp_ptr   = vb_vsharp;
        bk->mslt_ptr        = mslt;
        bk->mbuf_ptr        = mbuf;
        bk->mbuf_view_ptr   = mbuf_view;
        bk->mbuf_vsharp_ptr = mb_vsharp;
        bk->alloc_vb        = vb_gpu;
        bk->alloc_mslt      = mslt_gpu;
        bk->orig_vb_flags   = *(const volatile uint16_t *)(uintptr_t)(vb + 0x10u);
        bk->orig_mbuf_flags = *(const volatile uint16_t *)(uintptr_t)(mbuf + 0x10u);

        /* Pin drawable in CStreaming BEFORE mutating any buffers so GTA VI cannot evict or
         * defragment it ~2-3 seconds after REQUEST_MODEL! */
        uint32_t sidx = g6_get_streaming_index(api, arch);
        if (sidx != G6_STR_REF_INVALID) {
            g6_streaming_set_ref(api, &bk->str_ref_handle, sidx, 0x21u);
        }

        bk->orig_vb_data = orig_vdata;
        bk->orig_vb_cnt  = *(const volatile uint32_t *)(uintptr_t)(vb + 0x08u);
        if (g6_pool_ptr_valid(vb_vsharp)) {
            const volatile uint32_t *vs = (const volatile uint32_t *)(uintptr_t)vb_vsharp;
            for (int i = 0; i < 4; ++i) bk->orig_vb_vsharp[i] = vs[i];
        }
        const volatile uint32_t *fo = (const volatile uint32_t *)(uintptr_t)fvf;
        for (uint32_t ch = 0u; ch < G6_FVF_NUM_CH; ++ch) bk->orig_fvf_all[ch] = fo[ch];

        bk->orig_mslt_data = *(const volatile uint64_t *)(uintptr_t)(mbuf + 0x18u);
        bk->orig_mslt_cnt  = *(const volatile uint32_t *)(uintptr_t)(mbuf + 0x08u);
        bk->orig_mslt_08   = *(const volatile uint32_t *)(uintptr_t)(mslt + 0x08u);
        bk->orig_mslt_0c   = *(const volatile uint32_t *)(uintptr_t)(mslt + 0x0Cu);
        if (g6_pool_ptr_valid(mb_vsharp)) {
            const volatile uint32_t *vs = (const volatile uint32_t *)(uintptr_t)mb_vsharp;
            for (int i = 0; i < 4; ++i) bk->orig_mbuf_vsharp[i] = vs[i];
        }

        bk->orig_gcnt10 = gcnt10;
        bk->orig_gcnt36 = *(const volatile uint16_t *)(uintptr_t)(mdl + 0x36u);
        uint64_t aabbs  = *(const volatile uint64_t *)(uintptr_t)(mdl + 0x18u);
        if (g6_pool_ptr_valid(aabbs)) {
            bk->orig_mdl_aabb_ptr = aabbs;
            api->memcpy_fn(bk->orig_mdl_aabb, (const void *)(uintptr_t)aabbs, sizeof(bk->orig_mdl_aabb));
        }

        api->memcpy_fn(bk->orig_cull_sphere, (const void *)(uintptr_t)(drw + 0x20u), 16u);
        api->memcpy_fn(bk->orig_drw_min,     (const void *)(uintptr_t)(drw + 0x30u), 16u);
        api->memcpy_fn(bk->orig_drw_max,     (const void *)(uintptr_t)(drw + 0x40u), 16u);
        bk->orig_lod_thr0 = *(const volatile float *)(uintptr_t)(drw + 0x70u);

        api->memcpy_fn(bk->orig_arch_min, (const void *)(uintptr_t)(arch + 0x30u), 16u);
        api->memcpy_fn(bk->orig_arch_max, (const void *)(uintptr_t)(arch + 0x40u), 16u);
    }
    api->memcpy_fn(bk->name, hdr->name, sizeof(bk->name));
    bk->name[sizeof(bk->name) - 1u] = '\0';

    /* Populate & cache-flush the brand-new bindless V# slots BEFORE anything references them! */
    if (new_vb_vsharp) {
        g6_write_vsharp_preserve(new_vb_vsharp, (uint64_t)(uintptr_t)vb_gpu, hdr->vb_bytes,
                                 bk->orig_vb_vsharp[1], bk->orig_vb_vsharp[3]);
    }
    if (new_mb_vsharp) {
        g6_write_vsharp_preserve(new_mb_vsharp, (uint64_t)(uintptr_t)mslt_gpu, hdr->mslt_bytes,
                                 bk->orig_mbuf_vsharp[1], bk->orig_mbuf_vsharp[3]);
    }

    /* Commit custom FVF offsets + buffer pointers/counts + fresh V# slot pointers! */
    volatile uint32_t *fo_w = (volatile uint32_t *)(uintptr_t)fvf;
    const volatile uint8_t *fmts = (const volatile uint8_t *)(uintptr_t)(fvf + G6_FVF_PRESENT_OFF);
    for (uint32_t ch = 0u; ch < G6_FVF_NUM_CH; ++ch) {
        if (fmts[ch] != 0u) fo_w[ch] = new_fvf[ch];
    }
    *(volatile uint64_t *)(uintptr_t)(vb + 0x18u) = (uint64_t)(uintptr_t)vb_gpu;
    *(volatile uint32_t *)(uintptr_t)(vb + 0x08u) = new_vb_cnt;

    *(volatile uint64_t *)(uintptr_t)(mbuf + 0x18u) = (uint64_t)(uintptr_t)mslt_gpu;
    *(volatile uint32_t *)(uintptr_t)(mbuf + 0x08u) = new_mslt_cnt;

    if (new_vb_vsharp && g6_pool_ptr_valid(vb_view)) {
        *(volatile uint64_t *)(uintptr_t)(vb_view + 0x18u) = new_vb_vsharp;
    }
    if (new_mb_vsharp && g6_pool_ptr_valid(mbuf_view)) {
        *(volatile uint64_t *)(uintptr_t)(mbuf_view + 0x18u) = new_mb_vsharp;
    }

    /* Triangle count is a 23-bit field: eboot 0x002F1689 `and ecx,0x7FFFFF` over u32[mslt+0x0A]
     * (draw count = tris*3 -> 0x0006E830), i.e. +0x0A,+0x0B AND bits 0..6 of +0x0C. Only bit 7
     * of +0x0C is a flag (0x002F0FF2 `and edx,[mslt+0x09]` & 0x80000000 -> V# index bit 31), so
     * preserve ONLY 0x80 of +0x0C (plus byte +0x0F): keeping the donor's bits 0..6 would add
     * (donor_bits << 16) triangles -> out-of-bounds MSLT/VB fetches on the GPU. */
    *(volatile uint32_t *)(uintptr_t)(mslt + 0x08u) =
        ((hdr->num_tris & 0xFFFFu) << 16) | (bk->orig_mslt_08 & 0x8000u) | (hdr->num_meshlets & 0x7FFFu);
    *(volatile uint32_t *)(uintptr_t)(mslt + 0x0Cu) =
        (bk->orig_mslt_0c & 0xFF000080u) | ((hdr->num_verts & 0xFFFFu) << 8);

    /* Hide extra donor sub-geometries via mdl+0x10 ONLY! NEVER lower mdl+0x36: grmModel::Draw
     * (0x084E2C7D -> 0x084E1F50) computes trailing-pass start = u16[mdl+0x36] - k, which turns
     * negative if mdl+0x36 < k and zero-extends to geoms[0xFFFFFFFF] (+32 GiB page fault!).
     * Lowering mdl+0x10 is memory-safe: 0x00313AE8 and 0x084E2062 gate geoms[i] on
     * i < u16[mdl+0x10] (+ null check); 0x084E2CB0 and 0x02BB3BA0 never read +0x10 and only
     * index geoms[] < u16[mdl+0x36], which still has all original (valid, untouched) entries.
     * NOTE: 0x084E2CB0 therefore still draws geoms[1..] with their STOCK buffers in that pass. */
    if (hdr->flags & G6_MESH_FLAG_SINGLE_GEOM) {
        *(volatile uint16_t *)(uintptr_t)(mdl + 0x10u) = 1u;
    } else {
        *(volatile uint16_t *)(uintptr_t)(mdl + 0x10u) = bk->orig_gcnt10;
    }

    /* Update culling bounds & publish LOD0 distance LAST so custom mesh renders cleanly! */
    api->memcpy_fn((void *)(uintptr_t)(drw + 0x20u), hdr->cull_sphere, 16u);
    api->memcpy_fn((void *)(uintptr_t)(drw + 0x30u), hdr->bb_min, 16u);
    api->memcpy_fn((void *)(uintptr_t)(drw + 0x40u), hdr->bb_max, 16u);

    api->memcpy_fn((void *)(uintptr_t)(arch + 0x30u), hdr->bb_min, 16u);
    api->memcpy_fn((void *)(uintptr_t)(arch + 0x40u), hdr->bb_max, 16u);
    if (g6_pool_ptr_valid(bk->orig_mdl_aabb_ptr)) {
        api->memcpy_fn((void *)(uintptr_t)bk->orig_mdl_aabb_ptr,        hdr->bb_min, 16u);
        api->memcpy_fn((void *)(uintptr_t)(bk->orig_mdl_aabb_ptr + 16), hdr->bb_max, 16u);
    }

    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    *(volatile float *)(uintptr_t)(drw + 0x70u) = 9999.0f;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    return 0;
}

/* SPDX-License-Identifier: MIT
 * mesh_importer.g6mod — Live Custom 3D Model (.obj -> .g6mesh) Importer for GTA VI PS5!
 *
 * Receives pre-compiled PS5 RAGE 9 Meshlet (MSLT) + 64-bit Quantized Vertex Buffer (.g6mesh)
 * models from ML6 Core (auto-scanned from /data/gta6_mods/meshes/ or USB, or pushed
 * live over LAN via `python3 tools/gta6_push.py <PS5_IP> mesh my_model.g6mesh`).
 *
 * Allocates unlimited-size 128-byte-aligned unified CPU+GPU memory via GTA VI's native
 * grcBuffer allocator (0x0E7911C0 / 0x0E7911B0), swaps up to 4 live donor drawables at once,
 * defers GPU buffer frees by 8 frames for command-buffer safety, and restores all stock
 * Rockstar models cleanly on Settings OFF or unload!
 */
#include <gta6/sdk.h>
#include <gta6/mesh_swap.h>

#define MAX_MESH_SWAPS  4u
#define MAX_RETIRE_BUFS 64u
#define RETIRE_TICKS    8u
/* A retired buffer that has aged >= (RETIRE_TICKS - RETIRE_EARLY_OK) game frames is past the
 * PS5's 2-3 frames of in-flight GPU command buffers and may be freed early when forced. */
#define RETIRE_EARLY_OK 4u

typedef struct {
    void    *ptr;
    uint32_t ticks_left;
} mi_retire_t;

typedef struct {
    /* Discoverable mailbox for ML6 Core daemon/standalone (preserved across Settings OFF/ON) */
    g6_mesh_mailbox_t mbox;

    /* Active custom mesh backups (for clean revert) */
    g6_mesh_backup_t  swaps[MAX_MESH_SWAPS];

    /* Snapshot of active staged allocation & pending commit (isolated from cross-process mailbox writes) */
    g6_mesh_hdr_t     pending_hdr;
    void             *staged_vb;
    void             *staged_mslt;
    uint32_t          staged_vb_bytes;
    uint32_t          staged_mslt_bytes;
    uint32_t          wait_model_ticks;
    uint32_t          pending_commit;
    uint64_t          quiesce_arch;
    uint64_t          quiesce_drw;
    float             quiesce_lod0;
    uint32_t          quiesce_ticks;
    uint32_t          quiesce_frame;
    uint32_t          last_game_frame;
    uint32_t          pause_retire_div;

    /* Deferred GPU frees (waits 8 rendered frames so PS5 GPU command buffers finish reading old buffers) */
    mi_retire_t       retire[MAX_RETIRE_BUFS];
} mi_state_t;

/* Compile-time magic so loader locates mailbox immediately even before first on_init() */
static mi_state_t g_mi = {
    .mbox = {
        .magic0 = G6_MMBOX_MAGIC0,
        .magic1 = G6_MMBOX_MAGIC1,
    }
};

static void mi_defer_free(const gta6_api_t *api, mi_state_t *st, void *ptr) {
    if (!ptr) return;
    uint32_t best_idx = 0u;
    uint32_t best_rem = 0xFFFFFFFFu;
    for (uint32_t i = 0u; i < MAX_RETIRE_BUFS; ++i) {
        if (st->retire[i].ptr == ptr) return; /* already queued: never double-free */
    }
    for (uint32_t i = 0u; i < MAX_RETIRE_BUFS; ++i) {
        if (!st->retire[i].ptr) {
            st->retire[i].ptr        = ptr;
            st->retire[i].ticks_left = RETIRE_TICKS;
            return;
        }
        if (st->retire[i].ticks_left < best_rem) {
            best_rem = st->retire[i].ticks_left;
            best_idx = i;
        }
    }
    /* Queue full: only evict an entry that is already past the GPU's in-flight window.
     * Otherwise LEAK the new buffer: a leak is recoverable, a GPU read of freed memory is not. */
    if (best_rem <= RETIRE_EARLY_OK) {
        g6_gpu_free(api, st->retire[best_idx].ptr);
        st->retire[best_idx].ptr        = ptr;
        st->retire[best_idx].ticks_left = RETIRE_TICKS;
    } else {
        api->log("[mesh_importer] retire queue full; leaking one GPU buffer instead of early free");
    }
}

static void mi_pump_retire(const gta6_api_t *api, const gta6_frame_t *fr, mi_state_t *st) {
    int advance = 0;
    if (!fr->paused) {
        if (fr->game_frame != st->last_game_frame) {
            st->last_game_frame = fr->game_frame;
            advance = 1;
        }
        st->pause_retire_div = 0u;
    } else if (++st->pause_retire_div >= 4u) {
        st->pause_retire_div = 0u;
        advance = 1;
    }
    if (!advance) return;
    for (uint32_t i = 0u; i < MAX_RETIRE_BUFS; ++i) {
        if (!st->retire[i].ptr) continue;
        if (st->retire[i].ticks_left > 0u) {
            st->retire[i].ticks_left--;
        } else {
            g6_gpu_free(api, st->retire[i].ptr);
            st->retire[i].ptr = (void *)0;
        }
    }
}

static void mi_cancel_quiesce(const gta6_api_t *api, mi_state_t *st) {
    if (st->quiesce_drw) {
        if (g6_resolve_drawable(api, st->quiesce_arch) == st->quiesce_drw) {
            *(volatile float *)(uintptr_t)(st->quiesce_drw + 0x70u) = st->quiesce_lod0;
        }
        st->quiesce_arch  = 0ULL;
        st->quiesce_drw   = 0ULL;
        st->quiesce_lod0  = 0.0f;
        st->quiesce_ticks = 0u;
    }
}

static void mi_drop_staged(const gta6_api_t *api, mi_state_t *st) {
    mi_cancel_quiesce(api, st);
    if (st->staged_vb) {
        mi_defer_free(api, st, st->staged_vb);
        st->staged_vb = (void *)0;
    }
    if (st->staged_mslt) {
        mi_defer_free(api, st, st->staged_mslt);
        st->staged_mslt = (void *)0;
    }
    st->staged_vb_bytes   = 0u;
    st->staged_mslt_bytes = 0u;
    st->mbox.vb_gpu_ptr   = 0ULL;
    st->mbox.mslt_gpu_ptr = 0ULL;
    st->pending_commit    = 0u;
    st->wait_model_ticks  = 0u;
}

static uint32_t mi_count_active(const mi_state_t *st) {
    uint32_t n = 0u;
    for (uint32_t i = 0u; i < MAX_MESH_SWAPS; ++i) {
        if (st->swaps[i].active) n++;
    }
    return n;
}

static int mi_find_or_alloc_slot(mi_state_t *st, uint64_t donor_hash) {
    int free_i = -1;
    for (uint32_t i = 0u; i < MAX_MESH_SWAPS; ++i) {
        if (st->swaps[i].active && st->swaps[i].donor_hash == donor_hash) return (int)i;
        if (!st->swaps[i].active && free_i < 0) free_i = (int)i;
    }
    return free_i;
}

static void mi_try_commit(const gta6_api_t *api, const gta6_frame_t *fr, mi_state_t *st) {
    const g6_mesh_hdr_t *hdr = &st->pending_hdr;
    void *vb   = st->staged_vb;
    void *mslt = st->staged_mslt;
    if (!vb || !mslt) {
        mi_drop_staged(api, st);
        __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_ERR_FORMAT, __ATOMIC_RELEASE);
        return;
    }

    /* Fast path: if donor drawable is already resident in DrawableStore/FragStore/DwdStore,
     * swap immediately even while the game is paused! */
    uint64_t resident_arch = g6_find_archetype(api, hdr->donor_hash);
    uint64_t resident_drw  = g6_resolve_drawable(api, resident_arch);
    if (!resident_drw) {
        if (fr->paused || !fr->local_ped) {
            /* Wait cleanly until unpaused so streaming can run */
            __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_WAIT_MODEL, __ATOMIC_RELEASE);
            return;
        }
        if (st->wait_model_ticks == 0u || !api->nat1(G6_NAT_HAS_MODEL_LOADED, hdr->donor_hash)) {
            if (st->wait_model_ticks == 0u) {
                api->nat1(G6_NAT_REQUEST_MODEL, hdr->donor_hash);
            }
        }
        /* Keep waiting until g6_resolve_drawable() publishes a valid drawable, even if
         * HAS_MODEL_LOADED flipped true a few ticks before DrawableStore populated. */
        if (++st->wait_model_ticks < 240u) {
            __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_WAIT_MODEL, __ATOMIC_RELEASE);
            return;
        }
        /* Timed out waiting for model stream */
        mi_drop_staged(api, st);
        __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_ERR_DONOR, __ATOMIC_RELEASE);
        return;
    }

    /* Quiesce the resident drawable (LOD0 cull distance = 0) for 6 rendered frames before
     * mutating buffers/FVF/MSLT/view+0x18 so every in-flight PS5 GPU command buffer referencing
     * the old donor finishes cleanly! */
    if (st->quiesce_drw != resident_drw) {
        mi_cancel_quiesce(api, st);
        st->quiesce_arch  = resident_arch;
        st->quiesce_drw   = resident_drw;
        st->quiesce_lod0  = *(const volatile float *)(uintptr_t)(resident_drw + 0x70u);
        st->quiesce_ticks = 6u;
        st->quiesce_frame = fr->game_frame;
        /* Set LOD0 threshold to -1e9f so even close-up/in-hand weapons (depth - radius <= 0)
         * fail vucomiss at eboot 0x08502D9C and stop recording LOD0 draws for 6 full frames! */
        *(volatile float *)(uintptr_t)(resident_drw + 0x70u) = -1.0e9f;
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_WAIT_MODEL, __ATOMIC_RELEASE);
        return;
    }
    if (st->quiesce_ticks > 0u) {
        if (fr->paused || fr->game_frame != st->quiesce_frame) {
            st->quiesce_frame = fr->game_frame;
            st->quiesce_ticks--;
        }
        if (st->quiesce_ticks > 0u) {
            __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_WAIT_MODEL, __ATOMIC_RELEASE);
            return;
        }
    }

    int slot = mi_find_or_alloc_slot(st, hdr->donor_hash);
    if (slot < 0) {
        mi_drop_staged(api, st);
        __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_ERR_SLOTS, __ATOMIC_RELEASE);
        return;
    }

    float saved_lod0 = st->quiesce_lod0;
    int was_active   = (st->swaps[slot].active && st->swaps[slot].drw_ptr == resident_drw);
    st->quiesce_arch = 0ULL;
    st->quiesce_drw  = 0ULL;
    st->quiesce_lod0 = 0.0f;

    void *old_vb = (void *)0, *old_mslt = (void *)0;
    int rc = g6_mesh_apply_buffers(api, hdr, vb, mslt, &st->swaps[slot], &old_vb, &old_mslt);
    if (rc != 0) {
        if (g6_resolve_drawable(api, resident_arch) == resident_drw) {
            *(volatile float *)(uintptr_t)(resident_drw + 0x70u) = saved_lod0;
        }
        mi_drop_staged(api, st);
        __atomic_store_n(&st->mbox.status, rc, __ATOMIC_RELEASE);
        return;
    }
    if (!was_active) {
        st->swaps[slot].orig_lod_thr0 = saved_lod0;
    }

    mi_defer_free(api, st, old_vb);
    mi_defer_free(api, st, old_mslt);
    st->staged_vb         = (void *)0;
    st->staged_mslt       = (void *)0;
    st->staged_vb_bytes   = 0u;
    st->staged_mslt_bytes = 0u;
    st->mbox.vb_gpu_ptr   = 0ULL;
    st->mbox.mslt_gpu_ptr = 0ULL;
    st->mbox.active_swaps = mi_count_active(st);
    st->pending_commit    = 0u;
    st->wait_model_ticks  = 0u;
    __atomic_fetch_add(&st->mbox.seq, 1u, __ATOMIC_RELEASE);
    __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_DONE, __ATOMIC_RELEASE);
    api->log("[mesh_importer] applied custom 3D .g6mesh live!");
    gta6_toast_show(api, "CUSTOM 3D MODEL",
                    st->swaps[slot].name[0] ? st->swaps[slot].name : "Custom .g6mesh loaded!", 3.0f);
}

static int mi_init(const gta6_api_t *api, void **ctx) {
    /* Initialize mailbox signature cleanly without wiping already-allocated swaps on re-enable */
    if (g_mi.mbox.magic0 != G6_MMBOX_MAGIC0 || g_mi.mbox.magic1 != G6_MMBOX_MAGIC1) {
        api->memset_fn(&g_mi, 0, sizeof(g_mi));
        g_mi.mbox.magic0 = G6_MMBOX_MAGIC0;
        g_mi.mbox.magic1 = G6_MMBOX_MAGIC1;
    }
    *ctx = &g_mi;
    api->log("[mesh_importer] ready (push .g6mesh via gta6_push.py mesh or /data/gta6_mods/meshes/)");
    return 0;
}

static void mi_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    mi_state_t *st = (mi_state_t *)ctx;
    mi_pump_retire(api, fr, st);

    /* Always poll mailbox commands BEFORE pending_commit so ALLOC/RESTORE can cancel a stalled stream wait */
    uint32_t cmd = __atomic_exchange_n(&st->mbox.cmd, G6_MMBOX_CMD_NONE, __ATOMIC_ACQ_REL);
    if (cmd == G6_MMBOX_CMD_ALLOC) {
        mi_drop_staged(api, st);
        g6_mesh_hdr_t req_hdr;
        api->memcpy_fn(&req_hdr, &st->mbox.hdr, sizeof(req_hdr));
        if (g6_mesh_validate_hdr(&req_hdr) != 0) {
            __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_ERR_FORMAT, __ATOMIC_RELEASE);
            return;
        }
        void *vb   = g6_gpu_alloc(api, req_hdr.vb_bytes);
        void *mslt = vb ? g6_gpu_alloc(api, req_hdr.mslt_bytes) : (void *)0;
        if (!vb || !mslt) {
            if (vb) g6_gpu_free(api, vb);
            __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_ERR_ALLOC, __ATOMIC_RELEASE);
            return;
        }
        st->staged_vb         = vb;
        st->staged_mslt       = mslt;
        st->staged_vb_bytes   = req_hdr.vb_bytes;
        st->staged_mslt_bytes = req_hdr.mslt_bytes;
        st->mbox.vb_gpu_ptr   = (uint64_t)(uintptr_t)vb;
        st->mbox.mslt_gpu_ptr = (uint64_t)(uintptr_t)mslt;
        __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_READY_COPY, __ATOMIC_RELEASE);
    } else if (cmd == G6_MMBOX_CMD_COMMIT) {
        api->memcpy_fn(&st->pending_hdr, &st->mbox.hdr, sizeof(st->pending_hdr));
        st->pending_hdr.name[sizeof(st->pending_hdr.name) - 1u] = '\0';
        if (!st->staged_vb || !st->staged_mslt ||
            st->pending_hdr.vb_bytes > st->staged_vb_bytes ||
            st->pending_hdr.mslt_bytes > st->staged_mslt_bytes ||
            g6_mesh_validate_hdr(&st->pending_hdr) != 0) {
            mi_drop_staged(api, st);
            __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_ERR_FORMAT, __ATOMIC_RELEASE);
            return;
        }
        st->wait_model_ticks = 0u;
        st->pending_commit   = 1u;
    } else if (cmd == G6_MMBOX_CMD_RESTORE) {
        uint64_t target = st->mbox.hdr.donor_hash;
        mi_drop_staged(api, st);
        for (uint32_t i = 0u; i < MAX_MESH_SWAPS; ++i) {
            if (st->swaps[i].active && (target == 0ULL || st->swaps[i].donor_hash == target)) {
                void *ov = (void *)0, *om = (void *)0;
                g6_mesh_restore_and_take_bufs(api, &st->swaps[i], &ov, &om);
                mi_defer_free(api, st, ov);
                mi_defer_free(api, st, om);
            }
        }
        st->mbox.active_swaps = mi_count_active(st);
        __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_DONE, __ATOMIC_RELEASE);
        api->log("[mesh_importer] restored stock Rockstar model(s)");
    }

    if (st->pending_commit) {
        mi_try_commit(api, fr, st);
    }
}

static void mi_unload(const gta6_api_t *api, void *ctx) {
    mi_state_t *st = (mi_state_t *)ctx;
    if (!st) return;
    /* on_unload runs for BOTH Settings-OFF (module stays resident; g_mi survives into the next
     * on_init and mi_tick keeps pumping the retire queue) and a real unload (no more ticks).
     *
     * 1) Staged buffers: if a COMMIT was pending the loader has finished copying + verifying and
     *    no V# ever referenced them -> GPU never saw them -> free synchronously now. If we are
     *    still in READY_COPY the loader may be mid-copy into them: freeing would let it scribble
     *    on recycled heap, so leave them staged (a later ALLOC/RESTORE/COMMIT reclaims them). */
    if (st->pending_commit) {
        mi_cancel_quiesce(api, st);
        if (st->staged_vb)   g6_gpu_free(api, st->staged_vb);
        if (st->staged_mslt) g6_gpu_free(api, st->staged_mslt);
        st->staged_vb         = (void *)0;
        st->staged_mslt       = (void *)0;
        st->staged_vb_bytes   = 0u;
        st->staged_mslt_bytes = 0u;
        st->mbox.vb_gpu_ptr   = 0ULL;
        st->mbox.mslt_gpu_ptr = 0ULL;
        st->pending_commit    = 0u;
        st->wait_model_ticks  = 0u;
        __atomic_store_n(&st->mbox.status, G6_MMBOX_ST_ERR_DONOR, __ATOMIC_RELEASE);
    }

    /* 2) Restore every donor to stock Rockstar geometry (pointers + V# first), then hand our
     *    GPU buffers to the retire queue: the GPU may still be drawing them for 2-3 frames, so
     *    they must NOT be freed synchronously here. */
    for (uint32_t i = 0u; i < MAX_MESH_SWAPS; ++i) {
        if (st->swaps[i].active) {
            void *ov = (void *)0, *om = (void *)0;
            g6_mesh_restore_and_take_bufs(api, &st->swaps[i], &ov, &om);
            mi_defer_free(api, st, ov);
            mi_defer_free(api, st, om);
        }
    }

    /* 3) Free retired buffers that are already past the in-flight GPU window; younger ones stay
     *    queued (drained by mi_tick after re-enable, or leaked on a true unload - never early). */
    for (uint32_t i = 0u; i < MAX_RETIRE_BUFS; ++i) {
        if (st->retire[i].ptr && st->retire[i].ticks_left <= RETIRE_EARLY_OK) {
            g6_gpu_free(api, st->retire[i].ptr);
            st->retire[i].ptr = (void *)0;
        }
    }
    st->mbox.active_swaps = mi_count_active(st);
}

G6MOD_DEFINE(
    .name        = "Mesh Importer",
    .version     = "1.0.0",
    .author      = "ClumsyPandali",
    .description = "Live custom 3D .obj/.g6mesh model importer for PS5 GPU memory! Push via gta6_push.py mesh.",
    .on_init     = mi_init,
    .on_pad      = NULL,
    .on_tick     = mi_tick,
    .on_unload   = mi_unload,
);

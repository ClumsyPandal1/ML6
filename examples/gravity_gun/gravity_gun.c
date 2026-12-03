/* SPDX-License-Identifier: MIT
 * gravity_gun.g6mod — GTA V / Half-Life 2 Gravity Gun for GTA VI PS5 (v1.6.0).
 *
 * Full-stack showcase of ML6 Hub (v7) in a single <16 KiB plugin:
 *   - Native L1 Weapon Wheel Slot: Automatically renames Speargun (0x9C7767FE, GROUP_LAUNCHER)
 *     to "GRAVITY GUN" / "BLACK MESA" via Hub v7 TextDb::Find + CItemDatabase+0x110, zeroes
 *     projectile damage, and adds it directly to your inventory via promise-free
 *     AddWeaponToInventory (0x03914BF0)!
 *   - Custom 3D HL2 Gravity Gun Mesh: Pairs natively with mesh_importer.g6mod +
 *     examples/meshes/gravity_gun.g6mesh (swaps donor w_lr_speargun 0x66a4ce75755e9ea6 in
 *     PS5 GPU memory -> Lucia/Jason natively holds & aims the custom 3D HL2 Gravity Gun!).
 *   - Live-Proven Physics + Ray-Cylinder Hitboxes: Levitate, pull/push, launch, and instant-punt
 *     vehicles (2.8m hitbox), NPCs (1.25m), and props (0.85m).
 *
 * Controls:
 *   - Native Weapon Wheel : Open L1 Wheel -> Launcher slot -> select "GRAVITY GUN"!
 *   - Manual Arm / Disarm : Pause -> Settings -> MODS -> "Gravity Gun Armed", OR L1 + L3
 *   - Custom Wheel Bind   : L1 + D-Pad Right (binds active gun, or re-adds Gravity Gun if unarmed)
 *   - Cycle 3D Model      : L1 + D-Pad Left (HL2 Gravity Gun / Power Drill / Blowtorch / Flare Gun / Detector / Off)
 *   - Lock Target         : Hold L2 (Aim) at any Vehicle, Ped, or Prop
 *   - Grab / Release      : Press R1 while holding L2
 *   - Pull / Push         : D-Pad Down / D-Pad Up while levitating (4m - 30m)
 *   - Launch / HL2 Punt   : Press R2 while holding (super-launch) OR while locked on target (instant punt!)
 *   - Cancel / Drop       : Release L2 or press Circle
 */
#include <gta6/sdk.h>

#define GG_TAG G6_TAG4('G', 'G', 'U', 'N')

#define GG_KIND_NONE 0u
#define GG_KIND_VEH  1u
#define GG_KIND_PED  2u
#define GG_KIND_OBJ  3u

/* 100% live-verified prop_am_tool_blowtorch_01a from database/props_catalog.json */
#define GG_MODEL_BLOWTORCH 0xd06eb4d2bca80540ULL

/* Persistent static strings registered into Hub v7 TextDb::Find custom slots 0..2 */
static const char GG_TXT_NAME[]  = "GRAVITY GUN";
static const char GG_TXT_DESC[]  = "Zero-Point Energy Field Manipulator. L2+R1 Grab, R2 Launch or Punt!";
static const char GG_TXT_BRAND[] = "BLACK MESA";

typedef struct {
    const char *label;
    uint64_t    hash;
    uint32_t    bone;      /* PH_R_HAND = engine weapon-grip helper (zero offset, barrel along aim) */
    float       pos[3];
    float       rot_deg[3];
} gg_model_preset_t;

static const gg_model_preset_t GG_MODELS[6] = {
    { "None (Stock)",    0ULL,                      0u,                  { 0.00f, 0.00f, 0.00f }, {   0.0f,   0.0f,   0.0f } },
    /* Weapon-archetype models are authored grip-at-origin for PH_R_Hand: zero offset = native hold pose */
    { "HL2 Gravity Gun", G6_WPN_SPEARGUN,           G6_BONE_PH_R_HAND,   { 0.00f, 0.00f, 0.00f }, {   0.0f,   0.0f,   0.0f } },
    { "Power Drill",     G6_PROP_TOOL_DRILL_01A,    G6_BONE_SKEL_R_HAND, { 0.11f, 0.03f, -0.02f }, {   0.0f,  90.0f,   0.0f } },
    { "Blowtorch",       GG_MODEL_BLOWTORCH,        G6_BONE_SKEL_R_HAND, { 0.12f, 0.03f, -0.03f }, {   0.0f,  90.0f,   0.0f } },
    { "Flare Gun",       G6_WPN_FLAREGUN_01,        G6_BONE_PH_R_HAND,   { 0.00f, 0.00f, 0.00f }, {   0.0f,   0.0f,   0.0f } },
    { "Metal Detector",  G6_PROP_METALDETECTOR_01A, G6_BONE_SKEL_R_HAND, { 0.12f, 0.02f, -0.03f }, {  15.0f,  80.0f,   0.0f } },
};

typedef struct {
    /* Settings -> MOD OPTIONS bridge slots (optional; works via hotkeys even if bridge is full) */
    int          tg_armed;
    int          sl_power;
    int          sl_dist;
    int          sl_range;
    int          tg_hud;
    uint32_t     seq_armed;
    uint32_t     seq_power;
    uint32_t     seq_dist;
    uint32_t     seq_range;
    uint32_t     seq_hud;

    /* Pad -> Script atomic handoff */
    volatile uint32_t armed;
    volatile uint32_t native_wpn_held;
    volatile uint32_t aim_held;
    volatile uint32_t holding;
    volatile uint32_t req_grab;
    volatile uint32_t req_launch;
    volatile uint32_t req_drop;
    volatile int32_t  req_dist_delta;
    volatile uint32_t req_toggle_arm;
    volatile uint32_t req_bind_wheel;
    volatile uint32_t req_cycle_model;
    uint8_t           prev_r2;          /* pad thread only: analog R2 edge detector */
    uint8_t           pad_rsv[3];

    /* Native Weapon Wheel slot ("GRAVITY GUN") & async commit tracking */
    uint32_t              native_wpn_hash;
    uint32_t              wheel_bound_hash;
    uint32_t              wheel_given;
    uint32_t              pending_give_hash;
    uint32_t              pending_give_ticks;
    uint32_t              give_retry_ticks;
    uint32_t              equip_grace_ticks;
    uint32_t              h_txt_name;
    uint32_t              h_txt_desc;
    uint32_t              h_txt_brand;
    g6_wpn_label_backup_t lbl_bk;

    /* Handheld 3D prop visual swap state */
    uint32_t      model_idx;       /* 0..5 index into GG_MODELS (default 1 = Speargun) */
    uint32_t      prop_state;      /* 0=none, 1=loading, 2=finding, 3=attached */
    uint32_t      prop_wait;
    uint32_t      prop_retries;
    uint64_t      prop_model_hash;
    float         prop_spawn_pos[3];
    gta6_handle_t prop_handle;
    uint64_t      prop_ptr;
    gta6_handle_t hidden_wpn;      /* stock weapon hidden while Gravity Gun prop is shown */
    gta6_handle_t last_ped;

    /* Active levitation state (script thread only) */
    uint64_t      held_ptr;
    gta6_handle_t held_handle;
    uint32_t      held_kind;
    uint32_t      held_ticks;
    float         prev_held_pos[3];
    uint64_t      hover_ptr;
    uint32_t      hover_kind;
    float         hold_dist;
    float         pref_hold_dist;
    float         lock_range;
    float         launch_speed;
    uint32_t      hud_on;
} gg_state_t;

static gg_state_t g_gg;

static inline float gg_clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline float gg_absf(float x) { return (x < 0.0f) ? -x : x; }

static inline float gg_sqrtf(float x) {
    if (x <= 1e-6f) return 0.0f;
    float r = x * 0.5f + 0.5f;
    for (int i = 0; i < 6; ++i) r = 0.5f * (r + x / r);
    return r;
}

static void gg_release(gg_state_t *st) {
    st->held_ptr       = 0ULL;
    st->held_handle.lo = 0ULL;
    st->held_handle.hi = 0ULL;
    st->held_kind      = GG_KIND_NONE;
    st->held_ticks     = 0u;
    __atomic_store_n(&st->holding, 0u, __ATOMIC_RELEASE);
}

static void gg_restore_hidden_wpn(const gta6_api_t *api, gg_state_t *st) {
    if (st->hidden_wpn.lo != 0ULL) {
        if (g6_handle_to_entity(api, &st->hidden_wpn) != 0ULL) {
            g6_set_entity_visible(api, st->hidden_wpn, 1);
        }
        st->hidden_wpn.lo = 0ULL;
        st->hidden_wpn.hi = 0ULL;
    }
}

static void gg_destroy_prop(const gta6_api_t *api, gg_state_t *st) {
    gg_restore_hidden_wpn(api, st);
    if (st->prop_handle.lo != 0ULL) {
        if (g6_handle_to_entity(api, &st->prop_handle) != 0ULL) {
            gta6_handle_t ph = st->prop_handle;
            uint64_t dargs[4] = { ph.lo, ph.hi, 0ULL, 0ULL };
            api->nat(G6_NAT_DETACH_ENTITY, dargs);
            /* DELETE_ENTITY (0x06B6CA10) silently no-ops unless the calling script id is in the
             * [0x0DC90BE8] handler table (no crash on that path). Hide + park the detached prop
             * 500m underground FIRST so a no-op never leaves a floating ghost gun in mid-air. */
            g6_set_entity_visible(api, ph, 0);
            g6_set_entity_coords(api, ph, 0.0f, 0.0f, -500.0f);
            api->nat(G6_NAT_DELETE_ENTITY, &ph);
        }
        st->prop_handle.lo = 0ULL;
        st->prop_handle.hi = 0ULL;
    }
    st->prop_ptr        = 0ULL;
    st->prop_state      = 0u;
    st->prop_wait       = 0u;
    st->prop_retries    = 0u;
    st->prop_model_hash = 0ULL;
}

static void gg_attach_prop(const gta6_api_t *api, gg_state_t *st, gta6_handle_t me) {
    const gg_model_preset_t *mp = &GG_MODELS[st->model_idx];
    struct { gta6_handle_t ped; uint64_t bone; } ba = { me, mp->bone };
    int32_t bone_r = (int32_t)api->nat(G6_NAT_GET_PED_BONE_INDEX, &ba);
    if (bone_r < 0) {
        ba.bone = G6_BONE_SKEL_R_HAND;
        bone_r  = (int32_t)api->nat(G6_NAT_GET_PED_BONE_INDEX, &ba);
    }

    g6_set_entity_collision(api, st->prop_handle, 0, 0);

    g6_attach_args_t a;
    api->memset_fn(&a, 0, sizeof(a));
    a.ent1      = st->prop_handle;
    a.ent2      = me;
    a.bone_idx  = (bone_r >= 0) ? bone_r : 0;
    a.pos[0]    = mp->pos[0];
    a.pos[1]    = mp->pos[1];
    a.pos[2]    = mp->pos[2];
    a.rot[0]    = g6_deg2rad(mp->rot_deg[0]);
    a.rot[1]    = g6_deg2rad(mp->rot_deg[1]);
    a.rot[2]    = g6_deg2rad(mp->rot_deg[2]);
    a.fixed_rot = 1;
    a.rot_order = 2;
    api->nat(G6_NAT_ATTACH_ENTITY, &a);
}

typedef struct {
    uint64_t arch;
    uint64_t skip;
    float    x, y, z, r2, best_d2;
    uint64_t best;
} gg_find_spawn_t;

static int gg_find_spawn_cb(uint64_t ent, uint32_t idx, void *user) {
    gg_find_spawn_t *f = (gg_find_spawn_t *)user;
    (void)idx;
    if (ent == f->skip) return 0;
    if (*(const volatile uint64_t *)(uintptr_t)(ent + 0x20u) != f->arch) return 0;
    /* create_object_raw spawns from a script thread => mission entity (ent+0xCC = script id != 0x3FFFFF).
     * GET_CLOSEST_OBJECT_OF_TYPE (0x06C19A60) hard-codes exclude-mission=1, so scan the pool directly! */
    if ((*(const volatile uint32_t *)(uintptr_t)(ent + 0xCCu) & 0x3FFFFFu) == 0x3FFFFFu) return 0;
    g6_vec4_t p = g6_entity_get_pos_fast(ent);
    float dx = p.x - f->x, dy = p.y - f->y, dz = p.z - f->z;
    float d2 = dx * dx + dy * dy + dz * dz;
    if (d2 < f->r2 && d2 < f->best_d2) {
        f->best_d2 = d2;
        f->best    = ent;
    }
    return 0;
}

static void gg_update_prop(const gta6_api_t *api, gg_state_t *st, gta6_handle_t me, uint32_t is_armed) {
    if (!is_armed || st->model_idx == 0u || st->model_idx >= 6u) {
        if (st->prop_state != 0u || st->hidden_wpn.lo != 0ULL) gg_destroy_prop(api, st);
        return;
    }

    uint64_t want_hash = GG_MODELS[st->model_idx].hash;
    if (st->prop_state != 0u && st->prop_model_hash != want_hash) {
        gg_destroy_prop(api, st);
    }

    if (st->prop_state == 0u) {
        if (st->prop_retries >= 3u) return;
        st->prop_model_hash = want_hash;
        st->prop_wait       = 0u;
        api->nat1(G6_NAT_REQUEST_MODEL, want_hash);
        st->prop_state = 1u;
        return;
    }

    if (st->prop_state == 1u) {
        if (++st->prop_wait > 180u) {
            st->prop_retries++;
            st->prop_state = 0u;
            return;
        }
        if (api->nat1(G6_NAT_HAS_MODEL_LOADED, want_hash)) {
            g6_vec4_t pos = g6_get_entity_coords(api, me, 1);
            st->prop_spawn_pos[0] = pos.x;
            st->prop_spawn_pos[1] = pos.y;
            st->prop_spawn_pos[2] = pos.z + 2.5f;
            api->create_object_raw(want_hash, st->prop_spawn_pos);
            st->prop_wait  = 0u;
            st->prop_state = 2u;
        }
        return;
    }

    if (st->prop_state == 2u) {
        st->prop_wait++;
        gg_find_spawn_t f;
        api->memset_fn(&f, 0, sizeof(f));
        f.arch = g6_find_archetype(api, want_hash);
        gta6_handle_t cw = g6_get_current_weapon_entity(api, me, 0);
        f.skip    = g6_handle_to_entity(api, &cw); /* never adopt the in-hand weapon object */
        f.x       = st->prop_spawn_pos[0];
        f.y       = st->prop_spawn_pos[1];
        f.z       = st->prop_spawn_pos[2];
        f.r2      = 8.0f * 8.0f;
        f.best_d2 = 1e30f;
        if (f.arch != 0ULL) {
            g6_pool_for_each(api, G6_POOL_OBJECT_RVA, G6_ENTITY_TYPE_OBJECT, gg_find_spawn_cb, &f);
        }
        gta6_handle_t cand = { 0ULL, 0ULL };
        if (f.best != 0ULL && g6_entity_to_handle(api, f.best, &cand, 1) &&
            !(api->nat(G6_NAT_IS_ENTITY_ATTACHED, &cand) & 1ULL)) {
            st->prop_handle  = cand;
            st->prop_ptr     = f.best;
            st->prop_retries = 0u;
            gg_attach_prop(api, st, me);
            st->prop_state   = 3u;
        } else if (st->prop_wait > 45u) {
            st->prop_retries++;
            st->prop_state = 0u;
        }
        return;
    }

    /* prop_state == 3: verify prop is still alive and hide stock weapon mesh if holding one */
    uint64_t live = g6_handle_to_entity(api, &st->prop_handle);
    if (live == 0ULL) {
        gg_destroy_prop(api, st);
        return;
    }
    st->prop_ptr = live;

    gta6_handle_t cur_wpn = g6_get_current_weapon_entity(api, me, 0);
    if (cur_wpn.lo != 0ULL && cur_wpn.lo != st->prop_handle.lo) {
        if (cur_wpn.lo != st->hidden_wpn.lo || cur_wpn.hi != st->hidden_wpn.hi) {
            gg_restore_hidden_wpn(api, st);
            g6_set_entity_visible(api, cur_wpn, 0);
            st->hidden_wpn = cur_wpn;
        }
    } else if (st->hidden_wpn.lo != 0ULL) {
        gg_restore_hidden_wpn(api, st);
    }
}

/* Full-pool direct ray-cylinder scan (ZERO buffer cap & ZERO fwScriptGuid allocations!).
 * Uses perpendicular distance to the aim ray (so wide vehicles & nearby NPCs lock reliably!)
 * with a priority bias favoring Vehicles and Peds over thousands of tiny static street props. */
static void gg_scan_pool(const gta6_api_t *api, uint32_t pool_rva, uint8_t ent_type,
                         uint32_t kind, uint64_t ignore_a, uint64_t ignore_b, uint64_t ignore_c,
                         g6_vec4_t cam_pos, g6_vec4_t cam_fwd,
                         float min_dist, float max_dist, float base_rad, float slope_rad, float prio_bias,
                         uint64_t *best_ptr, uint32_t *best_kind, float *best_score) {
    uint64_t p_addr = *(const volatile uint64_t *)(uintptr_t)(api->eboot_base + pool_rva);
    if (!g6_pool_ptr_valid(p_addr)) return;
    const volatile g6_pool_t *pool = (const volatile g6_pool_t *)(uintptr_t)p_addr;
    uint64_t base_addr  = (uint64_t)(uintptr_t)pool->base;
    uint64_t state_addr = (uint64_t)(uintptr_t)pool->state;
    uint32_t item_sz    = pool->item_size;
    uint32_t max_sz     = pool->max_size;
    uint32_t mask       = pool->in_use_mask;
    if (!g6_pool_ptr_valid(base_addr) || !g6_pool_ptr_valid(state_addr) ||
        item_sz < 0xA0u || item_sz > 0x2000u || max_sz == 0u || max_sz > 65536u || mask == 0u)
        return;

    const volatile uint32_t *st_arr = (const volatile uint32_t *)(uintptr_t)state_addr;
    float max_d2 = max_dist * max_dist;
    float min_d2 = min_dist * min_dist;
    for (uint32_t i = 0u; i < max_sz; ++i) {
        if ((st_arr[i] & mask) != mask) continue;
        uint64_t ep = base_addr + (uint64_t)i * (uint64_t)item_sz;
        if (ep == ignore_a || ep == ignore_b || ep == ignore_c) continue;
        uint64_t vtbl = *(const volatile uint64_t *)(uintptr_t)ep;
        if (!g6_pool_ptr_valid(vtbl)) continue;
        if (*(const volatile uint8_t *)(uintptr_t)(ep + 0x30u) != ent_type) continue;

        g6_vec4_t p = g6_entity_get_pos_fast(ep);
        if (kind == GG_KIND_VEH) p.z += 0.90f;
        else if (kind == GG_KIND_PED) p.z += 0.95f;
        float dx = p.x - cam_pos.x;
        if (gg_absf(dx) > max_dist) continue;
        float dy = p.y - cam_pos.y;
        if (gg_absf(dy) > max_dist) continue;
        float dz = p.z - cam_pos.z;
        if (gg_absf(dz) > max_dist) continue;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < min_d2 || d2 > max_d2) continue;

        /* Project onto forward ray: must be in front of camera */
        float proj = dx * cam_fwd.x + dy * cam_fwd.y + dz * cam_fwd.z;
        if (proj < min_dist) continue;

        /* Perpendicular distance squared from entity center to aim ray */
        float perp2 = d2 - proj * proj;
        if (perp2 < 0.0f) perp2 = 0.0f;
        float allow = base_rad + proj * slope_rad;
        if (perp2 > allow * allow) continue;

        float perp = gg_sqrtf(perp2);
        /* Normalized miss fraction [0..1] + gentle distance tie-break + class priority */
        float score = (perp / allow) * 10.0f + proj * 0.06f + prio_bias;
        if (score < *best_score) {
            *best_score = score;
            *best_ptr   = ep;
            *best_kind  = kind;
        }
    }
}

static int gg_get_aim_ray(const gta6_api_t *api, gta6_handle_t me, g6_vec4_t *pos, g6_vec4_t *fwd) {
    if (g6_cam_get_basis(api, pos, fwd, (g6_vec4_t *)0, (g6_vec4_t *)0)) {
        float m = gg_sqrtf(fwd->x * fwd->x + fwd->y * fwd->y + fwd->z * fwd->z);
        if (m > 0.01f) {
            fwd->x /= m; fwd->y /= m; fwd->z /= m;
            return 1;
        }
    }
    /* Safe fallback using player coords + heading if rendering camera is temporarily unavailable */
    g6_vec4_t p = g6_get_entity_coords(api, me, 1);
    float h = g6_get_entity_heading(api, me);
    pos->x = p.x; pos->y = p.y; pos->z = p.z + 1.45f; pos->w = 0.0f;
    fwd->x = -g6_sinf(h); fwd->y = g6_cosf(h); fwd->z = 0.0f; fwd->w = 0.0f;
    return 1;
}

static void gg_set_armed(const gta6_api_t *api, gg_state_t *st, uint32_t next) {
    __atomic_store_n(&st->armed, next, __ATOMIC_RELEASE);
    if (st->tg_armed >= 0) {
        g6_settings_set_toggle(api->eboot_base, st->tg_armed, (int)next,
                               next ? G6_EXT_APPLIED_ON : G6_EXT_APPLIED_OFF);
    }
    if (!next) {
        gg_release(st);
        gg_destroy_prop(api, st);
    }
}

static int gg_apply_wheel_identity(const gta6_api_t *api, gg_state_t *st, uint32_t wpn_hash) {
    if (!wpn_hash) return 0;
    if (st->native_wpn_hash != 0u && st->native_wpn_hash != wpn_hash) {
        g6_weapon_restore_wheel(&st->lbl_bk);
    }
    st->native_wpn_hash  = wpn_hash;
    st->wheel_bound_hash = wpn_hash;
    return g6_weapon_rename_wheel_ex(api, wpn_hash, st->h_txt_name, st->h_txt_desc,
                                     st->h_txt_brand, G6_RENAME_CLASS, &st->lbl_bk);
}

static int gg_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_gg, 0, sizeof(g_gg));
    g_gg.hold_dist    = 9.0f;
    g_gg.launch_speed = 75.0f;
    g_gg.model_idx    = 0u; /* Default: None (Stock) — press L1+Left to cycle optional handheld props */
    *ctx = &g_gg;

    /* Register native L1 Weapon Wheel labels ("GRAVITY GUN" / "BLACK MESA") via Hub v7 TextDb::Find */
    g_gg.h_txt_name  = g6_text_set_custom(api, 0u, GG_TXT_NAME);
    g_gg.h_txt_desc  = g6_text_set_custom(api, 1u, GG_TXT_DESC);
    g_gg.h_txt_brand = g6_text_set_custom(api, 2u, GG_TXT_BRAND);

    uint64_t base = api->eboot_base;
    g_gg.pref_hold_dist = 9.0f;
    g_gg.lock_range     = 55.0f;
    g_gg.hud_on         = 1u;
    g_gg.tg_armed = g6_settings_register_toggle(
        base, GG_TAG, "Gravity Gun Armed", "Select GRAVITY GUN on L1 Wheel, or press L1+L3",
        0, G6_EXT_FLAG_PLUGIN);
    g_gg.sl_power = g6_settings_register_float_slider(
        base, GG_TAG, "Grav Launch Speed", "Launch & punt velocity in m/s (25 - 200)",
        75.0f, 25.0f, 200.0f, 15.0f, G6_EXT_FLAG_PLUGIN);
    g_gg.sl_dist = g6_settings_register_float_slider(
        base, GG_TAG, "Grav Hold Distance", "Default levitation hold distance in meters (4 - 25)",
        9.0f, 4.0f, 25.0f, 1.0f, G6_EXT_FLAG_PLUGIN);
    g_gg.sl_range = g6_settings_register_float_slider(
        base, GG_TAG, "Grav Lock Range", "Max targeting lock-on range in meters (20 - 90)",
        55.0f, 20.0f, 90.0f, 5.0f, G6_EXT_FLAG_PLUGIN);
    g_gg.tg_hud = g6_settings_register_toggle(
        base, GG_TAG, "Grav HUD Reticle", "Show Gravity Gun crosshair & lock-on status banner",
        1u, G6_EXT_FLAG_PLUGIN);

    api->log("[gravity_gun] v1.6.0 ready (5 MOD OPTIONS settings + L1 Wheel rename)");
    return 0;
}

static void gg_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    gg_state_t *st = (gg_state_t *)ctx;
    if (!pad->connected || api->is_paused()) {
        st->prev_r2 = 0u;
        __atomic_store_n(&st->aim_held, 0u, __ATOMIC_RELEASE);
        return;
    }

    /* Whenever native GRAVITY GUN wheel slot is equipped, ALWAYS block R2 harpoon firing
     * (placed BEFORE L1 hotkey early-returns so combos never leak a harpoon shot!) */
    if (__atomic_load_n(&st->native_wpn_held, __ATOMIC_ACQUIRE)) {
        pad->suppress_mask |= G6_BTN_R2;
    }

    uint8_t r2_edge = (pad->r2 > 140u && st->prev_r2 <= 140u) ? 1u : 0u;
    st->prev_r2 = pad->r2;

    /* Quick arm/disarm combo: hold L1 + tap L3 */
    if ((pad->prev_buttons & G6_BTN_L1) && (pad->pressed & G6_BTN_L3)) {
        __atomic_store_n(&st->req_toggle_arm, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_L3;
        return;
    }
    /* Weapon Wheel slot bind/unbind (or re-give Gravity Gun): hold L1 + tap D-Pad Right */
    if ((pad->prev_buttons & G6_BTN_L1) && (pad->pressed & G6_BTN_RIGHT)) {
        __atomic_store_n(&st->req_bind_wheel, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_RIGHT;
        return;
    }
    /* Cycle handheld 3D Gravity Gun prop model: hold L1 + tap D-Pad Left */
    if ((pad->prev_buttons & G6_BTN_L1) && (pad->pressed & G6_BTN_LEFT)) {
        __atomic_store_n(&st->req_cycle_model, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_LEFT;
        return;
    }

    if (!__atomic_load_n(&st->armed, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&st->aim_held, 0u, __ATOMIC_RELEASE);
        return;
    }

    int aiming = (pad->l2 > 96u) || ((pad->buttons & G6_BTN_L2) != 0u);
    __atomic_store_n(&st->aim_held, aiming ? 1u : 0u, __ATOMIC_RELEASE);

    int is_holding = (__atomic_load_n(&st->holding, __ATOMIC_ACQUIRE) != 0u);
    if (!aiming) {
        if (is_holding) __atomic_store_n(&st->req_drop, 1u, __ATOMIC_RELEASE);
        return;
    }

    /* While aiming Gravity Gun: block normal gun fire (digital + analog R2 suppressed by Hub!) */
    pad->suppress_mask |= G6_BTN_R2;

    /* While aiming with Gravity Gun armed: R1 grabs/drops */
    if (pad->pressed & G6_BTN_R1) {
        __atomic_store_n(&st->req_grab, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_R1;
    }

    /* Edge-triggered R2: super-launch while holding, or HL2 Gravity Punt while locked on target */
    int r2_fire = ((pad->pressed & G6_BTN_R2) != 0u) || (r2_edge != 0u);
    if (is_holding) {
        if (r2_fire) {
            __atomic_store_n(&st->req_launch, 1u, __ATOMIC_RELEASE);
        }
        if (pad->pressed & G6_BTN_CIRCLE) {
            __atomic_store_n(&st->req_drop, 1u, __ATOMIC_RELEASE);
            pad->suppress_mask |= G6_BTN_CIRCLE;
        }
        if (pad->buttons & G6_BTN_UP) {
            __atomic_fetch_add(&st->req_dist_delta, 1, __ATOMIC_RELAXED);
            pad->suppress_mask |= G6_BTN_UP;
        } else if (pad->buttons & G6_BTN_DOWN) {
            __atomic_fetch_sub(&st->req_dist_delta, 1, __ATOMIC_RELAXED);
            pad->suppress_mask |= G6_BTN_DOWN;
        }
    } else if (r2_fire) {
        __atomic_store_n(&st->req_launch, 1u, __ATOMIC_RELEASE);
    }
}

/* Live log: "<msg> wh=0x9C7767FE c=0x00000002 slotId=0x... n_lbl=0x..." (c: 2=weapon_container, 1=character, 0=absent) */
static void gg_log_wpn(const gta6_api_t *api, const char *msg, uint32_t wh, uint64_t where, int32_t n_lbl) {
    static const char LBL[4][9] = { " wh=", " c=", " slotId=", " n_lbl=" };
    const uint32_t v[4] = { wh, (uint32_t)(where >> 32), (uint32_t)where, (uint32_t)n_lbl };
    char buf[144];
    char *p = buf;
    while (*msg) *p++ = *msg++; /* msg: caller-owned literal, always < 64 chars */
    for (uint32_t i = 0u; i < 4u; ++i) {
        for (const char *l = LBL[i]; *l; ) *p++ = *l++;
        p = g6_hex32_to_str(p, v[i]); /* <= 64 + 4*(8+10) + NUL = 137 B */
    }
    api->log(buf);
}

static __attribute__((noinline)) void gg_toast(const gta6_api_t *api,
                                                const char *t, const char *b, float sec) {
    if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) gta6_toast_show(api, t, b, sec);
}

static void gg_finish_wheel_equip(const gta6_api_t *api, gg_state_t *st,
                                  uint64_t ped_ptr, gta6_handle_t me, uint32_t wh) {
    int n_lbl = gg_apply_wheel_identity(api, st, wh);
    uint64_t where = g6_where_is_weapon(api, ped_ptr, wh);
    g6_set_current_ped_weapon(api, me, wh, 1);
    st->equip_grace_ticks = 45u;
    gg_log_wpn(api, "[gravity_gun] COMMITTED", wh, where, n_lbl);
    gg_toast(api, "GRAVITY GUN EQUIPPED",
             "Now on L1 Weapon Wheel! L2+R1 Grab, R2 Launch/Punt.", 4.5f);
}

static void gg_try_give_native_wheel(const gta6_api_t *api, gg_state_t *st,
                                     uint64_t ped_ptr, gta6_handle_t me) {
    /* Candidate on-foot weapons filtered strictly by CItemDatabase+0x58 slot tags:
     * MUST have WPN_A (0x1D2757A5) or WPN_B (0x2AE8F328) and MUST NOT have SLOTID_TOOL
     * (0xC4DE1C03), guaranteeing placement into weapon_container [1] (L1 Weapon Wheel)! */
    static const uint32_t CANDS[10] = {
        G6_WPN_HASH_SPEARGUN,
        G6_WPN_HASH_LAUNCHER_01,
        G6_WPN_HASH_LAUNCHER_02,
        G6_WPN_HASH_STUNGUN_01,
        G6_WPN_HASH_PISTOL_02,
        G6_WPN_HASH_PISTOL_01,
        0x63900E61u, /* GROUP_REVOLVER (ui=9) */
        0x241C85A2u, /* GROUP_SMG (ui=9) */
        0x2E40179Cu, /* GROUP_SHOTGUN (ui=9) */
        G6_WPN_HASH_KNIFE_01,
    };

    /* Pass 1: non-destructive (policy=0) into empty weapon_container slot (skip_slot_check=0!)
     * Pass 2: evict-on-full (policy=2) if all category slots are full (still skip_slot_check=0!) */
    for (uint32_t pass = 0u; pass < 2u; ++pass) {
        uint32_t policy = (pass == 0u) ? 0u : 2u;
        for (uint32_t i = 0u; i < 10u; ++i) {
            uint32_t wh = CANDS[i];
            int tags = g6_item_slot_tags(api, wh);
            if (tags < 0 || (tags & 1) != 0 || (tags & 6) == 0) continue;

            if (g6_has_ped_got_weapon(api, me, wh)) {
                st->wheel_given = 1u;
                st->pending_give_hash = 0u;
                gg_finish_wheel_equip(api, st, ped_ptr, me, wh);
                return;
            }
            int stg = 0;
            int ok = g6_give_weapon_direct_ex(api, ped_ptr, wh, 0, 1, 0, policy, &stg);
            if (!ok && stg == 0) {
                st->give_retry_ticks = 30u;
                api->log("[gravity_gun] inventory not ready yet (stage=0), retrying...");
                return;
            }
            if (ok) {
                /* AddWeaponToInventory is ASYNC: poll HAS_PED_GOT_WEAPON on subsequent ticks! */
                st->wheel_given        = 1u;
                st->pending_give_hash  = wh;
                st->pending_give_ticks = 60u;
                gg_log_wpn(api, "[gravity_gun] tx submitted, awaiting commit", wh, 0ULL,
                           gg_apply_wheel_identity(api, st, wh));
                return;
            }
        }
    }

    st->wheel_given = 1u;
    api->log("[gravity_gun] no free weapon_container donor; hold any gun + L1+Right (or L1+L3)!");
}

static __attribute__((noinline)) void gg_force(const gta6_api_t *api, gta6_handle_t h,
                                                float fx, float fy, float fz) {
    g6_apply_force_to_entity(api, h, 1, fx, fy, fz,
                             0.0f, 0.0f, 0.0f, 0, 0, 0, 1, 0, 1);
}

static __attribute__((noinline)) void gg_sync_flt(uint64_t base, int idx, uint32_t *last_seq,
                                                   float lo, float hi, float *dst1, float *dst2) {
    if (idx < 0) return;
    float v = 0.0f; uint32_t seq = 0u;
    if (g6_settings_read_float(base, idx, &v, &seq) == 0 && seq != *last_seq) {
        *last_seq = seq;
        if (v >= lo && v <= hi) { *dst1 = v; if (dst2) *dst2 = v; }
    }
}

static __attribute__((noinline)) void gg_banner(const gta6_api_t *api, const char *s,
                                                float cy, float ch_h, int r, int g, int b, int a) {
    uint32_t len = 0u;
    while (s[len] != '\0' && len < 24u) len++;
    if (len == 0u) return;
    float row_h = ch_h * 0.2f, cw = row_h * 0.5625f, adv = cw * 4.0f;
    float tw = (float)len * adv - cw;
    g6_draw_rect(api, 0.5f, cy, tw + 0.018f, ch_h + 0.010f, 10, 12, 20, 210);
    float x = 0.5f - tw * 0.5f, y0 = cy - ch_h * 0.5f;
#pragma clang loop unroll(disable)
    for (uint32_t i = 0u; i < len; ++i, x += adv) {
        uint16_t mask = (s[i] == ' ') ? 0u : g6_draw_micro_mask(s[i]);
        if (mask == 0u) continue;
        float py = y0 + 0.5f * row_h;
#pragma clang loop unroll(disable)
        for (uint32_t row = 0u; row < 5u; ++row, py += row_h) {
            uint32_t col = 0u;
            while (col < 3u) {
                if (!((mask >> (row * 3u + col)) & 1u)) { col++; continue; }
                uint32_t c0 = col;
                while (col < 3u && ((mask >> (row * 3u + col)) & 1u)) col++;
                g6_draw_rect(api, x + (float)(col + c0) * (0.5f * cw), py,
                             (float)(col - c0) * cw, row_h, r, g, b, a);
            }
        }
    }
}

static void gg_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    gg_state_t *st = (gg_state_t *)ctx;
    uint64_t base = api->eboot_base;

    /* Sync Settings -> MOD OPTIONS controls */
    if (st->tg_armed >= 0) {
        uint32_t seq = 0u;
        int32_t iv = 0;
        if (g6_settings_read_int(base, st->tg_armed, &iv, &seq) == 0 && seq != st->seq_armed) {
            st->seq_armed = seq;
            st->wheel_bound_hash = 0u; /* explicit Settings toggle enters manual mode */
            gg_set_armed(api, st, iv ? 1u : 0u);
        }
    }
    gg_sync_flt(base, st->sl_power, &st->seq_power, 15.0f, 220.0f, &st->launch_speed, (float *)0);
    gg_sync_flt(base, st->sl_dist,  &st->seq_dist,   4.0f,  30.0f, &st->pref_hold_dist, &st->hold_dist);
    gg_sync_flt(base, st->sl_range, &st->seq_range, 15.0f, 100.0f, &st->lock_range, (float *)0);
    if (st->tg_hud >= 0) {
        uint32_t seq = 0u;
        int32_t iv = 0;
        if (g6_settings_read_int(base, st->tg_hud, &iv, &seq) == 0 && seq != st->seq_hud) {
            st->seq_hud = seq;
            st->hud_on = iv ? 1u : 0u;
        }
    }

    if (fr->paused || !fr->local_ped || fr->ped_dead) {
        if (st->held_ptr != 0ULL) gg_release(st);
        if (fr->ped_dead || !fr->local_ped) gg_destroy_prop(api, st);
        __atomic_store_n(&st->req_grab, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&st->req_launch, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&st->req_drop, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&st->req_dist_delta, 0, __ATOMIC_RELEASE);
        __atomic_store_n(&st->req_toggle_arm, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&st->req_bind_wheel, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&st->req_cycle_model, 0u, __ATOMIC_RELEASE);
        return;
    }

    gta6_handle_t me = g6_player_ped_id(api);
    if (me.lo == 0ULL) {
        gg_release(st);
        gg_destroy_prop(api, st);
        return;
    }
    if (st->last_ped.lo != 0ULL && (me.lo != st->last_ped.lo || me.hi != st->last_ped.hi)) {
        gg_release(st);
        gg_destroy_prop(api, st);
        st->wheel_given = 0u; /* character switched: re-check native Wheel weapon */
    }
    st->last_ped = me;

    /* Auto-give native "GRAVITY GUN" onto L1 Weapon Wheel once when unpaused (with async commit poll) */
    if (!st->wheel_given) {
        if (st->give_retry_ticks > 0u) {
            st->give_retry_ticks--;
        } else {
            gg_try_give_native_wheel(api, st, fr->local_ped, me);
        }
    }
    if (st->pending_give_hash != 0u) {
        if (g6_has_ped_got_weapon(api, me, st->pending_give_hash)) {
            uint32_t wh = st->pending_give_hash;
            st->pending_give_hash  = 0u;
            st->pending_give_ticks = 0u;
            gg_finish_wheel_equip(api, st, fr->local_ped, me, wh);
        } else if (st->pending_give_ticks > 0u) {
            st->pending_give_ticks--;
        } else {
            st->pending_give_hash = 0u;
            api->log("[gravity_gun] async weapon tx did not commit; press L1+Right on any gun or L1+L3");
        }
    }

    /* Handle L1+L3 manual arm/disarm */
    if (__atomic_exchange_n(&st->req_toggle_arm, 0u, __ATOMIC_ACQ_REL)) {
        st->wheel_bound_hash = 0u;
        uint32_t next = __atomic_load_n(&st->armed, __ATOMIC_RELAXED) ? 0u : 1u;
        gg_set_armed(api, st, next);
        api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
        gg_toast(api, "GRAVITY GUN",
                 next ? "ARMED! L2+R1 Grab, R2 Launch/Punt, L1+Left 3D Model." : "Disarmed.",
                 3.0f);
    }

    /* Handle L1+D-Pad Left: cycle 3D handheld model */
    if (__atomic_exchange_n(&st->req_cycle_model, 0u, __ATOMIC_ACQ_REL)) {
        st->model_idx = (st->model_idx + 1u) % 6u;
        gg_destroy_prop(api, st);
        api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
        gg_toast(api, "GRAVITY GUN MODEL", GG_MODELS[st->model_idx].label, 2.5f);
    }

    /* Handle L1+D-Pad Right: bind active gun, or give & equip native GRAVITY GUN if unarmed */
    if (__atomic_exchange_n(&st->req_bind_wheel, 0u, __ATOMIC_ACQ_REL)) {
        uint32_t sel = g6_get_selected_ped_weapon(api, me);
        api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
        if (sel == 0u || sel == G6_WPN_HASH_UNARMED) {
            st->wheel_given = 0u;
            st->give_retry_ticks = 0u;
            gg_try_give_native_wheel(api, st, fr->local_ped, me);
            if (st->native_wpn_hash != 0u) {
                g6_set_current_ped_weapon(api, me, st->native_wpn_hash, 1);
            }
            st->equip_grace_ticks = 30u; /* wait for async equip before auto-disarm checks */
            gg_set_armed(api, st, 1u);
        } else if (st->wheel_bound_hash != 0u && sel == st->wheel_bound_hash) {
            st->wheel_bound_hash = 0u;
            st->equip_grace_ticks = 0u;
            gg_set_armed(api, st, 0u);
            gg_toast(api, "GRAVITY GUN WHEEL",
                     "Wheel bind cleared. Use L1+L3 to arm or L1+Right unarmed to restore.", 3.0f);
        } else {
            gg_apply_wheel_identity(api, st, sel);
            st->equip_grace_ticks = 0u;
            gg_set_armed(api, st, 1u);
            gg_toast(api, "GRAVITY GUN WHEEL",
                     "Bound & renamed on Weapon Wheel! Switch via L1 Wheel anytime.", 3.5f);
        }
    }

    /* Track currently selected L1 Weapon Wheel weapon & auto-arm/disarm */
    uint32_t sel_wpn = g6_get_selected_ped_weapon(api, me);
    int holding_native_gg = (st->native_wpn_hash != 0u && sel_wpn == st->native_wpn_hash) ? 1 : 0;
    __atomic_store_n(&st->native_wpn_held, (uint32_t)holding_native_gg, __ATOMIC_RELEASE);

    if (st->wheel_bound_hash != 0u) {
        if (sel_wpn == st->wheel_bound_hash) {
            st->equip_grace_ticks = 0u;
        }
        uint32_t want = (sel_wpn == st->wheel_bound_hash) ? 1u : 0u;
        if (!want && st->equip_grace_ticks > 0u) {
            st->equip_grace_ticks--;
            want = 1u;
        }
        uint32_t cur = __atomic_load_n(&st->armed, __ATOMIC_RELAXED);
        if (want != cur) gg_set_armed(api, st, want);
    }

    uint32_t is_armed = __atomic_load_n(&st->armed, __ATOMIC_ACQUIRE);
    /* Only skip the attached 3D prop if the player is natively holding Speargun (whose own
     * w_lr_speargun drawable is replaced by gravity_gun.g6mesh); for any other Wheel slot,
     * attach the 3D HL2 Gravity Gun prop and hide the stock weapon entity! */
    uint32_t need_prop = (is_armed && !(sel_wpn == G6_WPN_HASH_SPEARGUN && st->model_idx == 1u)) ? 1u : 0u;
    gg_update_prop(api, st, me, need_prop);
    if (!is_armed) return;

    /* Exclude local player, player's own vehicle, and Gravity Gun 3D prop from grab scan */
    uint64_t my_ped_ptr = fr->local_ped;
    uint64_t my_veh_ptr = 0ULL;
    gta6_handle_t my_veh = g6_get_vehicle_ped_is_in(api, me, 0);
    if (my_veh.lo != 0ULL) my_veh_ptr = g6_handle_to_entity(api, &my_veh);

    g6_vec4_t cam_pos, cam_fwd;
    gg_get_aim_ray(api, me, &cam_pos, &cam_fwd);

    uint32_t aiming = __atomic_load_n(&st->aim_held, __ATOMIC_ACQUIRE);

    /* Drop requested? */
    if (__atomic_exchange_n(&st->req_drop, 0u, __ATOMIC_ACQ_REL) || !aiming) {
        if (st->held_ptr != 0ULL) gg_release(st);
    }

    /* Validate currently held entity is still alive */
    if (st->held_ptr != 0ULL) {
        uint64_t live = g6_handle_to_entity(api, &st->held_handle);
        if (live == 0ULL) gg_release(st);
    }

    /* Ray-cylinder scan when aiming & not holding: generous hitboxes for cars & peds! */
    st->hover_ptr  = 0ULL;
    st->hover_kind = GG_KIND_NONE;
    if (aiming && st->held_ptr == 0ULL) {
        uint64_t bp = 0ULL;
        uint32_t bk = GG_KIND_NONE;
        float best = 1e9f;
        float rng_v = st->lock_range;
        float rng_p = rng_v * 0.76f;
        float rng_o = rng_v * 0.58f;
        /* Vehicles: 2.8m base hitbox, configurable max range, highest priority (-2.0) */
        gg_scan_pool(api, G6_POOL_VEHICLE_RVA, G6_ENTITY_TYPE_VEHICLE, GG_KIND_VEH,
                     my_ped_ptr, my_veh_ptr, st->prop_ptr, cam_pos, cam_fwd,
                     1.5f, rng_v, 2.8f, 0.14f, -2.0f, &bp, &bk, &best);
        /* Peds: 1.25m base hitbox, second priority (-1.5) */
        gg_scan_pool(api, G6_POOL_PED_RVA, G6_ENTITY_TYPE_PED, GG_KIND_PED,
                     my_ped_ptr, my_veh_ptr, st->prop_ptr, cam_pos, cam_fwd,
                     1.2f, rng_p, 1.25f, 0.10f, -1.5f, &bp, &bk, &best);
        /* Objects: 0.85m base hitbox. Exclude the player's own in-hand weapon object
         * (sits right on the aim ray; grabbing/punting a ped-owned weapon entity is unsafe). */
        gta6_handle_t cw = g6_get_current_weapon_entity(api, me, 0);
        gg_scan_pool(api, G6_POOL_OBJECT_RVA, G6_ENTITY_TYPE_OBJECT, GG_KIND_OBJ,
                     g6_handle_to_entity(api, &cw), my_veh_ptr, st->prop_ptr, cam_pos, cam_fwd,
                     1.2f, rng_o, 0.85f, 0.07f, 0.0f, &bp, &bk, &best);
        st->hover_ptr  = bp;
        st->hover_kind = bk;
    }

    /* Handle R1 grab / drop toggle */
    if (__atomic_exchange_n(&st->req_grab, 0u, __ATOMIC_ACQ_REL)) {
        if (st->held_ptr != 0ULL) {
            gg_release(st);
            api->play_sound_fe(0x70C0EB35u, "FRONTEND_MENU_SOUNDS");
        } else if (st->hover_ptr != 0ULL) {
            gta6_handle_t h;
            if (g6_entity_to_handle(api, st->hover_ptr, &h, 1)) {
                st->held_ptr    = st->hover_ptr;
                st->held_handle = h;
                st->held_kind   = st->hover_kind;
                st->held_ticks  = 0u;
                __atomic_store_n(&st->holding, 1u, __ATOMIC_RELEASE);
                st->hold_dist   = (st->held_kind == GG_KIND_VEH)
                                  ? gg_clampf(st->pref_hold_dist + 2.0f, 6.0f, 28.0f)
                                  : st->pref_hold_dist;

                /* Wake Havok physics using ONLY 100% live-proven PS5 natives! */
                if (st->held_kind == GG_KIND_PED) {
                    g6_clear_ped_tasks(api, h);
                    gg_force(api, h, 0.0f, 0.0f, 6.0f);
                } else {
                    if (st->held_kind == GG_KIND_VEH) {
                        g6_set_vehicle_forward_speed(api, h, 0.5f);
                    }
                    gg_force(api, h, 0.0f, 0.0f, 3.5f);
                }
                g6_vec4_t p0 = g6_get_entity_coords(api, h, 1);
                st->prev_held_pos[0] = p0.x;
                st->prev_held_pos[1] = p0.y;
                st->prev_held_pos[2] = p0.z;

                api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
                g6_set_pad_shake(api, 120, 140);
            }
        }
    }

    /* Handle D-Pad push/pull distance adjustment */
    int32_t ddelta = __atomic_exchange_n(&st->req_dist_delta, 0, __ATOMIC_ACQ_REL);
    if (ddelta != 0 && st->held_ptr != 0ULL && g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) {
        if (ddelta < -2) ddelta = -2;
        else if (ddelta > 2) ddelta = 2;
        st->hold_dist = gg_clampf(st->hold_dist + (float)ddelta * 0.40f, 4.0f, 30.0f);
    }

    /* Handle R2 super-launch (while holding) OR HL2 Gravity Punt (while locked on target)! */
    if (__atomic_exchange_n(&st->req_launch, 0u, __ATOMIC_ACQ_REL)) {
        /* Shared fling path: held -> super-launch (1.00x, +7.5 up), locked -> punt (0.85x, +8.5 up) */
        uint32_t      held = (st->held_ptr != 0ULL) ? 1u : 0u;
        gta6_handle_t fh   = st->held_handle;
        uint32_t      fk   = st->held_kind;
        int           ok   = (int)held;
        if (!held && st->hover_ptr != 0ULL) {
            ok = g6_entity_to_handle(api, st->hover_ptr, &fh, 1);
            fk = st->hover_kind;
        }
        if (ok) {
            float sp = held ? st->launch_speed : st->launch_speed * 0.85f;
            float lx = cam_fwd.x * sp;
            float ly = cam_fwd.y * sp;
            float lz = cam_fwd.z * sp + (held ? 7.5f : 8.5f);
            if (fk == GG_KIND_PED) {
                g6_clear_ped_tasks(api, fh);
            } else if (fk == GG_KIND_VEH && !held) {
                g6_set_vehicle_forward_speed(api, fh, 1.0f);
            }
            gg_force(api, fh, lx, ly, lz);
            g6_set_entity_velocity(api, fh, lx, ly, lz);
            api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
            g6_set_pad_shake(api, held ? 220 : 200, held ? 255 : 240);
            if (held) gg_release(st);
        }
    }

    /* Levitate held entity smoothly to target point in front of camera */
    if (st->held_ptr != 0ULL) {
        st->held_ticks++;
        float tx = cam_pos.x + cam_fwd.x * st->hold_dist;
        float ty = cam_pos.y + cam_fwd.y * st->hold_dist;
        float tz = cam_pos.z + cam_fwd.z * st->hold_dist;
        /* Keep target slightly above ground so cars/NPCs break ground friction cleanly */
        if (tz < cam_pos.z - 0.35f) tz = cam_pos.z - 0.35f;

        g6_vec4_t cur = g6_get_entity_coords(api, st->held_handle, 1);
        float dx = tx - cur.x;
        float dy = ty - cur.y;
        float dz = tz - cur.z;
        float mdx = cur.x - st->prev_held_pos[0];
        float mdy = cur.y - st->prev_held_pos[1];
        float mdz = cur.z - st->prev_held_pos[2];
        float moved2 = mdx * mdx + mdy * mdy + mdz * mdz;
        float err2   = dx * dx + dy * dy + dz * dz;

        /* Break ped locomotion / handbraked vehicles / bolted props via live-proven SET_ENTITY_COORDS */
        int need_lift = (st->held_kind == GG_KIND_PED) ||
                        (st->held_ticks > 2u && moved2 < 0.01f && err2 > 0.64f);
        if (need_lift) {
            float sx = gg_clampf(dx * 0.28f, -1.6f, 1.6f);
            float sy = gg_clampf(dy * 0.28f, -1.6f, 1.6f);
            float sz = gg_clampf(dz * 0.28f + 0.08f, -1.2f, 1.6f);
            g6_set_entity_coords(api, st->held_handle, cur.x + sx, cur.y + sy, cur.z + sz);
        }

        float gain = 7.5f;
        float vx = gg_clampf(dx * gain, -40.0f, 40.0f);
        float vy = gg_clampf(dy * gain, -40.0f, 40.0f);
        float vz = gg_clampf(dz * gain + 1.15f, -32.0f, 36.0f);
        if (st->held_kind == GG_KIND_VEH) {
            /* Gentle upward mass-independent impulse keeps heavy vehicles & trucks awake */
            gg_force(api, st->held_handle,
                     gg_clampf(dx * 0.6f, -3.5f, 3.5f),
                     gg_clampf(dy * 0.6f, -3.5f, 3.5f),
                     gg_clampf(dz * 0.6f + 0.45f, -2.5f, 4.0f));
        }
        g6_set_entity_velocity(api, st->held_handle, vx, vy, vz);

        st->prev_held_pos[0] = cur.x;
        st->prev_held_pos[1] = cur.y;
        st->prev_held_pos[2] = cur.z;
    }

    /* Render Gravity Gun 2D HUD (reticle + best-axis 3x5 micro-font status banner) */
    if (!st->hud_on) return;
    float rad = 0.012f, gap = 0.005f, thk = 0.0022f, bh = 0.015f;
    int hr = 255, hg = 155, hb = 45, ha = 200;
    const char *lbl = aiming ? "GRAV GUN AIM" : (const char *)0;
    if (st->held_ptr != 0ULL) {
        rad = 0.020f; gap = 0.008f; thk = 0.0032f; bh = 0.017f;
        hr = 255; hg = 95; hb = 210; ha = 240;
        lbl = (st->held_kind == GG_KIND_VEH) ? "HOLD VEH R2 LAUNCH" :
              (st->held_kind == GG_KIND_PED) ? "HOLD PED R2 LAUNCH" : "HOLD OBJ R2 LAUNCH";
    } else if (st->hover_ptr != 0ULL) {
        rad = 0.017f; gap = 0.006f; thk = 0.0028f; bh = 0.017f;
        hr = 60; hg = 255; hb = 220; ha = 235;
        lbl = (st->hover_kind == GG_KIND_VEH) ? "LOCK VEH R1 GRAB" :
              (st->hover_kind == GG_KIND_PED) ? "LOCK PED R1 GRAB" : "LOCK OBJ R1 GRAB";
    }
    g6_draw_crosshair(api, rad, gap, thk, hr, hg, hb, ha);
    if (lbl) gg_banner(api, lbl, 0.06f, bh, hr, hg, hb, ha);
}

static void gg_unload(const gta6_api_t *api, void *ctx) {
    gg_state_t *st = (gg_state_t *)ctx;
    uint64_t base = api->eboot_base;
    gg_release(st);
    gg_destroy_prop(api, st);
    __atomic_store_n(&st->armed, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&st->native_wpn_held, 0u, __ATOMIC_RELEASE);

    /* Restore stock CItemDatabase+0x110 labels BEFORE clearing TextDb slots */
    g6_weapon_restore_wheel(&st->lbl_bk);
    g6_text_set_custom(api, 0u, (const char *)0);
    g6_text_set_custom(api, 1u, (const char *)0);
    g6_text_set_custom(api, 2u, (const char *)0);

    const int ids[5] = { st->tg_armed, st->sl_power, st->sl_dist, st->sl_range, st->tg_hud };
    for (uint32_t i = 0u; i < 5u; ++i) g6_settings_unregister_toggle(base, ids[i], GG_TAG);
}

G6MOD_DEFINE(
    .name        = "Gravity Gun",
    .version     = "1.6.1",
    .author      = "ML6",
    .description = "HL2 Gravity Gun in your L1 Weapon Wheel! L2+R1 Grab, R2 Launch/Punt + 5 live MOD OPTIONS settings.",
    .on_init     = gg_init,
    .on_pad      = gg_pad,
    .on_tick     = gg_tick,
    .on_unload   = gg_unload,
);

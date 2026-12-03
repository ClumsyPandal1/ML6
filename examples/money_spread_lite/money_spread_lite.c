/* SPDX-License-Identifier: MIT
 * money_spread_lite.c — Full OG Money Spread v2.0 (8 Viral Poses + 5 Live Props + Hold-Freeze).
 *
 * Open Menu with R3 + D-Pad Up, or trigger instant flex hotkeys:
 *   - L2 + R1 : In-Face 7-Bill Flex (auto-swaps to zoomed base_fp in 1st-Person!)
 *   - L2 + L1 : Dual 10-Bill Flex (5 RH + 5 LH bicep flex / true 2H _fp in 1st-Person!)
 *   - Menu (R3 + D-Pad Up):
 *       1. In-Face 7-Bill Flex       5. Wipe Tears w/ Cash
 *       2. Dual 10-Bill Flex         6. Money Phone (Brick)
 *       3. Dual Face Spread          7. Selfie Flex (L-Hand)
 *       4. Dual Cash Clap            8. 10-Bill Make It Rain
 *       9. Prop Style: BILLS / ROLLS / BRICK / CARDS / CHAMP
 *      10. Auto 1st-Person: ON / OFF
 *
 * Uses direct G6_POOL_OBJECT_RVA mission-entity adoption (avoiding GET_CLOSEST_OBJECT_OF_TYPE's
 * hard-coded exclude-mission-entities filter) and holds peak flex pose hands-free until you move!
 */
#include <gta6/sdk.h>

#define MS_MAX_BILLS  10u
#define MS_MAX_THROWN 10u
#define MS_NUM_POSES   8u
#define MS_NUM_PROPS   5u

#define MS_PF_FAN       (1u << 0)
#define MS_PF_DUAL      (1u << 1)
#define MS_PF_TOSS      (1u << 2)
#define MS_PF_LOOP      (1u << 3)
#define MS_PF_HOLD_LAST (1u << 4)
#define MS_PF_MIRROR_L  (1u << 5)
#define MS_PF_BRICK     (1u << 6)

typedef struct {
    uint64_t    model_hash;
    const char *label;
    uint8_t     is_flat_fan;
    uint8_t     rain_count;
} ms_prop_t;

static const ms_prop_t MS_PROPS[MS_NUM_PROPS] = {
    { G6_PROP_CASH_PILE_POCKET_01A, "BILLS", 1u, 10u },
    { G6_PROP_CASH_ROLL_POCKET_01A, "ROLLS", 0u,  6u },
    { G6_PROP_CASH_BUNDLE_01E,      "BRICK", 0u,  4u },
    { G6_PROP_PLAYING_CARDS_02A,    "CARDS", 1u, 10u },
    { G6_PROP_DRINK_CHAMPAGNE_01A,  "CHAMP", 0u,  4u },
};

typedef struct {
    uint32_t dict, clip, fp_dict, fp_clip, filter, bone;
    float    hold_phase;
    float    pivot_y_off;
    uint8_t  num_bills;
    uint8_t  flags;
    uint8_t  fp_flags;
} ms_pose_t;

static const ms_pose_t MS_POSES[MS_NUM_POSES] = {
    /* 0: In-Face 7-Bill Flex */
    { G6_DICT_CAM_SNAPSHOT, G6_CLIP_CAM_LOOP, G6_DICT_FP_ZOOM_RH, G6_CLIP_BASE_FP,
      G6_FILTER_UPPER_NO_LARM, G6_BONE_SKEL_R_HAND, 0.50f, 0.034f, 7u,
      MS_PF_FAN | MS_PF_LOOP, MS_PF_FAN | MS_PF_LOOP },
    /* 1: Dual 10-Bill Flex */
    { G6_DICT_M_SHOVER, G6_CLIP_DUAL_BICEP_LR, G6_DICT_CELLPHONE_LH, G6_CLIP_2H_LANDSCAPE_FP,
      G6_FILTER_UPPER_FEATHERED, G6_BONE_SKEL_R_HAND, 0.42f, 0.0f, 10u,
      MS_PF_FAN | MS_PF_DUAL, MS_PF_FAN | MS_PF_DUAL | MS_PF_HOLD_LAST },
    /* 2: Dual Face Spread */
    { G6_DICT_CELLPHONE_RH, G6_CLIP_2H_LANDSCAPE, G6_DICT_CELLPHONE_LH, G6_CLIP_2H_LANDSCAPE_FP,
      G6_FILTER_UPPER_FEATHERED, G6_BONE_SKEL_R_HAND, 0.90f, 0.0f, 10u,
      MS_PF_FAN | MS_PF_DUAL | MS_PF_HOLD_LAST, MS_PF_FAN | MS_PF_DUAL | MS_PF_HOLD_LAST },
    /* 3: Dual Cash Clap */
    { G6_DICT_M_SHOVER, G6_CLIP_DUAL_CLAP_LR, 0u, 0u,
      G6_FILTER_UPPER_FEATHERED, G6_BONE_SKEL_R_HAND, 0.45f, 0.0f, 10u,
      MS_PF_FAN | MS_PF_DUAL, MS_PF_FAN | MS_PF_DUAL },
    /* 4: Wipe Tears w/ Cash */
    { G6_DICT_M_SHOVER, G6_CLIP_WIPE_TEARS_LR, 0u, 0u,
      G6_FILTER_UPPER_FEATHERED, G6_BONE_SKEL_R_HAND, 0.38f, 0.0f, 10u,
      MS_PF_FAN | MS_PF_DUAL, MS_PF_FAN | MS_PF_DUAL },
    /* 5: Money Phone (Fat Cash Brick to ear) */
    { G6_DICT_CELLPHONE_RH, G6_CLIP_MONEY_PHONE_R, G6_DICT_CELLPHONE_RH, G6_CLIP_MONEY_PHONE_FP,
      G6_FILTER_BONEMASK_ARMONLY_R, G6_BONE_SKEL_R_HAND, 0.92f, 0.0f, 1u,
      MS_PF_HOLD_LAST | MS_PF_BRICK, MS_PF_HOLD_LAST | MS_PF_BRICK },
    /* 6: Selfie Flex (Mirrored Left-Hand 7-Bill Fan) */
    { G6_DICT_M_SHOVER, G6_CLIP_SELFIE_PHONE_L, G6_DICT_FP_ZOOM_LH, G6_CLIP_BASE_FP,
      G6_FILTER_BONEMASK_ARMONLY_L, G6_BONE_SKEL_L_HAND, 0.45f, 0.0f, 7u,
      MS_PF_FAN | MS_PF_MIRROR_L, MS_PF_FAN | MS_PF_MIRROR_L | MS_PF_LOOP },
    /* 7: 10-Bill Make It Rain (3D Spinning Cash Shower) */
    { G6_DICT_F_SHOUTER, G6_CLIP_DUAL_STOP_LR, 0u, 0u,
      G6_FILTER_UPPER_FEATHERED, G6_BONE_SKEL_R_HAND, 0.28f, 0.0f, 10u,
      MS_PF_FAN | MS_PF_DUAL | MS_PF_TOSS, MS_PF_FAN | MS_PF_DUAL | MS_PF_TOSS },
};

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    uint32_t          auto_fp, fp_forced, prop_style;
    uint32_t          state, pose_id, use_fp, use_fan, target_n;
    uint64_t          active_model;
    uint32_t          spawned, inflight, wait_ticks, fx_ticks, tossed;
    uint32_t          pose_frozen, closing, close_start, started_moving;
    int32_t           bone_main, bone_l;
    gta6_handle_t     player;
    gta6_handle_t     objs[MS_MAX_BILLS];
    uint64_t          obj_ptrs[MS_MAX_BILLS];
    gta6_handle_t     thrown[MS_MAX_THROWN];
    uint32_t          thrown_next;
    float             spawn_pos[3];
    uint32_t          active_dict, active_clip;
    volatile uint32_t left_stick_moving;
    volatile uint32_t req_pose; /* 0 = none, 1..8 = pose_id + 1 */
    volatile uint32_t pad_allow_quick;
} spread_t;

static spread_t g_ms;

static inline uint8_t cur_flags(const spread_t *ms, const ms_pose_t *p) {
    return ms->use_fp ? p->fp_flags : p->flags;
}

static void delete_prop_safe(const gta6_api_t *api, gta6_handle_t h) {
    if (h.lo == 0ULL) return;
    if (g6_handle_to_entity(api, &h) != 0ULL) {
        g6_set_entity_visible(api, h, 0);
        g6_set_entity_coords(api, h, 0.0f, 0.0f, -500.0f);
        api->nat(G6_NAT_DELETE_OBJECT, &h);
        if (h.lo != 0ULL) api->nat(G6_NAT_DELETE_ENTITY, &h);
    }
}

static void cleanup_thrown(spread_t *ms) {
    for (uint32_t i = 0u; i < MS_MAX_THROWN; ++i) {
        delete_prop_safe(ms->api, ms->thrown[i]);
        ms->thrown[i] = (gta6_handle_t){ 0ULL, 0ULL };
    }
    ms->thrown_next = 0u;
}

static void attach_prop(spread_t *ms, uint32_t i, uint32_t n, float spread, uint32_t t) {
    const ms_pose_t *p = &MS_POSES[ms->pose_id];
    uint8_t pf = cur_flags(ms, p);
    int is_left = (pf & MS_PF_MIRROR_L) ? 1 : 0;
    uint32_t hi = i, hn = n;
    int32_t bidx = ms->bone_main;

    if (pf & MS_PF_DUAL) {
        uint32_t half = n >> 1;
        if (half == 0u) half = 1u;
        if (i >= half) {
            is_left = 1;
            hi = i - half;
            hn = n - half;
            bidx = ms->bone_l;
        } else {
            is_left = 0;
            hn = half;
        }
    }

    float px, py, pz, rx, ry, rz;
    if (ms->use_fan) {
        float k2   = (hn > 1u) ? (float)(2 * (int)hi - (int)(hn - 1u)) : 0.0f;
        float th   = (k2 * g6_deg2rad(7.2f) + g6_deg2rad(3.2f) * g6_tri_wave(t + (hi << 1), 12u)) * spread;
        float tilt = g6_deg2rad(6.5f) * g6_tri_wave(t + (is_left ? 4u : 0u), 12u) * spread;
        px = 0.082f + 0.060f * g6_cosf(th);
        py = (0.020f + p->pivot_y_off) + 0.060f * g6_sinf(th);
        pz = -0.012f + k2 * 0.0020f;
        rx = g6_deg2rad(8.0f) + tilt;
        ry = 0.0f;
        rz = g6_deg2rad(90.0f) + th;
        if (is_left) {
            pz = -pz;
            rx = -rx;
        }
    } else {
        /* Chunky prop (Brick / Cash Roll / Champagne): snug handheld palm grip */
        px = 0.115f;
        py = 0.025f + p->pivot_y_off;
        pz = is_left ? 0.018f : -0.018f;
        rx = is_left ? g6_deg2rad(-12.0f) : g6_deg2rad(12.0f);
        ry = 0.0f;
        rz = g6_deg2rad(90.0f);
    }

    g6_attach_args_t a;
    ms->api->memset_fn(&a, 0, sizeof(a));
    a.ent1 = ms->objs[i];
    a.ent2 = ms->player;
    a.bone_idx = (bidx >= 0) ? bidx : 0;
    a.pos[0] = px; a.pos[1] = py; a.pos[2] = pz;
    a.rot[0] = rx; a.rot[1] = ry; a.rot[2] = rz;
    a.fixed_rot = 1;
    a.rot_order = 2;
    ms->api->nat(G6_NAT_ATTACH_ENTITY, &a);
}

static void release_props(spread_t *ms, int scatter) {
    if (scatter) cleanup_thrown(ms);
    for (uint32_t i = 0u; i < ms->spawned && i < MS_MAX_BILLS; ++i) {
        if (ms->objs[i].lo == 0ULL) continue;
        uint64_t dargs[4] = { ms->objs[i].lo, ms->objs[i].hi, (uint64_t)scatter, (uint64_t)scatter };
        ms->api->nat(G6_NAT_DETACH_ENTITY, dargs);
        if (scatter) {
            g6_set_entity_collision(ms->api, ms->objs[i], 1, 1);
            float k2 = (float)(2 * (int)i - (int)(ms->spawned - 1u));
            struct {
                gta6_handle_t e; uint64_t ftype; float f[4]; float off[4];
                uint64_t bone, rel, ign, mass, u58, tw;
            } fa = {
                ms->objs[i], 1ULL,
                { k2 * 0.36f, 2.0f + (float)(i & 3u) * 0.4f, 2.2f + (float)((i * 3u) & 3u) * 0.5f, 0.0f },
                { (i & 1u) ? 0.045f : -0.045f, (i & 2u) ? 0.025f : -0.025f, 0.015f, 0.0f },
                0, 1, 0, 1, 0, 1
            };
            ms->api->nat(G6_NAT_APPLY_FORCE_TO_ENTITY, &fa);
            uint32_t slot = ms->thrown_next++ % MS_MAX_THROWN;
            delete_prop_safe(ms->api, ms->thrown[slot]);
            ms->thrown[slot] = ms->objs[i];
        } else {
            delete_prop_safe(ms->api, ms->objs[i]);
        }
        ms->objs[i]     = (gta6_handle_t){ 0ULL, 0ULL };
        ms->obj_ptrs[i] = 0ULL;
    }
    ms->spawned = 0u;
}

static void play_pose_anim(spread_t *ms, float start_phase, float rate, float blend_in) {
    const ms_pose_t *p = &MS_POSES[ms->pose_id];
    uint8_t pf = cur_flags(ms, p);
    uint32_t dict = (ms->use_fp && p->fp_dict) ? p->fp_dict : p->dict;
    uint32_t clip = (ms->use_fp && p->fp_dict) ? p->fp_clip : p->clip;

    g6_scripted_anim_params_t ap;
    ms->api->memset_fn(&ap, 0, sizeof(ap));
    ap.dict_hash   = dict;
    ap.clip_hash   = clip;
    ap.start_phase = start_phase;
    ap.rate        = rate;
    ap.weight      = 1.0f;
    ap.filter_hash = p->filter;
    ap.blend_in    = blend_in;
    ap.blend_out   = 0.30f;
    ap.aux_blend   = 0.25f;
    ap.duration_ms = -1;
    ap.anim_flags  = (pf & MS_PF_LOOP) ? 1ULL : ((pf & MS_PF_HOLD_LAST) ? 2ULL : 0ULL);
    ap.task_flags  = 1ULL;
    struct { gta6_handle_t ped; g6_scripted_anim_params_t *p; } args = { ms->player, &ap };
    ms->api->nat(G6_NAT_TASK_SCRIPTED_ANIM, &args);
    ms->active_dict = dict;
    ms->active_clip = clip;
}

static void stop_spread(spread_t *ms, int keep_fp) {
    if (ms->fp_forced && !keep_fp) {
        g6_set_first_person(ms->api, 0);
        ms->fp_forced = 0u;
    }
    if (ms->active_dict != 0u) {
        union { float f; uint64_t u; } bo = { 0.30f };
        uint64_t sargs[5] = { ms->player.lo, ms->player.hi, ms->active_dict, ms->active_clip, bo.u };
        ms->api->nat(G6_NAT_STOP_ANIM_TASK, sargs);
        ms->active_dict = 0u;
        ms->active_clip = 0u;
    }
    release_props(ms, 0);
    ms->state = 0u;
    ms->inflight = 0u;
    ms->wait_ticks = 0u;
    ms->pose_frozen = 0u;
    ms->closing = 0u;
}

static void start_pose(spread_t *ms, uint32_t pid) {
    if (pid >= MS_NUM_POSES) pid = 0u;
    int keep_fp = (ms->auto_fp && pid != 6u) ? 1 : 0;
    if (ms->state != 0u) stop_spread(ms, keep_fp);

    ms->pose_id = pid;
    ms->player  = g6_player_ped_id(ms->api);
    if (ms->player.lo == 0ULL) return;

    const ms_pose_t *p  = &MS_POSES[pid];
    const ms_prop_t *pr = &MS_PROPS[ms->prop_style % MS_NUM_PROPS];

    int cur_fp = g6_is_first_person(ms->api);
    ms->use_fp = ((cur_fp || (ms->auto_fp && pid != 6u)) && p->fp_dict != 0u) ? 1u : 0u;
    uint8_t pf = cur_flags(ms, p);

    if (ms->prop_style == 0u && (pf & MS_PF_BRICK)) {
        ms->active_model = G6_PROP_CASH_BUNDLE_01E;
        ms->use_fan      = 0u;
        ms->target_n     = 1u;
    } else {
        ms->active_model = pr->model_hash;
        if (pr->is_flat_fan && (pf & MS_PF_FAN)) {
            ms->use_fan  = 1u;
            ms->target_n = p->num_bills;
        } else {
            ms->use_fan  = 0u;
            ms->target_n = (pf & MS_PF_TOSS) ? pr->rain_count : ((pf & MS_PF_DUAL) ? 2u : 1u);
        }
    }
    if (ms->target_n > MS_MAX_BILLS) ms->target_n = MS_MAX_BILLS;

    struct { gta6_handle_t ped; uint64_t bone; } ba = { ms->player, p->bone };
    ms->bone_main = (int32_t)ms->api->nat(G6_NAT_GET_PED_BONE_INDEX, &ba);
    ba.bone       = G6_BONE_SKEL_L_HAND;
    ms->bone_l    = (int32_t)ms->api->nat(G6_NAT_GET_PED_BONE_INDEX, &ba);

    uint32_t dict = (ms->use_fp && p->fp_dict) ? p->fp_dict : p->dict;
    ms->api->nat1(G6_NAT_REQUEST_MODEL, ms->active_model);
    ms->api->nat1(G6_NAT_REQUEST_ANIM_DICT, dict);
    ms->spawned = 0u; ms->inflight = 0u; ms->wait_ticks = 0u;
    ms->fx_ticks = 0u; ms->tossed = 0u; ms->pose_frozen = 0u; ms->closing = 0u;
    ms->started_moving = __atomic_load_n(&ms->left_stick_moving, __ATOMIC_RELAXED);
    ms->state = 1u;
    g6_menu_force_close(&ms->menu);
}

typedef struct {
    spread_t *ms;
    uint64_t  arch;
    float     x, y, z, best_d2;
    uint64_t  best;
} ms_find_t;

static int ms_find_cb(uint64_t ent, uint32_t idx, void *user) {
    ms_find_t *f = (ms_find_t *)user;
    (void)idx;
    if (*(const volatile uint64_t *)(uintptr_t)(ent + 0x20u) != f->arch) return 0;
    /* Script-spawned objects are mission entities: (ent+0xCC & 0x3FFFFF) != 0x3FFFFF */
    if ((*(const volatile uint32_t *)(uintptr_t)(ent + 0xCCu) & 0x3FFFFFu) == 0x3FFFFFu) return 0;
    for (uint32_t i = 0u; i < f->ms->spawned; ++i) {
        if (f->ms->obj_ptrs[i] == ent) return 0;
    }
    g6_vec4_t pos = g6_entity_get_pos_fast(ent);
    float dx = pos.x - f->x, dy = pos.y - f->y, dz = pos.z - f->z;
    float d2 = dx * dx + dy * dy + dz * dz;
    if (d2 < 36.0f && d2 < f->best_d2) {
        f->best_d2 = d2;
        f->best    = ent;
    }
    return 0;
}

static void exec_pose(int d, void *u) {
    (void)d;
    spread_t *ms = (spread_t *)u;
    start_pose(ms, ms->menu.sel);
}

static const char *get_prop_val(void *u) {
    return MS_PROPS[((spread_t *)u)->prop_style % MS_NUM_PROPS].label;
}
static void exec_prop(int d, void *u) {
    spread_t *ms = (spread_t *)u;
    if (d < 0) ms->prop_style = (ms->prop_style + MS_NUM_PROPS - 1u) % MS_NUM_PROPS;
    else       ms->prop_style = (ms->prop_style + 1u) % MS_NUM_PROPS;
}
static const char *get_fp_val(void *u) { return ((spread_t *)u)->auto_fp ? "ON" : "OFF"; }
static void exec_fp(int d, void *u) { (void)d; ((spread_t *)u)->auto_fp ^= 1u; }

static const g6_menu_item_t ITEMS[] = {
    { "In-Face 7-Bill Flex",   NULL,         exec_pose },
    { "Dual 10-Bill Flex",     NULL,         exec_pose },
    { "Dual Face Spread",      NULL,         exec_pose },
    { "Dual Cash Clap",        NULL,         exec_pose },
    { "Wipe Tears w/ Cash",    NULL,         exec_pose },
    { "Money Phone (Brick)",   NULL,         exec_pose },
    { "Selfie Flex (L-Hand)",  NULL,         exec_pose },
    { "10-Bill Make It Rain",  NULL,         exec_pose },
    { "Prop Style: ",          get_prop_val, exec_prop },
    { "Auto 1st-Person: ",     get_fp_val,   exec_fp   },
};

static __attribute__((noinline)) void ms_toast(const gta6_api_t *api, const char *b) {
    if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) gta6_toast_show(api, "MONEY SPREAD", b, 2.5f);
}

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_ms, 0, sizeof(g_ms));
    g_ms.api     = api;
    g_ms.auto_fp = 1u;
    g6_menu_init(&g_ms.menu, "MONEY SPREAD OG", "X: Flex  L/R: Prop  O: Close",
                 ITEMS, (uint32_t)(sizeof(ITEMS) / sizeof(ITEMS[0])),
                 G6_BTN_R3, G6_BTN_UP, &g_ms);
    *ctx = &g_ms;
    api->log("[money_spread] v2.1.0 OG ready (R3+Up Menu, L2+R1 In-Face Flex, L2+L1 Dual Flex)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    spread_t *ms = (spread_t *)ctx;
    uint32_t mv = ((uint32_t)(pad->lx - 60u) > 136u) | ((uint32_t)(pad->ly - 60u) > 136u);
    __atomic_store_n(&ms->left_stick_moving, mv, __ATOMIC_RELEASE);
    g6_menu_pad(&ms->menu, pad);
    /* OG Quick-Flex hotkeys when on foot & unarmed (or stopping active flex): L2+R1 / L2+L1 */
    if (!ms->menu.open && pad->connected && (pad->prev_buttons & G6_BTN_L2) &&
        __atomic_load_n(&ms->pad_allow_quick, __ATOMIC_ACQUIRE)) {
        if (pad->pressed & G6_BTN_R1) {
            __atomic_store_n(&ms->req_pose, 1u, __ATOMIC_RELEASE);
            pad->suppress_mask |= G6_BTN_R1;
        } else if (pad->pressed & G6_BTN_L1) {
            __atomic_store_n(&ms->req_pose, 2u, __ATOMIC_RELEASE);
            pad->suppress_mask |= G6_BTN_L1;
        }
    }
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    spread_t *ms = (spread_t *)ctx;
    g6_menu_tick(&ms->menu, api);

    uint32_t moving = __atomic_load_n(&ms->left_stick_moving, __ATOMIC_ACQUIRE);
    if (fr->ped_dead || fr->local_ped == 0ULL) {
        __atomic_store_n(&ms->pad_allow_quick, 0u, __ATOMIC_RELEASE);
        stop_spread(ms, 0);
        cleanup_thrown(ms);
        return;
    }

    gta6_handle_t cur_ped = g6_player_ped_id(api);
    if (ms->player.lo != 0ULL && (cur_ped.lo != ms->player.lo || cur_ped.hi != ms->player.hi)) {
        __atomic_store_n(&ms->pad_allow_quick, 0u, __ATOMIC_RELEASE);
        stop_spread(ms, 0);
        cleanup_thrown(ms);
        ms->player = (gta6_handle_t){ 0ULL, 0ULL };
        return;
    }

    if (fr->paused) {
        __atomic_store_n(&ms->pad_allow_quick, 0u, __ATOMIC_RELEASE);
        return;
    }

    int on_foot = (cur_ped.lo != 0ULL) && ((api->nat(G6_NAT_IS_PED_ON_FOOT, &cur_ped) & 1ULL) != 0ULL);
    int unarmed = (cur_ped.lo != 0ULL) && (g6_get_selected_ped_weapon(api, cur_ped) == G6_WPN_HASH_UNARMED);
    int allow   = on_foot && (ms->state != 0u || unarmed);
    __atomic_store_n(&ms->pad_allow_quick, allow ? 1u : 0u, __ATOMIC_RELEASE);

    uint32_t req = __atomic_exchange_n(&ms->req_pose, 0u, __ATOMIC_ACQ_REL);
    if (req != 0u) {
        uint32_t pid = req - 1u;
        if (ms->state == 3u && ms->pose_id == pid && !ms->closing) {
            ms->closing = 1u;
            ms->close_start = ms->fx_ticks;
        } else if (allow) {
            start_pose(ms, pid);
        }
    }

    if (ms->state == 0u) return;

    const ms_pose_t *p = &MS_POSES[ms->pose_id];
    uint8_t pf = cur_flags(ms, p);
    uint32_t dict = (ms->use_fp && p->fp_dict) ? p->fp_dict : p->dict;

    if (ms->state == 1u) {
        if (++ms->wait_ticks >= 180u) {
            stop_spread(ms, 0);
            ms_toast(api, "Asset loading timed out.");
            return;
        }
        if (api->nat1(G6_NAT_HAS_MODEL_LOADED, ms->active_model) &&
            api->nat1(G6_NAT_HAS_ANIM_DICT_LOADED, dict)) {
            ms->state = 2u;
        }
    } else if (ms->state == 2u) {
        if (!ms->inflight) {
            g6_vec4_t pos = g6_get_entity_coords(api, ms->player, 1);
            ms->spawn_pos[0] = pos.x;
            ms->spawn_pos[1] = pos.y;
            ms->spawn_pos[2] = pos.z + 2.5f;
            api->create_object_raw(ms->active_model, ms->spawn_pos);
            ms->inflight = 1u;
            ms->wait_ticks = 0u;
        } else {
            ms->wait_ticks++;
            ms_find_t f;
            api->memset_fn(&f, 0, sizeof(f));
            f.ms      = ms;
            f.arch    = g6_find_archetype(api, ms->active_model);
            f.x       = ms->spawn_pos[0];
            f.y       = ms->spawn_pos[1];
            f.z       = ms->spawn_pos[2];
            f.best_d2 = 1e30f;
            if (f.arch != 0ULL) {
                g6_pool_for_each(api, G6_POOL_OBJECT_RVA, G6_ENTITY_TYPE_OBJECT, ms_find_cb, &f);
            }
            gta6_handle_t cand = { 0ULL, 0ULL };
            if (f.best != 0ULL && g6_entity_to_handle(api, f.best, &cand, 1) &&
                !(api->nat(G6_NAT_IS_ENTITY_ATTACHED, &cand) & 1ULL)) {
                g6_set_entity_collision(api, cand, 0, 0);
                ms->objs[ms->spawned]     = cand;
                ms->obj_ptrs[ms->spawned] = f.best;
                attach_prop(ms, ms->spawned, ms->target_n, 0.0f, 0u);
                ms->spawned++;
                ms->inflight = 0u;
            } else if (ms->wait_ticks > 35u) {
                stop_spread(ms, 0);
                ms_toast(api, "Prop spawn timed out.");
                return;
            }
            if (ms->spawned >= ms->target_n) {
                if (ms->auto_fp && ms->pose_id != 6u && !g6_is_first_person(api)) {
                    g6_set_first_person(api, 1);
                    ms->fp_forced = 1u;
                }
                play_pose_anim(ms, 0.0f, 1.0f, 0.25f);
                api->play_sound_fe(G6_SND_SNAP, "FRONTEND_MENU_SOUNDS");
                ms->state = 3u;
            }
        }
    } else if (ms->state == 3u) {
        ms->fx_ticks++;
        if (!moving) ms->started_moving = 0u;

        uint64_t pargs[5] = { ms->player.lo, ms->player.hi, ms->active_dict, ms->active_clip, 1ULL };
        uint32_t playing  = (uint32_t)(api->nat(G6_NAT_IS_ENTITY_PLAYING_ANIM, pargs) & 1ULL);
        union { uint32_t u; float f; } tb = { (uint32_t)api->nat(G6_NAT_GET_ENTITY_ANIM_TIME, pargs) };

        /* Make It Rain: launch spinning 3D cash shower at release phase + whoosh SFX */
        if ((pf & MS_PF_TOSS) && !ms->tossed && (tb.f >= p->hold_phase || ms->fx_ticks >= 24u)) {
            ms->tossed = 1u;
            api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
            release_props(ms, 1);
        }

        /* OG Hold-Until-Move freeze right at peak flex phase */
        int auto_holds = (pf & (MS_PF_LOOP | MS_PF_HOLD_LAST)) != 0u;
        int want_hold  = (pf & MS_PF_TOSS) ? 0 : !moving;
        if (!ms->closing && !(pf & MS_PF_TOSS) && !auto_holds) {
            uint32_t want_freeze = (uint32_t)(want_hold && (ms->pose_frozen || (playing && tb.f >= p->hold_phase)));
            if (want_freeze != ms->pose_frozen) {
                ms->pose_frozen = want_freeze;
                play_pose_anim(ms, p->hold_phase, want_freeze ? 0.0f : 1.0f, 0.08f);
                if (!want_freeze) { ms->closing = 1u; ms->close_start = ms->fx_ticks; }
            }
        }

        if (!ms->closing) {
            if ((moving && !ms->started_moving && ms->fx_ticks > 20u) ||
                ms->fx_ticks > 1800u ||
                ((pf & MS_PF_TOSS) && ms->fx_ticks > 85u) ||
                (!playing && !ms->pose_frozen && ms->fx_ticks > 30u)) {
                ms->closing = 1u;
                ms->close_start = ms->fx_ticks;
            }
        }

        float s = 1.0f;
        if (ms->fx_ticks < 10u) {
            float u = (float)ms->fx_ticks / 10.0f;
            s = u * (2.0f - u);
        } else if (ms->closing) {
            uint32_t c = ms->fx_ticks - ms->close_start;
            if (c >= 10u || ms->spawned == 0u) {
                stop_spread(ms, 0);
                return;
            }
            float u = 1.0f - ((float)c / 10.0f);
            s = u * u;
        }

        if (ms->use_fan) {
            for (uint32_t i = 0u; i < ms->spawned; ++i) {
                attach_prop(ms, i, ms->spawned, s, ms->fx_ticks);
            }
        }
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    spread_t *ms = (spread_t *)ctx;
    stop_spread(ms, 0);
    cleanup_thrown(ms);
    g6_menu_unload(&ms->menu, api);
}

G6MOD_DEFINE(
    .name        = "Money Spread",
    .version     = "2.1.0",
    .author      = "ClumsyPandal1",
    .description = "OG 8-pose viral cash flex (In-Face, Dual 10-Bill, Wipe Tears, Money Phone, Make It Rain) + 5 props! R3+Up or L2+R1/L1.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

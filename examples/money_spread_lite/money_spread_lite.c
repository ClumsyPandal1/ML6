/* SPDX-License-Identifier: MIT
 * money_spread_lite.c — Clean .g6mod Example of Async Props + Bone Attachment + Dual-Hand Anims!
 *
 * Demonstrates how clean a complex GTA VI prop + animation + physics mod becomes with
 * ML6 Core's split-section relocator (normal floats, g6_sinf/g6_cosf, normal strings!):
 *   - Open menu with R3 + D-Pad Up:
 *       1. In-Face 7-Bill Flex (auto-swaps to zoomed _fp in 1st-Person!)
 *       2. Dual-Hand 10-Bill Spread (5 RH + 5 LH via UpperBodyFeathered_Filter 0x0FCDD409!)
 *       3. 10-Bill Make It Rain (3D spinning APPLY_FORCE_TO_ENTITY shower!)
 *       4. Auto 1st-Person POV Toggle (ON / OFF)
 */
#include <gta6/sdk.h>

#define MAX_BILLS 10u

typedef struct {
    uint32_t dict, clip, fp_dict, fp_clip, filter, num_bills;
    int      dual, toss, loop;
} spread_pose_t;

static const spread_pose_t POSES[3] = {
    { G6_DICT_CAM_SNAPSHOT, G6_CLIP_CAM_LOOP,      G6_DICT_FP_ZOOM_RH,  G6_CLIP_BASE_FP,         G6_FILTER_UPPER_NO_LARM,   7u,  0, 0, 1 },
    { G6_DICT_M_SHOVER,     G6_CLIP_DUAL_BICEP_LR, G6_DICT_CELLPHONE_LH,G6_CLIP_2H_LANDSCAPE_FP, G6_FILTER_UPPER_FEATHERED, 10u, 1, 0, 0 },
    { G6_DICT_F_SHOUTER,    G6_CLIP_DUAL_STOP_LR,  0u,                  0u,                      G6_FILTER_UPPER_FEATHERED, 10u, 1, 1, 0 },
};

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    uint32_t          auto_fp, fp_forced, state, pose_id, use_fp;
    uint32_t          spawned, inflight, wait_ticks, fx_ticks, tossed;
    int32_t           bone_r, bone_l;
    gta6_handle_t     player, objs[MAX_BILLS];
    gta6_handle_t     thrown[8];
    uint32_t          thrown_next;
    float             spawn_pos[3];
    uint32_t          active_dict, active_clip;
    volatile uint32_t left_stick_moving;
} spread_t;

static spread_t g_ms;

static void attach_bill(spread_t *ms, uint32_t i, uint32_t n, float spread, uint32_t t) {
    const spread_pose_t *p = &POSES[ms->pose_id];
    int is_left = 0;
    uint32_t hi = i, hn = n;
    int32_t bidx = ms->bone_r;
    if (p->dual) {
        uint32_t half = n >> 1;
        if (i >= half) { is_left = 1; hi = i - half; hn = n - half; bidx = ms->bone_l; }
        else           { hn = half; }
    }
    float k2   = (float)(2 * (int)hi - (int)(hn - 1u));
    float th   = (k2 * g6_deg2rad(7.2f) + g6_deg2rad(3.2f) * g6_tri_wave(t + (hi << 1), 12u)) * spread;
    float tilt = g6_deg2rad(6.5f) * g6_tri_wave(t + (is_left ? 4u : 0u), 12u) * spread;
    float px   = 0.082f + 0.060f * g6_cosf(th);
    float py   = (p->dual ? 0.020f : 0.054f) + 0.060f * g6_sinf(th);
    float pz   = -0.012f + k2 * 0.0020f;
    float rx   = g6_deg2rad(8.0f) + tilt;
    if (is_left) { pz = -pz; rx = -rx; }

    g6_attach_args_t a;
    ms->api->memset_fn(&a, 0, sizeof(a));
    a.ent1 = ms->objs[i]; a.ent2 = ms->player; a.bone_idx = (bidx >= 0) ? bidx : 0;
    a.pos[0] = px; a.pos[1] = py; a.pos[2] = pz;
    a.rot[0] = rx; a.rot[1] = 0.0f; a.rot[2] = g6_deg2rad(90.0f) + th;
    a.fixed_rot = 1; a.rot_order = 2;
    ms->api->nat(G6_NAT_ATTACH_ENTITY, &a);
}

static void cleanup_props(spread_t *ms) {
    for (uint32_t i = 0u; i < 8u; ++i) {
        if (ms->thrown[i].lo != 0) ms->api->nat(G6_NAT_DELETE_ENTITY, &ms->thrown[i]);
        ms->thrown[i] = (gta6_handle_t){0, 0};
    }
    ms->thrown_next = 0u;
}

static void release_bills(spread_t *ms, int scatter) {
    if (scatter) cleanup_props(ms);
    for (uint32_t i = 0; i < ms->spawned && i < MAX_BILLS; ++i) {
        if (ms->objs[i].lo == 0) continue;
        uint64_t dargs[4] = { ms->objs[i].lo, ms->objs[i].hi, (uint64_t)scatter, (uint64_t)scatter };
        ms->api->nat(G6_NAT_DETACH_ENTITY, dargs);
        if (scatter) {
            float k2 = (float)(2 * (int)i - (int)(ms->spawned - 1u));
            struct {
                gta6_handle_t e; uint64_t ftype; float f[4]; float off[4];
                uint64_t bone, rel, ign, mass, u58, tw;
            } fa = {
                ms->objs[i], 1ULL,
                { k2 * 0.36f, 2.0f + (float)(i & 3u) * 0.4f, 2.0f + (float)((i * 3u) & 3u) * 0.5f, 0.0f },
                { (i & 1u) ? 0.045f : -0.045f, (i & 2u) ? 0.025f : -0.025f, 0.015f, 0.0f },
                0, 1, 0, 1, 0, 1
            };
            ms->api->nat(G6_NAT_APPLY_FORCE_TO_ENTITY, &fa);
            uint32_t slot = ms->thrown_next++ % 8u;
            if (ms->thrown[slot].lo != 0)
                ms->api->nat(G6_NAT_DELETE_ENTITY, &ms->thrown[slot]);
            ms->thrown[slot] = ms->objs[i];
        } else {
            ms->api->nat(G6_NAT_DELETE_ENTITY, dargs);
        }
        ms->objs[i] = (gta6_handle_t){ 0, 0 };
    }
    ms->spawned = 0u;
}

static void stop_spread(spread_t *ms) {
    if (ms->fp_forced) { g6_set_first_person(ms->api, 0); ms->fp_forced = 0u; }
    if (ms->active_dict) {
        union { float f; uint64_t u; } bo = { 0.30f };
        uint64_t sargs[5] = { ms->player.lo, ms->player.hi, ms->active_dict, ms->active_clip, bo.u };
        ms->api->nat(G6_NAT_STOP_ANIM_TASK, sargs);
        ms->active_dict = 0u; ms->active_clip = 0u;
    }
    release_bills(ms, 0);
    ms->state = 0u;
    ms->inflight = 0u; ms->wait_ticks = 0u;
}

static void start_pose(spread_t *ms, uint32_t pid) {
    if (ms->state != 0u) stop_spread(ms);
    ms->pose_id = pid;
    ms->player  = g6_player_ped_id(ms->api);
    if (ms->player.lo == 0) return;

    const spread_pose_t *p = &POSES[pid];
    int cur_fp = g6_is_first_person(ms->api);
    ms->use_fp = ((cur_fp || ms->auto_fp) && p->fp_dict != 0u) ? 1u : 0u;

    struct { gta6_handle_t ped; uint64_t bone; } ba = { ms->player, G6_BONE_SKEL_R_HAND };
    ms->bone_r = (int32_t)ms->api->nat(G6_NAT_GET_PED_BONE_INDEX, &ba);
    ba.bone    = G6_BONE_SKEL_L_HAND;
    ms->bone_l = (int32_t)ms->api->nat(G6_NAT_GET_PED_BONE_INDEX, &ba);

    ms->api->nat1(G6_NAT_REQUEST_MODEL, G6_PROP_CASH_PILE_POCKET_01A);
    ms->api->nat1(G6_NAT_REQUEST_ANIM_DICT, ms->use_fp ? p->fp_dict : p->dict);
    ms->spawned = 0u; ms->inflight = 0u; ms->wait_ticks = 0u; ms->fx_ticks = 0u; ms->tossed = 0u;
    ms->state = 1u;
    g6_menu_force_close(&ms->menu);
}

static void exec_p0(int d, void *u) { (void)d; start_pose((spread_t *)u, 0u); }
static void exec_p1(int d, void *u) { (void)d; start_pose((spread_t *)u, 1u); }
static void exec_p2(int d, void *u) { (void)d; start_pose((spread_t *)u, 2u); }
static const char *get_fp_val(void *u) { return ((spread_t *)u)->auto_fp ? "ON" : "OFF"; }
static void exec_fp(int d, void *u) { (void)d; ((spread_t *)u)->auto_fp ^= 1u; }

static const g6_menu_item_t ITEMS[] = {
    { "In-Face 7-Bill Flex",   NULL,       exec_p0 },
    { "Dual 10-Bill Spread",   NULL,       exec_p1 },
    { "10-Bill Make It Rain",  NULL,       exec_p2 },
    { "Auto 1st-Person: ",     get_fp_val, exec_fp },
};

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_ms, 0, sizeof(g_ms));
    g_ms.api = api; g_ms.auto_fp = 1u;
    g6_menu_init(&g_ms.menu, "MONEY SPREAD LITE", "X: Flex  O: Close",
                 ITEMS, 4u, G6_BTN_R3, G6_BTN_UP, &g_ms);
    *ctx = &g_ms;
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    spread_t *ms = (spread_t *)ctx;
    __atomic_store_n(&ms->left_stick_moving, ((uint32_t)(pad->lx - 60u) > 136u) | ((uint32_t)(pad->ly - 60u) > 136u), __ATOMIC_RELEASE);
    g6_menu_pad(&ms->menu, pad);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    spread_t *ms = (spread_t *)ctx;
    g6_menu_tick(&ms->menu, api);
    uint32_t moving = __atomic_exchange_n(&ms->left_stick_moving, 0u, __ATOMIC_ACQ_REL);
    if (fr->ped_dead || fr->local_ped == 0) {
        stop_spread(ms); cleanup_props(ms);
        return;
    }
    gta6_handle_t cur_ped = g6_player_ped_id(api);
    if (ms->player.lo && (cur_ped.lo != ms->player.lo || cur_ped.hi != ms->player.hi)) {
        stop_spread(ms); cleanup_props(ms);
        ms->player = (gta6_handle_t){0, 0};
        return;
    }
    if (fr->paused || ms->state == 0u) return;

    const spread_pose_t *p = &POSES[ms->pose_id];
    uint32_t dict = ms->use_fp ? p->fp_dict : p->dict;
    uint32_t clip = ms->use_fp ? p->fp_clip : p->clip;

    if (ms->state == 1u) {
        if (++ms->wait_ticks >= 180u) {
            stop_spread(ms);
            if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE)
                gta6_toast_show(api, "MONEY SPREAD LITE", "Asset loading timed out.", 2.5f);
            return;
        }
        if (api->nat1(G6_NAT_HAS_MODEL_LOADED, G6_PROP_CASH_PILE_POCKET_01A) &&
            api->nat1(G6_NAT_HAS_ANIM_DICT_LOADED, dict)) {
            ms->state = 2u;
        }
    } else if (ms->state == 2u) {
        if (!ms->inflight) {
            g6_vec4_t pos = g6_get_entity_coords(api, ms->player, 1);
            ms->spawn_pos[0] = pos.x; ms->spawn_pos[1] = pos.y; ms->spawn_pos[2] = pos.z + 2.5f;
            api->create_object_raw(G6_PROP_CASH_PILE_POCKET_01A, ms->spawn_pos);
            ms->inflight = 1u; ms->wait_ticks = 0u;
        } else {
            ms->wait_ticks++;
            union { float f; uint32_t u; } x = {ms->spawn_pos[0]}, y = {ms->spawn_pos[1]}, z = {ms->spawn_pos[2]}, r = {0.5f};
            uint64_t g[6] = { (uint64_t)x.u | ((uint64_t)y.u << 32), z.u, r.u, G6_PROP_CASH_PILE_POCKET_01A, 0, 0 };
            gta6_handle_t cand = { 0, 0 };
            api->nat_out(G6_NAT_GET_CLOSEST_OBJ_TYPE, g, &cand);
            int dup = 0;
            for (uint32_t i = 0; i < ms->spawned; ++i) if (ms->objs[i].lo == cand.lo) dup = 1;
            if (cand.lo != 0 && !dup) {
                ms->objs[ms->spawned] = cand;
                attach_bill(ms, ms->spawned, p->num_bills, 0.0f, 0u);
                ms->spawned++; ms->inflight = 0u;
            } else if (ms->wait_ticks > 30u) {
                stop_spread(ms);
                if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE)
                    gta6_toast_show(api, "MONEY SPREAD LITE", "Object spawn timed out. Pose cancelled.", 2.5f);
                return;
            }
            if (ms->spawned >= p->num_bills) {
                if (ms->auto_fp && !g6_is_first_person(api)) { g6_set_first_person(api, 1); ms->fp_forced = 1u; }
                g6_scripted_anim_params_t ap;
                api->memset_fn(&ap, 0, sizeof(ap));
                ap.dict_hash = dict; ap.clip_hash = clip; ap.rate = 1.0f; ap.weight = 1.0f;
                ap.filter_hash = p->filter; ap.blend_in = 0.25f; ap.blend_out = 0.30f; ap.aux_blend = 0.25f;
                ap.duration_ms = -1; ap.anim_flags = p->loop ? 1ULL : 2ULL; ap.task_flags = 1ULL;
                struct { gta6_handle_t ped; g6_scripted_anim_params_t *p; } args = { ms->player, &ap };
                api->nat(G6_NAT_TASK_SCRIPTED_ANIM, &args);
                ms->active_dict = dict; ms->active_clip = clip;
                api->play_sound_fe(G6_SND_SNAP, "FRONTEND_MENU_SOUNDS");
                ms->state = 3u;
            }
        }
    } else if (ms->state == 3u) {
        ms->fx_ticks++;
        float s = (ms->fx_ticks < 10u) ? ((float)ms->fx_ticks / 10.0f) : 1.0f;
        if (p->toss && !ms->tossed && ms->fx_ticks >= 25u) {
            ms->tossed = 1u;
            api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
            release_bills(ms, 1);
        }
        for (uint32_t i = 0; i < ms->spawned; ++i) attach_bill(ms, i, ms->spawned, s, ms->fx_ticks);
        if ((moving && ms->fx_ticks > 35u) || ms->fx_ticks > 600u || (p->toss && ms->fx_ticks > 90u)) {
            stop_spread(ms);
        }
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    spread_t *ms = (spread_t *)ctx;
    stop_spread(ms);
    cleanup_props(ms);
    g6_menu_unload(&ms->menu, api);
}

G6MOD_DEFINE(
    .name        = "money_spread_lite",
    .version     = "1.0.0",
    .author      = "ClumsyPandali",
    .description = "Animated cash-bill flex, dual-hand money spread & Make It Rain physics shower. Menu: R3+D-Pad Up.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

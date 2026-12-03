/* SPDX-License-Identifier: MIT
 * npc_crowd_control.c — GTA VI PS5 (.g6mod) NPC & Crowd AI Director v2.1.0!
 *
 * Focus an NPC (8s auto-latch!) or toggle Scope -> CROWD 22M, open R1 + D-Pad Down:
 *   0. Scope: 1 NPC / CROWD 22M (CPed pool scan within 22m, up to 16 NPCs)
 *   1. Stick Up! (TASK_HANDS_UP)
 *   2. Turn & Stare at Player
 *   3. Panic & Flee! (TASK_SMART_FLEE_COORD)
 *   4. Attack Player (TASK_COMBAT_PED)
 *   5. Clear Tasks
 *   6. Infinite Ammo + Clip Toggle
 */
#include <gta6/sdk.h>

#define NC_MAX_CROWD 16u

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    uint32_t          inf_ammo;
    uint32_t          crowd_mode;
    uint32_t          latch_until_ms;
    uint32_t          cur_ms;
    uint64_t          local_ped_ptr;
    gta6_handle_t     ammo_ped;
    gta6_handle_t     latched_ped;
    char              msg[48];
} npc_ctrl_t;

static npc_ctrl_t g_nc;

static const char *get_scope_val(void *u) { return ((npc_ctrl_t *)u)->crowd_mode ? "CROWD 22M" : "1 NPC"; }
static const char *get_ammo_val(void *u)  { return ((npc_ctrl_t *)u)->inf_ammo ? "ON" : "OFF"; }
static void exec_scope(int dir, void *u)  { (void)dir; ((npc_ctrl_t *)u)->crowd_mode ^= 1u; }

typedef struct {
    const gta6_api_t *api;
    uint64_t          local_ped;
    float             px, py;
    gta6_handle_t    *out;
    uint32_t          cnt, max;
} nc_scan_t;

static int nc_scan_cb(uint64_t ent, uint32_t idx, void *user) {
    (void)idx;
    nc_scan_t *s = (nc_scan_t *)user;
    if (s->cnt >= s->max) return 1;
    if (ent == s->local_ped) return 0;
    g6_vec4_t pos = g6_entity_get_pos_fast(ent);
    if (g6_dist2_2d(pos.x, pos.y, s->px, s->py) > (22.0f * 22.0f)) return 0;
    gta6_handle_t h = { 0ULL, 0ULL };
    if (!g6_entity_to_handle(s->api, ent, &h, 1) || h.lo == 0ULL) return 0;
    if (s->api->nat(G6_NAT_IS_ENTITY_DEAD, &h)) return 0;
    s->out[s->cnt++] = h;
    return (s->cnt >= s->max) ? 1 : 0;
}

static int valid_npc(const gta6_api_t *api, gta6_handle_t th, gta6_handle_t pl) {
    return th.lo != 0ULL && (th.lo != pl.lo || th.hi != pl.hi) &&
           g6_is_entity_a_ped(api, th) && !api->nat(G6_NAT_IS_ENTITY_DEAD, &th);
}

static uint32_t resolve_targets(npc_ctrl_t *nc, gta6_handle_t *pl, gta6_handle_t *out, uint32_t max) {
    const gta6_api_t *api = nc->api;
    *pl = g6_player_ped_id(api);
    if (pl->lo == 0ULL) return 0u;
    if (nc->crowd_mode) {
        g6_vec4_t pp = g6_get_entity_coords(api, *pl, 1);
        nc_scan_t sc = { api, nc->local_ped_ptr, pp.x, pp.y, out, 0u, max };
        g6_pool_for_each(api, G6_POOL_PED_RVA, G6_ENTITY_TYPE_PED, nc_scan_cb, &sc);
        return sc.cnt;
    }
    gta6_handle_t th = g6_get_focused_target(api);
    if (!valid_npc(api, th, *pl) &&
        nc->latched_ped.lo != 0ULL && ((int32_t)(nc->latch_until_ms - nc->cur_ms) > 0) &&
        valid_npc(api, nc->latched_ped, *pl)) {
        th = nc->latched_ped;
    }
    if (!valid_npc(api, th, *pl)) return 0u;
    out[0] = th;
    return 1u;
}

static void dispatch_task(npc_ctrl_t *nc, uint32_t kind) {
    gta6_handle_t pl, list[NC_MAX_CROWD];
    uint32_t n = resolve_targets(nc, &pl, list, NC_MAX_CROWD);
    if (n == 0u) {
        g6_menu_close_with_toast(&nc->menu, nc->api, "NPC DIRECTOR",
                                 nc->crowd_mode ? "No NPCs within 22m!" : "Look at/L2-focus an NPC first!", 2.5f);
        return;
    }
    const gta6_api_t *api = nc->api;
    g6_vec4_t pos = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (kind == 2u) pos = g6_get_entity_coords(api, pl, 1);
    for (uint32_t i = 0u; i < n; ++i) {
        gta6_handle_t th = list[i];
        if (kind != 1u) g6_clear_ped_tasks(api, th);
        if (kind == 0u)      g6_task_hands_up(api, th, 10000, pl);
        else if (kind == 1u) { g6_task_turn_to_face(api, th, pl, 8000); g6_task_look_at_entity(api, th, pl, 8000); }
        else if (kind == 2u) g6_task_smart_flee_coord(api, th, pos.x, pos.y, pos.z, 80.0f, 15000);
        else if (kind == 3u) g6_task_combat_ped(api, th, pl);
    }
    api->play_sound_fe(G6_SND_SNAP, "FRONTEND_MENU_SOUNDS");
    g6_set_pad_shake(api, 120, 160);
    char num[12];
    g6_u32_to_str(num, n);
    char *p = nc->msg, *e = nc->msg + sizeof(nc->msg) - 1u;
    p = g6_str_append(p, e, "Directed ");
    p = g6_str_append(p, e, num);
    p = g6_str_append(p, e, " NPC(s)!");
    *p = '\0';
    g6_menu_close_with_toast(&nc->menu, api, "NPC DIRECTOR", nc->msg, 2.2f);
}

static void exec_task(int dir, void *u) {
    (void)dir;
    npc_ctrl_t *nc = (npc_ctrl_t *)u;
    if (nc->menu.sel >= 1u && nc->menu.sel <= 5u) dispatch_task(nc, nc->menu.sel - 1u);
}

static void exec_ammo(int dir, void *u) {
    (void)dir;
    npc_ctrl_t *nc = (npc_ctrl_t *)u;
    if (nc->ammo_ped.lo != 0ULL) {
        g6_set_infinite_ammo(nc->api, nc->ammo_ped, 0);
        g6_set_infinite_ammo_clip(nc->api, nc->ammo_ped, 0);
    }
    nc->inf_ammo ^= 1u;
    gta6_handle_t pl = g6_player_ped_id(nc->api);
    if (pl.lo != 0ULL) {
        nc->ammo_ped = pl;
        g6_set_infinite_ammo(nc->api, pl, (int)nc->inf_ammo);
        g6_set_infinite_ammo_clip(nc->api, pl, (int)nc->inf_ammo);
    }
}

static const g6_menu_item_t ITEMS[] = {
    { "Scope: ",                 get_scope_val, exec_scope },
    { "Stick Up! (Hands Up)",    NULL,          exec_task  },
    { "Turn & Stare at Player",  NULL,          exec_task  },
    { "Panic & Flee!",           NULL,          exec_task  },
    { "Attack Player",           NULL,          exec_task  },
    { "Clear Tasks",             NULL,          exec_task  },
    { "Infinite Ammo + Clip: ",  get_ammo_val,  exec_ammo  },
};

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_nc, 0, sizeof(g_nc));
    g_nc.api = api;
    g6_menu_init(&g_nc.menu,
                 "NPC DIRECTOR",
                 "L/R: Scope | X: Run | O: Close",
                 ITEMS, (uint32_t)(sizeof(ITEMS) / sizeof(ITEMS[0])),
                 G6_BTN_R1, G6_BTN_DOWN, &g_nc);
    *ctx = &g_nc;
    api->log("[npc_crowd_control] v2.1.0 ready (R1+Down: 8s target latch + CROWD 22M)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    g6_menu_pad(&((npc_ctrl_t *)ctx)->menu, pad);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    npc_ctrl_t *nc = (npc_ctrl_t *)ctx;
    nc->cur_ms = fr->game_time_ms;
    nc->local_ped_ptr = fr->local_ped;
    g6_menu_tick(&nc->menu, api);
    if (fr->paused || fr->ped_dead || !fr->local_ped) return;

    gta6_handle_t pl = g6_player_ped_id(api);
    if (!nc->menu.open && pl.lo != 0ULL) {
        gta6_handle_t foc = g6_get_focused_target(api);
        if (valid_npc(api, foc, pl)) {
            nc->latched_ped = foc;
            nc->latch_until_ms = fr->game_time_ms + 8000u;
        }
    }

    if (!nc->inf_ammo || pl.lo == 0ULL) return;
    if (pl.lo != nc->ammo_ped.lo || pl.hi != nc->ammo_ped.hi) {
        if (nc->ammo_ped.lo) {
            g6_set_infinite_ammo(api, nc->ammo_ped, 0);
            g6_set_infinite_ammo_clip(api, nc->ammo_ped, 0);
        }
        nc->ammo_ped = pl;
        g6_set_infinite_ammo(api, pl, 1);
        g6_set_infinite_ammo_clip(api, pl, 1);
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    npc_ctrl_t *nc = (npc_ctrl_t *)ctx;
    if (nc->ammo_ped.lo != 0ULL) {
        g6_set_infinite_ammo(api, nc->ammo_ped, 0);
        g6_set_infinite_ammo_clip(api, nc->ammo_ped, 0);
    }
    if (nc->inf_ammo) {
        gta6_handle_t pl = g6_player_ped_id(api);
        if (pl.lo != 0ULL) {
            g6_set_infinite_ammo(api, pl, 0);
            g6_set_infinite_ammo_clip(api, pl, 0);
        }
    }
    g6_menu_unload(&nc->menu, api);
}

G6MOD_DEFINE(
    .name        = "npc_crowd_control",
    .version     = "2.1.0",
    .author      = "ClumsyPandali",
    .description = "Direct focused NPC (8s latch) or 22m crowd (hands up, stare, flee, combat) + Infinite Ammo. Menu: R1+Down.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

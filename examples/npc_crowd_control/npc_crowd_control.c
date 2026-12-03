/* SPDX-License-Identifier: MIT
 * npc_crowd_control.c — GTA VI PS5 (.g6mod) NPC AI Director & Infinite Ammo Toolkit!
 *
 * Focus/target any Vice City NPC (L2 / interact) and open menu with L3 + D-Pad Down:
 *   1. Stick Up! (TASK_HANDS_UP 0x06D1CBF0)
 *   2. Turn & Stare at Me (TASK_TURN_PED_TO_FACE_ENTITY + TASK_LOOK_AT_ENTITY)
 *   3. Panic & Flee! (TASK_SMART_FLEE_COORD 0x06D3EE10)
 *   4. Attack Player (TASK_COMBAT_PED 0x06D1BF30)
 *   5. Clear Tasks (CLEAR_PED_TASKS 0x06D2F5C0)
 *   6. Infinite Ammo & No-Reload Clip Toggle (0x06D7CBC0 + 0x06D83800)
 */
#include <gta6/sdk.h>

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    uint32_t          inf_ammo;
    gta6_handle_t     ammo_ped;
} npc_ctrl_t;

static npc_ctrl_t g_nc;

static const char *get_ammo_val(void *u) { return ((npc_ctrl_t *)u)->inf_ammo ? "ON" : "OFF"; }

static gta6_handle_t require_target(npc_ctrl_t *nc, gta6_handle_t *out_player) {
    *out_player = g6_player_ped_id(nc->api);
    gta6_handle_t th = g6_get_focused_target(nc->api);
    if (th.lo == 0 || (th.lo == out_player->lo && th.hi == out_player->hi) || !g6_is_entity_a_ped(nc->api, th) || nc->api->nat(G6_NAT_IS_ENTITY_DEAD, &th)) {
        g6_menu_close_with_toast(&nc->menu, nc->api, "NPC DIRECTOR", "Focus an NPC with L2 first!", 2.5f);
        return (gta6_handle_t){ 0, 0 };
    }
    return th;
}

static void exec_hands_up(int dir, void *u) {
    (void)dir;
    npc_ctrl_t *nc = (npc_ctrl_t *)u;
    gta6_handle_t pl, th = require_target(nc, &pl);
    if (th.lo == 0) return;
    g6_clear_ped_tasks(nc->api, th);
    g6_task_hands_up(nc->api, th, 10000, pl);
    nc->api->log("[npc_crowd_control] TASK_HANDS_UP dispatched");
}

static void exec_stare(int dir, void *u) {
    (void)dir;
    npc_ctrl_t *nc = (npc_ctrl_t *)u;
    gta6_handle_t pl, th = require_target(nc, &pl);
    if (th.lo == 0) return;
    g6_task_turn_to_face(nc->api, th, pl, 8000);
    g6_task_look_at_entity(nc->api, th, pl, 8000);
    nc->api->log("[npc_crowd_control] TASK_TURN + LOOK_AT dispatched");
}

static void exec_flee(int dir, void *u) {
    (void)dir;
    npc_ctrl_t *nc = (npc_ctrl_t *)u;
    gta6_handle_t pl, th = require_target(nc, &pl);
    if (th.lo == 0) return;
    g6_vec4_t pos = g6_get_entity_coords(nc->api, pl, 1);
    g6_clear_ped_tasks(nc->api, th);
    g6_task_smart_flee_coord(nc->api, th, pos.x, pos.y, pos.z, 80.0f, 15000);
    nc->api->log("[npc_crowd_control] TASK_SMART_FLEE_COORD dispatched");
}

static void exec_brawl(int dir, void *u) {
    (void)dir;
    npc_ctrl_t *nc = (npc_ctrl_t *)u;
    gta6_handle_t pl, th = require_target(nc, &pl);
    if (th.lo == 0) return;
    g6_clear_ped_tasks(nc->api, th);
    g6_task_combat_ped(nc->api, th, pl);
    nc->api->log("[npc_crowd_control] TASK_COMBAT_PED dispatched");
}

static void exec_calm(int dir, void *u) {
    (void)dir;
    npc_ctrl_t *nc = (npc_ctrl_t *)u;
    gta6_handle_t pl, th = require_target(nc, &pl);
    if (th.lo == 0) return;
    g6_clear_ped_tasks(nc->api, th);
}

static void exec_ammo(int dir, void *u) {
    (void)dir;
    npc_ctrl_t *nc = (npc_ctrl_t *)u;
    if (nc->ammo_ped.lo != 0) {
        g6_set_infinite_ammo(nc->api, nc->ammo_ped, 0);
        g6_set_infinite_ammo_clip(nc->api, nc->ammo_ped, 0);
    }
    nc->inf_ammo ^= 1u;
    gta6_handle_t pl = g6_player_ped_id(nc->api);
    if (pl.lo != 0) {
        nc->ammo_ped = pl;
        g6_set_infinite_ammo(nc->api, pl, (int)nc->inf_ammo);
        g6_set_infinite_ammo_clip(nc->api, pl, (int)nc->inf_ammo);
    }
}

static const g6_menu_item_t ITEMS[] = {
    { "Stick Up! (Hands Up)",    NULL,         exec_hands_up },
    { "Turn & Stare at Player",  NULL,         exec_stare    },
    { "Panic & Flee!",           NULL,         exec_flee     },
    { "Attack Player",           NULL,         exec_brawl    },
    { "Clear Tasks",      NULL,         exec_calm     },
    { "Infinite Ammo + Clip: ",  get_ammo_val, exec_ammo     },
};

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_nc, 0, sizeof(g_nc));
    g_nc.api = api;
    g6_menu_init(&g_nc.menu,
                 "NPC DIRECTOR",
                 "Focus NPC w/ L2 | X: Run  O: Close",
                 ITEMS, (uint32_t)(sizeof(ITEMS) / sizeof(ITEMS[0])),
                 G6_BTN_L3, G6_BTN_DOWN, &g_nc);
    *ctx = &g_nc;
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    g6_menu_pad(&((npc_ctrl_t *)ctx)->menu, pad);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    npc_ctrl_t *nc = (npc_ctrl_t *)ctx;
    g6_menu_tick(&nc->menu, api);
    if (fr->paused || fr->ped_dead || !fr->local_ped || !nc->inf_ammo) return;
    gta6_handle_t pl = g6_player_ped_id(api);
    if (pl.lo && (pl.lo != nc->ammo_ped.lo || pl.hi != nc->ammo_ped.hi)) {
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
    if (nc->ammo_ped.lo != 0) {
        g6_set_infinite_ammo(api, nc->ammo_ped, 0);
        g6_set_infinite_ammo_clip(api, nc->ammo_ped, 0);
    }
    if (nc->inf_ammo) {
        gta6_handle_t pl = g6_player_ped_id(api);
        if (pl.lo != 0) {
            g6_set_infinite_ammo(api, pl, 0);
            g6_set_infinite_ammo_clip(api, pl, 0);
        }
    }
    g6_menu_unload(&nc->menu, api);
}

G6MOD_DEFINE(
    .name        = "npc_crowd_control",
    .version     = "1.0.0",
    .author      = "ML6",
    .description = "Direct nearby NPCs (hands up, stare, flee, combat) plus Infinite Ammo toggle. Menu: L3+D-Pad Down.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

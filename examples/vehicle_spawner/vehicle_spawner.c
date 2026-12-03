/* SPDX-License-Identifier: MIT
 * vehicle_spawner.c — GTA VI PS5 (.g6mod) Live Vehicle Spawner & Garage Toolkit!
 *
 * Open OEM Type 1 Menu with L3 + D-Pad Right:
 *   - Cycle & spawn 10 Vice City vehicles right in front of the player via the direct
 *     engine helper 0x06DDD370 (queues request & streams the vehicle model automatically,
 *     bypassing the script-promise crash in CREATE_VEHICLE 0x06D98BF0!)
 *   - Super Nitro Boost, Fix Body Deformation, and Toggle Engine On/Off
 *   - Logs every spawn to ML6 Core's live PC debug console (`api->log`)!
 */
#include <gta6/sdk.h>

typedef struct {
    const char *name;
    uint64_t    hash;
    float       dist;   /* metres in front of the player */
} veh_entry_t;

static const veh_entry_t VEHICLES[] = {
    { "Banshee",          G6_VEH_BANSHEE,    6.0f  },
    { "Cheetah Classic",  G6_VEH_CHEETAH2,   6.0f  },
    { "Comet S2",         G6_VEH_COMET7,     6.0f  },
    { "Coquette D10",     G6_VEH_COQUETTE4,  6.0f  },
    { "Emerus",           G6_VEH_EMERUS,     6.0f  },
    { "Infernus Classic", G6_VEH_INFERNUS2,  6.0f  },
    { "Dominator GT",     G6_VEH_DOMINATOR9, 6.0f  },
    { "Bison 900",        G6_VEH_BISON900,   7.0f  },
    { "Rhino Tank",       G6_VEH_RHINO,      9.0f  },
    { "P-996 Lazer",      G6_VEH_LAZER,      15.0f },
};
#define NUM_VEHICLES (sizeof(VEHICLES) / sizeof(VEHICLES[0]))

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    uint32_t          veh_idx;
    uint32_t          engine_on;
} spawner_t;

static spawner_t g_sp;

static const char *get_veh_name(void *u) { return VEHICLES[((spawner_t *)u)->veh_idx].name; }

/* Runs on the script thread (g6_menu_tick executes callbacks from on_tick). */
static void spawn_selected(spawner_t *sp) {
    const gta6_api_t  *api = sp->api;
    const veh_entry_t *v   = &VEHICLES[sp->veh_idx];
    gta6_handle_t ped = g6_player_ped_id(api);
    if (ped.lo == 0) return;

    g6_vec4_t pos = g6_get_entity_coords(api, ped, 1);
    g6_vec4_t fwd = g6_get_entity_forward_vec(api, ped);
    float hdg = g6_get_entity_heading(api, ped); /* radians */
    float x = pos.x + fwd.x * v->dist;
    float y = pos.y + fwd.y * v->dist;
    float z = pos.z + 0.5f;
    float gz = 0.0f;
    if (g6_get_ground_z(api, x, y, pos.z + 2.0f, &gz)) z = gz + 1.0f;

    uint32_t st = 0u;
    g6_create_vehicle_raw(api, v->hash, x, y, z, hdg, &st);

    if (st == G6_VEH_ST_QUEUED) {
        api->play_sound_fe(G6_SND_SNAP, "FRONTEND_MENU_SOUNDS");
        g6_set_pad_shake(api, 140, 180);
        g6_menu_close_with_toast(&sp->menu, api, "VEHICLE SPAWNER", "Spawn queued", 2.5f);
        api->log("[vehicle_spawner] spawn queued via 0x06DDD370");
        return;
    }
    const char *why = "Engine rejected the request.";
    if (st == G6_VEH_ST_QUEUE_FULL)         why = "Spawn queue busy. Try again.";
    else if (st == G6_VEH_ST_BAD_REQUEST)   why = "Bad model/position or vehicle limit.";
    else if (st == G6_VEH_ST_NOT_A_VEHICLE) why = "Model is not a vehicle.";
    g6_menu_close_with_toast(&sp->menu, api, "VEHICLE SPAWNER", why, 2.5f);
    api->log(why);
}

static void exec_cycle_veh(int dir, void *u) {
    spawner_t *sp = (spawner_t *)u;
    if (dir == 0) {
        spawn_selected(sp);
        return;
    }
    uint32_t n = (uint32_t)NUM_VEHICLES;
    sp->veh_idx = (sp->veh_idx + ((dir < 0) ? (n - 1u) : 1u)) % n;
}

static void exec_fix_car(int dir, void *u) {
    (void)dir;
    spawner_t *sp = (spawner_t *)u;
    gta6_handle_t ped = g6_player_ped_id(sp->api);
    gta6_handle_t veh = (ped.lo != 0) ? g6_get_vehicle_ped_is_in(sp->api, ped, 0) : (gta6_handle_t){0, 0};
    if (veh.lo == 0) {
        g6_menu_close_with_toast(&sp->menu, sp->api, "VEHICLE SPAWNER", "Get into a vehicle first!", 2.5f);
        return;
    }
    g6_fix_vehicle_deformation(sp->api, veh);
    g6_set_pad_shake(sp->api, 120, 140);
    sp->api->log("[vehicle_spawner] fixed vehicle deformation");
}

static void exec_boost(int dir, void *u) {
    (void)dir;
    spawner_t *sp = (spawner_t *)u;
    gta6_handle_t ped = g6_player_ped_id(sp->api);
    gta6_handle_t veh = (ped.lo != 0) ? g6_get_vehicle_ped_is_in(sp->api, ped, 0) : (gta6_handle_t){0, 0};
    if (veh.lo == 0) {
        g6_menu_close_with_toast(&sp->menu, sp->api, "VEHICLE SPAWNER", "Get into a vehicle first!", 2.5f);
        return;
    }
    g6_set_vehicle_forward_speed(sp->api, veh, 55.0f);
    g6_set_pad_shake(sp->api, 220, 240);
    sp->api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
}

static void exec_engine(int dir, void *u) {
    (void)dir;
    spawner_t *sp = (spawner_t *)u;
    gta6_handle_t ped = g6_player_ped_id(sp->api);
    gta6_handle_t veh = (ped.lo != 0) ? g6_get_vehicle_ped_is_in(sp->api, ped, 0) : (gta6_handle_t){0, 0};
    if (veh.lo == 0) {
        g6_menu_close_with_toast(&sp->menu, sp->api, "VEHICLE SPAWNER", "Get into a vehicle first!", 2.5f);
        return;
    }
    sp->engine_on ^= 1u;
    g6_set_vehicle_engine_on(sp->api, veh, (int)sp->engine_on, 1, 0);
}

static const g6_menu_item_t ITEMS[] = {
    { "Spawn (L/R, X): ",     get_veh_name, exec_cycle_veh },
    { "Fix Vehicle Body",     NULL,         exec_fix_car   },
    { "Nitro Boost (55 m/s)", NULL,         exec_boost     },
    { "Toggle Engine (On/Off)", NULL,         exec_engine    },
};

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_sp, 0, sizeof(g_sp));
    g_sp.api       = api;
    g_sp.engine_on = 1u;
    g6_menu_init(&g_sp.menu,
                 "VEHICLE SPAWNER",
                 "L/R: Pick  X: Spawn  O: Close",
                 ITEMS, (uint32_t)(sizeof(ITEMS) / sizeof(ITEMS[0])),
                 G6_BTN_L3, G6_BTN_RIGHT, &g_sp);
    *ctx = &g_sp;
    api->log("[vehicle_spawner] initialized (L3 + D-Pad Right)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    g6_menu_pad(&((spawner_t *)ctx)->menu, pad);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    (void)fr;
    g6_menu_tick(&((spawner_t *)ctx)->menu, api);
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    spawner_t *sp = (spawner_t *)ctx;
    g6_menu_unload(&sp->menu, api);
}

G6MOD_DEFINE(
    .name        = "vehicle_spawner",
    .version     = "1.0.0",
    .author      = "ML6",
    .description = "Spawn Vice City vehicles in front of you, boost nitro, fix body & toggle engine. Menu: L3+D-Pad Right.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

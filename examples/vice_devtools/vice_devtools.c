/* SPDX-License-Identifier: MIT
 * vice_devtools.c — Showcase GTA VI PS5 (.g6mod) Dev & Cinema Toolkit!
 *
 * Toggle OEM Rockstar Type 1 Menu with R3 + D-Pad Up:
 *   1. Teleport to Waypoint (multi-tick ground Z lookup)
 *   2. Wanted Level (0..6 Stars via LAW::SET_WANTED_LEVEL 0x06BBBEA0!)
 *   3. Full Health Restore (GET_ENTITY_MAX_HEALTH + SET_ENTITY_HEALTH!)
 *   4. Vehicle Boost + Fix Body (SET_VEHICLE_FORWARD_SPEED + DEFORMATION_FIXED!)
 *   5. Slow-Mo Time Scale (1.0x / 0.5x / 0.3x / 0.15x via SET_TIME_SCALE!)
 *   6. Time of Day Preset (Sunset 18:30 / Noon 12:00 / Night 00:00 / Dawn 06:30)
 *   7. Camera POV Toggle (1st-Person / 3rd-Person via SET_FIRST_PERSON!)
 *   8. DualSense Haptic Shake Test (SET_PAD_SHAKE 0x06C2F3B0!)
 */
#include <gta6/plugin.h>
#include <gta6/natives.h>
#include <gta6/ui_menu.h>

static const float       SLOWMO_VALS[4]   = { 1.0f, 0.5f, 0.3f, 0.15f };
static const char *const SLOWMO_LABELS[4] = { "1.0x", "0.5x", "0.3x", "0.15x" };

static const int32_t     TOD_HOURS[4]     = { 18, 12, 0, 6 };
static const int32_t     TOD_MINS[4]      = { 30,  0, 0, 30 };
static const char *const TOD_LABELS[4]    = { "Sunset 18:30", "Noon 12:00", "Night 00:00", "Dawn 06:30" };

static const char *const STAR_LABELS[7]   = { "0 (Clear)", "1 Star", "2 Stars", "3 Stars", "4 Stars", "5 Stars", "6 Stars!" };

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    uint32_t          slowmo_idx;
    uint32_t          tod_idx;

    /* Multi-tick Waypoint Teleport state */
    gta6_handle_t     tp_ped;
    uint32_t          tp_active;
    uint32_t          tp_tries;
    float             tp_start_x, tp_start_y, tp_start_z;
    float             tp_x, tp_y;
} devtools_t;

static devtools_t g_dt;

static const char *get_wanted_val(void *u) {
    int32_t s = g6_get_wanted_level(((devtools_t *)u)->api);
    if (s < 0) s = 0;
    if (s > 6) s = 6;
    return STAR_LABELS[s];
}
static const char *get_slowmo_val(void *u) { return SLOWMO_LABELS[((devtools_t *)u)->slowmo_idx & 3u]; }
static const char *get_tod_val(void *u)    { return TOD_LABELS[((devtools_t *)u)->tod_idx & 3u]; }
static const char *get_fp_val(void *u)     { return g6_is_first_person(((devtools_t *)u)->api) ? "1st-Person" : "3rd-Person"; }

static void exec_waypoint_tp(int dir, void *u) {
    (void)dir;
    devtools_t *dt = (devtools_t *)u;
    if (!g6_is_waypoint_active(dt->api)) {
        g6_menu_close_with_toast(&dt->menu, dt->api, "VICE DEVTOOLS", "No active map waypoint!\nPlace a waypoint on the map first.", 3.0f);
        return;
    }
    g6_vec4_t wp = g6_get_waypoint_coords(dt->api);
    gta6_handle_t ped = g6_player_ped_id(dt->api);
    if (ped.lo == 0) return;

    g6_vec4_t start = g6_get_entity_coords(dt->api, ped, 1);
    dt->tp_ped = ped;
    dt->tp_x = wp.x;
    dt->tp_y = wp.y;
    dt->tp_start_x = start.x;
    dt->tp_start_y = start.y;
    dt->tp_start_z = start.z;
    dt->tp_active = 1u;
    dt->tp_tries  = 0u;
    g6_menu_force_close(&dt->menu);
    g6_set_entity_coords(dt->api, ped, wp.x, wp.y, 120.0f);
    dt->api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
}

static void exec_wanted(int dir, void *u) {
    devtools_t *dt = (devtools_t *)u;
    int32_t cur = g6_get_wanted_level(dt->api);
    int32_t next = (dir == 0) ? 0 : ((cur + ((dir < 0) ? 6 : 1)) % 7);
    g6_set_wanted_level(dt->api, next);
}

static void exec_heal(int dir, void *u) {
    (void)dir;
    devtools_t *dt = (devtools_t *)u;
    gta6_handle_t ped = g6_player_ped_id(dt->api);
    if (ped.lo == 0) return;
    int32_t mx = g6_get_entity_max_health(dt->api, ped);
    g6_set_entity_health(dt->api, ped, (mx > 0) ? mx : 200);
    g6_set_pad_shake(dt->api, 120, 140);
}

static void exec_veh_boost(int dir, void *u) {
    (void)dir;
    devtools_t *dt = (devtools_t *)u;
    gta6_handle_t ped = g6_player_ped_id(dt->api);
    gta6_handle_t veh = (ped.lo != 0) ? g6_get_vehicle_ped_is_in(dt->api, ped, 0) : (gta6_handle_t){0, 0};
    if (veh.lo == 0) {
        g6_menu_close_with_toast(&dt->menu, dt->api, "VICE DEVTOOLS", "Get into a vehicle first!", 2.5f);
        return;
    }
    g6_fix_vehicle_deformation(dt->api, veh);
    g6_set_vehicle_forward_speed(dt->api, veh, 45.0f);
    g6_set_pad_shake(dt->api, 200, 220);
    dt->api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
}

static void exec_slowmo(int dir, void *u) {
    devtools_t *dt = (devtools_t *)u;
    dt->slowmo_idx = (dt->slowmo_idx + ((dir < 0) ? 3u : 1u)) & 3u;
    g6_set_time_scale(dt->api, SLOWMO_VALS[dt->slowmo_idx]);
}

static void exec_tod(int dir, void *u) {
    devtools_t *dt = (devtools_t *)u;
    if (dir != 0) dt->tod_idx = (dt->tod_idx + ((dir < 0) ? 3u : 1u)) & 3u;
    g6_set_clock_time(dt->api, TOD_HOURS[dt->tod_idx], TOD_MINS[dt->tod_idx], 0);
}

static void exec_fp(int dir, void *u) {
    (void)dir;
    devtools_t *dt = (devtools_t *)u;
    g6_set_first_person(dt->api, !g6_is_first_person(dt->api));
}

static void exec_rumble(int dir, void *u) {
    (void)dir;
    devtools_t *dt = (devtools_t *)u;
    g6_set_pad_shake(dt->api, 300, 200);
    dt->api->play_sound_fe(G6_SND_SNAP, "FRONTEND_MENU_SOUNDS");
}

static const g6_menu_item_t MENU_ITEMS[] = {
    { "Waypoint Teleport",  NULL,           exec_waypoint_tp },
    { "Wanted Level: ",        get_wanted_val, exec_wanted      },
    { "Restore Full Health",   NULL,           exec_heal        },
    { "Vehicle Fix + Boost",   NULL,           exec_veh_boost   },
    { "Slow-Mo: ",             get_slowmo_val, exec_slowmo      },
    { "Time Preset: ",         get_tod_val,    exec_tod         },
    { "Camera POV: ",          get_fp_val,     exec_fp          },
    { "DualSense Shake Test",  NULL,           exec_rumble      },
};

static void abort_teleport(devtools_t *dt, const gta6_api_t *api) {
    if (!dt->tp_active) return;
    if (dt->tp_ped.lo != 0)
        g6_set_entity_coords(api, dt->tp_ped, dt->tp_start_x, dt->tp_start_y, dt->tp_start_z);
    dt->tp_active = 0u;
    dt->tp_tries = 0u;
}

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_dt, 0, sizeof(g_dt));
    g_dt.api = api;
    g6_menu_init(&g_dt.menu,
                 "VICE DEVTOOLS",
                 "X: Select  L/R: Cycle  O: Close",
                 MENU_ITEMS,
                 (uint32_t)(sizeof(MENU_ITEMS) / sizeof(MENU_ITEMS[0])),
                 G6_BTN_R3, G6_BTN_UP, &g_dt);
    *ctx = &g_dt;
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    g6_menu_pad(&((devtools_t *)ctx)->menu, pad);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    devtools_t *dt = (devtools_t *)ctx;
    g6_menu_tick(&dt->menu, api);
    if (fr->ped_dead || fr->local_ped == 0) {
        abort_teleport(dt, api);
        return;
    }
    if (fr->paused) return;
    gta6_handle_t cur_ped = g6_player_ped_id(api);
    if (dt->tp_active && (cur_ped.lo != dt->tp_ped.lo || cur_ped.hi != dt->tp_ped.hi)) {
        abort_teleport(dt, api);
        return;
    }

    if (dt->tp_active) {
        dt->tp_tries++;
        float gz = 0.0f;
        if (g6_get_ground_z(api, dt->tp_x, dt->tp_y, 250.0f, &gz) && gz > -100.0f) {
            gta6_handle_t ped = g6_player_ped_id(api);
            if (ped.lo != 0) g6_set_entity_coords(api, ped, dt->tp_x, dt->tp_y, gz + 1.0f);
            dt->tp_active = 0u;
            g6_set_pad_shake(api, 150, 160);
            if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) gta6_toast_show(api, "VICE DEVTOOLS", "Teleported to waypoint!", 2.5f);
        } else if (dt->tp_tries > 45u) {
            gta6_handle_t ped = g6_player_ped_id(api);
            if (ped.lo != 0) g6_set_entity_coords(api, ped, dt->tp_start_x, dt->tp_start_y, dt->tp_start_z + 0.5f);
            dt->tp_active = 0u;
            if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) gta6_toast_show(api, "VICE DEVTOOLS", "Teleport failed (ground not streamed).\nReturned to starting position.", 3.0f);
        }
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    devtools_t *dt = (devtools_t *)ctx;
    abort_teleport(dt, api);
    if (dt->slowmo_idx != 0u) g6_set_time_scale(api, 1.0f);
    g6_menu_unload(&dt->menu, api);
}

G6MOD_DEFINE(
    .name        = "vice_devtools",
    .version     = "1.2.0",
    .author      = "ClumsyPandali",
    .description = "Dev toolkit: waypoint teleport, wanted stars, full heal, nitro, slow-mo, clock & POV. R3+D-Pad Up.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

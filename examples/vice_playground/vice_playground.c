/* SPDX-License-Identifier: MIT
 * vice_playground.g6mod — Hub v7 Native MODS Tab + GTA V Parity Showcase Plugin.
 *
 * Registers live native controls directly inside Pause -> Settings -> MODS:
 *   1. Int Slider:    Wanted Level (0..6)
 *   2. Float Slider:  Time Scale (0.2..2.0)
 *   3. Toggle:        2D HUD Overlay (crosshair + pool counter via draw2d.h)
 *   4. Action Button: Boost Nearby Cars (world vehicle pool iteration via pools.h)
 *   5. Toggle:        Custom Fiber Mission (linear WAIT()-style mission via fiber.h)
 */
#include <gta6/sdk.h>

#define PG_TAG G6_TAG4('V', 'P', 'G', '7')

typedef struct {
    int      sl_wanted;
    int      sl_timescale;
    int      tg_hud;
    int      act_boost;
    int      tg_mission;

    uint32_t seq_wanted;
    uint32_t seq_timescale;
    uint32_t seq_boost;

    int      hud_on;
    int      mission_on;
    int      pending_boost;
    float    mission_progress;
    uint32_t veh_pool_cnt;
    g6_draw_guard_t draw_guard;

    g6_fiber_t fiber;
    uint8_t    fiber_stack[8192] __attribute__((aligned(16)));
} pg_state_t;

static pg_state_t g_pg;

static inline float pg_dist2d(float ax, float ay, float bx, float by) {
    float dx = ax - bx;
    float dy = ay - by;
    float d2 = dx * dx + dy * dy;
    if (d2 <= 1e-6f) return 0.0f;
    float r = d2 * 0.5f + 0.5f;
    for (int i = 0; i < 6; ++i) r = 0.5f * (r + d2 / r);
    return r;
}

/* Linear ScriptHookV-style custom mission using g6_fiber_wait_ms() */
static void demo_mission_fiber(g6_fiber_t *fb, const gta6_api_t *api, void *user) {
    pg_state_t *st = (pg_state_t *)user;
    st->mission_progress = 0.05f;
    api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
    gta6_toast_show(api, "VICE CONTRACT", "Stage 1: Move 35m from here to reach the drop!", 4.0f);

    gta6_handle_t me = g6_player_ped_id(api);
    g6_vec4_t s = g6_get_entity_coords(api, me, 1);

    /* Stage 1: travel 35m from start position (sets waypoint 60m north) */
    g6_set_new_waypoint(api, s.x, s.y + 60.0f, s.z);
    while (st->mission_on) {
        g6_fiber_wait_ms(fb, 150u);
        if (!st->mission_on) return;
        g6_vec4_t p = g6_get_entity_coords(api, g6_player_ped_id(api), 1);
        float d = pg_dist2d(p.x, p.y, s.x, s.y);
        st->mission_progress = (d / 35.0f) * 0.5f;
        if (st->mission_progress > 0.5f) st->mission_progress = 0.5f;
        if (d >= 35.0f) break;
    }
    if (!st->mission_on) return;

    /* Stage 2: 8-second heat survival timer */
    g6_clear_waypoint(api);
    g6_set_wanted_level(api, 2);
    api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
    gta6_toast_show(api, "VICE CONTRACT", "Stage 2: Survive 8 seconds of heat!", 4.0f);

    for (uint32_t step = 0u; step < 32u && st->mission_on; ++step) {
        g6_fiber_wait_ms(fb, 250u);
        st->mission_progress = 0.5f + ((float)(step + 1u) / 32.0f) * 0.5f;
    }
    if (!st->mission_on) return;

    /* Stage 3: reward & cleanup */
    g6_set_wanted_level(api, 0);
    g6_set_entity_health(api, g6_player_ped_id(api), 200);
    api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
    gta6_toast_show(api, "CONTRACT PASSED", "Heat cleared & health restored! (Fiber demo complete)", 5.0f);
    st->mission_on = 0;
    st->mission_progress = 0.0f;
    if (st->tg_mission >= 0) {
        g6_settings_set_toggle(api->eboot_base, st->tg_mission, 0, G6_EXT_APPLIED_OFF);
    }
}

static void boost_nearby_vehicles(const gta6_api_t *api) {
    gta6_handle_t me = g6_player_ped_id(api);
    g6_vec4_t p = g6_get_entity_coords(api, me, 1);

    uint64_t vehs[64];
    uint32_t n = g6_world_get_all_vehicle_ptrs(api, vehs, 64u);
    uint32_t boosted = 0u;
    for (uint32_t i = 0u; i < n && boosted < 12u; ++i) {
        gta6_handle_t vh;
        if (!g6_entity_to_handle(api, vehs[i], &vh, 1)) continue;
        g6_vec4_t v = g6_get_entity_coords(api, vh, 1);
        float dx = p.x - v.x;
        float dy = p.y - v.y;
        if (dx * dx + dy * dy <= 55.0f * 55.0f) {
            g6_set_vehicle_forward_speed(api, vh, 38.0f);
            boosted++;
        }
    }
    api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
    gta6_toast_show(api, "VICE PLAYGROUND", "Boosted nearby vehicles via pools.h!", 3.0f);
}

static int pg_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_pg, 0, sizeof(g_pg));
    *ctx = &g_pg;

    uint64_t base = api->eboot_base;
    g_pg.sl_wanted = g6_settings_register_int_slider(
        base, PG_TAG, "Wanted Stars", "Live int slider (0-6 stars)",
        0, 0, 6, 1, G6_EXT_FLAG_PLUGIN);
    g_pg.sl_timescale = g6_settings_register_float_slider(
        base, PG_TAG, "Game Time Scale", "Live float slider (0.2x - 2.0x)",
        1.0f, 0.2f, 2.0f, 0.2f, G6_EXT_FLAG_PLUGIN);
    g_pg.tg_hud = g6_settings_register_toggle(
        base, PG_TAG, "2D HUD Overlay", "Draw crosshair & vehicle count (draw2d.h)",
        0, G6_EXT_FLAG_PLUGIN);
    g_pg.act_boost = g6_settings_register_action(
        base, PG_TAG, "Boost Nearby Cars", "Trigger speed boost on nearby pool vehicles",
        G6_EXT_FLAG_PLUGIN);
    g_pg.tg_mission = g6_settings_register_toggle(
        base, PG_TAG, "Vice Contract Mission", "Start linear fiber.h WAIT() demo mission",
        0, G6_EXT_FLAG_PLUGIN);

    api->log("[vice_playground] v1.1.0 registered native MODS tab controls");
    return 0;
}

static void pg_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    pg_state_t *st = (pg_state_t *)ctx;
    uint64_t base = api->eboot_base;

    /* 1) Int Slider: Wanted Stars */
    if (st->sl_wanted >= 0) {
        int32_t w = 0;
        uint32_t seq = 0u;
        if (g6_settings_read_int(base, st->sl_wanted, &w, &seq) == 0 && seq != st->seq_wanted) {
            st->seq_wanted = seq;
            g6_set_wanted_level(api, w);
        }
    }

    /* 2) Float Slider: Time Scale */
    if (st->sl_timescale >= 0) {
        float ts = 1.0f;
        uint32_t seq = 0u;
        if (g6_settings_read_float(base, st->sl_timescale, &ts, &seq) == 0 && seq != st->seq_timescale) {
            st->seq_timescale = seq;
            if (ts >= 0.1f && ts <= 2.5f) g6_set_time_scale(api, ts);
        }
    }

    /* 3) Toggle: 2D HUD */
    if (st->tg_hud >= 0) {
        int v = g6_settings_read_toggle(base, st->tg_hud, NULL);
        if (v >= 0) st->hud_on = v;
    }

    /* 4) Action Button: Boost Nearby Cars (latched if clicked while paused) */
    if (st->act_boost >= 0 && g6_settings_poll_action(base, st->act_boost, &st->seq_boost)) {
        st->pending_boost = 1;
        api->play_sound_fe(0xB18082D7u, "FRONTEND_MENU_SOUNDS");
    }
    if (st->pending_boost && !fr->paused && fr->local_ped) {
        st->pending_boost = 0;
        boost_nearby_vehicles(api);
    }

    /* 5) Toggle: Custom Fiber Mission */
    if (st->tg_mission >= 0) {
        int mv = g6_settings_read_toggle(base, st->tg_mission, NULL);
        if (mv == 1 && !st->mission_on && !fr->paused && fr->local_ped) {
            st->mission_on = 1;
            st->mission_progress = 0.0f;
            g6_fiber_start(&st->fiber, st->fiber_stack, sizeof(st->fiber_stack), demo_mission_fiber, st);
        } else if (mv == 0 && st->mission_on) {
            st->mission_on = 0;
            st->mission_progress = 0.0f;
            g6_fiber_cancel(&st->fiber);
            g6_clear_waypoint(api);
        }
    }

    if (!fr->paused && fr->local_ped) {
        if (st->mission_on) g6_fiber_tick(&st->fiber, api, fr);
        if (st->hud_on && (fr->script_frame & 7u) == 0u) {
            st->veh_pool_cnt = g6_pool_used_count(api, G6_POOL_VEHICLE_RVA);
        }
        if ((st->mission_on || st->hud_on) && g6_draw_guard_begin(api, &st->draw_guard, fr->game_frame)) {
            if (st->mission_on) {
                g6_draw_bar(api, 0.5f, 0.946f, 0.16f, 0.0045f, st->mission_progress, 255, 110, 199, 200);
            }
            if (st->hud_on) {
                g6_draw_crosshair(api, 0.012f, 0.005f, 0.0018f, 255, 110, 199, 175);
                g6_draw_7seg_uint(api, st->veh_pool_cnt, 0.962f, 0.50f, 0.0065f, 0.015f, 0.0018f,
                                  242, 242, 238, 165);
            }
        }
    }
}

static void pg_unload(const gta6_api_t *api, void *ctx) {
    pg_state_t *st = (pg_state_t *)ctx;
    uint64_t base = api->eboot_base;
    g6_fiber_cancel(&st->fiber);
    g6_set_time_scale(api, 1.0f);
    g6_settings_unregister_toggle(base, st->sl_wanted,    PG_TAG);
    g6_settings_unregister_toggle(base, st->sl_timescale, PG_TAG);
    g6_settings_unregister_toggle(base, st->tg_hud,       PG_TAG);
    g6_settings_unregister_toggle(base, st->act_boost,    PG_TAG);
    g6_settings_unregister_toggle(base, st->tg_mission,   PG_TAG);
}

G6MOD_DEFINE(
    .name        = "Vice Playground",
    .version     = "1.1.0",
    .author      = "ClumsyPandali",
    .description = "Hub v7 showcase: Settings sliders (Wanted, Time Scale), 2D HUD, nearby car boost & demo fiber mission.",
    .on_init     = pg_init,
    .on_pad      = NULL,
    .on_tick     = pg_tick,
    .on_unload   = pg_unload,
);

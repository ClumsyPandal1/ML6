/* SPDX-License-Identifier: MIT
 * gps_multistop.c — Multi-Stop GPS Route Planner for GTA VI PS5 (.g6mod)!
 *
 * Chain up to 8 robbery locations, safe houses, or custom map stops in order:
 *   - While GTA VI's Map Menu (G6_UIAPP_MAP) is open with Auto-Chain ON:
 *       New waypoint changes (>42m apart) are appended until the 8-stop queue is full.
 *   - Close the Map -> your Rockstar GPS automatically routes to Stop #1.
 *   - Arrive within 35m of a stop -> chime + DualSense pulse + auto-routes to Stop #2, #3...
 *   - Press R3 + D-Pad Down anytime for Route Controls (Auto-Chain, Loop Route,
 *     Add Current Position, Skip Stop, Undo Last Stop, Clear Route).
 */
#include <gta6/sdk.h>

#define MAX_STOPS          8u
#define DEDUPE_DIST_M      42.0f
#define DEDUPE_DIST2       (DEDUPE_DIST_M * DEDUPE_DIST_M)
#define ARRIVE_DIST_M      35.0f
#define ARRIVAL_DIST2      (ARRIVE_DIST_M * ARRIVE_DIST_M) /* auto-advance within 35m */

typedef struct {
    float x, y, z;
} gps_stop_t;

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    gps_stop_t        stops[MAX_STOPS];
    uint32_t          count;
    uint32_t          cur_idx;
    uint32_t          chain_on;
    uint32_t          loop_on;
    uint32_t          route_active;
    uint32_t          was_map_open;
    gps_stop_t        last_wp;
    uint32_t          route_modified_in_map;
    uint32_t          full_notified;
    uint32_t          arrival_until_ms;
    uint32_t          arrival_cooldown;
    uint32_t          wait_depart;
    gps_stop_t        depart_pos;
    uint32_t          has_last_wp;
    char              count_str[16];
    char              msg[128];
} gps_state_t;

static gps_state_t g_gps;

static const char *get_chain_val(void *u) { return ((gps_state_t *)u)->chain_on ? "ON" : "OFF"; }
static const char *get_loop_val(void *u)  { return ((gps_state_t *)u)->loop_on  ? "ON" : "OFF"; }
static const char *get_count_val(void *u) {
    gps_state_t *g = (gps_state_t *)u;
    char *p = g->count_str;
    if (g->count > 0u) {
        p = g6_u32_to_str(p, g->cur_idx + 1u);
        *p++ = '/';
        p = g6_u32_to_str(p, g->count);
    } else {
        *p++ = '0';
    }
    *p++ = ')';
    *p = '\0';
    return g->count_str;
}

static void apply_current_stop(gps_state_t *g, int announce) {
    if (g->count == 0u || g->cur_idx >= g->count) {
        g->route_active = 0u;
        return;
    }
    gps_stop_t *s = &g->stops[g->cur_idx];
    g6_set_new_waypoint(g->api, s->x, s->y, s->z);
    g->last_wp = *s;
    g->has_last_wp = 1u;
    g->route_active = 1u;
    if (announce) {
        char *p = g->msg, *end = g->msg + sizeof(g->msg) - 1u;
        p = g6_menu_append(p, end, "Routing to Stop #");
        p = g6_u32_to_str(p, g->cur_idx + 1u);
        p = g6_menu_append(p, end, " of ");
        p = g6_u32_to_str(p, g->count);
        *p = '\0';
        if (g6_ui_owner(g->api) == G6_HUB_UI_OWNER_FREE)
            gta6_toast_show(g->api, "MULTI-STOP GPS", g->msg, 3.0f);
        g->api->log(g->msg);
    }
}

static int push_stop(gps_state_t *g, float x, float y, float z) {
    if (g->count >= MAX_STOPS) return 0;
    if (g->count > 0u) {
        gps_stop_t *prev = &g->stops[g->count - 1u];
        if (g6_dist2_2d(x, y, prev->x, prev->y) < DEDUPE_DIST2) return 0;
    }
    g->stops[g->count].x = x;
    g->stops[g->count].y = y;
    g->stops[g->count].z = z;
    g->count++;
    return 1;
}

static void exec_toggle_chain(int dir, void *u) {
    (void)dir;
    ((gps_state_t *)u)->chain_on ^= 1u;
}

static void exec_toggle_loop(int dir, void *u) {
    (void)dir;
    ((gps_state_t *)u)->loop_on ^= 1u;
}

static void exec_add_here(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    gta6_handle_t ped = g6_player_ped_id(g->api);
    if (ped.lo == 0) return;
    g6_vec4_t pos = g6_get_entity_coords(g->api, ped, 1);
    uint32_t was_empty = g->count == 0u;
    if (push_stop(g, pos.x, pos.y, pos.z)) {
        if (was_empty) { g->wait_depart = 1u; g->depart_pos = (gps_stop_t){pos.x, pos.y, pos.z}; }
        if (!g->route_active) apply_current_stop(g, 0);
        char *p = g->msg, *end = g->msg + sizeof(g->msg) - 1u;
        p = g6_menu_append(p, end, "Added current spot as Stop #");
        p = g6_u32_to_str(p, g->count);
        *p = '\0';
        g6_menu_close_with_toast(&g->menu, g->api, "MULTI-STOP GPS", g->msg, 2.5f);
        g->api->log(g->msg);
    } else {
        g6_menu_close_with_toast(&g->menu, g->api, "MULTI-STOP GPS", "Route full (8/8) or too close.", 2.5f);
    }
}

static void exec_skip_stop(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    if (g->count == 0u) return;
    if (g->cur_idx + 1u < g->count) {
        g->cur_idx++;
        g6_menu_force_close(&g->menu);
        apply_current_stop(g, 1);
    } else if (g->loop_on) {
        g->cur_idx = 0u;
        g6_menu_force_close(&g->menu);
        apply_current_stop(g, 1);
    } else {
        g->count = 0u;
        g->cur_idx = 0u;
        g->route_active = 0u;
        g6_clear_waypoint(g->api);
        g6_menu_close_with_toast(&g->menu, g->api, "MULTI-STOP GPS", "Final stop skipped. Route complete!", 2.5f);
    }
}

static void exec_undo_stop(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    if (g->count == 0u) return;
    g->count--;
    if (g->count == 0u) {
        g->cur_idx = 0u;
        g->route_active = 0u;
        g6_clear_waypoint(g->api);
    } else if (g->cur_idx >= g->count) {
        g->cur_idx = g->count - 1u;
        apply_current_stop(g, 0);
    }
}

static void exec_clear_route(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    g->count = 0u;
    g->cur_idx = 0u;
    g->route_active = 0u;
    g->has_last_wp = 0u;
    g6_clear_waypoint(g->api);
    g6_menu_close_with_toast(&g->menu, g->api, "MULTI-STOP GPS", "Cleared all GPS stops.", 2.0f);
}

static const g6_menu_item_t ITEMS[] = {
    { "Map Auto-Chain: ",      get_chain_val, exec_toggle_chain },
    { "Loop Route: ",          get_loop_val,  exec_toggle_loop  },
    { "Add Current Position",  NULL,          exec_add_here     },
    { "Stops (",               get_count_val, exec_skip_stop    },
    { "Undo Last Stop",        NULL,          exec_undo_stop    },
    { "Clear All Stops",       NULL,          exec_clear_route  },
};

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_gps, 0, sizeof(g_gps));
    g_gps.api      = api;
    g_gps.chain_on = 1u;
    g6_menu_init(&g_gps.menu,
                 "MULTI-STOP GPS",
                 "Drop map pins to chain | O Close",
                 ITEMS, (uint32_t)(sizeof(ITEMS) / sizeof(ITEMS[0])),
                 G6_BTN_R3, G6_BTN_DOWN, &g_gps);
    *ctx = &g_gps;
    api->log("[gps_multistop] ready (drop pins on Map or R3 + D-Pad Down)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    g6_menu_pad(&((gps_state_t *)ctx)->menu, pad);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    gps_state_t *g = (gps_state_t *)ctx;
    g6_menu_tick(&g->menu, api);
    if (fr->local_ped == 0ULL || fr->ped_dead) return;

    /* Monitor GTA VI Map Menu (G6_UIAPP_MAP = 0x8646B488) to auto-chain dropped pins! */
    int map_open = g6_is_ui_app_active(api, G6_UIAPP_MAP);
    if (map_open && !g->chain_on) g->route_active = 0u;
    if (map_open && !g->was_map_open) {
        g->route_modified_in_map = 0u;
        g->full_notified = 0u;
        /* An existing pin on first entry is a baseline, not a new user action. */
        if (!g->has_last_wp && g6_is_waypoint_active(api)) {
            g6_vec4_t wp = g6_get_waypoint_coords(api);
            g->last_wp = (gps_stop_t){wp.x, wp.y, wp.z};
            g->has_last_wp = 1u;
        }
    }
    if (map_open && g6_is_waypoint_active(api)) {
        g6_vec4_t wp = g6_get_waypoint_coords(api);
        int changed = !g->has_last_wp ||
            g6_dist2_2d(wp.x, wp.y, g->last_wp.x, g->last_wp.y) >= DEDUPE_DIST2;
        if (changed && g->chain_on) {
            if (g->count >= MAX_STOPS) {
                if (!g->full_notified && g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) {
                    gta6_toast_show(api, "MULTI-STOP GPS", "Route full (8/8)", 2.0f);
                    g->full_notified = 1u;
                }
                /* Preserve last_wp: the rejected pin must not become the baseline. */
            } else if (push_stop(g, wp.x, wp.y, wp.z)) {
                g->last_wp = (gps_stop_t){wp.x, wp.y, wp.z};
                g->has_last_wp = 1u;
                g->route_modified_in_map = 1u;
                g->full_notified = 0u;
                api->play_sound_fe(G6_SND_MENU_ENTER, "FRONTEND_MENU_SOUNDS");
            }
        } else if (changed && !g->chain_on) {
            /* Auto-Chain OFF relinquishes routing to this unrelated user waypoint. */
            g->route_active = 0u;
            g->route_modified_in_map = 0u;
            g->last_wp = (gps_stop_t){wp.x, wp.y, wp.z};
            g->has_last_wp = 1u;
        }
    }
    if (g->was_map_open && !map_open && g->chain_on && g->count > 0u &&
        (g->route_modified_in_map || g->route_active)) {
        apply_current_stop(g, 1);
    }
    g->was_map_open = (uint32_t)map_open;

    if (map_open || fr->paused || fr->ped_dead || !g->route_active || g->count == 0u) return;

    /* Check arrival at current stop (35m radius) */
    gta6_handle_t ped = g6_player_ped_id(api);
    if (ped.lo == 0) return;
    g6_vec4_t pos = g6_get_entity_coords(api, ped, 1);
    gps_stop_t *s = &g->stops[g->cur_idx];
    float dist2 = g6_dist2_3d(pos.x, pos.y, pos.z, s->x, s->y, s->z);
    if (g->wait_depart) {
        if (g6_dist2_3d(pos.x, pos.y, pos.z, g->depart_pos.x, g->depart_pos.y, g->depart_pos.z) > 40.0f * 40.0f) g->wait_depart = 0u;
        return;
    }
    if (g->arrival_cooldown) {
        if ((int32_t)(fr->game_time_ms - g->arrival_until_ms) < 0) return;
        g->arrival_cooldown = 0u;
    }
    if (dist2 <= ARRIVAL_DIST2) {
        g->arrival_until_ms = fr->game_time_ms + 1500u;
        g->arrival_cooldown = 1u;
        api->play_sound_fe(G6_SND_MAP_EXPAND_EXIT, "HUD_Map_Expand_Reveal_Sounds");
        g6_set_pad_shake(api, 180, 180);
        g->wait_depart = 1u;
        g->depart_pos = (gps_stop_t){pos.x, pos.y, pos.z};
        if (g->cur_idx + 1u < g->count) {
            g->cur_idx++;
            apply_current_stop(g, 1);
        } else if (g->loop_on && g->count > 1u) {
            g->cur_idx = 0u;
            apply_current_stop(g, 1);
        } else {
            g->route_active = 0u;
            g->count = 0u;
            g->cur_idx = 0u;
            g->has_last_wp = 0u;
            g6_clear_waypoint(api);
            if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) {
                gta6_toast_show(api, "MULTI-STOP GPS", "All stops completed! Route cleared.", 3.5f);
            }
            api->log("[gps_multistop] route completed");
        }
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    g6_menu_unload(&((gps_state_t *)ctx)->menu, api);
}

G6MOD_DEFINE(
    .name        = "gps_multistop",
    .version     = "1.0.0",
    .author      = "ClumsyPandali",
    .description = "Chain up to 8 GPS waypoints in order from the pause map with auto-advance. Menu: R3+D-Pad Down.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

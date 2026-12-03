/* SPDX-License-Identifier: MIT
 * dev_hud_inspector.c — Live In-Game Developer HUD & Coordinate Dumper (.g6mod)!
 *
 * Built for GTA VI modders who want instant in-game telemetry without leaving the couch:
 *   - Toggle Live HUD  : L1 + R3
 *   - Dump Pos to PC   : L1 + Triangle (logs formatted coordinate telemetry to `api->log()`,
 *                        visible immediately on PC via `gta6_push.py logs` or `gta6_watch.py`!)
 *
 * Displays live:
 *   - Player XYZ coordinates & Heading (both RADIANS & DEGREES!)
 *   - In-Game Clock (HH:MM), Wanted Stars (0..6), POV Mode (1P/3P), TimeScale
 *   - Vehicle state (In Vehicle vs On Foot) & life-state
 */
#include <gta6/sdk.h>

typedef struct {
    volatile uint32_t want_toggle;
    volatile uint32_t want_dump;
    uint32_t          hud_on;
    uint32_t          refresh_cd;
    uint32_t          dump_count;
    char              body[224];
    char              log_line[160];
} hud_state_t;

static hud_state_t g_hud;

static uint32_t hud_token(void) {
    uint32_t tok = (uint32_t)(uintptr_t)&g_hud;
    return tok > 0xFFu ? tok : (tok | 0x80000000u);
}

static void hide_hud(const gta6_api_t *api, hud_state_t *h) {
    h->hud_on = 0u;
    if (g6_ui_is_owner(api, hud_token())) {
        api->toast_dismiss();
        g6_ui_release(api, hud_token());
    }
}

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_hud, 0, sizeof(g_hud));
    *ctx = &g_hud;
    api->log("[dev_hud_inspector] ready (L1+R3 toggle live HUD, L1+Triangle dump coords)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    hud_state_t *h = (hud_state_t *)ctx;
    if (!pad->connected) return;

    if ((pad->buttons & G6_BTN_L1) && (pad->pressed & G6_BTN_R3)) {
        __atomic_store_n(&h->want_toggle, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_R3;
    }
    if ((pad->buttons & G6_BTN_L1) && (pad->pressed & G6_BTN_TRIANGLE)) {
        __atomic_store_n(&h->want_dump, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_TRIANGLE;
    }
}

static void format_coords(const gta6_api_t *api, hud_state_t *h, int to_log) {
    gta6_handle_t ped = g6_player_ped_id(api);
    if (ped.lo == 0) return;

    g6_vec4_t pos = g6_get_entity_coords(api, ped, 1);
    float hdg_rad = g6_get_entity_heading(api, ped);
    float hdg_deg = g6_rad2deg(hdg_rad);
    int32_t stars = g6_get_wanted_level(api);
    int32_t hp    = g6_get_entity_health(api, ped);
    int     is_fp = g6_is_first_person(api);
    gta6_handle_t veh = g6_get_vehicle_ped_is_in(api, ped, 0);

    /* Read live CClock (hour, minute) & fwTimer timeScale straight from globals */
    const volatile int32_t *clk = (const volatile int32_t *)(api->eboot_base + G6_CLOCK_BASE_RVA);
    uint32_t hh = (uint32_t)clk[4] % 24u;
    uint32_t mm = (uint32_t)clk[5] % 60u;
    float ts = *(const volatile float *)(api->eboot_base + G6_TIMESCALE_EFF_RVA);

    if (to_log) {
        h->dump_count++;
        char *p = h->log_line;
        char *end = h->log_line + sizeof(h->log_line) - 1u;
        p = g6_menu_append(p, end, "[COORD #");
        p = g6_u32_to_str(p, h->dump_count);
        p = g6_menu_append(p, end, "] pos={");
        p = g6_f32_to_str(p, pos.x, 2);
        p = g6_menu_append(p, end, "f, ");
        p = g6_f32_to_str(p, pos.y, 2);
        p = g6_menu_append(p, end, "f, ");
        p = g6_f32_to_str(p, pos.z, 2);
        p = g6_menu_append(p, end, "f} hdg=");
        p = g6_f32_to_str(p, hdg_rad, 2);
        p = g6_menu_append(p, end, "rad (");
        p = g6_f32_to_str(p, hdg_deg, 1);
        p = g6_menu_append(p, end, "deg)");
        *p = '\0';
        api->log(h->log_line);
        api->play_sound_fe(G6_SND_MENU_ENTER, "FRONTEND_MENU_SOUNDS");
        if (!h->hud_on && g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) {
            gta6_toast_show(api, "COORDS LOGGED TO PC", h->log_line, 3.5f);
        }
        return;
    }

    char *p = h->body;
    char *end = h->body + sizeof(h->body) - 1u;
    p = g6_menu_append(p, end, "XYZ: ");
    p = g6_f32_to_str(p, pos.x, 1);
    p = g6_menu_append(p, end, ", ");
    p = g6_f32_to_str(p, pos.y, 1);
    p = g6_menu_append(p, end, ", ");
    p = g6_f32_to_str(p, pos.z, 1);
    p = g6_menu_append(p, end, "\nHDG: ");
    p = g6_f32_to_str(p, hdg_rad, 2);
    p = g6_menu_append(p, end, "r (");
    p = g6_f32_to_str(p, hdg_deg, 1);
    p = g6_menu_append(p, end, "d) | ");
    p = g6_menu_append(p, end, is_fp ? "1P" : "3P");
    p = g6_menu_append(p, end, " | ");
    p = g6_menu_append(p, end, veh.lo ? "VEH" : "FOOT");
    p = g6_menu_append(p, end, "\nCLK: ");
    p = g6_u32_pad2(p, hh);
    p = g6_menu_append(p, end, ":");
    p = g6_u32_pad2(p, mm);
    p = g6_menu_append(p, end, " | HP:");
    p = g6_i32_to_str(p, hp);
    p = g6_menu_append(p, end, " | W:");
    p = g6_i32_to_str(p, stars);
    p = g6_menu_append(p, end, "* | TS:");
    p = g6_f32_to_str(p, ts, 2);
    p = g6_menu_append(p, end, "\nL1+Tri: Log Pos | L1+R3: Hide");
    *p = '\0';

    gta6_toast_show(api, "DEV HUD INSPECTOR", h->body, -1.0f);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    hud_state_t *h = (hud_state_t *)ctx;
    uint32_t toggle = __atomic_exchange_n(&h->want_toggle, 0u, __ATOMIC_ACQ_REL);
    uint32_t dump = __atomic_exchange_n(&h->want_dump, 0u, __ATOMIC_ACQ_REL);
    if (fr->paused || fr->ped_dead || fr->local_ped == 0) {
        hide_hud(api, h);
        return;
    }
    if (h->hud_on && !g6_ui_is_owner(api, hud_token())) h->hud_on = 0u;
    if (toggle) {
        if (h->hud_on) hide_hud(api, h);
        else if (g6_ui_try_acquire(api, hud_token())) {
            h->hud_on = 1u;
            h->refresh_cd = 0u;
        }
    }
    if (dump) format_coords(api, h, 1);
    if (h->hud_on && g6_ui_is_owner(api, hud_token())) {
        if (h->refresh_cd > 0u) h->refresh_cd--;
        else {
            h->refresh_cd = 20u; /* ~1.5 Hz at 30 script ticks per second */
            format_coords(api, h, 0);
        }
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (ctx) hide_hud(api, (hud_state_t *)ctx);
}

G6MOD_DEFINE(
    .name        = "dev_hud_inspector",
    .version     = "1.0.0",
    .author      = "ML6",
    .description = "Live developer HUD for XYZ coords, heading, clock & wanted stars. L1+R3 toggle HUD, L1+Triangle log.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

/* SPDX-License-Identifier: MIT
 * gps_multistop.c — Multi-Stop GPS Route Planner & Route HUD v2.0.0 (.g6mod).
 *
 * Features:
 *   - Instant pin acknowledgement while dropping pins on GTA VI's Pause Map:
 *       distinct SFX per event, DualSense pulse, on-map/top-center 2D feedback pill,
 *       PC log trace, un-pin last stop gesture, and a deferred summary toast on unpause.
 *   - 2D horizontal arrival detection (+ optional Z sanity gate on Add Current Position)
 *     plus armed hysteresis & 2s debounce so multi-level garages/bridges & clustered stops never stall.
 *   - Sleek top-center 2D GPS Route HUD strip (0.500, 0.112 — <= 100 quads/frame):
 *       active stop, live distance, 8-way compass bearing, step-progress dots & total remaining.
 *   - 12-item Route Planner Menu (R3 + D-Pad Down):
 *       Live summary, Auto-Chain, Loop, Route HUD, Units, Add Here, Prev/Next Stop,
 *       Optimize Order (Nearest-Neighbor + 2-opt), Reverse Remaining, Undo, Clear All.
 *   - 3 Pause -> Settings -> MOD OPTIONS controls ('GPSR'):
 *       GPS Auto-Chain, GPS Route HUD, GPS Arrive Radius (20-80m).
 */
#include <gta6/sdk.h>

#define MAX_STOPS          8u
#define DEDUPE_DIST_M      42.0f
#define DEDUPE_DIST2       (DEDUPE_DIST_M * DEDUPE_DIST_M)
#define ARM_HYST_M         15.0f
#define ARRIVE_DEBOUNCE_MS 2000u
#define GPS_HUD_Y          0.112f
#define GPS_TAG            G6_TAG4('G', 'P', 'S', 'R')

#define GPS_SF_ZVALID      (1u << 0)
#define GPS_SF_FROM_MAP    (1u << 1)

#ifndef GPS_BLIP_STYLE
#define GPS_BLIP_STYLE     0u /* Keep 0 until a RAGE 9 blip style hash is live-verified */
#endif

enum {
    EV_ADDED = 1,
    EV_DUP,
    EV_FULL,
    EV_REMOVED,
    EV_ARRIVED,
    EV_DONE,
    EV_YIELD
};

typedef struct {
    float    x, y, z;
    uint32_t flags;
    int32_t  blip;
    uint32_t _pad;
} gps_stop_t;

typedef struct {
    char     text[24];
    uint32_t until_frame;
    uint32_t rgba;
} gps_banner_t;

typedef struct {
    int32_t  h[3];   /* 0=chain, 1=hud, 2=arrive_m */
    uint32_t seq[3];
    uint32_t retry_frame, retries;
} gps_opts_t;

typedef struct {
    const gta6_api_t *api;
    g6_menu_t         menu;
    gps_stop_t        stops[MAX_STOPS];
    uint8_t           count, cur_idx, route_active, armed;
    uint8_t           chain_on, loop_on, hud_on, units_km;
    uint8_t           in_session, session_dirty, pushed_in_session, baseline_pending;
    uint8_t           seen_valid, toast_pending, yielded, added_in_session;
    float             seen_x, seen_y;
    float             legs_after_cur;
    float             last_leg_m;
    uint32_t          arrive_m;
    uint32_t          cur_script_frame;
    uint32_t          debounce_until_ms;
    uint32_t          toast_frame;
    uint32_t          wp_check_frame;
    uint32_t          hud_frame;
    gps_banner_t      banner;
    gps_opts_t        opt;
    char              hud_row1[20];
    char              hud_row2[16];
    char              sum_str[24];
    char              msg[128];
} gps_state_t;

static gps_state_t g_gps;

static __attribute__((noinline)) float gps_d(float ax, float ay, float bx, float by) {
    return g6_sqrtf(g6_dist2_2d(ax, ay, bx, by));
}
static __attribute__((noinline)) char *gps_app(char *p, char *e, const char *s) {
    return g6_str_append(p, e, s);
}
static __attribute__((noinline)) char *gps_u32(char *p, uint32_t v) {
    return g6_u32_to_str(p, v);
}
static __attribute__((noinline)) uint32_t gps_bearing_sector(float dx, float dy) {
    float ax = g6_absf(dx), ay = g6_absf(dy);
    const float k = 0.41421356f; /* tan(22.5 deg) */
    if (ax <= k * ay) return (dy >= 0.0f) ? 0u : 4u;
    if (ay <= k * ax) return (dx >= 0.0f) ? 2u : 6u;
    if (dx >= 0.0f) return (dy >= 0.0f) ? 1u : 3u;
    return (dy >= 0.0f) ? 7u : 5u;
}
static __attribute__((noinline)) char *gps_frac(char *p, char *end, uint32_t a, uint32_t b) {
    char num[16];
    gps_u32(num, a);
    p = gps_app(p, end, num);
    if (p < end) *p++ = '/';
    gps_u32(num, b);
    return gps_app(p, end, num);
}
static __attribute__((noinline)) gta6_handle_t gps_me(const gta6_api_t *api) {
    return g6_player_ped_id(api);
}
static __attribute__((noinline)) g6_vec4_t gps_pos(const gta6_api_t *api, gta6_handle_t ent) {
    return g6_get_entity_coords(api, ent, 1);
}
static __attribute__((noinline)) g6_vec4_t gps_wp_pos(const gta6_api_t *api) {
    return g6_get_waypoint_coords(api);
}
static __attribute__((noinline)) int gps_wp_active(const gta6_api_t *api) {
    return g6_is_waypoint_active(api);
}
static __attribute__((noinline)) void gps_set_wp(const gta6_api_t *api, const gps_stop_t *s) {
    g6_set_new_waypoint(api, s->x, s->y, s->z);
}
static __attribute__((noinline)) int gps_ui_active(const gta6_api_t *api, uint32_t app) {
    return g6_is_ui_app_active(api, app);
}
static __attribute__((noinline)) int gps_wheel_open(const gta6_api_t *api) {
    return g6_is_weapon_wheel_open(api);
}
static __attribute__((noinline)) void gps_toast(const gta6_api_t *api, const char *b, float sec) {
    if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) gta6_toast_show(api, "MULTI-STOP GPS", b, sec);
}
static __attribute__((noinline)) void gps_close_toast(gps_state_t *g, const char *b, float sec) {
    g6_menu_close_with_toast(&g->menu, g->api, "MULTI-STOP GPS", b, sec);
}

static void gps_legs_recalc(gps_state_t *g) {
    float sum = 0.0f;
    for (uint32_t i = (uint32_t)g->cur_idx; i + 1u < g->count; ++i) {
        sum += gps_d(g->stops[i].x, g->stops[i].y, g->stops[i + 1u].x, g->stops[i + 1u].y);
    }
    g->legs_after_cur = sum;
}

static __attribute__((noinline)) char *gps_fmt_dist(char *p, char *end, float meters, int units_km) {
    if (meters < 0.0f) meters = 0.0f;
    char num[16];
    float thresh = units_km ? 1000.0f : 160.9344f;
    if (meters < thresh) {
        float small = units_km ? meters : (meters * 3.28084f);
        gps_u32(num, (uint32_t)(small + 0.5f));
        p = gps_app(p, end, num);
        return gps_app(p, end, units_km ? "M" : "FT");
    }
    float big = meters * (units_km ? 0.001f : 0.000621371f);
    if (big < 10.0f) {
        uint32_t d10 = (uint32_t)(big * 10.0f + 0.5f);
        char *s0 = p;
        p = gps_frac(p, end, d10 / 10u, d10 % 10u);
        if ((p - s0) >= 2 && p[-2] == '/') p[-2] = '.';
    } else {
        gps_u32(num, (uint32_t)(big + 0.5f));
        p = gps_app(p, end, num);
    }
    return gps_app(p, end, units_km ? "KM" : "MI");
}

static void gps_blips_sync(gps_state_t *g) {
#if GPS_BLIP_STYLE
    static const char *const STOP_NAMES[MAX_STOPS] = {
        "GPS Stop 1", "GPS Stop 2", "GPS Stop 3", "GPS Stop 4",
        "GPS Stop 5", "GPS Stop 6", "GPS Stop 7", "GPS Stop 8"
    };
    const gta6_api_t *api = g->api;
    for (uint32_t i = 0u; i < MAX_STOPS; ++i) {
        gps_stop_t *s = &g->stops[i];
        int want = (i < g->count) && (i > g->cur_idx || !g->route_active);
        if (!want) { if (s->blip) g6_remove_blip(api, &s->blip); continue; }
        if (s->blip && !g6_does_blip_exist(api, s->blip)) s->blip = 0;
        if (!s->blip) s->blip = g6_blip_add_for_coords(api, GPS_BLIP_STYLE, s->x, s->y, s->z);
        if (s->blip) g6_set_blip_name(api, s->blip, STOP_NAMES[i]);
    }
#else
    (void)g;
#endif
}

static void gps_reset_route(gps_state_t *g) {
    g->count = 0u;
    g->cur_idx = 0u;
    g->route_active = 0u;
    g->armed = 0u;
    g->yielded = 0u;
    g->seen_valid = 0u;
    g->session_dirty = 0u;
    g->pushed_in_session = 0u;
    g->added_in_session = 0u;
    g->baseline_pending = 0u;
    g->toast_pending = 0u;
    g->legs_after_cur = 0.0f;
    g->debounce_until_ms = 0u;
    gps_blips_sync(g);
}

static void gps_clear_wp_if_ours(const gps_state_t *g) {
    const gta6_api_t *api = g->api;
    if (g->count == 0u || g->cur_idx >= g->count || !gps_wp_active(api)) return;
    g6_vec4_t wp = gps_wp_pos(api);
    const gps_stop_t *s = &g->stops[g->cur_idx];
    if (g6_dist2_2d(wp.x, wp.y, s->x, s->y) <= 100.0f) {
        g6_clear_waypoint(api);
    }
}

typedef struct {
    uint32_t rgba;
    uint32_t snd_hash;
    uint16_t shake_ms;
    uint8_t  shake_freq;
    uint8_t  use_map_snd;
} gps_ev_cfg_t;

static __attribute__((noinline)) void gps_event(gps_state_t *g, uint32_t script_frame, uint8_t kind) {
    static const gps_ev_cfg_t CFG[8] = {
        { 0xFFFFFFFFu, 0u,                    0u,   0u,   0u }, /* 0 unused */
        { 0x3CDCFFF0u, G6_SND_MENU_ENTER,     70u, 120u,  0u }, /* EV_ADDED */
        { 0xFFAF3CF0u, G6_SND_MENU_CLOSE,     0u,   0u,   0u }, /* EV_DUP */
        { 0xFF5050F0u, G6_SND_MENU_CLOSE,     0u,   0u,   0u }, /* EV_FULL */
        { 0xC8C8D2F0u, G6_SND_SNAP,           40u,  80u,  0u }, /* EV_REMOVED */
        { 0x46FF8CF0u, G6_SND_MAP_EXPAND_EXIT,180u,180u,  1u }, /* EV_ARRIVED */
        { 0x46FF8CF0u, G6_SND_MAP_EXPAND_EXIT,300u,220u,  1u }, /* EV_DONE */
        { 0xC8C8D2F0u, G6_SND_MENU_CLOSE,     0u,   0u,   0u }, /* EV_YIELD */
    };
    if (kind == 0u || kind > EV_YIELD) return;
    const gps_ev_cfg_t *c = &CFG[kind];
    const gta6_api_t *api = g->api;

    static const char *const PREFIX[8] = {
        "", "+STOP ", "TOO CLOSE ", "ROUTE FULL 8/8",
        "-STOP ", "ARRIVED ", "ROUTE DONE", "GPS PAUSED"
    };
    char *p = g->banner.text;
    char *end = g->banner.text + sizeof(g->banner.text) - 1u;
    p = gps_app(p, end, PREFIX[kind]);
    if (kind == EV_ADDED || kind == EV_DUP) {
        p = gps_frac(p, end, g->count, MAX_STOPS);
        if (kind == EV_ADDED && g->last_leg_m > 1.0f && p < end) {
            *p++ = ' ';
            p = gps_fmt_dist(p, end, g->last_leg_m, g->units_km);
        }
    } else if (kind == EV_REMOVED) {
        p = gps_u32(p, (uint32_t)g->count + 1u);
        p = gps_app(p, end, " GONE");
    } else if (kind == EV_ARRIVED) {
        p = gps_frac(p, end, g->cur_idx, g->count);
    }
    *p = '\0';

    g->banner.rgba = c->rgba;
    g->banner.until_frame = script_frame + 90u;

    api->play_sound_fe(c->snd_hash,
                       c->use_map_snd ? "HUD_Map_Expand_Reveal_Sounds" : "FRONTEND_MENU_SOUNDS");
    if (c->shake_ms > 0u) g6_set_pad_shake(api, (int32_t)c->shake_ms, (int32_t)c->shake_freq);
    api->log(g->banner.text);
}

static __attribute__((noinline)) float gps_player_to_cur_m(const gps_state_t *g, float *out_px, float *out_py) {
    gta6_handle_t ped = gps_me(g->api);
    if (ped.lo == 0ULL) return 0.0f;
    g6_vec4_t pos = gps_pos(g->api, ped);
    if (out_px) *out_px = pos.x;
    if (out_py) *out_py = pos.y;
    if (g->count == 0u || g->cur_idx >= g->count) return 0.0f;
    return gps_d(pos.x, pos.y, g->stops[g->cur_idx].x, g->stops[g->cur_idx].y);
}

static __attribute__((noinline)) void gps_activate(gps_state_t *g, int chained, int announce) {
    if (g->count == 0u || g->cur_idx >= g->count) {
        g->route_active = 0u;
        return;
    }
    const gps_stop_t *s = &g->stops[g->cur_idx];
    gps_set_wp(g->api, s);
    g->route_active = 1u;
    g->yielded = 0u;
    gps_legs_recalc(g);
    gps_blips_sync(g);

    float px = 0.0f, py = 0.0f;
    float dm = gps_player_to_cur_m(g, &px, &py);
    float r = (float)g->arrive_m;
    g->armed = chained ? 1u : ((dm > r) ? 1u : 0u);
    g->hud_frame = 0u;

    if (announce) {
        char *p = g->msg, *end = g->msg + sizeof(g->msg) - 1u;
        if (!chained && g->added_in_session) {
            *p++ = '+';
            p = gps_u32(p, g->added_in_session);
            *p++ = ' ';
            g->added_in_session = 0u;
        }
        p = gps_app(p, end, "Stop ");
        p = gps_frac(p, end, (uint32_t)g->cur_idx + 1u, g->count);
        p = gps_app(p, end, " - ");
        p = gps_fmt_dist(p, end, dm, g->units_km);
        *p = '\0';
        gps_toast(g->api, g->msg, 3.2f);
    }
}

static int push_stop(gps_state_t *g, float x, float y, float z, uint32_t flags) {
    if (g->count >= MAX_STOPS) return 0;
    float leg_m = 0.0f;
    if (g->count > 0u) {
        const gps_stop_t *prev = &g->stops[g->count - 1u];
        float d2 = g6_dist2_2d(x, y, prev->x, prev->y);
        if (d2 < DEDUPE_DIST2) return 0;
        leg_m = g6_sqrtf(d2);
    } else {
        gta6_handle_t ped = gps_me(g->api);
        if (ped.lo != 0ULL) {
            g6_vec4_t ppos = gps_pos(g->api, ped);
            leg_m = gps_d(ppos.x, ppos.y, x, y);
        }
    }
    gps_stop_t *s = &g->stops[g->count++];
    s->x = x; s->y = y; s->z = z;
    s->flags = flags;
    s->blip = 0;
    s->_pad = 0u;
    g->last_leg_m = leg_m;
    gps_legs_recalc(g);
    return 1;
}

static void gps_pop_last(gps_state_t *g) {
    if (g->count == 0u) return;
    g->count--;
#if GPS_BLIP_STYLE
    if (g->stops[g->count].blip) g6_remove_blip(g->api, &g->stops[g->count].blip);
#endif
    if (g->count == 0u) {
        gps_clear_wp_if_ours(g);
        gps_reset_route(g);
    } else if (g->cur_idx >= g->count) {
        /* Removing active final stop completes route cleanly rather than routing backwards */
        gps_clear_wp_if_ours(g);
        gps_reset_route(g);
        gps_event(g, g->cur_script_frame, EV_DONE);
    } else {
        gps_legs_recalc(g);
        gps_blips_sync(g);
    }
}

static void gps_reverse_range(gps_state_t *g, uint32_t i, uint32_t k) {
    while (i < k) {
        gps_stop_t tmp = g->stops[i];
        g->stops[i] = g->stops[k];
        g->stops[k] = tmp;
        i++;
        k--;
    }
}

static __attribute__((noinline)) float gps_path_len(const gps_state_t *g, uint32_t a, float px, float py) {
    float tot = 0.0f, cx = px, cy = py;
    for (uint32_t i = a; i < g->count; ++i) {
        tot += gps_d(cx, cy, g->stops[i].x, g->stops[i].y);
        cx = g->stops[i].x;
        cy = g->stops[i].y;
    }
    return tot;
}

static __attribute__((noinline)) void gps_optimize(gps_state_t *g, float px, float py) {
    uint32_t a = g->cur_idx, n = g->count;
    if (n < a + 2u) return;
    float cx = px, cy = py;
    for (uint32_t i = a; i < n; ++i) {
        uint32_t best = i;
        float bd = 3.0e38f;
        for (uint32_t j = i; j < n; ++j) {
            float d = g6_dist2_2d(cx, cy, g->stops[j].x, g->stops[j].y);
            if (d < bd) { bd = d; best = j; }
        }
        gps_stop_t t = g->stops[i];
        g->stops[i] = g->stops[best];
        g->stops[best] = t;
        cx = g->stops[i].x;
        cy = g->stops[i].y;
    }
    float best_len = gps_path_len(g, a, px, py);
    for (uint32_t pass = 0u, imp = 1u; imp && pass < 2u; ++pass) {
        imp = 0u;
        for (uint32_t i = a; i + 1u < n; ++i) {
            for (uint32_t k = i + 1u; k < n; ++k) {
                gps_reverse_range(g, i, k);
                float cur = gps_path_len(g, a, px, py);
                if (cur + 1.0f < best_len) { best_len = cur; imp = 1u; }
                else gps_reverse_range(g, i, k);
            }
        }
    }
}

/* ==================== Single No-Inline 2D Primitives (Keeps .text Small!) ==================== */

static __attribute__((noinline)) void gps_rect(const gta6_api_t *api,
                                               float x, float y, float w, float h,
                                               uint32_t rgba, uint32_t *q_left) {
    if (!q_left || *q_left == 0u) return;
    (*q_left)--;
    g6_draw_rect(api, x, y, w, h,
                 (int)((rgba >> 24) & 0xFFu), (int)((rgba >> 16) & 0xFFu),
                 (int)((rgba >> 8) & 0xFFu), (int)(rgba & 0xFFu));
}

static __attribute__((noinline)) void gps_text(const gta6_api_t *api, const char *s,
                                               float x, float y, float ch_h,
                                               uint32_t rgba, uint32_t *q_left) {
    if (!q_left || !s) return;
    float row_h = ch_h * 0.2f;
    float cw    = row_h * 0.5625f;
    float adv   = cw * 4.0f;
#pragma clang loop unroll(disable)
    for (uint32_t i = 0u; s[i] != '\0' && i < 32u && *q_left > 0u; ++i, x += adv) {
        uint16_t mask = (s[i] == ' ') ? 0u : g6_draw_micro_mask(s[i]);
        if (mask == 0u) continue;
        float py = y + 0.5f * row_h;
#pragma clang loop unroll(disable)
        for (uint32_t row = 0u; row < 5u; ++row, py += row_h) {
            uint32_t col = 0u;
            while (col < 3u) {
                if (!((mask >> (row * 3u + col)) & 1u)) { col++; continue; }
                uint32_t c0 = col;
                while (col < 3u && ((mask >> (row * 3u + col)) & 1u)) col++;
                gps_rect(api, x + (float)(col + c0) * (0.5f * cw), py,
                         (float)(col - c0) * cw, row_h, rgba, q_left);
            }
        }
    }
}

static __attribute__((noinline)) float gps_str_w(const char *s, float ch_h) {
    uint32_t n = 0u;
    while (s[n] != '\0') n++;
    if (n == 0u) return 0.0f;
    float cw = ch_h * 0.2f * 0.5625f;
    return (float)n * (cw * 4.0f) - cw;
}

static __attribute__((noinline)) void gps_draw_hud(gps_state_t *g, const gta6_frame_t *fr, int map_open) {
    const gta6_api_t *api = g->api;
    uint32_t q_left = 100u;
    int has_banner = ((int32_t)(g->banner.until_frame - fr->script_frame) > 0) && (g->banner.text[0] != '\0');
    int show_strip = (!map_open && g->hud_on && g->route_active && g->count > 0u);
    if (!has_banner && !show_strip) return;

    if (show_strip && fr->script_frame >= g->hud_frame) {
        g->hud_frame = fr->script_frame + 6u;
        gta6_handle_t ped = gps_me(api);
        if (ped.lo != 0ULL && g->cur_idx < g->count) {
            static const char CARD[8][3] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
            g6_vec4_t pos = gps_pos(api, ped);
            const gps_stop_t *s = &g->stops[g->cur_idx];
            float sdm = gps_d(s->x, s->y, pos.x, pos.y);
            uint32_t sector = gps_bearing_sector(s->x - pos.x, s->y - pos.y);

            char *p = g->hud_row1, *e = g->hud_row1 + sizeof(g->hud_row1) - 1u;
            p = gps_frac(p, e, (uint32_t)g->cur_idx + 1u, g->count);
            *p++ = ' ';
            p = gps_fmt_dist(p, e, sdm, g->units_km);
            *p++ = ' ';
            p = gps_app(p, e, CARD[sector]);
            *p = '\0';

            p = g->hud_row2;
            e = g->hud_row2 + sizeof(g->hud_row2) - 1u;
            p = gps_app(p, e, "ALL ");
            p = gps_fmt_dist(p, e, sdm + g->legs_after_cur, g->units_km);
            *p = '\0';
        }
    }

    int use_b = has_banner || !show_strip;
    const char *r1 = use_b ? g->banner.text : g->hud_row1;
    uint32_t col   = use_b ? g->banner.rgba : 0x00F0FFF5u;

    float w1 = gps_str_w(r1, 0.0145f);
    float bw = show_strip ? 0.178f : (w1 + 0.024f);
    float bh = show_strip ? 0.048f : 0.030f;
    float ty = show_strip ? (GPS_HUD_Y - 0.0175f) : (GPS_HUD_Y - 0.0065f);

    gps_rect(api, 0.500f, GPS_HUD_Y, bw, bh, map_open ? 0x0A0C16D7u : 0x0A0C16C6u, &q_left);
    gps_rect(api, 0.500f, GPS_HUD_Y - bh * 0.5f + 0.0014f, bw, 0.0028f, col, &q_left);
    gps_text(api, r1, 0.500f - w1 * 0.5f, ty, 0.0145f, col | 0x05u, &q_left);

    if (!show_strip) return;

    /* Row 2 left: step progress dots (<= 8) + loop tick */
    static const uint32_t DOT[3] = { 0x6E78877Du, 0xB9D2EBB4u, 0x00F0FFFAu };
    static const float DW[3]     = { 0.0038f, 0.0038f, 0.0052f };
    static const float DH[3]     = { 0.0065f, 0.0065f, 0.0092f };
    float dx = 0.422f;
#pragma clang loop unroll(disable)
    for (uint32_t i = 0u; i < g->count && i < MAX_STOPS; ++i) {
        int kind = (i == g->cur_idx) ? 2 : ((i < g->cur_idx) ? 0 : 1);
        gps_rect(api, dx, GPS_HUD_Y + 0.0115f, DW[kind], DH[kind], DOT[kind], &q_left);
        dx += 0.0082f;
    }
    if (g->loop_on) {
        gps_rect(api, dx + 0.002f, GPS_HUD_Y + 0.0115f, 0.0022f, 0.0085f, 0xFF50B9DCu, &q_left);
    }

    float w2 = gps_str_w(g->hud_row2, 0.0110f);
    gps_text(api, g->hud_row2, 0.580f - w2, GPS_HUD_Y + 0.0065f, 0.0110f, 0xD2E1F5DCu, &q_left);
}

/* ==================== Menu & MOD OPTIONS Integration ==================== */

static __attribute__((noinline)) void gps_opts_register(gps_state_t *g) {
    static const char *const L[3] = { "GPS Auto-Chain", "GPS Route HUD", "GPS Arrive Radius" };
    static const char *const D[3] = {
        "Map pins become route stops (planner: R3 + D-Pad Down)",
        "Top strip: next stop, distance, bearing, progress dots",
        "Meters from a stop that counts as arrived (2D, 20-80m)"
    };
    uint64_t b = g->api->eboot_base;
    if (g->opt.h[0] < 0)
        g->opt.h[0] = g6_settings_register_toggle(b, GPS_TAG, L[0], D[0], g->chain_on, G6_EXT_FLAG_PLUGIN);
    if (g->opt.h[1] < 0)
        g->opt.h[1] = g6_settings_register_toggle(b, GPS_TAG, L[1], D[1], g->hud_on, G6_EXT_FLAG_PLUGIN);
    if (g->opt.h[2] < 0)
        g->opt.h[2] = g6_settings_register_int_slider(b, GPS_TAG, L[2], D[2],
                                                      (int32_t)g->arrive_m, 20, 80, 5, G6_EXT_FLAG_PLUGIN);
    if (g->opt.h[0] >= 0 && g->opt.h[1] >= 0 && g->opt.h[2] >= 0) g->opt.retries = 10u;
}

static __attribute__((noinline)) void gps_opts_poll(gps_state_t *g) {
    uint64_t b = g->api->eboot_base;
    for (uint32_t i = 0u; i < 3u; ++i) {
        uint32_t seq = 0u;
        int32_t iv = 0;
        if (g6_settings_read_int(b, g->opt.h[i], &iv, &seq) != 0 || seq == g->opt.seq[i]) continue;
        g->opt.seq[i] = seq;
        if (i == 0u) g->chain_on = (uint8_t)(iv != 0);
        else if (i == 1u) g->hud_on = (uint8_t)(iv != 0);
        else g->arrive_m = (uint32_t)((iv < 20) ? 20 : (iv > 80) ? 80 : iv);
    }
}

static const char *get_sum_val(void *u) {
    gps_state_t *g = (gps_state_t *)u;
    if (g->count == 0u) return "EMPTY";
    if (!g->route_active) return g->yielded ? "PAUSED (X)" : "STOPPED";
    float dm = gps_player_to_cur_m(g, (float *)0, (float *)0);
    char *p = g->sum_str, *e = g->sum_str + sizeof(g->sum_str) - 1u;
    p = gps_frac(p, e, (uint32_t)g->cur_idx + 1u, g->count);
    p = gps_app(p, e, " ");
    p = gps_fmt_dist(p, e, dm + g->legs_after_cur, g->units_km);
    *p = '\0';
    return g->sum_str;
}
static const char *get_chain_val(void *u) { return ((gps_state_t *)u)->chain_on ? "ON" : "OFF"; }
static const char *get_loop_val(void *u)  { return ((gps_state_t *)u)->loop_on  ? "ON" : "OFF"; }
static const char *get_hud_val(void *u)   { return ((gps_state_t *)u)->hud_on   ? "ON" : "OFF"; }
static const char *get_units_val(void *u) { return ((gps_state_t *)u)->units_km ? "KM" : "MILES"; }

static __attribute__((noinline)) void gps_toggle_opt(gps_state_t *g, uint32_t idx, uint8_t *flag) {
    *flag ^= 1u;
    g6_settings_set_toggle(g->api->eboot_base, g->opt.h[idx], *flag,
                           *flag ? G6_EXT_APPLIED_ON : G6_EXT_APPLIED_OFF);
}

static void exec_resume_route(int dir, void *u) {
    if (dir != 0) return;
    gps_state_t *g = (gps_state_t *)u;
    if (g->count > 0u) gps_activate(g, 0, 0);
}
static void exec_toggle_chain(int dir, void *u) { (void)dir; gps_state_t *g = (gps_state_t *)u; gps_toggle_opt(g, 0u, &g->chain_on); }
static void exec_toggle_loop(int dir, void *u)  { (void)dir; ((gps_state_t *)u)->loop_on  ^= 1u; }
static void exec_toggle_hud(int dir, void *u)   { (void)dir; gps_state_t *g = (gps_state_t *)u; gps_toggle_opt(g, 1u, &g->hud_on); }
static void exec_toggle_units(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    g->units_km ^= 1u;
    g->hud_frame = 0u;
}
static void exec_add_here(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    gta6_handle_t ped = gps_me(g->api);
    if (ped.lo == 0ULL) return;
    g6_vec4_t pos = gps_pos(g->api, ped);
    if (push_stop(g, pos.x, pos.y, pos.z, GPS_SF_ZVALID)) {
        if (!g->route_active) gps_activate(g, 0, 0);
        gps_blips_sync(g);
        char *p = g->msg, *end = g->msg + sizeof(g->msg) - 1u;
        p = gps_app(p, end, "+Stop ");
        p = gps_frac(p, end, g->count, MAX_STOPS);
        *p++ = ' ';
        p = gps_fmt_dist(p, end, g->last_leg_m, g->units_km);
        *p = '\0';
        gps_close_toast(g, g->msg, 2.5f);
    } else {
        gps_close_toast(g, "Route full (8/8) or within 42m of previous stop.", 2.5f);
    }
}
static void exec_prev_stop(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    if (g->count == 0u) return;
    if (g->cur_idx > 0u) g->cur_idx--;
    else if (g->loop_on) g->cur_idx = (uint8_t)(g->count - 1u);
    else return;
    gps_activate(g, 0, 0);
}
static __attribute__((noinline)) void gps_advance(gps_state_t *g, const gta6_frame_t *fr, int arrived) {
    if (g->count == 0u) return;
    if (arrived) g->debounce_until_ms = fr->game_time_ms + ARRIVE_DEBOUNCE_MS;
    if (g->cur_idx + 1u < g->count) {
        g->cur_idx++;
    } else if (g->loop_on && g->count > 1u) {
        g->cur_idx = 0u;
    } else {
        uint8_t n_done = g->count;
        g6_clear_waypoint(g->api);
        gps_reset_route(g);
        if (arrived) {
            gps_event(g, fr->script_frame, EV_DONE);
            char *p = g->msg, *e = g->msg + sizeof(g->msg) - 1u;
            p = gps_u32(p, n_done);
            p = gps_app(p, e, " stops completed!");
            *p = '\0';
            gps_toast(g->api, g->msg, 3.5f);
        } else {
            gps_close_toast(g, "Route complete!", 2.5f);
        }
        return;
    }
    if (arrived) gps_event(g, fr->script_frame, EV_ARRIVED);
    gps_activate(g, arrived, arrived);
}

static void exec_next_stop(int dir, void *u) {
    (void)dir;
    gps_advance((gps_state_t *)u, (const gta6_frame_t *)0, 0);
}
static void exec_optimize(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    if (g->count < (uint32_t)g->cur_idx + 2u) return;
    gta6_handle_t ped = gps_me(g->api);
    if (ped.lo == 0ULL) return;
    g6_vec4_t pos = gps_pos(g->api, ped);
    gps_optimize(g, pos.x, pos.y);
    gps_activate(g, 0, 0);
}
static void exec_reverse(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    if (g->count < (uint32_t)g->cur_idx + 2u) return;
    gps_reverse_range(g, g->cur_idx, (uint32_t)g->count - 1u);
    gps_activate(g, 0, 0);
}
static void exec_undo_stop(int dir, void *u) { (void)dir; gps_pop_last((gps_state_t *)u); }
static void exec_clear_route(int dir, void *u) {
    (void)dir;
    gps_state_t *g = (gps_state_t *)u;
    gps_clear_wp_if_ours(g);
    gps_reset_route(g);
    gps_close_toast(g, "Cleared all GPS stops.", 2.0f);
}

static const g6_menu_item_t ITEMS[] = {
    { "Route: ",                  get_sum_val,   exec_resume_route },
    { "Map Auto-Chain: ",         get_chain_val, exec_toggle_chain },
    { "Loop Route: ",             get_loop_val,  exec_toggle_loop  },
    { "GPS Route HUD: ",          get_hud_val,   exec_toggle_hud   },
    { "Units: ",                  get_units_val, exec_toggle_units },
    { "Add Current Position",     NULL,          exec_add_here     },
    { "< Previous Stop",          NULL,          exec_prev_stop    },
    { "Next / Skip Stop >",       NULL,          exec_next_stop    },
    { "Optimize Order (Nearest)", NULL,          exec_optimize     },
    { "Reverse Remaining",        NULL,          exec_reverse      },
    { "Undo Last Stop",           NULL,          exec_undo_stop    },
    { "Clear All Stops",          NULL,          exec_clear_route  },
};

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_gps, 0, sizeof(g_gps));
    g_gps.api       = api;
    g_gps.chain_on  = 1u;
    g_gps.hud_on    = 1u;
    g_gps.arrive_m  = 35u;
    g_gps.opt.h[0] = g_gps.opt.h[1] = g_gps.opt.h[2] = -1;
    gps_opts_register(&g_gps);
    g6_menu_init(&g_gps.menu,
                 "MULTI-STOP GPS",
                 "L/R Change | X Select | O Close",
                 ITEMS, (uint32_t)(sizeof(ITEMS) / sizeof(ITEMS[0])),
                 G6_BTN_R3, G6_BTN_DOWN, &g_gps);
    *ctx = &g_gps;
    api->log("[gps_multistop] v2.0.0 ready (Pause Map pins -> Route HUD + R3+Down Planner)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    g6_menu_pad(&((gps_state_t *)ctx)->menu, pad);
}

static __attribute__((noinline)) void gps_session_pins(gps_state_t *g, const gta6_frame_t *fr) {
    const gta6_api_t *api = g->api;
    if (!gps_wp_active(api)) {
        if (g->seen_valid && g->pushed_in_session && g->count > 0u &&
            g6_dist2_2d(g->seen_x, g->seen_y,
                        g->stops[g->count - 1u].x, g->stops[g->count - 1u].y) < 16.0f) {
            gps_pop_last(g);
            if (g->added_in_session > 0u) g->added_in_session--;
            gps_event(g, fr->script_frame, EV_REMOVED);
        }
        g->seen_valid = 0u;
        g->baseline_pending = 0u;
        return;
    }
    g6_vec4_t wp = gps_wp_pos(api);
    if (g->seen_valid && g6_dist2_2d(wp.x, wp.y, g->seen_x, g->seen_y) < 4.0f) return;
    g->seen_x = wp.x;
    g->seen_y = wp.y;
    g->seen_valid = 1u;
    if (g->baseline_pending) {
        g->baseline_pending = 0u;
        return;
    }
    if (!g->chain_on) {
        g->route_active = 0u;
        g->yielded = 1u;
        gps_blips_sync(g);
        return;
    }
    if (g->count >= MAX_STOPS) {
        gps_event(g, fr->script_frame, EV_FULL);
        return;
    }
    if (!push_stop(g, wp.x, wp.y, wp.z, GPS_SF_FROM_MAP)) {
        gps_event(g, fr->script_frame, EV_DUP);
        return;
    }
    g->session_dirty = 1u;
    g->pushed_in_session = 1u;
    g->added_in_session++;
    gps_blips_sync(g);
    gps_event(g, fr->script_frame, EV_ADDED);
}

static void gps_arrive(gps_state_t *g, const gta6_frame_t *fr) {
    g->added_in_session = 0u;
    gps_advance(g, fr, 1);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    gps_state_t *g = (gps_state_t *)ctx;
    g->cur_script_frame = fr->script_frame;

    if (g->opt.retries < 10u && fr->script_frame >= g->opt.retry_frame) {
        g->opt.retries++;
        g->opt.retry_frame = fr->script_frame + 300u;
        gps_opts_register(g);
    }
    gps_opts_poll(g);
    g6_menu_tick(&g->menu, api);

    if (fr->local_ped == 0ULL) return;

    int map_open   = gps_ui_active(api, G6_UIAPP_MAP);
    int in_session = map_open || gps_ui_active(api, G6_UIAPP_PAUSE_MENU);

    if (in_session && !g->in_session) {
        g->in_session = 1u;
        g->session_dirty = 0u;
        g->pushed_in_session = 0u;
        g->added_in_session = 0u;
        g->seen_valid = 0u;
        g->baseline_pending = (uint8_t)gps_wp_active(api);
    }
    if (map_open) gps_session_pins(g, fr);
    if (!in_session && g->in_session) {
        g->in_session = 0u;
        if (g->count > 0u && (g->session_dirty || g->route_active)) {
            gps_activate(g, 0, 0);
            if (g->session_dirty) {
                g->toast_pending = 1u;
                g->toast_frame = fr->script_frame + 12u;
            }
        }
    }

    if (map_open) {
        gps_draw_hud(g, fr, 1);
        return;
    }
    if (in_session || fr->paused || fr->ped_dead) return;

    /* Deferred summary toast cleanly after exiting Pause Map */
    if (g->toast_pending && fr->script_frame >= g->toast_frame) {
        g->toast_pending = 0u;
        if (g->route_active && g->count > 0u) gps_activate(g, 0, 1);
    }

    if (g->route_active && g->count > 0u && g->cur_idx < g->count) {
        gta6_handle_t ped = gps_me(api);
        if (ped.lo != 0ULL) {
            g6_vec4_t pos = gps_pos(api, ped);
            const gps_stop_t *s = &g->stops[g->cur_idx];
            float d2 = g6_dist2_2d(pos.x, pos.y, s->x, s->y);
            float r  = (float)g->arrive_m;
            int arrived = 0;

            if (fr->script_frame >= g->wp_check_frame) {
                g->wp_check_frame = fr->script_frame + 15u;
                if (!gps_wp_active(api)) {
                    if (g->armed && d2 <= 4.0f * r * r) arrived = 1;
                    else gps_set_wp(api, s);
                } else {
                    g6_vec4_t wp = gps_wp_pos(api);
                    if (g6_dist2_2d(wp.x, wp.y, s->x, s->y) > 25.0f) {
                        g->route_active = 0u;
                        g->yielded = 1u;
                        gps_event(g, fr->script_frame, EV_YIELD);
                    }
                }
            }

            if (g->route_active && !arrived) {
                if (!g->armed) {
                    if (d2 > (r + ARM_HYST_M) * (r + ARM_HYST_M)) g->armed = 1u;
                } else if (g6_expired(fr, g->debounce_until_ms)) {
                    int z_ok = !(s->flags & GPS_SF_ZVALID) || g6_absf(pos.z - s->z) <= 25.0f;
                    if (d2 <= r * r && z_ok) arrived = 1;
                }
            }
            if (arrived) gps_arrive(g, fr);
        }
    }

    if (!gps_wheel_open(api)) gps_draw_hud(g, fr, 0);
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    gps_state_t *g = (gps_state_t *)ctx;
    uint64_t b = api->eboot_base;
    for (uint32_t i = 0u; i < 3u; ++i) g6_settings_unregister_toggle(b, g->opt.h[i], GPS_TAG);
    gps_clear_wp_if_ours(g);
    gps_reset_route(g);
    g6_menu_unload(&g->menu, api);
}

G6MOD_DEFINE(
    .name        = "gps_multistop",
    .version     = "2.0.0",
    .author      = "ClumsyPandal1",
    .description = "Multi-stop GPS route planner + top HUD strip, pin notifications, NN+2-opt optimizer & MOD OPTIONS! Menu: R3+Down.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

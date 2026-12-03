/* SPDX-License-Identifier: MIT
 * bullet_time_cinema.c — Matrix Bullet-Time Cinema & Live Weather/Lighting Cycler (.g6mod)!
 *
 * Zero-menu instant hotkeys:
 *   - Hold L3 + R1     : Matrix Bullet-Time (slow-mo + green Matrix cinema tint + audio whoosh + rumble!)
 *   - Press L3 + L1    : Cycle 15 weather presets from CWeather::ms_WeatherTypes.
 *   - Press L3 + Square: Cycle Vice City Lighting Presets (Golden Sunset / Neon Night / Dawn / Noon)
 *
 * Native Pause -> Settings -> MOD OPTIONS controls:
 *   - Bullet Time Speed   (0.10x - 0.65x float slider, default 0.28x)
 *   - Matrix Green Filter (ON/OFF toggle, default ON)
 */
#include <gta6/sdk.h>

#define BTCN_TAG G6_TAG4('B', 'T', 'C', 'N')

static const uint32_t WEATHER_HASHES[15] = {
    G6_WEATHER_HIGHPRESSURE, G6_WEATHER_SUNNY,        G6_WEATHER_MISTY,
    G6_WEATHER_FOG,          G6_WEATHER_CLOUDS,       G6_WEATHER_OVERCAST,
    G6_WEATHER_OVERCASTDARK, G6_WEATHER_DRIZZLE,      G6_WEATHER_RAIN,
    G6_WEATHER_THUNDER,      G6_WEATHER_THUNDERSTORM, G6_WEATHER_HURRICANE,
    G6_WEATHER_SHOWER,       G6_WEATHER_HAIL,         G6_WEATHER_SANDSTORM,
};
static const char *const WEATHER_NAMES[15] = {
    "HIGHPRESSURE", "SUNNY",        "MISTY",
    "FOG",          "CLOUDS",       "OVERCAST",
    "OVERCASTDARK", "DRIZZLE",      "RAIN",
    "THUNDER",      "THUNDERSTORM", "HURRICANE",
    "SHOWER",       "HAIL",         "SANDSTORM",
};

static const int32_t     HOURS[4]  = { 18, 0, 6, 12 };
static const int32_t     MINS[4]   = { 30, 30, 15, 0 };
static const char *const LABELS[4] = {
    "Golden Hour Sunset (18:30)",
    "Neon Vice Midnight (00:30)",
    "Ocean Beach Dawn (06:15)",
    "Vice City Noon (12:00)",
};

typedef struct {
    volatile uint32_t want_bt;
    volatile uint32_t want_next_weather;
    volatile uint32_t want_next_tod;
    uint32_t          bt_active;
    uint32_t          weather_idx;
    uint32_t          tod_idx;
    float             bt_scale;
    float             prev_scale;
    uint32_t          matrix_filter;
    int               sl_speed;
    int               tg_filter;
    uint32_t          seq_speed;
    uint32_t          seq_filter;
    g6_draw_guard_t   draw_guard;
    char              msg[96];
} cinema_t;

static cinema_t g_cin;

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_cin, 0, sizeof(g_cin));
    g_cin.bt_scale      = 0.28f;
    g_cin.prev_scale    = 1.0f;
    g_cin.matrix_filter = 1u;
    g_cin.sl_speed      = g6_settings_register_float_slider(
        api->eboot_base, BTCN_TAG, "Bullet Time Speed",
        "Slow-mo time scale while holding L3+R1 (0.10x - 0.65x)",
        0.28f, 0.10f, 0.65f, 0.05f, G6_EXT_FLAG_PLUGIN);
    g_cin.tg_filter     = g6_settings_register_toggle(
        api->eboot_base, BTCN_TAG, "Matrix Green Filter",
        "Show Matrix-style green tint & cinema bars during Bullet Time",
        1u, G6_EXT_FLAG_PLUGIN);
    *ctx = &g_cin;
    api->log("[bullet_time_cinema] v1.2.0 ready (L3+R1 Matrix Bullet-Time, L3+L1 Weather, L3+Square Time)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    cinema_t *c = (cinema_t *)ctx;
    if (!pad->connected) { __atomic_store_n(&c->want_bt, 0u, __ATOMIC_RELEASE); return; }

    uint32_t bt = ((pad->buttons & (G6_BTN_L3 | G6_BTN_R1)) == (G6_BTN_L3 | G6_BTN_R1)) ? 1u : 0u;
    __atomic_store_n(&c->want_bt, bt, __ATOMIC_RELEASE);
    if (bt) pad->suppress_mask |= (G6_BTN_L3 | G6_BTN_R1);
    if ((pad->prev_buttons & G6_BTN_L3) && (pad->pressed & G6_BTN_L1)) {
        __atomic_store_n(&c->want_next_weather, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_L1;
    }
    if ((pad->prev_buttons & G6_BTN_L3) && (pad->pressed & G6_BTN_SQUARE)) {
        __atomic_store_n(&c->want_next_tod, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_SQUARE;
    }
}

static void draw_matrix_overlay(const gta6_api_t *api, const gta6_frame_t *fr, cinema_t *c) {
    if (!g6_draw_guard_begin(api, &c->draw_guard, fr->game_frame)) return;
    /* Soft translucent Matrix green cinema filter wash */
    g6_draw_rect(api, 0.5f, 0.5f, 1.0f, 1.0f, 8, 140, 42, 28);
    /* Slim dark-emerald cinema letterbox bars + hairline trims (below compass, off center HUD) */
    g6_draw_rect(api, 0.5f, 0.018f, 1.0f, 0.036f, 1, 4, 2, 155);
    g6_draw_rect(api, 0.5f, 0.982f, 1.0f, 0.036f, 1, 4, 2, 155);
    g6_draw_rect(api, 0.5f, 0.0365f, 1.0f, 0.0014f, 45, 220, 90, 75);
    g6_draw_rect(api, 0.5f, 0.9635f, 1.0f, 0.0014f, 45, 220, 90, 75);
    /* Crisp DIN vector caption centered in the bottom bar */
    uint32_t rem = 96u;
    g6_draw_text_vec(api, "BULLET TIME", 0.5f, 0.976f, 0.0125f,
                     g6_tx_rgba(210, 248, 220, 185), G6_TX_CENTER | G6_TX_SHADOW, &rem);
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    cinema_t *c = (cinema_t *)ctx;
    uint64_t base = api->eboot_base;

    /* Sync Settings -> MOD OPTIONS controls */
    if (c->sl_speed >= 0) {
        float v = 0.28f;
        uint32_t seq = 0u;
        if (g6_settings_read_float(base, c->sl_speed, &v, &seq) == 0 && seq != c->seq_speed) {
            c->seq_speed = seq;
            if (v >= 0.08f && v <= 0.70f) {
                c->bt_scale = v;
                if (c->bt_active) g6_set_time_scale(api, c->bt_scale);
            }
        }
    }
    if (c->tg_filter >= 0) {
        uint32_t seq = 0u;
        int v = g6_settings_read_toggle(base, c->tg_filter, &seq);
        if (v >= 0 && seq != c->seq_filter) {
            c->seq_filter = seq;
            c->matrix_filter = v ? 1u : 0u;
        }
    }

    uint32_t weather = __atomic_exchange_n(&c->want_next_weather, 0u, __ATOMIC_ACQ_REL);
    uint32_t tod = __atomic_exchange_n(&c->want_next_tod, 0u, __ATOMIC_ACQ_REL);
    if (fr->paused || fr->ped_dead || fr->local_ped == 0) {
        if (c->bt_active) {
            g6_set_time_scale(api, (c->prev_scale > 0.0f) ? c->prev_scale : 1.0f);
            c->bt_active = 0u;
        }
        return;
    }

    /* Bullet-Time Slow-Mo toggle */
    uint32_t want = __atomic_load_n(&c->want_bt, __ATOMIC_ACQUIRE);
    if (want != c->bt_active) {
        if (want) {
            float cur = *(const volatile float *)(uintptr_t)(base + G6_TIMESCALE_SCR_RVA);
            c->prev_scale = (g6_f32_finite(cur) && cur >= 0.10f && cur <= 1.0f) ? cur : 1.0f;
            g6_set_time_scale(api, c->bt_scale);
        } else {
            g6_set_time_scale(api, (c->prev_scale > 0.0f) ? c->prev_scale : 1.0f);
        }
        c->bt_active = want;
        api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
        g6_set_pad_shake(api, want ? 180 : 90, want ? 150 : 90);
    }

    if (c->bt_active && c->matrix_filter) {
        draw_matrix_overlay(api, fr, c);
    }

    /* Cycle the 15 weather presets. */
    if (weather) {
        uint32_t wh = WEATHER_HASHES[c->weather_idx];
        g6_set_weather_type(api, wh, 0, 0.0f);
        api->play_sound_fe(G6_SND_MENU_NAV, "FRONTEND_MENU_SOUNDS");
        char *p = c->msg;
        char *end = c->msg + sizeof(c->msg) - 1u;
        p = g6_menu_append(p, end, "Weather: ");
        p = g6_menu_append(p, end, WEATHER_NAMES[c->weather_idx]);
        *p = '\0';
        if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE)
            gta6_toast_show(api, "VICE CINEMA", c->msg, 2.5f);
        c->weather_idx = (c->weather_idx + 1u) % 15u;
        api->log(c->msg);
    }

    /* Cycle Vice City lighting presets */
    if (tod) {
        g6_set_clock_time(api, HOURS[c->tod_idx], MINS[c->tod_idx], 0);
        api->play_sound_fe(G6_SND_MENU_NAV, "FRONTEND_MENU_SOUNDS");
        if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE)
            gta6_toast_show(api, "VICE CINEMA", LABELS[c->tod_idx], 2.5f);
        c->tod_idx = (c->tod_idx + 1u) & 3u;
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    cinema_t *c = (cinema_t *)ctx;
    if (c->bt_active) g6_set_time_scale(api, (c->prev_scale > 0.0f) ? c->prev_scale : 1.0f);
    c->bt_active = 0u;
    g6_settings_unregister_toggle(api->eboot_base, c->sl_speed,  BTCN_TAG);
    g6_settings_unregister_toggle(api->eboot_base, c->tg_filter, BTCN_TAG);
}

G6MOD_DEFINE(
    .name        = "Bullet Time Cinema",
    .version     = "1.2.0",
    .author      = "ClumsyPandali",
    .description = "Matrix green-filter slow-mo bullet time & weather/lighting cycler. Hold L3+R1, L3+L1 weather, L3+Square time.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

/* SPDX-License-Identifier: MIT
 * bullet_time_cinema.c — Instant Hotkey Cinema, Bullet-Time & Live Weather Cycler (.g6mod)!
 *
 * Zero-menu instant hotkeys:
 *   - Hold L3 + R1 : Max Payne Bullet-Time (0.28x slow-mo + audio whoosh + gentle rumble!)
 *   - Press L3 + L1: Cycle 15 weather presets from CWeather::ms_WeatherTypes.
 *   - Press L3 + Square: Cycle Vice City Lighting Presets (Golden Sunset / Neon Night / Dawn / Noon)
 */
#include <gta6/sdk.h>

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
    char              msg[96];
} cinema_t;

static cinema_t g_cin;

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_cin, 0, sizeof(g_cin));
    *ctx = &g_cin;
    api->log("[bullet_time_cinema] ready (L3+R1 Bullet-Time, L3+L1 Weather, L3+Square Time)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    cinema_t *c = (cinema_t *)ctx;
    if (!pad->connected) { __atomic_store_n(&c->want_bt, 0u, __ATOMIC_RELEASE); return; }

    uint32_t bt = ((pad->buttons & (G6_BTN_L3 | G6_BTN_R1)) == (G6_BTN_L3 | G6_BTN_R1)) ? 1u : 0u;
    __atomic_store_n(&c->want_bt, bt, __ATOMIC_RELEASE);
    if (bt) pad->suppress_mask |= (G6_BTN_L3 | G6_BTN_R1);
    if ((pad->buttons & G6_BTN_L3) && (pad->pressed & G6_BTN_L1)) {
        __atomic_store_n(&c->want_next_weather, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_L1;
    }
    if ((pad->buttons & G6_BTN_L3) && (pad->pressed & G6_BTN_SQUARE)) {
        __atomic_store_n(&c->want_next_tod, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_SQUARE;
    }
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    cinema_t *c = (cinema_t *)ctx;
    uint32_t weather = __atomic_exchange_n(&c->want_next_weather, 0u, __ATOMIC_ACQ_REL);
    uint32_t tod = __atomic_exchange_n(&c->want_next_tod, 0u, __ATOMIC_ACQ_REL);
    if (fr->paused || fr->ped_dead || fr->local_ped == 0) {
        if (c->bt_active) { g6_set_time_scale(api, 1.0f); c->bt_active = 0u; }
        return;
    }

    /* Bullet-Time Slow-Mo toggle */
    uint32_t want = __atomic_load_n(&c->want_bt, __ATOMIC_ACQUIRE);
    if (want != c->bt_active) {
        c->bt_active = want;
        g6_set_time_scale(api, want ? 0.28f : 1.0f);
        api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
        g6_set_pad_shake(api, want ? 180 : 90, want ? 150 : 90);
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
    if (c->bt_active) g6_set_time_scale(api, 1.0f);
    c->bt_active = 0u;
}

G6MOD_DEFINE(
    .name        = "bullet_time_cinema",
    .version     = "1.0.0",
    .author      = "ML6",
    .description = "Slow-mo bullet time & live weather/lighting cycler. Hold L3+R1 slow-mo, L3+L1 weather, L3+Square time.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

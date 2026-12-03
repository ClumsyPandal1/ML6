/* SPDX-License-Identifier: MIT
 * hello_toast.c — Minimal GTA VI PS5 (.g6mod) Plugin Example.
 *
 * Demonstrates normal C string literals, floats, static state, OEM Type 1 Toasts,
 * Frontend Audio, and DualSense haptic rumble — zero manual XOM boilerplate!
 */
#include <gta6/plugin.h>
#include <gta6/natives.h>
#include <gta6/memory_map.h>

static struct {
    volatile uint32_t trigger_toast; /* on_pad -> on_tick */
    volatile uint32_t rumble_ticks;
} g_st;

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_st, 0, sizeof(g_st));
    *ctx = &g_st;
    api->log("[hello_toast] loaded (press L3 + R3 for toast + haptics)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api; (void)ctx;
    if (!pad->connected) return;
    if ((pad->buttons & G6_BTN_L3) && (pad->pressed & G6_BTN_R3)) {
        __atomic_store_n(&g_st.trigger_toast, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= (G6_BTN_L3 | G6_BTN_R3);
    }
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    (void)ctx;
    uint32_t trigger = __atomic_exchange_n(&g_st.trigger_toast, 0u, __ATOMIC_ACQ_REL);
    if (fr->paused || fr->ped_dead || fr->local_ped == 0) {
        g_st.rumble_ticks = 0u;
        return;
    }
    if (trigger) g_st.rumble_ticks = 8u;

    if (g_st.rumble_ticks > 0u) {
        g6_set_pad_rumble(api, 0.75f, 0.45f);
        g_st.rumble_ticks--;
    }
    if (trigger && g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) {
        api->play_sound_fe(G6_SND_MENU_ENTER, "FRONTEND_MENU_SOUNDS");
        gta6_toast_show(api, "HELLO VICE CITY", "Running inside ML6 Core!\nEdit hello_toast.c and run: make push", 3.5f);
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    (void)api; (void)ctx;
}

G6MOD_DEFINE(
    .name        = "hello_toast",
    .version     = "1.0.0",
    .author      = "ClumsyPandali",
    .description = "Starter SDK test mod showing native Rockstar toasts, menu sound & DualSense rumble. Press L3+R3.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

/* SPDX-License-Identifier: MIT
 * no_crash_slowmo.c — Disable Forced Crash / Impact / Streaming-Spike Slow-Mo (v2.0.0).
 *
 * Removes Rockstar's forced time-scale dips triggered during vehicle crashes, heavy impacts,
 * stunt cams, alive-player hit reactions, and high-speed streaming hitches (fwTimer layers
 * 0, 3, 4, 5, 6), while leaving script slow-mo / Bullet Time (layer 1) and death cam resets intact.
 * Uses fwTimer MAX_MODE (0x0E7586B8) when no allowed slow-mo is active so native C++ writers
 * computing max(1.0f, slow) cannot inject single-frame slow-mo dips between ticks!
 *
 * Optional Pause -> Settings -> MOD OPTIONS toggle:
 *   - "Real-Time Weapon Wheel" (also disables layer 2 0.10x slow-mo when holding L1 wheel)
 */
#include <gta6/sdk.h>

#define NCSM_TAG G6_TAG4('N', 'C', 'S', 'M')

typedef struct {
    int               tg_wheel;
    uint32_t          seq_wheel;
    volatile uint32_t no_wheel_slow;
    volatile uint32_t l1_held;
    uint32_t          retry_frame;
    uint32_t          retries;
} ncsm_state_t;

static ncsm_state_t g_ncsm;

static __attribute__((noinline)) void recompute_eff_min(uint64_t base) {
    float eff = 1.0f;
    for (uint32_t i = 0u; i < 7u; ++i) {
        float v = *(const volatile float *)(uintptr_t)(base + G6_TIMESCALE_CAM_RVA + i * 4u);
        if (g6_f32_finite(v) && v > 0.0f && v < eff) eff = v;
    }
    *(volatile float *)(uintptr_t)(base + G6_TIMESCALE_EFF_RVA) = eff;
}

static __attribute__((noinline)) void restore_stock_mode(uint64_t base) {
    *(volatile int32_t *)(uintptr_t)(base + G6_TIMESCALE_MAX_MODE_RVA) = 0;
    recompute_eff_min(base);
}

static __attribute__((noinline)) void clamp_auto_slowmo(uint64_t base, uint32_t no_wheel_slow, uint32_t l1_held) {
    static const uint32_t CLAMP_RVAS[6] = {
        G6_TIMESCALE_CAM_RVA,   /* layer 0 */
        G6_TIMESCALE_CRASH_RVA, /* layer 3 */
        G6_TIMESCALE_DEATH_RVA, /* layer 4 (alive-player reaction/impact slow-mo) */
        G6_TIMESCALE_EVENT_RVA, /* layer 5 */
        G6_TIMESCALE_HITCH_RVA, /* layer 6 */
        G6_TIMESCALE_WHEEL_RVA, /* layer 2 (only when no_wheel_slow != 0) */
    };
    uint32_t count = no_wheel_slow ? 6u : 5u;
    for (uint32_t i = 0u; i < count; ++i) {
        volatile float *fp = (volatile float *)(uintptr_t)(base + CLAMP_RVAS[i]);
        float v = *fp;
        if (g6_f32_finite(v) && v > 0.001f && v < 0.999f) *fp = 1.0f;
    }

    float scr = *(const volatile float *)(uintptr_t)(base + G6_TIMESCALE_SCR_RVA);
    float whl = *(const volatile float *)(uintptr_t)(base + G6_TIMESCALE_WHEEL_RVA);
    int scr_slow = g6_f32_finite(scr) && scr > 0.001f && scr < 0.999f;
    int whl_slow = !no_wheel_slow && (l1_held != 0u || (g6_f32_finite(whl) && whl > 0.001f && whl < 0.999f));

    if (!scr_slow && !whl_slow) {
        *(volatile int32_t *)(uintptr_t)(base + G6_TIMESCALE_MAX_MODE_RVA) = 1;
        *(volatile float *)(uintptr_t)(base + G6_TIMESCALE_EFF_RVA) = 1.0f;
    } else {
        restore_stock_mode(base);
    }
}

static void ncsm_try_register(const gta6_api_t *api, ncsm_state_t *s) {
    if (s->tg_wheel < 0) {
        s->tg_wheel = g6_settings_register_toggle(
            api->eboot_base, NCSM_TAG, "Real-Time Weapon Wheel",
            "Also keep 1.0x normal game speed while holding L1 Weapon Wheel",
            0u, G6_EXT_FLAG_PLUGIN);
    }
}

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_ncsm, 0, sizeof(g_ncsm));
    g_ncsm.tg_wheel = -1;
    ncsm_try_register(api, &g_ncsm);
    *ctx = &g_ncsm;
    api->log("[no_crash_slowmo] v2.0.0 ready (layers 0,3,4,5,6 + MAX_MODE race lock)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    ncsm_state_t *s = (ncsm_state_t *)ctx;
    uint32_t l1 = (pad && pad->connected && (pad->buttons & G6_BTN_L1)) ? 1u : 0u;
    __atomic_store_n(&s->l1_held, l1, __ATOMIC_RELEASE);
    uint64_t ped = api->local_ped();
    if (!api->is_paused() && ped != 0ULL && !api->is_ped_dead(ped)) {
        clamp_auto_slowmo(api->eboot_base, __atomic_load_n(&s->no_wheel_slow, __ATOMIC_ACQUIRE), l1);
    } else {
        restore_stock_mode(api->eboot_base);
    }
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    ncsm_state_t *s = (ncsm_state_t *)ctx;
    if (s->tg_wheel < 0 && s->retries < 10u && fr->script_frame >= s->retry_frame) {
        s->retries++;
        s->retry_frame = fr->script_frame + 180u;
        ncsm_try_register(api, s);
    }
    if (s->tg_wheel >= 0) {
        uint32_t seq = 0u;
        int v = g6_settings_read_toggle(api->eboot_base, s->tg_wheel, &seq);
        if (v >= 0 && seq != s->seq_wheel) {
            s->seq_wheel = seq;
            __atomic_store_n(&s->no_wheel_slow, v ? 1u : 0u, __ATOMIC_RELEASE);
        }
    }
    if (!fr->paused && fr->local_ped != 0ULL && !fr->ped_dead) {
        clamp_auto_slowmo(api->eboot_base,
                          __atomic_load_n(&s->no_wheel_slow, __ATOMIC_ACQUIRE),
                          __atomic_load_n(&s->l1_held, __ATOMIC_ACQUIRE));
    } else {
        restore_stock_mode(api->eboot_base);
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    ncsm_state_t *s = (ncsm_state_t *)ctx;
    restore_stock_mode(api->eboot_base);
    g6_settings_unregister_toggle(api->eboot_base, s->tg_wheel, NCSM_TAG);
    s->tg_wheel = -1;
}

G6MOD_DEFINE(
    .name        = "No Crash Slow-Mo",
    .version     = "2.0.0",
    .author      = "ClumsyPandali",
    .description = "Zero-race slow-mo removal across crash, stunt, reaction, event & hitch layers (0,3,4,5,6) while keeping Bullet Time intact.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

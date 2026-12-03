/* SPDX-License-Identifier: MIT
 * no_crash_slowmo.c — Disable Forced Crash / Impact / Streaming-Spike Slow-Mo (.g6mod).
 *
 * Removes Rockstar's forced time-scale dips triggered during vehicle crashes, heavy impacts,
 * stunt cams, and high-speed streaming hitches (fwTimer layers 0, 3, 5, 6), while leaving
 * script slow-mo / Bullet Time (layer 1) and wasted/death cam (layer 4) untouched!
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
    uint32_t          retry_frame;
    uint32_t          retries;
} ncsm_state_t;

static ncsm_state_t g_ncsm;

static __attribute__((noinline)) void clamp_auto_slowmo(uint64_t base, uint32_t no_wheel_slow) {
    static const uint32_t CLAMP_RVAS[5] = {
        G6_TIMESCALE_CAM_RVA,   /* layer 0 */
        G6_TIMESCALE_CRASH_RVA, /* layer 3 */
        G6_TIMESCALE_EVENT_RVA, /* layer 5 */
        G6_TIMESCALE_HITCH_RVA, /* layer 6 */
        G6_TIMESCALE_WHEEL_RVA, /* layer 2 (only when no_wheel_slow != 0) */
    };
    uint32_t count = no_wheel_slow ? 5u : 4u;
    int clamped = 0;
    for (uint32_t i = 0u; i < count; ++i) {
        volatile float *fp = (volatile float *)(uintptr_t)(base + CLAMP_RVAS[i]);
        float v = *fp;
        if (g6_f32_finite(v) && v > 0.001f && v < 0.999f) {
            *fp = 1.0f;
            clamped = 1;
        }
    }
    if (clamped && *(const volatile int32_t *)(uintptr_t)(base + G6_TIMESCALE_MAX_MODE_RVA) == 0) {
        float eff = 1.0f;
        for (uint32_t i = 0u; i < 7u; ++i) {
            float v = *(const volatile float *)(uintptr_t)(base + G6_TIMESCALE_CAM_RVA + i * 4u);
            if (g6_f32_finite(v) && v > 0.0f && v < eff) eff = v;
        }
        *(volatile float *)(uintptr_t)(base + G6_TIMESCALE_EFF_RVA) = eff;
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
    api->log("[no_crash_slowmo] ready (crash/impact/hitch auto-slowmo disabled)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)pad;
    ncsm_state_t *s = (ncsm_state_t *)ctx;
    if (!api->is_paused() && api->local_ped() != 0ULL) {
        clamp_auto_slowmo(api->eboot_base, __atomic_load_n(&s->no_wheel_slow, __ATOMIC_ACQUIRE));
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
        clamp_auto_slowmo(api->eboot_base, __atomic_load_n(&s->no_wheel_slow, __ATOMIC_ACQUIRE));
    }
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (!ctx) return;
    ncsm_state_t *s = (ncsm_state_t *)ctx;
    g6_settings_unregister_toggle(api->eboot_base, s->tg_wheel, NCSM_TAG);
    s->tg_wheel = -1;
}

G6MOD_DEFINE(
    .name        = "No Crash Slow-Mo",
    .version     = "1.0.0",
    .author      = "ML6",
    .description = "Removes forced slow-mo on car crashes, impacts & high-speed streaming spikes while keeping Bullet Time intact.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

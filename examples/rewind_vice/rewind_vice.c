/* SPDX-License-Identifier: MIT
 * rewind_vice.c — Player & Vehicle Position Rewind (.g6mod).
 *
 * Showcase mod demonstrating high-level gameplay engineering on ML6 SDK:
 *   - 160-sample 20 Hz ring buffer (about 8s history) right in 16 KiB RW BSS
 *   - Automatically records either your active Vehicle or your Player Ped on foot
 *   - Hold R3 + D-Pad Left to smoothly scrub time backward at 2x speed with
 *     heading interpolation, DualSense rewind rumble & OEM whoosh audio
 *   - Positional + heading rollback only: pitch/roll, damage and world state are not restored.
 *   - Release to resume with velocity estimated from recorded positions.
 */
#include <gta6/sdk.h>

#define RW_CAP            160u     /* 160 * 50ms = 8.0 seconds */
#define RW_SAMPLE_MS      50u      /* 20 Hz game-time recording */
#define RW_MIN_SAMPLES    10u
#define RW_JUMP_RESET_D2  (60.0f * 60.0f)

typedef struct {
    float    x, y, z;
    float    hdg;
    uint32_t time_ms;
    uint32_t pad;
} rw_sample_t;

typedef struct {
    volatile uint32_t want_rewind;
    rw_sample_t       ring[RW_CAP];
    uint32_t          head;        /* next write index */
    uint32_t          count;       /* valid samples in ring (0..RW_CAP) */
    gta6_handle_t     subject;     /* ped or vehicle currently recorded */
    uint32_t          next_sample_ms;
    uint32_t          cooldown_until_ms;
    uint32_t          rewinding;
    float             play_cursor; /* elapsed milliseconds back from newest sample */
    uint32_t          last_tick_ms;
    uint32_t          tick_valid;
    rw_sample_t       observed;
    uint32_t          observed_valid;
    g6_draw_guard_t   draw_guard;
} rw_state_t;

static rw_state_t g_rw;

static void rw_clear(rw_state_t *r) {
    r->head = 0u;
    r->count = 0u;
    r->rewinding = 0u;
    r->play_cursor = 0.0f;
    r->observed_valid = 0u;
}

static const rw_sample_t *rw_at(const rw_state_t *r, uint32_t back_idx) {
    uint32_t idx = (r->head + RW_CAP - 1u - back_idx) % RW_CAP;
    return &r->ring[idx];
}

static float lerp_angle(float a, float b, float t) {
    float diff = g6_wrap_pi(b - a);
    return g6_wrap_pi(a + diff * t);
}

static int on_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_rw, 0, sizeof(g_rw));
    *ctx = &g_rw;
    api->log("[rewind_vice] v2.2.0 ready (hold R3 + D-Pad Left to VHS rewind 8s!)");
    return 0;
}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    rw_state_t *r = (rw_state_t *)ctx;
    if (!pad->connected) {
        __atomic_store_n(&r->want_rewind, 0u, __ATOMIC_RELEASE);
        return;
    }
    uint32_t extra = G6_BTN_L1 | G6_BTN_R1 | G6_BTN_L3 | G6_BTN_SQUARE;
    uint32_t held = ((pad->buttons & (G6_BTN_R3 | G6_BTN_LEFT)) == (G6_BTN_R3 | G6_BTN_LEFT)) &&
                    ((pad->buttons & extra) == 0u);
    __atomic_store_n(&r->want_rewind, held ? 1u : 0u, __ATOMIC_RELEASE);
    if (held) pad->suppress_mask |= (G6_BTN_R3 | G6_BTN_LEFT);
}

static uint32_t playback_index(const rw_state_t *r) {
    uint32_t i = 0u;
    while (i + 1u < r->count &&
           (float)(rw_at(r, 0u)->time_ms - rw_at(r, i + 1u)->time_ms) <= r->play_cursor) ++i;
    return i;
}

static __attribute__((noinline)) void rw_rect(const gta6_api_t *api,
                                              float x, float y, float w, float h, uint32_t rgba) {
    g6_draw_rect(api, x, y, w, h,
                 (int)((rgba >> 24) & 0xFFu), (int)((rgba >> 16) & 0xFFu),
                 (int)((rgba >> 8) & 0xFFu), (int)(rgba & 0xFFu));
}

static __attribute__((noinline)) void draw_vhs_overlay(rw_state_t *r, const gta6_api_t *api,
                                                       const gta6_frame_t *fr,
                                                       float play_ms, float max_ms) {
    if (!g6_draw_guard_begin(api, &r->draw_guard, fr->game_frame)) return;
    static const struct { float y, w, h; uint32_t c; } VHS[3] = {
        { 0.500f, 1.00f, 1.000f, 0x00B8FF18u }, /* soft cyan wash */
        { 0.014f, 1.00f, 0.028f, 0x000203B0u }, /* slim top bar below compass edge */
        { 0.978f, 1.00f, 0.044f, 0x000203C0u }, /* bottom VHS bar */
    };
#pragma clang loop unroll(disable)
    for (uint32_t i = 0u; i < 3u; ++i) {
        rw_rect(api, 0.5f, VHS[i].y, VHS[i].w, VHS[i].h, VHS[i].c);
    }
    rw_rect(api, 0.5f, 0.15f + (float)((fr->script_frame * 7u) % 70u) * 0.01f, 1.0f, 0.004f, 0xB4F5FF1Cu);
    rw_rect(api, 0.5f, 0.85f - (float)((fr->script_frame * 11u) % 70u) * 0.01f, 1.0f, 0.004f, 0xB4F5FF1Cu);

    float prog = (max_ms > 1.0f) ? g6_clampf(1.0f - play_ms / max_ms, 0.0f, 1.0f) : 0.0f;
    rw_rect(api, 0.5f, 0.988f, 0.20f, 0.0028f, 0xFFFFFF3Cu);
    if (prog > 0.001f) {
        float fw = 0.20f * prog;
        rw_rect(api, 0.5f - 0.10f + fw * 0.5f, 0.988f, fw, 0.0028f, 0x00E1FFD8u);
    }

    uint32_t d10 = (uint32_t)(play_ms * 0.01f + 0.5f);
    if (d10 > 99u) d10 = 99u;
    char label[12] = "REW -0.0s";
    label[5] = (char)('0' + (d10 / 10u));
    label[7] = (char)('0' + (d10 % 10u));
    uint32_t rem = 64u;
    g6_draw_text_vec(api, label, 0.5f, 0.961f, 0.0125f, 0xF2F2EEDCu, G6_TX_CENTER | G6_TX_SHADOW, &rem);
}

/* All interruptions share velocity restoration, rumble stop, partial ring trim and cooldown. */
static void finish_rewind(rw_state_t *r, const gta6_api_t *api, int restore_vel) {
    if (r->rewinding) g6_set_pad_rumble(api, 0.0f, 0.0f);
    if (r->rewinding && restore_vel && r->count > 1u) {
        uint32_t idx = playback_index(r);
        uint32_t vidx = (idx == 0u) ? 1u : idx;
        if (r->subject.lo) {
            const rw_sample_t *cur = rw_at(r, vidx);
            const rw_sample_t *next = rw_at(r, vidx - 1u);
            float dt = (float)(next->time_ms - cur->time_ms) * 0.001f;
            if (dt > 0.01f && dt < 0.5f) {
                g6_set_entity_velocity(api, r->subject,
                    g6_clampf((next->x - cur->x) / dt, -45.0f, 45.0f),
                    g6_clampf((next->y - cur->y) / dt, -45.0f, 45.0f),
                    g6_clampf((next->z - cur->z) / dt, -10.0f, 15.0f));
            }
        }
        r->count = (idx < r->count) ? (r->count - idx) : 0u;
        r->head = (r->head + RW_CAP - idx) % RW_CAP;
        r->rewinding = 0u;
        r->play_cursor = 0.0f;
        r->observed_valid = 0u;
    } else {
        rw_clear(r);
    }
    r->cooldown_until_ms = r->last_tick_ms + 300u;
}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    rw_state_t *r = (rw_state_t *)ctx;
    uint32_t dt_ms = r->tick_valid ? fr->game_time_ms - r->last_tick_ms : 0u;
    r->last_tick_ms = fr->game_time_ms;
    r->tick_valid = 1u;
    if (fr->paused || fr->local_ped == 0ULL || fr->ped_dead) {
        finish_rewind(r, api, !fr->ped_dead && fr->local_ped != 0ULL);
        return;
    }
    gta6_handle_t ped = g6_player_ped_id(api);
    if (ped.lo == 0ULL) { finish_rewind(r, api, 0); return; }
    gta6_handle_t veh = g6_get_vehicle_ped_is_in(api, ped, 0);
    gta6_handle_t subj = veh.lo ? veh : ped;
    if (subj.lo != r->subject.lo || subj.hi != r->subject.hi) {
        finish_rewind(r, api, 1);
        r->subject = subj;
    }
    uint32_t want = __atomic_load_n(&r->want_rewind, __ATOMIC_ACQUIRE);
    if (want && (r->rewinding || (r->count >= RW_MIN_SAMPLES && g6_expired(fr, r->cooldown_until_ms)))) {
        if (!r->rewinding) {
            r->rewinding = 1u;
            r->play_cursor = 0.0f;
            dt_ms = 0u;
            api->play_sound_fe(G6_SND_WHOOSH, "PLAYER_SWITCH_CUSTOM_SOUNDSET");
        }
        r->play_cursor += 2.0f * (float)dt_ms;
        float max_ms = (float)(rw_at(r, 0u)->time_ms - rw_at(r, r->count - 1u)->time_ms);
        if (r->play_cursor > max_ms) r->play_cursor = max_ms;
        uint32_t idx0 = playback_index(r);
        uint32_t idx1 = idx0 + 1u < r->count ? idx0 + 1u : idx0;
        const rw_sample_t *s0 = rw_at(r, idx0), *s1 = rw_at(r, idx1);
        float age0 = (float)(rw_at(r, 0u)->time_ms - s0->time_ms);
        uint32_t span = s0->time_ms - s1->time_ms;
        float frac = span ? (r->play_cursor - age0) / (float)span : 0.0f;
        g6_set_entity_coords(api, subj, g6_lerpf(s0->x, s1->x, frac),
            g6_lerpf(s0->y, s1->y, frac), g6_lerpf(s0->z, s1->z, frac));
        g6_set_entity_heading(api, subj, lerp_angle(s0->hdg, s1->hdg, frac));
        g6_set_entity_velocity(api, subj, 0.0f, 0.0f, 0.0f);
        g6_set_pad_rumble(api, 0.35f, 0.15f);
        draw_vhs_overlay(r, api, fr, r->play_cursor, max_ms);
        return;
    }
    if (r->rewinding) { finish_rewind(r, api, 1); return; }

    g6_vec4_t pos = g6_get_entity_coords(api, subj, 1);
    rw_sample_t now = {pos.x, pos.y, pos.z, g6_get_entity_heading(api, subj), fr->game_time_ms, 0u};
    if (r->observed_valid && (dt_ms > RW_CAP * RW_SAMPLE_MS ||
        g6_dist2_3d(now.x, now.y, now.z, r->observed.x, r->observed.y, r->observed.z) > RW_JUMP_RESET_D2))
        rw_clear(r);
    if (!r->observed_valid) {
        r->observed = now;
        r->observed_valid = 1u;
        r->next_sample_ms = fr->game_time_ms;
    }
    /* Keep the 50ms grid at 30/60Hz, interpolating across the previous observation. */
    while (g6_expired(fr, r->next_sample_ms)) {
        uint32_t span = now.time_ms - r->observed.time_ms;
        float frac = span ? (float)(r->next_sample_ms - r->observed.time_ms) / (float)span : 1.0f;
        rw_sample_t *dst = &r->ring[r->head];
        dst->x = g6_lerpf(r->observed.x, now.x, frac);
        dst->y = g6_lerpf(r->observed.y, now.y, frac);
        dst->z = g6_lerpf(r->observed.z, now.z, frac);
        dst->hdg = lerp_angle(r->observed.hdg, now.hdg, frac);
        dst->time_ms = r->next_sample_ms;
        dst->pad = 0u;
        r->head = (r->head + 1u) % RW_CAP;
        if (r->count < RW_CAP) ++r->count;
        r->next_sample_ms += RW_SAMPLE_MS;
    }
    r->observed = now;
}

static void on_unload(const gta6_api_t *api, void *ctx) {
    if (ctx) finish_rewind((rw_state_t *)ctx, api, 1);
}

G6MOD_DEFINE(
    .name        = "rewind_vice",
    .version     = "2.2.0",
    .author      = "ClumsyPandali",
    .description = "Forza-style 8-second position & heading rewind on foot or in vehicles. Hold R3+D-Pad Left to scrub.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);

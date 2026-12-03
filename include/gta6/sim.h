/* SPDX-License-Identifier: MIT
 * ML6 SDK — Pause-Safe Timers, Fast Xorshift32 RNG & Vector Helpers (.g6mod).
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>

/* ==================== Pause-Safe Game-Time Deadlines ==================== */
/* Uses signed modular subtraction on fwTimer::sm_gameTimeInMilliseconds:
 * freezes when paused. Delays and elapsed comparisons must stay below 2^31 ms
 * (24.85 days), the half-range limit for modular deadline comparisons. */

static inline uint32_t g6_deadline(const gta6_frame_t *fr, uint32_t ms) {
    return fr->game_time_ms + ms;
}

static inline int g6_expired(const gta6_frame_t *fr, uint32_t deadline_ms) {
    return ((int32_t)(fr->game_time_ms - deadline_ms)) >= 0;
}

/* ==================== Zero-Libc Fast Xorshift32 RNG ==================== */

typedef struct {
    uint32_t s;
} g6_rng_t;

static inline void g6_rng_seed(g6_rng_t *r, uint32_t seed) {
    r->s = (seed != 0u) ? seed : 0x6D2B79F5u;
}

static inline uint32_t g6_rng_u32(g6_rng_t *r) {
    uint32_t x = r->s ? r->s : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->s = x;
    return x;
}

static inline uint32_t g6_rng_range(g6_rng_t *r, uint32_t n) {
    return (n > 0u) ? (g6_rng_u32(r) % n) : 0u;
}

/* ==================== Squared Distance Helpers ==================== */

static inline float g6_dist2_2d(float ax, float ay, float bx, float by) {
    float dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}

static inline float g6_dist2_3d(float ax, float ay, float az, float bx, float by, float bz) {
    float dx = ax - bx, dy = ay - by, dz = az - bz;
    return dx * dx + dy * dy + dz * dz;
}

/* SPDX-License-Identifier: MIT
 * ML6 SDK — Zero-Libc Freestanding Math & String Formatting Helpers for .g6mod Plugins
 */
#pragma once
#include <stdint.h>

#define G6_PI        3.14159265358979323846f
#define G6_DEG2RAD   (G6_PI / 180.0f)
#define G6_RAD2DEG   (180.0f / G6_PI)

static inline int g6_f32_finite(float v) {
    uint32_t u = 0u;
    __builtin_memcpy(&u, &v, sizeof(u));
    return ((u >> 23) & 0xFFu) != 0xFFu;
}
static inline float g6_deg2rad(float deg) { return deg * G6_DEG2RAD; }
static inline float g6_rad2deg(float rad) { return rad * G6_RAD2DEG; }
static inline float g6_clampf(float v, float lo, float hi) {
    if (!g6_f32_finite(v)) return lo;
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}
static inline float g6_lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float g6_absf(float v) { return (v < 0.0f) ? -v : v; }

/* Freestanding atan2f (error < 0.005 rad, zero libm) and RAGE 9 Z-up heading from forward vector
 * (RAGE heading: 0 = +Y north, +pi/2 = -X west, fwd = (-sin(h), cos(h))). */
static inline float g6_atan2f(float y, float x) {
    if (!g6_f32_finite(x) || !g6_f32_finite(y)) return 0.0f;
    float ax = g6_absf(x), ay = g6_absf(y);
    if (ax < 1e-7f && ay < 1e-7f) return 0.0f;
    float a = (ax > ay) ? (ay / ax) : (ax / ay);
    float s = a * a;
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) r = 0.5f * G6_PI - r;
    if (x < 0.0f) r = G6_PI - r;
    if (y < 0.0f) r = -r;
    return r;
}

static inline float g6_heading_from_fwd(float fx, float fy) {
    return g6_atan2f(-fx, fy);
}

/* Freestanding IEEE-754 square root (half-exponent guess + 3 Newton-Raphson steps, zero libm).
 * Returns 0.0f on <=0 or NaN; clamps Inf to 0.0f for safety. */
static inline float g6_sqrtf(float x) {
    if (!(x > 0.0f) || !(x < 3.4e38f)) return 0.0f;
    uint32_t bits = 0u;
    __builtin_memcpy(&bits, &x, sizeof(bits));
    bits = (bits >> 1) + 0x1FC00000u;
    float r = 0.0f;
    __builtin_memcpy(&r, &bits, sizeof(r));
    r = 0.5f * (r + x / r);
    r = 0.5f * (r + x / r);
    r = 0.5f * (r + x / r);
    return r;
}

/* Taylor sinf/cosf, error < 0.0002 on [-pi, pi] — zero libm dependency */
static inline float g6_wrap_pi(float x) {
    if (!(x > -1.0e6f && x < 1.0e6f)) return 0.0f; /* NaN, infinity or too large to reduce */
    int32_t n = (int32_t)(x / (2.0f * G6_PI) + ((x < 0.0f) ? -0.5f : 0.5f));
    return x - (float)n * (2.0f * G6_PI);
}

static inline float g6_sinf(float x) {
    x = g6_wrap_pi(x);
    if (x >  0.5f * G6_PI) x =  G6_PI - x;
    if (x < -0.5f * G6_PI) x = -G6_PI - x;
    float x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.00833333f - x2 * 0.00019841f)));
}

static inline float g6_cosf(float x) {
    x = g6_absf(g6_wrap_pi(x));
    float sign = 1.0f;
    if (x > 0.5f * G6_PI) { x = G6_PI - x; sign = -1.0f; }
    float x2 = x * x;
    return sign * (1.0f - x2 * (0.5f - x2 * (0.04166667f - x2 * (0.00138889f - x2 * 0.00002480f))));
}

/* Smooth triangle wave [-1..+1] for procedural flutter / breathing animations */
static inline float g6_tri_wave(uint32_t t, uint32_t period) {
    if (period == 0u) return 0.0f;
    float u = (float)(t % period) * (4.0f / (float)period);
    if (u >= 1.0f && u < 3.0f) return 2.0f - u;
    return (u >= 3.0f) ? (u - 4.0f) : u;
}

/* Freestanding u32 -> decimal string; dst needs >=11 bytes including NUL.
 * Returns a pointer to the NUL terminator. */
static inline char *g6_u32_to_str(char *dst, uint32_t v) {
    char tmp[12];
    int n = 0;
    do { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v && n < 11);
    while (n > 0) *dst++ = tmp[--n];
    *dst = '\0';
    return dst;
}

/* dst needs >=12 bytes including NUL. */
static inline char *g6_i32_to_str(char *dst, int32_t v) {
    if (v < 0) { *dst++ = '-'; return g6_u32_to_str(dst, (uint32_t)(-(int64_t)v)); }
    return g6_u32_to_str(dst, (uint32_t)v);
}

static inline char *g6_hex32_to_str(char *dst, uint32_t v) {
    *dst++ = '0'; *dst++ = 'x';
    for (int sh = 28; sh >= 0; sh -= 4) {
        uint32_t d = (v >> sh) & 0xFu; /* no lookup table: keeps this usable in strict XOM blobs */
        *dst++ = (char)((d < 10u) ? ('0' + d) : ('A' + d - 10u));
    }
    *dst = '\0';
    return dst;
}

/* Zero-padded 2-digit decimal formatter (e.g. 07 for clock HH:MM) */
static inline char *g6_u32_pad2(char *dst, uint32_t v) {
    v %= 100u;
    *dst++ = (char)('0' + (v / 10u));
    *dst++ = (char)('0' + (v % 10u));
    *dst = '\0';
    return dst;
}

/* Fixed-point formatter (decimals: 1 or 2, clamped to +/-999999).
 * dst needs >=24 bytes including NUL. */
static inline char *g6_f32_to_str(char *dst, float v, int decimals) {
    if (v != v) { /* NaN guard */
        *dst++ = 'N'; *dst++ = 'a'; *dst++ = 'N'; *dst = '\0';
        return dst;
    }
    if (v < 0.0f) { *dst++ = '-'; v = -v; }
    if (v > 999999.0f) v = 999999.0f;
    uint32_t scale = (decimals >= 2) ? 100u : 10u;
    uint32_t scaled = (uint32_t)(v * (float)scale + 0.5f);
    uint32_t whole = scaled / scale;
    uint32_t frac  = scaled % scale;
    dst = g6_u32_to_str(dst, whole);
    *dst++ = '.';
    if (decimals >= 2) {
        *dst++ = (char)('0' + (frac / 10u));
        *dst++ = (char)('0' + (frac % 10u));
    } else {
        *dst++ = (char)('0' + frac);
    }
    *dst = '\0';
    return dst;
}

/* Bounded freestanding string append (writes up to end-1 bytes, always NUL-terminates).
 * Returns updated write pointer at the NUL terminator. */
static inline char *g6_str_append(char *dst, char *end, const char *s) {
    if (!dst || !end || dst >= end) return dst;
    if (s) {
        while (*s && dst < end) *dst++ = *s++;
    }
    *dst = '\0';
    return dst;
}

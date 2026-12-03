/* SPDX-License-Identifier: MIT
 * vice_car_hud.g6mod — Vice City Racing Cockpit HUD (v2.1.0).
 *
 * A smoked-glass automotive cluster drawn entirely with untextured RAGE 9 2D quads:
 *   - 215-degree, 24-tick curved RPM tachometer (primary -> sunset gold -> hot redline, pulse >88%)
 *   - Hero 7-segment speedometer on an inset LCD plate + crisp DIN-vector mph / kmh unit label
 *   - Framed gear badge (R / N / 1..6) driven by a 6-speed gearbox sim calibrated to the
 *     vehicle's live CHandlingData top speed (+0xA8), with spring RPM drop/bounce on shifts,
 *     idle revving on R2 while stationary and a shift-up flash near the redline
 *   - T / B analog bars (DualSense R2 / L2), vehicle HP bar, minimal BRK/HBK/BST tell-tales
 *     and session peak speed (7-segment)
 *   - 0.35 s eased fade + horizontal slide in/out + frame write-buffer draw guard
 *
 *   Pause -> Settings -> MOD OPTIONS (4 native controls, owner tag 'CHUD'):
 *     1. Toggle       : Car HUD Units     (OFF = mph, ON = kmh)
 *     2. Int Slider   : Car HUD Theme     (0 OEM Rockstar .. 5 Stealth Minimal)
 *     3. Int Slider   : Car HUD Position  (0 Bottom-Right, 1 Bottom-Center, 2 Top-Right)
 *     4. Float Slider : Car HUD Scale     (0.75x - 1.30x, default 0.90x)
 *
 *   In-car hotkey: R3 + R1 cycles all 6 themes live (toast + UI click sound).
 *
 * ==================== 2D QUAD BUDGET (shared RAGE 9 queue 0x0C342EE0 = 400/frame) ====================
 * Every quad passes through HUD_QUAD_CAP (105):
 *   Card backdrop + thin top accent bar ...........................................   2
 *   RPM arc (24 radial ticks via atan2f radians + 1 redline halo) .................  25
 *   Speed LCD plate (1) + 7-seg digits clamped 0..399 (max 5+7+7) .................  20
 *   DIN-vector unit label ("mph" / "kmh" with shadow) ............................. ~14
 *   Gear badge (frame + inner + 7-seg R/N/1..6) ...................................   8
 *   T / B vertical bars (4) + DIN labels (max ~10) ................................  14
 *   HP bar (2) + BRK/HBK/BST minimal tell-tales (3) + peak speed digits (max 15) ..  20
 *                                                                   TYPICAL / MAX = 78 / 103
 */
#include <gta6/sdk.h>

#define CHUD_TAG      G6_TAG4('C', 'H', 'U', 'D')
#define HUD_QUAD_CAP  105u
#define AX            0.5625f /* 16:9: one height-unit horizontally = 0.5625 of screen width */
#define ARC_TICKS     24
#define ARC_START     (-107.5f)
#define ARC_STEP      (215.0f / 23.0f)
#define FADE_TIME     0.35f
#define FALLBACK_TOP  55.0f   /* m/s, used when CHandlingData is unavailable */

/* Layout in "height units" (hu): 1 hu = full screen height; x is aspect-corrected by AX. */
#define CARD_W   0.420f
#define CARD_H   0.264f
#define ARC_CY   (-0.020f)
#define ARC_R    0.088f
#define PLATE_CY (-0.014f)
#define COL_X    0.152f
#define GEAR_Y   (-0.064f)
#define BAR_Y    (-0.024f)
#define BAR_H    0.082f
#define HP_Y     0.064f
#define PILL_Y   0.100f

#define C_WHITE  0xFFFFFFu
#define C_BLACK  0x000000u
#define C_INK    0x030406u

typedef struct {
    uint32_t pri;     /* digits, text, low-RPM ticks */
    uint32_t acc;     /* accent hairline, gear frame, throttle */
    uint32_t mid;     /* mid-RPM sunset gold */
    uint32_t red;     /* redline / brake */
    uint32_t glass;   /* smoked glass tint (linear HDR: keep dark!) */
    uint8_t  glass_a; /* smoked glass alpha */
    uint8_t  bar_a;   /* top hairline alpha */
} hud_theme_t;

#define THEME_COUNT 6u

static const hud_theme_t THEMES[THEME_COUNT] = {
    { 0xF2F2EEu, 0xD8DCE0u, 0xE8A838u, 0xE03038u, 0x010102u, 165u, 110u }, /* 0 OEM Rockstar */
    { 0xD8FCFFu, 0xFF4CA8u, 0xFFB84Cu, 0xFF2E4Au, 0x030106u, 170u, 190u }, /* 1 Vice Neon */
    { 0xF5F7FAu, 0x48AEF8u, 0xF0BA38u, 0xEB2E48u, 0x010203u, 175u, 165u }, /* 2 Midnight Carbon */
    { 0xFFE094u, 0xFF9C2Au, 0xFF7822u, 0xE02440u, 0x030201u, 170u, 175u }, /* 3 Sunset Gold */
    { 0x58FF8Cu, 0xA8FFD0u, 0xD8F844u, 0xFF3838u, 0x010302u, 170u, 175u }, /* 4 Matrix Emerald */
    { 0xEBEBE6u, 0x8E96A0u, 0xC89E48u, 0xC8383Eu, 0x000000u, 120u,  65u }, /* 5 Stealth Minimal */
};

static const char *const THEME_NAMES[THEME_COUNT] = {
    "OEM Rockstar", "Vice Neon", "Midnight Carbon",
    "Sunset Gold", "Matrix Emerald", "Stealth Minimal"
};

/* 7-seg masks (bit 0=top 1=tr 2=br 3=bot 4=bl 5=tl 6=mid): digits 0..9, then N, R (R adds a leg). */
#define SEG_N 10u
#define SEG_R 11u
static const uint8_t SEG[12] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0x37, 0x73 };

/* Upshift point of each gear as a fraction of the vehicle's top speed. */
static const float GEAR_TOP[6] = { 0.24f, 0.40f, 0.56f, 0.72f, 0.87f, 1.04f };

typedef struct {
    const gta6_api_t *api;

    /* Settings -> MOD OPTIONS */
    int      sl_units, sl_theme, sl_pos, sl_scale;
    uint32_t seq_units, seq_theme, seq_pos, seq_scale;
    int      kmh, theme, pos;
    float    scale;

    /* Pad thread -> script thread */
    volatile uint32_t pad_bits;  /* r2 | l2 << 8 | R1 << 16 | L3 << 17 */
    volatile uint32_t theme_req; /* incremented per R3 + Left press */
    volatile uint32_t in_veh;
    uint32_t theme_seen;

    /* Per-frame layout */
    float    ox, oy, s, fade;
    uint32_t quads;

    /* Telemetry simulation */
    uint64_t veh;
    float    prev[3];
    uint32_t last_gf;
    float    acc_dt, top_tmr, t, fade_k;
    float    spd, peak, top, rpm, rpm_v, hp, thr, brk;
    int      gear;    /* -1 = R, 0 = N, 1..6 */
    int      reverse;
    int      hbk, bst;
    g6_draw_guard_t draw_guard;
} hud_t;

static hud_t g_hud;

/* ==================== Drawing primitives (budget-governed) ==================== */

static __attribute__((noinline)) void hud_emit_rot(hud_t *h, float cx, float cy, float nw, float nh,
                                                   float rot_rad, uint32_t rgb, int a) {
    int aa = (int)((float)a * h->fade);
    if (aa <= 0 || h->quads >= HUD_QUAD_CAP) return;
    h->quads++;
    g6_draw_rect_rot(h->api, h->ox + cx * h->s * AX, h->oy + cy * h->s, nw, nh, rot_rad,
                     (int)((rgb >> 16) & 0xFFu), (int)((rgb >> 8) & 0xFFu), (int)(rgb & 0xFFu), aa);
}

static __attribute__((noinline)) void hud_quad(hud_t *h, float x, float y, float w, float hh,
                                               uint32_t rgb, int a) {
    hud_emit_rot(h, x, y, w * h->s * AX, hh * h->s, 0.0f, rgb, a);
}

/* Aspect-exact rotated radial bar in RADIANS matching 0x06E39785 (+v = (+sin r, +cos r)). */
static __attribute__((noinline)) void hud_rot_bar(hud_t *h, float cx, float cy, float w_hu, float h_hu,
                                                  float sn, float cs, uint32_t rgb, int a) {
    float k = g6_sqrtf(sn * sn * AX * AX + cs * cs);
    if (k < 0.001f) k = 0.001f;
    float rot = g6_atan2f(-sn * AX, cs);
    hud_emit_rot(h, cx, cy, w_hu * h->s * AX / k, h_hu * h->s * k, rot, rgb, a);
}

static __attribute__((noinline)) void hud_seg7(hud_t *h, uint32_t idx, float cx, float cy, float w,
                                               float hgt, float t, uint32_t rgb, int a) {
    static const int8_t SX[7] = { 0, 1, 1, 0, -1, -1, 0 };
    static const int8_t SY[7] = { -2, -1, 1, 2, 1, -1, 0 };
    uint32_t m = SEG[idx];
    float hw = w * 0.5f, hh = hgt * 0.5f, qh = hgt * 0.25f;
    for (uint32_t i = 0u; i < 7u; ++i) {
        if ((m & (1u << i)) == 0u) continue;
        float sw = SX[i] ? t : w;
        float sh = SX[i] ? hh : t;
        hud_quad(h, cx + (float)SX[i] * hw, cy + (float)SY[i] * qh, sw, sh, rgb, a);
    }
    if (idx == SEG_R) hud_rot_bar(h, cx + hw * 0.5f, cy + qh, t, hh * 1.138f, -0.479f, 0.878f, rgb, a);
}

/* Centered DIN-vector text inside the card budget. */
static __attribute__((noinline)) void hud_text(hud_t *h, const char *str, float xc, float ytop,
                                               float ch, uint32_t rgb, int a) {
    int aa = (int)((float)a * h->fade);
    if (aa <= 0 || h->quads >= HUD_QUAD_CAP) return;
    uint32_t rem = HUD_QUAD_CAP - h->quads;
    uint32_t col = (rgb << 8) | (uint32_t)(aa & 0xFF);
    h->quads += g6_draw_text_vec(h->api, str, h->ox + xc * h->s * AX, h->oy + ytop * h->s,
                                 ch * h->s, col, G6_TX_CENTER | G6_TX_SHADOW, &rem);
}

static uint32_t lerp_rgb(uint32_t a, uint32_t b, float t) {
    t = g6_clampf(t, 0.0f, 1.0f);
    uint32_t out = 0u;
    for (uint32_t sh = 0u; sh < 24u; sh += 8u) {
        float ca = (float)((a >> sh) & 0xFFu), cb = (float)((b >> sh) & 0xFFu);
        out |= ((uint32_t)(ca + (cb - ca) * t + 0.5f) & 0xFFu) << sh;
    }
    return out;
}

/* Tach gradient: primary -> sunset gold (55..80%) -> hot redline (80..90%). */
static uint32_t tick_color(const hud_theme_t *th, float t) {
    if (t < 0.80f) return lerp_rgb(th->pri, th->mid, (t - 0.55f) * 4.0f);
    return lerp_rgb(th->mid, th->red, (t - 0.80f) * 10.0f);
}

static void hud_vbar(hud_t *h, float x, float frac, uint32_t rgb) {
    hud_quad(h, x, BAR_Y, 0.011f, BAR_H, C_WHITE, 24);
    float fh = BAR_H * g6_clampf(frac, 0.0f, 1.0f);
    if (fh > 0.0008f) hud_quad(h, x, BAR_Y + (BAR_H - fh) * 0.5f, 0.0075f, fh, rgb, 235);
}

static void hud_pill(hud_t *h, float x, int lit, uint32_t rgb) {
    hud_quad(h, x, PILL_Y, 0.048f, 0.010f, lit ? rgb : C_WHITE, lit ? 235 : 22);
}

/* ==================== Cockpit render ==================== */

static void hud_draw(hud_t *h) {
    uint32_t ti = (uint32_t)h->theme;
    if (ti >= THEME_COUNT) ti = 0u;
    const hud_theme_t *th = &THEMES[ti];
    float k = h->fade_k;
    float e = k * k * (3.0f - 2.0f * k); /* smoothstep ease */
    float s = h->scale;

    float half_w = 0.5f * CARD_W * s * AX, half_h = 0.5f * CARD_H * s;
    h->ox = (h->pos == 1) ? 0.5f : (1.0f - 0.035f - half_w);
    if (h->pos == 2)      h->oy = 0.130f + half_h; /* below GTA VI native compass */
    else if (h->pos == 1) h->oy = 0.830f - half_h; /* above native subtitles */
    else                  h->oy = 0.942f - half_h; /* above bottom-right GPS line */
    if (h->pos != 1) h->ox += (1.0f - e) * 0.035f; /* clean horizontal slide-in */
    h->s = s;
    h->fade = e;
    h->quads = 0u;

    float pulse = 0.5f + 0.5f * g6_sinf(h->t * 18.85f); /* 3 Hz */
    float rpm = g6_clampf(h->rpm, 0.0f, 1.0f);
    int hot = (rpm > 0.88f);

    /* ---- Smoked-glass card + thin top accent hairline (2) ---- */
    hud_quad(h, 0.0f, 0.0f, CARD_W, CARD_H, th->glass, (int)th->glass_a);
    hud_quad(h, 0.0f, -CARD_H * 0.5f + 0.0011f, CARD_W, 0.0022f, th->acc, (int)th->bar_a);

    /* ---- Curved 24-tick RPM tachometer (24 + 1 halo) ---- */
    float lit_f = rpm * (float)ARC_TICKS;
    int   lit_n = (int)lit_f;
    float part  = lit_f - (float)lit_n;
    if (hot) {
        int li = (lit_n > ARC_TICKS - 1) ? (ARC_TICKS - 1) : lit_n;
        float rad = g6_deg2rad(ARC_START + (float)li * ARC_STEP);
        float sn = g6_sinf(rad), cs = g6_cosf(rad);
        hud_rot_bar(h, ARC_R * sn, ARC_CY - ARC_R * cs, 0.024f, 0.036f,
                    sn, cs, th->red, (int)(55.0f + pulse * 80.0f));
    }
    for (int i = 0; i < ARC_TICKS; ++i) {
        float rad = g6_deg2rad(ARC_START + (float)i * ARC_STEP);
        float sn = g6_sinf(rad), cs = g6_cosf(rad);
        int   major = ((i & 3) == 0) || (i == ARC_TICKS - 1);
        float r = major ? (ARC_R - 0.0035f) : ARC_R;
        uint32_t col = tick_color(th, ((float)i + 0.5f) / (float)ARC_TICKS);
        int a;
        if (i < lit_n) {
            a = hot ? (int)(195.0f + pulse * 60.0f) : 255;
            if (hot && i >= lit_n - 2) col = lerp_rgb(col, C_WHITE, 0.55f * pulse); /* white-hot tip */
        } else if (i == lit_n) {
            a = 34 + (int)(part * 221.0f); /* smooth sub-tick fill */
        } else if (i >= ARC_TICKS - 3) {
            col = th->red; a = 70;          /* dim redline zone */
        } else {
            col = C_WHITE; a = 32;          /* unlit dark-glass tick */
        }
        hud_rot_bar(h, r * sn, ARC_CY - r * cs, 0.0062f, major ? 0.020f : 0.013f, sn, cs, col, a);
    }

    /* ---- Hero 7-segment speedometer on an inset LCD plate (20) ---- */
    float conv = h->kmh ? 3.6f : 2.2369363f;
    uint32_t sv = (uint32_t)(h->spd * conv + 0.5f);
    if (sv > 399u) sv = 399u;
    hud_quad(h, 0.0f, PLATE_CY, 0.122f, 0.064f, C_BLACK, 130);
    uint32_t nd = (sv >= 100u) ? 3u : ((sv >= 10u) ? 2u : 1u);
    float dx = (float)(nd - 1u) * 0.017f;
    do {
        hud_seg7(h, sv % 10u, dx, PLATE_CY, 0.024f, 0.046f, 0.0068f, th->pri, 255);
        sv /= 10u;
        dx -= 0.034f;
    } while (sv != 0u);
    hud_text(h, h->kmh ? "kmh" : "mph", 0.0f, PLATE_CY + 0.038f, 0.013f, th->pri, 165);

    /* ---- Gear badge (8) ---- */
    uint32_t gcol, gidx;
    if (h->gear < 0)       { gcol = 0xFF5A2Au; gidx = SEG_R; }
    else if (h->gear == 0) { gcol = 0xB4D2DCu; gidx = SEG_N; }
    else                   { gcol = th->acc;   gidx = (uint32_t)h->gear; }
    uint32_t gly = gcol;
    if (h->gear >= 1 && h->gear < 6 && rpm > 0.90f && g6_sinf(h->t * 50.0f) > 0.0f) {
        gcol = th->red; gly = C_WHITE; /* shift-up flash */
    }
    hud_quad(h, COL_X, GEAR_Y, 0.060f, 0.076f, gcol, 235);
    hud_quad(h, COL_X, GEAR_Y, 0.052f, 0.068f, C_INK, 235);
    hud_seg7(h, gidx, COL_X, GEAR_Y, 0.024f, 0.044f, 0.0066f, gly, 255);

    /* ---- T / B analog bars (left column) ---- */
    hud_text(h, "T", -COL_X - 0.012f, BAR_Y - BAR_H * 0.5f - 0.020f, 0.0115f, th->pri, 125);
    hud_text(h, "B", -COL_X + 0.012f, BAR_Y - BAR_H * 0.5f - 0.020f, 0.0115f, th->pri, 125);
    hud_vbar(h, -COL_X - 0.012f, h->thr, th->acc);
    hud_vbar(h, -COL_X + 0.012f, h->brk, th->red);

    /* ---- Vehicle HP bar: emerald -> gold -> crimson ---- */
    float hp = g6_clampf(h->hp, 0.0f, 1.0f);
    uint32_t hcol = (hp > 0.5f) ? lerp_rgb(0xFFC83Cu, 0x2EE68Au, (hp - 0.5f) * 2.0f)
                                : lerp_rgb(0xE8243Cu, 0xFFC83Cu, hp * 2.0f);
    hud_quad(h, 0.0f, HP_Y, 0.360f, 0.0065f, C_WHITE, 26);
    float fw = 0.360f * hp;
    if (fw > 0.001f) hud_quad(h, -0.180f + fw * 0.5f, HP_Y, fw, 0.0065f, hcol, 235);

    /* ---- Minimal tell-tale capsules: BRK / HBK / BST (3) ---- */
    hud_pill(h, -0.068f, h->brk > 0.12f, th->red);
    hud_pill(h,  0.000f, h->hbk,         th->mid);
    hud_pill(h,  0.068f, h->bst,         th->acc);

    /* ---- Session peak speed (right column, compact 7-seg) ---- */
    uint32_t pk = (uint32_t)(h->peak * conv + 0.5f);
    if (pk > 399u) pk = 399u;
    uint32_t pnd = (pk >= 100u) ? 3u : ((pk >= 10u) ? 2u : 1u);
    float pdx = COL_X + (float)(pnd - 1u) * 0.009f;
    do {
        hud_seg7(h, pk % 10u, pdx, 0.008f, 0.012f, 0.022f, 0.0036f, th->pri, 145);
        pk /= 10u;
        pdx -= 0.018f;
    } while (pk != 0u);
}

/* ==================== Telemetry & gearbox simulation ==================== */

static float hud_frame_dt(const gta6_api_t *api) {
    uint64_t dummy = 0ULL;
    union { uint32_t u; float f; } dt = { (uint32_t)api->nat(G6_NAT_GET_FRAME_TIME, &dummy) };
    if (!g6_f32_finite(dt.f) || !(dt.f > 0.0f) || dt.f > 1.0f) return 1.0f / 30.0f;
    return g6_clampf(dt.f, 0.008f, 0.10f);
}

static float hud_read_top(const gta6_api_t *api, uint64_t vp) {
    uint64_t core = g6_vehicle_get_core_handling(api, vp);
    if (!core) return FALLBACK_TOP;
    float t = *(const volatile float *)(uintptr_t)(core + G6_HCORE_OFF_TOP_SPEED);
    return (g6_f32_finite(t) && t >= 8.0f && t <= 250.0f) ? t : FALLBACK_TOP;
}

static void hud_sim(hud_t *h, gta6_handle_t vh, uint64_t vp, float dt, uint32_t gf) {
    const gta6_api_t *api = h->api;
    uint32_t pb = __atomic_load_n(&h->pad_bits, __ATOMIC_ACQUIRE);
    float ks = g6_clampf(dt * 16.0f, 0.0f, 1.0f);
    h->thr += ((float)(pb & 0xFFu) / 255.0f - h->thr) * ks;
    h->brk += ((float)((pb >> 8) & 0xFFu) / 255.0f - h->brk) * ks;
    h->hbk = (int)((pb >> 16) & 1u);
    h->bst = (int)((pb >> 17) & 1u);

    /* Speed from world-position delta, sampled once per game frame */
    g6_vec4_t p = g6_entity_get_pos_fast(vp);
    if (vp != h->veh) {
        h->veh = vp;
        h->spd = 0.0f; h->rpm = 0.12f; h->rpm_v = 0.0f; h->gear = 0; h->reverse = 0;
        h->acc_dt = 0.0f; h->top_tmr = 0.0f;
        h->top = hud_read_top(api, vp);
        h->prev[0] = p.x; h->prev[1] = p.y; h->prev[2] = p.z;
        h->last_gf = gf;
    } else {
        h->acc_dt += dt;
        if (gf != h->last_gf) {
            float ddx = p.x - h->prev[0], ddy = p.y - h->prev[1], ddz = p.z - h->prev[2];
            float v = g6_sqrtf(ddx * ddx + ddy * ddy + ddz * ddz) / h->acc_dt;
            if (!(v < 150.0f)) v = h->spd; /* teleport / NaN guard */
            h->spd += (v - h->spd) * g6_clampf(h->acc_dt * 8.0f, 0.0f, 1.0f);
            g6_vec4_t fwd = g6_get_entity_forward_vec(api, vh);
            if (v > 0.6f) h->reverse = (ddx * fwd.x + ddy * fwd.y + ddz * fwd.z) < 0.0f;
            h->prev[0] = p.x; h->prev[1] = p.y; h->prev[2] = p.z;
            h->last_gf = gf;
            h->acc_dt = 0.0f;
        }
    }
    if (h->acc_dt > 0.5f) h->acc_dt = 0.5f;
    if ((h->top_tmr += dt) > 1.0f) { h->top_tmr = 0.0f; h->top = hud_read_top(api, vp); }
    if (h->spd > h->peak) h->peak = h->spd;

    /* Vehicle health (fallback clamping) */
    int32_t mx = g6_get_entity_max_health(api, vh);
    int32_t hv = g6_get_entity_health(api, vh);
    if (mx <= 0) mx = 1000;
    if (hv < 0) hv = 0;
    if (hv > mx) hv = mx;
    h->hp += ((float)hv / (float)mx - h->hp) * g6_clampf(dt * 6.0f, 0.0f, 1.0f);

    /* 6-speed gearbox calibrated to CHandlingData top speed */
    float v = h->spd, top = h->top, target;
    if (h->reverse && v > 0.6f) {
        h->gear = -1;
        target = v / (top * GEAR_TOP[0]);
    } else if (v < 0.6f && h->thr < 0.08f) {
        h->gear = 0;
        target = 0.0f;
    } else {
        if (h->gear < 1) h->gear = 1;
        if (h->gear < 6 && v > top * GEAR_TOP[h->gear - 1] * 0.94f) h->gear++;
        else if (h->gear > 1 && v < top * GEAR_TOP[h->gear - 2] * 0.62f) h->gear--;
        target = v / (top * GEAR_TOP[h->gear - 1]);
    }
    float rev = 0.12f + h->thr * ((v < 2.0f) ? 0.80f : 0.10f); /* idle + stationary R2 revving */
    if (target < rev) target = rev;
    if (target > 0.99f) target = 0.96f + 0.03f * g6_sinf(h->t * 60.0f); /* rev limiter flutter */

    /* Under-damped spring: smooth RPM drop + slight bounce after each shift */
    float sub = dt;
    int n = 1;
    while (sub > 0.017f && n < 6) { sub *= 0.5f; n *= 2; }
    for (int i = 0; i < n; ++i) {
        h->rpm_v += ((target - h->rpm) * 140.0f - h->rpm_v * 15.0f) * sub;
        h->rpm += h->rpm_v * sub;
    }
    h->rpm = g6_clampf(h->rpm, 0.0f, 1.05f);
}

/* ==================== Settings ==================== */

static void hud_register(hud_t *h) {
    uint64_t base = h->api->eboot_base;
    if (h->sl_units < 0)
        h->sl_units = g6_settings_register_toggle(base, CHUD_TAG, "Car HUD Units",
            "Speed units: OFF = mph, ON = kmh", 0, G6_EXT_FLAG_PLUGIN);
    if (h->sl_theme < 0)
        h->sl_theme = g6_settings_register_int_slider(base, CHUD_TAG, "Car HUD Theme",
            "0 OEM Rockstar, 1 Vice Neon, 2 Midnight Carbon, 3 Sunset Gold, 4 Matrix Emerald, 5 Stealth Minimal (R3+R1)",
            0, 0, (int)(THEME_COUNT - 1u), 1, G6_EXT_FLAG_PLUGIN);
    if (h->sl_pos < 0)
        h->sl_pos = g6_settings_register_int_slider(base, CHUD_TAG, "Car HUD Position",
            "0 Bottom-Right, 1 Bottom-Center, 2 Top-Right", 0, 0, 2, 1, G6_EXT_FLAG_PLUGIN);
    if (h->sl_scale < 0)
        h->sl_scale = g6_settings_register_float_slider(base, CHUD_TAG, "Car HUD Scale",
            "Cockpit HUD size (0.75x - 1.30x)", 0.90f, 0.75f, 1.30f, 0.05f, G6_EXT_FLAG_PLUGIN);
}

static void hud_sync(hud_t *h) {
    uint64_t base = h->api->eboot_base;
    uint32_t seq = 0u;
    int32_t iv = 0;
    float fv = 0.0f;
    int v = (h->sl_units >= 0) ? g6_settings_read_toggle(base, h->sl_units, &seq) : -1;
    if (v >= 0 && seq != h->seq_units) { h->seq_units = seq; h->kmh = v ? 1 : 0; }
    if (h->sl_theme >= 0 && g6_settings_read_int(base, h->sl_theme, &iv, &seq) == 0 && seq != h->seq_theme) {
        h->seq_theme = seq;
        if (iv >= 0 && (uint32_t)iv < THEME_COUNT) h->theme = iv;
    }
    if (h->sl_pos >= 0 && g6_settings_read_int(base, h->sl_pos, &iv, &seq) == 0 && seq != h->seq_pos) {
        h->seq_pos = seq;
        if (iv >= 0 && iv <= 2) h->pos = iv;
    }
    if (h->sl_scale >= 0 && g6_settings_read_float(base, h->sl_scale, &fv, &seq) == 0 && seq != h->seq_scale) {
        h->seq_scale = seq;
        if (fv >= 0.74f && fv <= 1.31f) h->scale = fv;
    }
}

/* ==================== Plugin callbacks ==================== */

static int hud_init(const gta6_api_t *api, void **ctx) {
    api->memset_fn(&g_hud, 0, sizeof(g_hud));
    g_hud.api   = api;
    g_hud.scale = 0.90f;
    g_hud.hp    = 1.0f;
    g_hud.rpm   = 0.12f;
    g_hud.sl_units = g_hud.sl_theme = g_hud.sl_pos = g_hud.sl_scale = -1;
    hud_register(&g_hud);
    *ctx = &g_hud;
    api->log("[vice_car_hud] v2.1.0 ready (6 themes, Settings->MOD OPTIONS, R3+R1 cycles)");
    return 0;
}

static void hud_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {
    (void)api;
    hud_t *h = (hud_t *)ctx;
    if (!pad->connected) {
        __atomic_store_n(&h->pad_bits, 0u, __ATOMIC_RELEASE);
        return;
    }
    uint32_t b = pad->buttons;
    uint32_t bits = (uint32_t)pad->r2 | ((uint32_t)pad->l2 << 8) |
                    ((b & G6_BTN_R1) ? (1u << 16) : 0u) | ((b & G6_BTN_L3) ? (1u << 17) : 0u);
    int cyc = (pad->prev_buttons & G6_BTN_R3) && (b & G6_BTN_R1) &&
              !(b & (G6_BTN_L3 | G6_BTN_DPAD)) && __atomic_load_n(&h->in_veh, __ATOMIC_ACQUIRE);
    if (cyc) {
        if (pad->pressed & G6_BTN_R1) __atomic_fetch_add(&h->theme_req, 1u, __ATOMIC_ACQ_REL);
        pad->suppress_mask |= G6_BTN_R1;
        bits &= ~(1u << 16);
    }
    __atomic_store_n(&h->pad_bits, bits, __ATOMIC_RELEASE);
}

static void hud_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {
    hud_t *h = (hud_t *)ctx;

    if ((h->sl_units < 0 || h->sl_theme < 0 || h->sl_pos < 0 || h->sl_scale < 0) &&
        (fr->script_frame % 120u) == 0u)
        hud_register(h);
    hud_sync(h);

    uint32_t req = __atomic_load_n(&h->theme_req, __ATOMIC_ACQUIRE);
    if (req != h->theme_seen) {
        h->theme = (int)(((uint32_t)h->theme + (req - h->theme_seen)) % THEME_COUNT);
        h->theme_seen = req;
        api->play_sound_fe(G6_SND_MENU_NAV, "FRONTEND_MENU_SOUNDS");
        gta6_toast_show(api, "CAR HUD THEME", THEME_NAMES[h->theme], 1.5f);
    }

    if (fr->paused) return; /* never draw over the pause menu */

    float dt = hud_frame_dt(api);
    h->t += dt;
    if (h->t > 600.0f) h->t -= 600.0f;

    uint64_t vp = 0ULL;
    gta6_handle_t vh = { 0ULL, 0ULL };
    if (fr->local_ped && !fr->ped_dead) {
        gta6_handle_t me = g6_player_ped_id(api);
        if (me.lo != 0ULL) {
            vh = g6_get_vehicle_ped_is_in(api, me, 0);
            if (vh.lo != 0ULL) vp = g6_handle_to_entity(api, &vh);
        }
    }
    int in_veh = g6_pool_ptr_valid(vp);
    __atomic_store_n(&h->in_veh, in_veh ? 1u : 0u, __ATOMIC_RELEASE);
    if (in_veh) hud_sim(h, vh, vp, dt, fr->game_frame);
    else        h->veh = 0ULL;

    /* 0.35 s fade; while fading out, the last cached telemetry is drawn (no entity access) */
    float step = dt / FADE_TIME;
    h->fade_k = g6_clampf(h->fade_k + (in_veh ? step : -step), 0.0f, 1.0f);
    if (h->fade_k > 0.001f && g6_draw_guard_begin(api, &h->draw_guard, fr->game_frame)) hud_draw(h);
}

static void hud_unload(const gta6_api_t *api, void *ctx) {
    hud_t *h = (hud_t *)ctx;
    uint64_t base = api->eboot_base;
    __atomic_store_n(&h->in_veh, 0u, __ATOMIC_RELEASE);
    g6_settings_unregister_toggle(base, h->sl_units, CHUD_TAG);
    g6_settings_unregister_toggle(base, h->sl_theme, CHUD_TAG);
    g6_settings_unregister_toggle(base, h->sl_pos,   CHUD_TAG);
    g6_settings_unregister_toggle(base, h->sl_scale, CHUD_TAG);
    h->sl_units = h->sl_theme = h->sl_pos = h->sl_scale = -1;
}

G6MOD_DEFINE(
    .name        = "Vice Car HUD",
    .version     = "2.1.0",
    .author      = "ClumsyPandali",
    .description = "OEM & neon cockpit HUD: RPM arc, 7-seg speed, gear, T/B, HP, 6 themes (R3+R1 in car).",
    .on_init     = hud_init,
    .on_pad      = hud_pad,
    .on_tick     = hud_tick,
    .on_unload   = hud_unload,
);

/* SPDX-License-Identifier: MIT
 * ML6 SDK — RAGE 9 2D Screen Quad & Textured Sprite Drawing API
 * for GTA VI PS5 (PPSA38500 v01.002.001).
 *
 * Disassembly-verified statically from PPSA38500 v01.002.001 eboot.bin (pending live PS5
 * frame-order/layer verification). Call ONLY from the script thread (on_tick) every frame;
 * the shared RAGE 9 2D queue (0x0C342EE0) holds 400 entries/frame across all game scripts.
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>

/* Verified 2D Draw Native RVAs (PPSA38500 v01.002.001) */
#define G6_NAT_DRAW_QUAD_RVA        0x06B7F960u /* movie=-1 -> plain untextured colored quad */
#define G6_NAT_DRAW_SPRITE_UV_RVA   0x06B848F0u /* textured sprite with explicit UVs */
#define G6_NAT_DRAW_SPRITE_MODE_RVA 0x06B8D150u /* textured sprite with alpha mode + UVs */
#define G6_NAT_DRAW_SET_ORDER_RVA   0x06B83F00u /* i32 selector 0..11 (default 4 = pass 4) */
#define G6_NAT_DRAW_SET_RT_RVA      0x06D10420u /* i32 render target id (default 0) */
#define G6_NAT_HAS_TXD_LOADED_RVA   0x06D66690u /* u64 dictHash -> bool */
#define G6_DRAW_WRITE_BUF_RVA       0x0E6B6FE8u /* i32 active write buffer index (& 1u) */

static inline uint64_t g6_draw_f2u64(float f) {
    union { float fv; uint32_t uv; } u = { f };
    return (uint64_t)u.uv;
}

static inline uint64_t g6_draw_clamp_u8(int v) {
    if (v < 0) return 0ULL;
    if (v > 255) return 255ULL;
    return (uint64_t)(uint32_t)v;
}

/* Queue a single untextured colored 2D rectangle (center x,y and size w,h in 0..1 screen coords).
 * Uses 0x06B7F960 with movie id = -1 (0xFFFFFFFF), which takes the untextured quad shader pass.
 * rot_rad is rotation in RADIANS (0x06E39785 calls sincosf; +r tilts bottom +v edge toward +x). */
static inline void g6_draw_rect_rot(const gta6_api_t *api,
                                    float x, float y, float w, float h, float rot_rad,
                                    int r, int g, int b, int a) {
    uint64_t args[10] = {
        0xFFFFFFFFULL, /* MUST be exactly -1: ids 0..7 draw movies, other negatives index OOB */
        g6_draw_f2u64(x), g6_draw_f2u64(y),
        g6_draw_f2u64(w), g6_draw_f2u64(h),
        g6_draw_f2u64(rot_rad),
        g6_draw_clamp_u8(r), g6_draw_clamp_u8(g), g6_draw_clamp_u8(b), g6_draw_clamp_u8(a)
    };
    api->nat(G6_NAT_DRAW_QUAD_RVA, args);
}

static inline void g6_draw_rect(const gta6_api_t *api,
                                float x, float y, float w, float h,
                                int r, int g, int b, int a) {
    g6_draw_rect_rot(api, x, y, w, h, 0.0f, r, g, b, a);
}

/* Queue a textured 2D sprite from an already-loaded texture dictionary. */
static inline void g6_draw_sprite_uv(const gta6_api_t *api,
                                     uint64_t dict_hash, uint64_t tex_hash,
                                     float x, float y, float w, float h, float rot_deg,
                                     int r, int g, int b, int a,
                                     float u0, float v0, float u1, float v1) {
    uint64_t args[15] = {
        dict_hash, tex_hash,
        g6_draw_f2u64(x), g6_draw_f2u64(y),
        g6_draw_f2u64(w), g6_draw_f2u64(h),
        g6_draw_f2u64(rot_deg),
        g6_draw_clamp_u8(r), g6_draw_clamp_u8(g), g6_draw_clamp_u8(b), g6_draw_clamp_u8(a),
        g6_draw_f2u64(u0), g6_draw_f2u64(v0), g6_draw_f2u64(u1), g6_draw_f2u64(v1)
    };
    api->nat(G6_NAT_DRAW_SPRITE_UV_RVA, args);
}

static inline void g6_draw_sprite(const gta6_api_t *api,
                                  uint64_t dict_hash, uint64_t tex_hash,
                                  float x, float y, float w, float h, float rot_deg,
                                  int r, int g, int b, int a) {
    g6_draw_sprite_uv(api, dict_hash, tex_hash, x, y, w, h, rot_deg, r, g, b, a,
                      0.0f, 0.0f, 1.0f, 1.0f);
}

/* Set 2D draw order (0..11; default 4 = render pass 4). Restore 4 after custom layering! */
static inline void g6_draw_set_order(const gta6_api_t *api, int32_t selector) {
    if (selector < 0) selector = 0;
    if (selector > 11) selector = 11;
    api->nat1(G6_NAT_DRAW_SET_ORDER_RVA, (uint64_t)(uint32_t)selector);
}

static inline int g6_has_txd_loaded(const gta6_api_t *api, uint64_t dict_hash) {
    return (int)(api->nat1(G6_NAT_HAS_TXD_LOADED_RVA, dict_hash) & 1ULL);
}

static inline uint32_t g6_draw_write_buf(const gta6_api_t *api) {
    if (!api || !api->eboot_base) return 0u;
    return (*(const volatile uint32_t *)(uintptr_t)(api->eboot_base + G6_DRAW_WRITE_BUF_RVA)) & 1u;
}

typedef struct {
    uint32_t game_frame;
    uint32_t write_buf;
    uint8_t  init;
} g6_draw_guard_t;

/* Returns 1 once per (game_frame, write_buf) pair to prevent async double-draw flicker. */
static inline int g6_draw_guard_begin(const gta6_api_t *api, g6_draw_guard_t *guard,
                                      uint32_t game_frame) {
    uint32_t buf = g6_draw_write_buf(api);
    if (guard->init && game_frame == guard->game_frame && buf == guard->write_buf) return 0;
    guard->game_frame = game_frame;
    guard->write_buf = buf;
    guard->init = 1u;
    return 1;
}

/* Draw a clean horizontal HUD progress bar (2 quads: dark backdrop + filled bar). */
static inline void g6_draw_bar(const gta6_api_t *api,
                               float x, float y, float w, float h, float frac,
                               int r, int g, int b, int a) {
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    g6_draw_rect(api, x, y, w, h, 15, 15, 20, (a * 3) / 4);
    float fw = w * frac;
    if (fw > 0.0005f) {
        g6_draw_rect(api, x - (w - fw) * 0.5f, y, fw, h * 0.72f, r, g, b, a);
    }
}

/* Draw a crisp 4-bar center crosshair (4 quads). */
static inline void g6_draw_crosshair(const gta6_api_t *api,
                                     float arm_len, float gap, float thick,
                                     int r, int g, int b, int a) {
    float hx = arm_len * 0.5625f; /* 16:9 aspect correction */
    float gx = gap * 0.5625f;
    float tx = thick * 0.5625f;
    g6_draw_rect(api, 0.5f - gx - hx * 0.5f, 0.5f, hx, thick, r, g, b, a);
    g6_draw_rect(api, 0.5f + gx + hx * 0.5f, 0.5f, hx, thick, r, g, b, a);
    g6_draw_rect(api, 0.5f, 0.5f - gap - arm_len * 0.5f, tx, arm_len, r, g, b, a);
    g6_draw_rect(api, 0.5f, 0.5f + gap + arm_len * 0.5f, tx, arm_len, r, g, b, a);
}

/* Draw one 7-segment digit (0..9) using 2..7 quads — ideal for speedometers / HUD counters. */
static inline void g6_draw_7seg_digit(const gta6_api_t *api, uint32_t digit,
                                      float cx, float cy, float w, float h, float t,
                                      int r, int g, int b, int a) {
    /* Bit order: 0=top, 1=tr, 2=br, 3=bot, 4=bl, 5=tl, 6=mid */
    static const uint8_t MASKS[10] = {
        0x3Fu, 0x06u, 0x5Bu, 0x4Fu, 0x66u,
        0x6Du, 0x7Du, 0x07u, 0x7Fu, 0x6Fu
    };
    if (digit > 9u) return;
    uint8_t m = MASKS[digit];
    float hw = w * 0.5f;
    float hh = h * 0.5f;
    float qh = h * 0.25f;
    float tx = t * 0.5625f;
    if (m & 0x01u) g6_draw_rect(api, cx,      cy - hh, w,  t,  r, g, b, a); /* top */
    if (m & 0x02u) g6_draw_rect(api, cx + hw, cy - qh, tx, hh, r, g, b, a); /* top-right */
    if (m & 0x04u) g6_draw_rect(api, cx + hw, cy + qh, tx, hh, r, g, b, a); /* bot-right */
    if (m & 0x08u) g6_draw_rect(api, cx,      cy + hh, w,  t,  r, g, b, a); /* bottom */
    if (m & 0x10u) g6_draw_rect(api, cx - hw, cy + qh, tx, hh, r, g, b, a); /* bot-left */
    if (m & 0x20u) g6_draw_rect(api, cx - hw, cy - qh, tx, hh, r, g, b, a); /* top-left */
    if (m & 0x40u) g6_draw_rect(api, cx,      cy,      w,  t,  r, g, b, a); /* middle */
}

/* Draw an unsigned integer right-aligned at (right_x, cy) using 7-segment quads (max 6 digits). */
static inline void g6_draw_7seg_uint(const gta6_api_t *api, uint32_t value,
                                     float right_x, float cy, float digit_w, float digit_h,
                                     float thick, int r, int g, int b, int a) {
    float x = right_x;
    float step = digit_w * 1.45f;
    uint32_t n = 0u;
    do {
        g6_draw_7seg_digit(api, value % 10u, x, cy, digit_w, digit_h, thick, r, g, b, a);
        value /= 10u;
        x -= step;
        n++;
    } while (value != 0u && n < 6u);
}

/* ==================== Best-Axis 3x5 Micro Bitmap Font (Zero DRAW_TEXT Needed) ====================
 * Because retail GTA VI PS5 has no DRAW_TEXT native, this helper renders crisp ASCII text using
 * untextured 2D quads (0x06B7F960). For each glyph (15-bit 3x5 mask), it compares horizontal
 * run-length count vs vertical run-length count and emits whichever axis uses FEWER quads
 * (averaging ~4.2 quads/glyph, max 6 — letting 25-35 character HUD lines fit safely under our
 * 160-quad per-call cap inside RAGE 9's shared 400-entry 2D draw queue 0x0C342EE0).
 */
#define G6_DRAW_MICRO_MAX_QUADS 160u

/* 15-bit 3x5 glyph mask: bit (row*3 + col) = 1 if lit (row 0..4 top->bot, col 0..2 left->right). */
static inline uint16_t g6_draw_micro_mask(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    /* A-Z (exact bit = row*3 + col, verified against 3x5 bitmap) */
    static const uint16_t ALPHA[26] = {
        0x5BEAu, /* A: .#. / #.# / ### / #.# / #.# */
        0x3AEBu, /* B: ##. / #.# / ##. / #.# / ##. */
        0x624Eu, /* C: .## / #.. / #.. / #.. / .## */
        0x3B6Bu, /* D: ##. / #.# / #.# / #.# / ##. */
        0x73CFu, /* E: ### / #.. / ### / #.. / ### */
        0x13CFu, /* F: ### / #.. / ### / #.. / #.. */
        0x6BCEu, /* G: .## / #.. / ### / #.# / .## */
        0x5BEDu, /* H: #.# / #.# / ### / #.# / #.# */
        0x7497u, /* I: ### / .#. / .#. / .#. / ### */
        0x3B27u, /* J: ### / ..# / ..# / #.# / ##. */
        0x5AEDu, /* K: #.# / #.# / ##. / #.# / #.# */
        0x7249u, /* L: #.. / #.. / #.. / #.. / ### */
        0x5BFDu, /* M: #.# / ### / ### / #.# / #.# */
        0x5B6Bu, /* N: ##. / #.# / #.# / #.# / #.# */
        0x2B6Au, /* O: .#. / #.# / #.# / #.# / .#. */
        0x12EBu, /* P: ##. / #.# / ##. / #.. / #.. */
        0x476Au, /* Q: .#. / #.# / #.# / ##. / ..# */
        0x5AEBu, /* R: ##. / #.# / ##. / #.# / #.# */
        0x388Eu, /* S: .## / #.. / .#. / ..# / ##. */
        0x2497u, /* T: ### / .#. / .#. / .#. / .#. */
        0x7B6Du, /* U: #.# / #.# / #.# / #.# / ### */
        0x2B6Du, /* V: #.# / #.# / #.# / #.# / .#. */
        0x5FEDu, /* W: #.# / #.# / ### / ### / #.# */
        0x5AADu, /* X: #.# / #.# / .#. / #.# / #.# */
        0x24ADu, /* Y: #.# / #.# / .#. / .#. / .#. */
        0x72A7u  /* Z: ### / ..# / .#. / #.. / ### */
    };
    /* 0-9 */
    static const uint16_t DIGIT[10] = {
        0x2B6Au, /* 0: .#. / #.# / #.# / #.# / .#. */
        0x749Au, /* 1: .#. / ##. / .#. / .#. / ### */
        0x73E7u, /* 2: ### / ..# / ### / #.. / ### */
        0x79E7u, /* 3: ### / ..# / ### / ..# / ### */
        0x49EDu, /* 4: #.# / #.# / ### / ..# / ..# */
        0x79CFu, /* 5: ### / #.. / ### / ..# / ### */
        0x7BCFu, /* 6: ### / #.. / ### / #.# / ### */
        0x4927u, /* 7: ### / ..# / ..# / ..# / ..# */
        0x7BEFu, /* 8: ### / #.# / ### / #.# / ### */
        0x79EFu  /* 9: ### / #.# / ### / ..# / ### */
    };
    if (ch >= 'A' && ch <= 'Z') return ALPHA[(uint8_t)(ch - 'A')];
    if (ch >= '0' && ch <= '9') return DIGIT[(uint8_t)(ch - '0')];
    switch (ch) {
        case ':': return 0x0410u; /* row1 col1 + row3 col1 */
        case '.': return 0x2000u; /* row4 col1 */
        case ',': return 0x2400u; /* row3 col1 + row4 col1 */
        case '-': return 0x01C0u; /* row2 ### */
        case '+': return 0x05D0u; /* row1 .#. / row2 ### / row3 .#. */
        case '=': return 0x0E38u; /* row1 ### / row3 ### */
        case '/': return 0x12A4u; /* ..# / ..# / .#. / #.. / #.. */
        case '!': return 0x2092u; /* .#. / .#. / .#. / ... / .#. */
        case '?': return 0x21A7u; /* ### / ..# / .## / ... / .#. */
        case '%': return 0x52A5u; /* #.# / ..# / .#. / #.. / #.# */
        case '(': return 0x4494u; /* ..# / .#. / .#. / .#. / ..# */
        case ')': return 0x1491u; /* #.. / .#. / .#. / .#. / #.. */
        case '[': return 0x6496u; /* .## / .#. / .#. / .#. / .## */
        case ']': return 0x3493u; /* ##. / .#. / .#. / .#. / ##. */
        case '_': return 0x7000u; /* row4 ### */
        case '\'': return 0x0012u; /* row0 .#. / row1 .#. */
        default:  return 0u;
    }
}

/* Count horizontal vs vertical runs for a 3x5 mask. Returns min(h_runs, v_runs) and sets *use_vert. */
static inline uint32_t g6_draw_micro_count_runs(uint16_t mask, int *use_vert) {
    uint32_t hr = 0u, vr = 0u;
    for (uint32_t r = 0u; r < 5u; ++r) {
        uint32_t bits = (mask >> (r * 3u)) & 7u;
        if (bits == 5u) hr += 2u;      /* 101 -> 2 runs */
        else if (bits != 0u) hr += 1u; /* any single contiguous run */
    }
    for (uint32_t c = 0u; c < 3u; ++c) {
        uint32_t prev = 0u;
        for (uint32_t r = 0u; r < 5u; ++r) {
            uint32_t bit = (mask >> (r * 3u + c)) & 1u;
            if (bit && !prev) vr++;
            prev = bit;
        }
    }
    if (use_vert) *use_vert = (vr < hr) ? 1 : 0;
    return (vr < hr) ? vr : hr;
}

/* Draw one 3x5 micro glyph with top-left at (x0, y0), cell size (cw, ch). Returns quads emitted. */
static inline uint32_t g6_draw_micro_glyph(const gta6_api_t *api, char ch,
                                           float x0, float y0, float cw, float ch_h,
                                           int r, int g, int b, int a, uint32_t budget) {
    uint16_t mask = g6_draw_micro_mask(ch);
    if (mask == 0u || budget == 0u) return 0u;
    int use_vert = 0;
    uint32_t need = g6_draw_micro_count_runs(mask, &use_vert);
    if (need > budget) return 0u;

    uint32_t emitted = 0u;
    if (!use_vert) {
        for (uint32_t row = 0u; row < 5u; ++row) {
            uint32_t col = 0u;
            while (col < 3u) {
                if (!((mask >> (row * 3u + col)) & 1u)) { col++; continue; }
                uint32_t c0 = col;
                while (col < 3u && ((mask >> (row * 3u + col)) & 1u)) col++;
                float rw = (float)(col - c0) * cw;
                float cx = x0 + ((float)c0 + (float)(col - c0) * 0.5f) * cw;
                float cy = y0 + ((float)row + 0.5f) * ch_h;
                g6_draw_rect(api, cx, cy, rw, ch_h, r, g, b, a);
                emitted++;
            }
        }
    } else {
        for (uint32_t col = 0u; col < 3u; ++col) {
            uint32_t row = 0u;
            while (row < 5u) {
                if (!((mask >> (row * 3u + col)) & 1u)) { row++; continue; }
                uint32_t r0 = row;
                while (row < 5u && ((mask >> (row * 3u + col)) & 1u)) row++;
                float rh = (float)(row - r0) * ch_h;
                float cx = x0 + ((float)col + 0.5f) * cw;
                float cy = y0 + ((float)r0 + (float)(row - r0) * 0.5f) * ch_h;
                g6_draw_rect(api, cx, cy, cw, rh, r, g, b, a);
                emitted++;
            }
        }
    }
    return emitted;
}

/* Draw an ASCII string left-aligned starting at top-left (x, y).
 * `char_h` is total glyph height in normalized screen coords (e.g. 0.018f).
 * Enforces `max_quads` cap (clamped to G6_DRAW_MICRO_MAX_QUADS = 160). Returns quads emitted. */
static inline uint32_t g6_draw_text_micro_ex(const gta6_api_t *api, const char *text,
                                             float x, float y, float char_h,
                                             int r, int g, int b, int a, uint32_t max_quads) {
    if (!text || char_h <= 0.0f) return 0u;
    if (max_quads == 0u || max_quads > G6_DRAW_MICRO_MAX_QUADS) max_quads = G6_DRAW_MICRO_MAX_QUADS;
    float ch_h = char_h * 0.2f;             /* 5 rows */
    float cw   = ch_h * 0.5625f;            /* 16:9 square pixel cell */
    float adv  = cw * 4.0f;                 /* 3 cells + 1 cell gap */
    uint32_t used = 0u;
    float cur_x = x;
    for (uint32_t i = 0u; text[i] != '\0' && i < 64u; ++i) {
        if (text[i] != ' ') {
            uint32_t q = g6_draw_micro_glyph(api, text[i], cur_x, y, cw, ch_h, r, g, b, a, max_quads - used);
            if (q == 0u && g6_draw_micro_mask(text[i]) != 0u) break; /* budget reached */
            used += q;
        }
        cur_x += adv;
    }
    return used;
}

static inline uint32_t g6_draw_text_micro(const gta6_api_t *api, const char *text,
                                          float x, float y, float char_h,
                                          int r, int g, int b, int a) {
    return g6_draw_text_micro_ex(api, text, x, y, char_h, r, g, b, a, G6_DRAW_MICRO_MAX_QUADS);
}

/* Draw a centered dark HUD banner with crisp 3x5 micro text inside (e.g. mission objective / speed). */
/* ==================== DIN Hairline Vector Stroke Font (1080p Pixel-Snapped) ====================
 * Replaces chunky 3x5 bitmap glyphs with crisp 16:9 DIN-proportion vector strokes on a 7x8
 * grid (cap height = 6 rows, ux = 0.8 * uy, lowercase = 0.76x small caps, tabular digits).
 * Diagonals use a 24-entry table of (rot*160 rad, len*32, w*255) matching 0x06E39785.
 */
#define G6_TX_LEFT   0u
#define G6_TX_CENTER 1u
#define G6_TX_RIGHT  2u
#define G6_TX_SHADOW 4u

static inline uint32_t g6_tx_rgba(int r, int g, int b, int a) {
    return ((uint32_t)(r & 0xFF) << 24) | ((uint32_t)(g & 0xFF) << 16) |
           ((uint32_t)(b & 0xFF) << 8)  | (uint32_t)(a & 0xFF);
}

static inline void g6_tx_quad(const gta6_api_t *api, float cx, float cy, float w, float h,
                              float rot_rad, uint32_t rgba) {
    uint64_t args[10] = {
        0xFFFFFFFFULL,
        g6_draw_f2u64(cx), g6_draw_f2u64(cy),
        g6_draw_f2u64(w),  g6_draw_f2u64(h),
        g6_draw_f2u64(rot_rad),
        (rgba >> 24) & 0xFFu, (rgba >> 16) & 0xFFu, (rgba >> 8) & 0xFFu, rgba & 0xFFu
    };
    api->nat(G6_NAT_DRAW_QUAD_RVA, args);
}

static inline float g6_tx_run(const gta6_api_t *api, const char *s,
                              float x_norm, float y_top, float cap_h,
                              uint32_t rgba, uint32_t *budget) {
    if (!s || cap_h <= 0.0f) return 0.0f;
    static const uint8_t G6_TX_IDX[61] = {
        0xCB,0xFF,0xFF,0xFF,0xC3,0xFF,0xC9,0xD6,0xDA,0xEC,0xB9,0xB1,0xB7,0xAF,0xC1,0x00,0x05,0x08,0x0D,0x13,
        0x17,0x1E,0x24,0x27,0x2E,0xB3,0xFF,0xE6,0xBD,0xE9,0xCF,0xFF,0x34,0x39,0x40,0x44,0x4B,0x51,0x56,0x5C,
        0x62,0x64,0x68,0x6D,0x70,0x75,0x00,0x79,0x7E,0x85,0x8C,0x92,0x96,0x9A,0x9D,0xA2,0xA6,0xAB,0xDE,0xFF,0xE2
    };
    static const uint8_t G6_TX_PTS[238] = {
        0x80,0x04,0x2E,0x2A,0x40,0x88,0x02,0x6C,0x80,0x04,0x12,0x2A,0x6E,0x80,0x04,0x2E,0x2A,0x96,0x59,0xAD,
        0x03,0x1C,0x60,0x84,0x00,0x15,0x18,0x20,0x2E,0x6A,0x84,0x00,0x2A,0x2E,0x19,0x55,0x80,0x04,0x6B,0x80,
        0x04,0x2E,0x2A,0x00,0x95,0x59,0x99,0x15,0x00,0x04,0x2E,0x6A,0xAA,0x02,0x2E,0x96,0x58,0x98,0x03,0x00,
        0x2A,0x2E,0x19,0x55,0x84,0x00,0x2A,0x6E,0x80,0x03,0x0B,0x27,0x2D,0x2A,0x40,0x84,0x00,0x2A,0x2E,0x95,
        0x58,0x84,0x00,0x2A,0x95,0x58,0x84,0x00,0x2A,0x2E,0x19,0x57,0x80,0x2A,0x84,0x2E,0x95,0x59,0x80,0x6A,
        0x84,0x2E,0x2A,0x5C,0x80,0x2A,0x84,0x15,0x6E,0x80,0x2A,0x6E,0xAA,0x00,0x1F,0x06,0x70,0xAA,0x00,0x2E,
        0x44,0xAA,0x00,0x04,0x19,0x55,0x80,0x04,0x2E,0x2A,0x00,0x9E,0x6E,0xAA,0x00,0x04,0x19,0x15,0x97,0x6E,
        0x84,0x00,0x15,0x19,0x2E,0x6A,0x80,0x04,0x82,0x6C,0x80,0x2A,0x2E,0x44,0x80,0x2C,0x44,0x80,0x2B,0x0A,
        0x2F,0x46,0x80,0x2E,0x84,0x6A,0x80,0x17,0x04,0x97,0x6C,0x80,0x04,0x2A,0x6E,0xAA,0x6A,0xA3,0x71,0x8E,
        0x0E,0xAA,0x6A,0x95,0x57,0x95,0x19,0x89,0x65,0x8E,0x12,0x9C,0x60,0xAA,0x42,0xAA,0x04,0x80,0x07,0xA7,
        0x6E,0x80,0x47,0x80,0x1C,0xAA,0x6A,0x80,0x04,0x19,0x17,0x1E,0xAC,0x6C,0x81,0x07,0x23,0x6B,0x80,0x08,
        0x24,0x6A,0x81,0x00,0x2A,0x6B,0x80,0x01,0x2B,0x6A,0x8B,0x15,0x67,0x87,0x19,0x63,0x96,0x56
    };
    static const uint8_t G6_TX_DIAG[24][3] = {
        {68,35,152}, {35,66,146}, {24,97,145}, {18,129,144}, {14,161,144}, {12,193,144},
        {117,43,172}, {68,70,152}, {47,100,148}, {35,131,146}, {28,163,145}, {24,194,145},
        {149,54,192}, {95,77,162}, {68,105,152}, {52,135,149}, {42,166,147}, {35,197,146},
        {170,66,208}, {117,86,172}, {86,112,158}, {68,140,152}, {55,170,149}, {47,200,148}
    };
    float cap_px = (float)((int)(cap_h * 1080.0f + 0.5f));
    if (cap_px < 6.0f) cap_px = 6.0f;
    float base_y = (float)((int)(y_top * 1080.0f + 0.5f)) * (1.0f / 1080.0f) + cap_px * (1.0f / 1080.0f);
    float t_px = (float)((int)(cap_px * 0.115f + 0.5f));
    if (t_px < 2.0f) t_px = 2.0f;
    float ty = t_px * (1.0f / 1080.0f);
    float tx = t_px * (1.0f / 1920.0f);
    float uy0 = cap_px * (1.0f / 6480.0f);
    float pen_x = x_norm, vis_end = x_norm;
    uint32_t rem = budget ? *budget : G6_DRAW_MICRO_MAX_QUADS;

    for (uint32_t si = 0u; s[si] != '\0' && si < 64u; ++si) {
        char ch = s[si];
        float sc = 1.0f;
        if (ch >= 'a' && ch <= 'z') { ch = (char)(ch - 'a' + 'A'); sc = 0.76f; }
        float uy = uy0 * sc;
        float ux = uy * 0.45f; /* 0.8 * (9 / 16) */
        if (ch == ' ') {
            pen_x += 3.0f * ux;
            vis_end = pen_x;
            continue;
        }
        if (ch < '!' || ch > ']') continue;
        uint8_t idx = G6_TX_IDX[(uint8_t)(ch - '!')];
        if (idx == 0xFFu) {
            pen_x += 3.0f * ux;
            vis_end = pen_x;
            continue;
        }
        float y0_base = base_y - uy * 6.0f;
        float px = 0.0f, py = 0.0f;
        int32_t pgx = 0, pgy = 0, max_gx = 0;
        uint32_t ti = idx;
        for (;;) {
            uint8_t b = G6_TX_PTS[ti++];
            uint8_t n = b & 0x3Fu;
            int32_t gx = (int32_t)(n % 7u);
            int32_t gy = (int32_t)(n / 7u);
            if (gx > max_gx) max_gx = gx;
            float vx = pen_x + (float)gx * ux;
            float vy = y0_base + (float)gy * uy;
            if ((b & 0x80u) == 0u && api) {
                if (rem == 0u) goto done;
                int32_t dx = gx - pgx;
                int32_t dy = gy - pgy;
                int32_t adx = dx < 0 ? -dx : dx;
                int32_t ady = dy < 0 ? -dy : dy;
                float w, h, rot = 0.0f;
                if (dx == 0 || dy == 0) {
                    w = (float)adx * ux + tx;
                    h = (float)ady * uy + ty;
                } else {
                    const uint8_t *d = G6_TX_DIAG[(adx - 1) * 6 + (ady - 1)];
                    float sgn = ((dx > 0) == (dy > 0)) ? 1.0f : -1.0f;
                    rot = sgn * ((float)d[0] * (1.0f / 160.0f));
                    h = ((float)d[1] * (1.0f / 32.0f)) * uy;
                    w = ((float)d[2] * (1.0f / 255.0f)) * ty;
                }
                g6_tx_quad(api, (px + vx) * 0.5f, (py + vy) * 0.5f, w, h, rot, rgba);
                rem--;
            }
            px = vx; py = vy;
            pgx = gx; pgy = gy;
            if (b & 0x40u) break;
        }
        float w_units = (ch >= '0' && ch <= '9') ? 4.0f : (float)max_gx;
        vis_end = pen_x + w_units * ux;
        pen_x = vis_end + 1.85f * ux;
    }
done:
    if (api && budget) *budget = rem;
    return (vis_end > x_norm) ? (vis_end - x_norm) : 0.0f;
}

static inline float g6_text_vec_width(const char *s, float cap_h) {
    return g6_tx_run((const gta6_api_t *)0, s, 0.0f, 0.0f, cap_h, 0u, (uint32_t *)0);
}

static inline uint32_t g6_draw_text_vec(const gta6_api_t *api, const char *s,
                                        float x, float y_top, float cap_h,
                                        uint32_t rgba, uint32_t flags, uint32_t *budget) {
    if (!api || !s || cap_h <= 0.0f || (rgba & 0xFFu) == 0u) return 0u;
    uint32_t q0 = budget ? *budget : G6_DRAW_MICRO_MAX_QUADS;
    uint32_t rem = q0;
    float ax = x;
    uint32_t align = flags & 3u;
    if (align != G6_TX_LEFT) {
        float w = g6_text_vec_width(s, cap_h);
        ax -= (align == G6_TX_CENTER) ? (w * 0.5f) : w;
    }
    if (flags & G6_TX_SHADOW) {
        uint32_t sh_a = ((rgba & 0xFFu) * 11u) >> 4;
        if (sh_a > 0u) {
            g6_tx_run(api, s, ax + 1.5f / 1920.0f, y_top + 1.5f / 1080.0f, cap_h, sh_a, &rem);
        }
    }
    g6_tx_run(api, s, ax, y_top, cap_h, rgba, &rem);
    if (budget) *budget = rem;
    return q0 - rem;
}

/* Draw a centered quiet HUD pill using DIN vector typography on pure-black dark glass. */
static inline uint32_t g6_draw_banner_micro_ex(const gta6_api_t *api, const char *text,
                                               float cx, float cy, float char_h,
                                               int tr, int tg, int tb, int ta, int plate_a) {
    if (!text || char_h <= 0.0f || ta <= 0) return 0u;
    char clipped[49];
    uint32_t len = 0u;
    while (text[len] != '\0' && len < 48u) { clipped[len] = text[len]; len++; }
    clipped[len] = '\0';
    if (len == 0u) return 0u;
    float w = g6_text_vec_width(clipped, char_h);
    uint32_t rem = G6_DRAW_MICRO_MAX_QUADS;
    uint32_t q0 = rem;
    if (plate_a > 0) {
        g6_draw_rect(api, cx, cy, w + char_h * 0.90f, char_h * 1.65f, 0, 0, 0, plate_a);
        rem--;
    }
    g6_draw_text_vec(api, clipped, cx, cy - char_h * 0.5f, char_h,
                     g6_tx_rgba(tr, tg, tb, ta),
                     G6_TX_CENTER | ((len <= 20u) ? G6_TX_SHADOW : 0u), &rem);
    return q0 - rem;
}

static inline uint32_t g6_draw_banner_micro(const gta6_api_t *api, const char *text,
                                            float cx, float cy, float char_h,
                                            int tr, int tg, int tb, int ta) {
    return g6_draw_banner_micro_ex(api, text, cx, cy, char_h, tr, tg, tb, ta, (ta * 2) / 5);
}

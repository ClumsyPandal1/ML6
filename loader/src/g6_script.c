/* SPDX-License-Identifier: MIT
 * ML6 Core — Compact `.g6s` Plain-Text Script Compiler -> G6SC v1 Bytecode.
 */
#include "g6_script.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gta6/plugin.h>

#define MAX_LABELS 32u
#define MAX_FIXUPS 64u

typedef struct {
    char     name[24];
    uint32_t pc;
} label_t;

typedef struct {
    char     label[24];
    uint32_t word_idx;
    uint32_t line_no;
} fixup_t;

static int eq_ci(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return (*a == '\0' && *b == '\0');
}

static uint32_t parse_btn(const char *s) {
    if (eq_ci(s, "L1"))       return G6_BTN_L1;
    if (eq_ci(s, "R1"))       return G6_BTN_R1;
    if (eq_ci(s, "L2"))       return G6_BTN_L2;
    if (eq_ci(s, "R2"))       return G6_BTN_R2;
    if (eq_ci(s, "L3"))       return G6_BTN_L3;
    if (eq_ci(s, "R3"))       return G6_BTN_R3;
    if (eq_ci(s, "UP"))       return G6_BTN_UP;
    if (eq_ci(s, "DOWN"))     return G6_BTN_DOWN;
    if (eq_ci(s, "LEFT"))     return G6_BTN_LEFT;
    if (eq_ci(s, "RIGHT"))    return G6_BTN_RIGHT;
    if (eq_ci(s, "CROSS") || eq_ci(s, "X"))    return G6_BTN_CROSS;
    if (eq_ci(s, "CIRCLE") || eq_ci(s, "O"))   return G6_BTN_CIRCLE;
    if (eq_ci(s, "SQUARE"))   return G6_BTN_SQUARE;
    if (eq_ci(s, "TRIANGLE")) return G6_BTN_TRIANGLE;
    if (eq_ci(s, "TOUCHPAD")) return G6_BTN_TOUCHPAD;
    return 0u;
}

static uint32_t parse_weather(const char *s, int *ok) {
    *ok = 1;
    if (eq_ci(s, "CLEAR") || eq_ci(s, "SUNNY")) return 0x614A1F91u;
    if (eq_ci(s, "CLOUDS"))       return 0x30FDAF5Cu;
    if (eq_ci(s, "OVERCAST"))     return 0xBB898D2Du;
    if (eq_ci(s, "RAIN"))         return 0x54A69840u;
    if (eq_ci(s, "THUNDER") || eq_ci(s, "STORM")) return 0xB677829Fu;
    if (eq_ci(s, "FOG") || eq_ci(s, "MIST"))      return 0xD61BDE01u;
    if (eq_ci(s, "HURRICANE"))    return 0x320D0951u;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        char *ep = NULL;
        unsigned long v = strtoul(s, &ep, 16);
        if (ep && *ep == '\0') return (uint32_t)v;
    }
    *ok = 0;
    return 0u;
}

static uint64_t parse_veh_hash(const char *s, int *ok) {
    *ok = 1;
    if (eq_ci(s, "banshee"))      return 0x4892be1f9e76de37ULL;
    if (eq_ci(s, "cheetah2"))     return 0xa7f6af9f0637077cULL;
    if (eq_ci(s, "comet7"))       return 0xf061c09618df81f2ULL;
    if (eq_ci(s, "coquette4"))    return 0x96f79e5e3405b7e9ULL;
    if (eq_ci(s, "emerus"))       return 0x9132b1fa6b156c7cULL;
    if (eq_ci(s, "infernus2"))    return 0x541613f9417c82baULL;
    if (eq_ci(s, "pmp700"))       return 0x3907b800d6180fb1ULL;
    if (eq_ci(s, "dominator9"))   return 0x72d7bf7ed381ca0cULL;
    if (eq_ci(s, "rhino"))        return 0x833f7939ecb6a4e3ULL;
    if (eq_ci(s, "buzzard"))      return 0x964e35f77d2e6f77ULL;
    if (eq_ci(s, "lazer"))        return 0x6c0088be0b1440a1ULL;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        char *ep = NULL;
        unsigned long long v = strtoull(s, &ep, 16);
        if (ep && *ep == '\0' && v != 0ULL) return (uint64_t)v;
    }
    *ok = 0;
    return 0ULL;
}

static int parse_reg(const char *s) {
    if ((s[0] == 'r' || s[0] == 'R') && s[1] >= '0' && s[1] <= '7' && s[2] == '\0')
        return s[1] - '0';
    return -1;
}

static int g6s_f32_finite(float f) {
    uint32_t u = 0u;
    memcpy(&u, &f, sizeof(u));
    return ((u >> 23) & 0xFFu) != 0xFFu;
}

/* Split a line into tokens (supports double-quoted strings with spaces).
 * Returns token count >= 0, or -1 on unterminated quote / overlong token. */
static int tokenize_line(const char *line, char toks[6][96]) {
    int n = 0;
    const char *p = line;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == ',') p++;
        if (*p == '\0' || *p == '#' || (*p == '/' && p[1] == '/')) break;
        if (n >= 6) return -1;
        char *d = toks[n];
        size_t len = 0;
        if (*p == '"') {
            p++;
            while (*p && *p != '"') {
                if (len + 1u >= 96u) return -1;
                if (*p == '\\' && p[1] == 'n') { d[len++] = '\n'; p += 2; }
                else { d[len++] = *p++; }
            }
            if (*p != '"') return -1;
            p++;
        } else {
            while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != ',' && *p != '#') {
                if (len + 1u >= 96u) return -1;
                d[len++] = *p++;
            }
        }
        d[len] = '\0';
        n++;
    }
    return n;
}

/* Add a NUL-terminated string aligned to 4 bytes into strtab. Returns offset/4, or -1 if full. */
static int add_str(uint8_t *strtab, uint32_t *str_len, const char *s) {
    uint32_t aligned = (*str_len + 3u) & ~3u;
    size_t slen = strlen(s) + 1u;
    if (aligned + slen > G6S_MAX_STRTAB) return -1;
    while (*str_len < aligned) strtab[(*str_len)++] = 0u;
    uint32_t off = *str_len;
    memcpy(strtab + off, s, slen);
    *str_len += (uint32_t)slen;
    return (int)(off >> 2);
}

int g6s_compile_text(const char *src, size_t src_len, g6s_compiled_t *out, char *err, size_t err_sz) {
    if (!src || !out) {
        snprintf(err, err_sz, "ERR: null script input");
        return -1;
    }
    memset(out, 0, sizeof(*out));
    snprintf(out->name, sizeof(out->name), "unnamed_script");

    uint32_t code[G6S_MAX_INSNS];
    uint32_t code_n = 0u;
    uint8_t  strtab[G6S_MAX_STRTAB];
    uint32_t str_n = 0u;

    label_t labels[MAX_LABELS];
    uint32_t label_n = 0u;
    fixup_t fixups[MAX_FIXUPS];
    uint32_t fixup_n = 0u;

    g6s_prog_hdr_t hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic   = G6S_PROG_MAGIC;
    hdr.version = G6S_PROG_VERSION;

    uint8_t last_op = 0xFFu;
    #define EMIT(w_) do { \
        if (code_n >= G6S_MAX_INSNS) { snprintf(err, err_sz, "ERR: line %u exceeds %u words", line_no, G6S_MAX_INSNS); return -1; } \
        code[code_n++] = (w_); \
    } while (0)
    #define EMIT_OP(op_, a_, b_, c_) do { \
        EMIT(G6S_PACK((op_), (a_), (b_), (c_))); \
        last_op = (uint8_t)(op_); \
    } while (0)

    size_t pos = 0u;
    uint32_t line_no = 0u;
    while (pos < src_len) {
        line_no++;
        size_t eol = pos;
        while (eol < src_len && src[eol] != '\n') eol++;
        char line[256];
        size_t ll = eol - pos;
        if (ll >= sizeof(line)) {
            snprintf(err, err_sz, "ERR: line %u exceeds %zu chars", line_no, sizeof(line) - 1u);
            return -1;
        }
        memcpy(line, src + pos, ll);
        line[ll] = '\0';
        pos = (eol < src_len) ? (eol + 1u) : eol;

        char tok[6][96];
        int nt = tokenize_line(line, tok);
        if (nt < 0) {
            snprintf(err, err_sz, "ERR: line %u syntax error (unterminated quote or overlong token)", line_no);
            return -1;
        }
        if (nt == 0) continue;

        /* Label definition: foo: */
        size_t t0len = strlen(tok[0]);
        if (t0len > 1u && tok[0][t0len - 1u] == ':') {
            if (label_n >= MAX_LABELS) { snprintf(err, err_sz, "ERR: line %u too many labels", line_no); return -1; }
            tok[0][t0len - 1u] = '\0';
            snprintf(labels[label_n].name, sizeof(labels[label_n].name), "%s", tok[0]);
            labels[label_n].pc = code_n;
            label_n++;
            last_op = 0xFFu; /* trailing label needs a following END so jumping to it stays in bounds */
            continue;
        }

        if (eq_ci(tok[0], "name") && nt >= 2) {
            snprintf(out->name, sizeof(out->name), "%s", tok[1]);
        } else if (eq_ci(tok[0], "autostart")) {
            hdr.flags |= G6S_FLAG_AUTOSTART;
        } else if (eq_ci(tok[0], "loop")) {
            hdr.flags |= G6S_FLAG_LOOP;
        } else if (eq_ci(tok[0], "hotkey") && nt >= 2) {
            if (nt >= 4 && eq_ci(tok[2], "+")) {
                hdr.hotkey_hold  = parse_btn(tok[1]);
                hdr.hotkey_press = parse_btn(tok[3]);
            } else if (nt >= 3) {
                hdr.hotkey_hold  = parse_btn(tok[1]);
                hdr.hotkey_press = parse_btn(tok[2]);
            } else {
                hdr.hotkey_hold  = 0u;
                hdr.hotkey_press = parse_btn(tok[1]);
            }
            if (hdr.hotkey_press == 0u) {
                snprintf(err, err_sz, "ERR: line %u unknown hotkey button", line_no);
                return -1;
            }
        } else if (eq_ci(tok[0], "end")) {
            EMIT_OP(G6S_OP_END, 0, 0, 0);
        } else if (eq_ci(tok[0], "yield")) {
            EMIT_OP(G6S_OP_YIELD, 0, 0, 0);
        } else if (eq_ci(tok[0], "set") && nt >= 3) {
            int r = parse_reg(tok[1]);
            if (r < 0) { snprintf(err, err_sz, "ERR: line %u invalid register '%s'", line_no, tok[1]); return -1; }
            int r2 = parse_reg(tok[2]);
            if (r2 >= 0) {
                EMIT_OP(G6S_OP_MOV, r, r2, 0);
            } else {
                int32_t v = (int32_t)strtol(tok[2], NULL, 0);
                EMIT_OP(G6S_OP_LDI, r, 0, 0);
                EMIT((uint32_t)v);
            }
        } else if ((eq_ci(tok[0], "add") || eq_ci(tok[0], "sub") || eq_ci(tok[0], "mul") ||
                    eq_ci(tok[0], "div") || eq_ci(tok[0], "cmplt") || eq_ci(tok[0], "cmpeq")) && nt >= 4) {
            int ra = parse_reg(tok[1]), rb = parse_reg(tok[2]), rc = parse_reg(tok[3]);
            if (ra < 0 || rb < 0 || rc < 0) { snprintf(err, err_sz, "ERR: line %u expected r0..r7", line_no); return -1; }
            uint8_t op = eq_ci(tok[0], "add") ? G6S_OP_ADD :
                         eq_ci(tok[0], "sub") ? G6S_OP_SUB :
                         eq_ci(tok[0], "mul") ? G6S_OP_MUL :
                         eq_ci(tok[0], "div") ? G6S_OP_DIV :
                         eq_ci(tok[0], "cmplt") ? G6S_OP_CMPLT : G6S_OP_CMPEQ;
            EMIT_OP(op, ra, rb, rc);
        } else if (eq_ci(tok[0], "jmp") && nt >= 2) {
            if (fixup_n >= MAX_FIXUPS) { snprintf(err, err_sz, "ERR: line %u too many jumps", line_no); return -1; }
            EMIT_OP(G6S_OP_JMP, 0, 0, 0);
            snprintf(fixups[fixup_n].label, sizeof(fixups[fixup_n].label), "%s", tok[1]);
            fixups[fixup_n].word_idx = code_n;
            fixups[fixup_n].line_no  = line_no;
            fixup_n++;
            EMIT(0u);
        } else if ((eq_ci(tok[0], "jz") || eq_ci(tok[0], "jnz")) && nt >= 3) {
            int r = parse_reg(tok[1]);
            if (r < 0 || fixup_n >= MAX_FIXUPS) { snprintf(err, err_sz, "ERR: line %u bad branch", line_no); return -1; }
            EMIT_OP(eq_ci(tok[0], "jz") ? G6S_OP_JZ : G6S_OP_JNZ, r, 0, 0);
            snprintf(fixups[fixup_n].label, sizeof(fixups[fixup_n].label), "%s", tok[2]);
            fixups[fixup_n].word_idx = code_n;
            fixups[fixup_n].line_no  = line_no;
            fixup_n++;
            EMIT(0u);
        } else if (eq_ci(tok[0], "wait") && nt >= 2) {
            int r = parse_reg(tok[1]);
            if (r >= 0) {
                EMIT_OP(G6S_OP_WAIT_MS, r, 0, 0);
            } else {
                uint32_t ms = (uint32_t)strtoul(tok[1], NULL, 0);
                EMIT_OP(G6S_OP_WAIT_MS, 0xFFu, 0, 0);
                EMIT(ms);
            }
        } else if (eq_ci(tok[0], "toast") && nt >= 3) {
            int st = add_str(strtab, &str_n, tok[1]);
            int sb = add_str(strtab, &str_n, tok[2]);
            if (st < 0 || sb < 0 || st > 255 || sb > 255) { snprintf(err, err_sz, "ERR: line %u string table full", line_no); return -1; }
            float dur = (nt >= 4) ? (float)atof(tok[3]) : 3.5f;
            if (!g6s_f32_finite(dur)) { snprintf(err, err_sz, "ERR: line %u invalid toast duration", line_no); return -1; }
            if (dur < 0.5f) dur = 0.5f;
            if (dur > 25.0f) dur = 25.0f;
            EMIT_OP(G6S_OP_TOAST, st, sb, (uint8_t)(dur * 10.0f));
        } else if (eq_ci(tok[0], "hud") && nt >= 2) {
            int s = add_str(strtab, &str_n, tok[1]);
            if (s < 0 || s > 255) { snprintf(err, err_sz, "ERR: line %u string table full", line_no); return -1; }
            int ticks = (nt >= 3) ? (atoi(tok[2]) / 80) : 30;
            if (ticks < 1) ticks = 1;
            if (ticks > 255) ticks = 255;
            EMIT_OP(G6S_OP_HUD_BANNER, s, ticks, 0);
        } else if (eq_ci(tok[0], "log") && nt >= 2) {
            int s = add_str(strtab, &str_n, tok[1]);
            if (s < 0 || s > 255) { snprintf(err, err_sz, "ERR: line %u string table full", line_no); return -1; }
            EMIT_OP(G6S_OP_LOG, s, 0, 0);
        } else if (eq_ci(tok[0], "sound") && nt >= 2) {
            uint32_t sh = (uint32_t)strtoul(tok[1], NULL, 0);
            EMIT_OP(G6S_OP_SOUND, 0, 0, 0);
            EMIT(sh);
        } else if (eq_ci(tok[0], "rumble") && nt >= 3) {
            int dur = atoi(tok[1]) / 10; if (dur < 1) dur = 1; if (dur > 255) dur = 255;
            int frq = atoi(tok[2]);      if (frq < 0) frq = 0; if (frq > 255) frq = 255;
            EMIT_OP(G6S_OP_RUMBLE, dur, frq, 0);
        } else if (eq_ci(tok[0], "wanted") && nt >= 2) {
            int r = parse_reg(tok[1]);
            if (r >= 0) EMIT_OP(G6S_OP_SET_WANTED, r, 1, 0);
            else {
                int w = atoi(tok[1]); if (w < 0) w = 0; if (w > 6) w = 6;
                EMIT_OP(G6S_OP_SET_WANTED, w, 0, 0);
            }
        } else if (eq_ci(tok[0], "get_wanted") && nt >= 2) {
            int r = parse_reg(tok[1]);
            if (r < 0) { snprintf(err, err_sz, "ERR: line %u expected r0..r7", line_no); return -1; }
            EMIT_OP(G6S_OP_GET_WANTED, r, 0, 0);
        } else if (eq_ci(tok[0], "weather") && nt >= 2) {
            int ok = 0;
            uint32_t wh = parse_weather(tok[1], &ok);
            if (!ok) { snprintf(err, err_sz, "ERR: line %u unknown weather '%s'", line_no, tok[1]); return -1; }
            EMIT_OP(G6S_OP_SET_WEATHER, 0, 0, 0);
            EMIT(wh);
        } else if (eq_ci(tok[0], "clock") && nt >= 3) {
            int h = atoi(tok[1]) % 24; if (h < 0) h = 0;
            int m = atoi(tok[2]) % 60; if (m < 0) m = 0;
            int s = (nt >= 4) ? (atoi(tok[3]) % 60) : 0; if (s < 0) s = 0;
            EMIT_OP(G6S_OP_SET_CLOCK, h, m, s);
        } else if (eq_ci(tok[0], "timescale") && nt >= 2) {
            float ts = (float)atof(tok[1]);
            if (!g6s_f32_finite(ts)) { snprintf(err, err_sz, "ERR: line %u invalid timescale", line_no); return -1; }
            if (ts < 0.1f) ts = 0.1f;
            if (ts > 2.5f) ts = 2.5f;
            uint32_t bits = 0u;
            memcpy(&bits, &ts, 4u);
            EMIT_OP(G6S_OP_SET_TSCALE, 0, 0, 0);
            EMIT(bits);
        } else if (eq_ci(tok[0], "health") && nt >= 2) {
            int hp = atoi(tok[1]); if (hp < 1) hp = 1; if (hp > 500) hp = 500;
            EMIT_OP(G6S_OP_SET_HEALTH, hp & 0xFF, (hp >> 8) & 0xFF, 0);
        } else if (eq_ci(tok[0], "waypoint_offset") && nt >= 3) {
            int dx = atoi(tok[1]) / 4; if (dx < -127) dx = -127; if (dx > 127) dx = 127;
            int dy = atoi(tok[2]) / 4; if (dy < -127) dy = -127; if (dy > 127) dy = 127;
            EMIT_OP(G6S_OP_WP_OFFSET, (uint8_t)(int8_t)dx, (uint8_t)(int8_t)dy, 0);
        } else if (eq_ci(tok[0], "clear_waypoint")) {
            EMIT_OP(G6S_OP_WP_CLEAR, 0, 0, 0);
        } else if (eq_ci(tok[0], "fix_veh")) {
            EMIT_OP(G6S_OP_VEH_FIX, 0, 0, 0);
        } else if (eq_ci(tok[0], "veh_speed") && nt >= 2) {
            int sp = atoi(tok[1]); if (sp < 0) sp = 0; if (sp > 120) sp = 120;
            EMIT_OP(G6S_OP_VEH_SPEED, sp, 0, 0);
        } else if (eq_ci(tok[0], "spawn_veh") && nt >= 2) {
            int ok = 0;
            uint64_t vh = parse_veh_hash(tok[1], &ok);
            if (!ok) { snprintf(err, err_sz, "ERR: line %u unknown vehicle '%s'", line_no, tok[1]); return -1; }
            EMIT_OP(G6S_OP_SPAWN_VEH, 0, 0, 0);
            EMIT((uint32_t)(vh & 0xFFFFFFFFULL));
            EMIT((uint32_t)(vh >> 32));
        } else if (eq_ci(tok[0], "mark_pos")) {
            EMIT_OP(G6S_OP_MARK_POS, 0, 0, 0);
        } else if (eq_ci(tok[0], "wait_move") && nt >= 2) {
            int dist = atoi(tok[1]); if (dist < 1) dist = 1; if (dist > 250) dist = 250;
            int to   = (nt >= 3) ? atoi(tok[2]) : 120; if (to < 5) to = 5; if (to > 255) to = 255;
            EMIT_OP(G6S_OP_WAIT_MOVE, dist, to, 0);
        } else {
            snprintf(err, err_sz, "ERR: line %u unknown instruction '%s'", line_no, tok[0]);
            return -1;
        }
    }
    #undef EMIT_OP
    #undef EMIT

    /* Ensure program always terminates cleanly (tracks real last opcode, not immediate words!) */
    if (code_n == 0u || last_op != G6S_OP_END) {
        if (code_n >= G6S_MAX_INSNS) { snprintf(err, err_sz, "ERR: program too large for trailing END"); return -1; }
        code[code_n++] = G6S_PACK(G6S_OP_END, 0, 0, 0);
    }

    /* Resolve jump label fixups */
    for (uint32_t i = 0u; i < fixup_n; ++i) {
        int found = 0;
        for (uint32_t j = 0u; j < label_n; ++j) {
            if (eq_ci(fixups[i].label, labels[j].name)) {
                code[fixups[i].word_idx] = labels[j].pc;
                found = 1;
                break;
            }
        }
        if (!found) {
            snprintf(err, err_sz, "ERR: line %u undefined label '%s'", fixups[i].line_no, fixups[i].label);
            return -1;
        }
    }

    /* Assemble final G6SC v1 binary blob: hdr (32 B) + code[] + strtab[] */
    hdr.code_words = code_n;
    hdr.str_bytes  = str_n;
    hdr.entry_pc   = 0u;
    uint32_t payload_bytes = code_n * 4u + str_n;
    if (sizeof(hdr) + payload_bytes > G6S_MAX_PROG_BYTES) {
        snprintf(err, err_sz, "ERR: compiled script exceeds %u B", (unsigned)G6S_MAX_PROG_BYTES);
        return -1;
    }

    memcpy(out->bytes + sizeof(hdr), code, code_n * 4u);
    memcpy(out->bytes + sizeof(hdr) + code_n * 4u, strtab, str_n);
    hdr.crc32 = g6s_fnv1a(out->bytes + sizeof(hdr), payload_bytes);
    memcpy(out->bytes, &hdr, sizeof(hdr));
    out->total_bytes = (uint32_t)(sizeof(hdr) + payload_bytes);
    return 0;
}

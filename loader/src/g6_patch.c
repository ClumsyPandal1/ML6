/* SPDX-License-Identifier: MIT
 * ML6 Core — Verified Drop-In .g6patch Parser & Anti-Overlap Validator.
 */
#include "g6_patch.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim_inplace(char *s) {
    while (*s && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) s++;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) {
        s[--n] = '\0';
    }
    return s;
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int parse_hex_bytes(const char *s, uint8_t *out, size_t max_len, uint16_t *out_len) {
    size_t n = 0;
    while (*s) {
        while (*s == ' ' || *s == '\t') s++;
        if (!*s) break;
        int hi = hex_nibble(s[0]);
        int lo = s[1] ? hex_nibble(s[1]) : -1;
        if (hi < 0 || lo < 0) return -1;
        if (n >= max_len) return -1;
        out[n++] = (uint8_t)((hi << 4) | lo);
        s += 2;
    }
    if (n == 0) return -1;
    *out_len = (uint16_t)n;
    return 0;
}

static int parse_u64_strict(const char *s, uint64_t *out) {
    if (!s || !*s || *s == '-') return -1;
    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, 0);
    if (errno != 0 || end == s || *end != '\0') return -1;
    *out = (uint64_t)v;
    return 0;
}

static int parse_i64_strict(const char *s, int64_t *out) {
    if (!s || !*s) return -1;
    errno = 0;
    char *end = NULL;
    long long v = strtoll(s, &end, 0);
    if (errno != 0 || end == s || *end != '\0') return -1;
    *out = (int64_t)v;
    return 0;
}

static int parse_op(const char *op_in, uint8_t *out, size_t max_len, uint16_t *out_len,
                    char *err, size_t err_sz, unsigned line_no) {
    if (strcmp(op_in, "ret") == 0) {
        out[0] = 0xC3;
        *out_len = 1u;
        return 0;
    }
    if (strcmp(op_in, "ret0") == 0) {
        out[0] = 0x31; out[1] = 0xC0; out[2] = 0xC3;
        *out_len = 3u;
        return 0;
    }
    if (strcmp(op_in, "ret1") == 0) {
        static const uint8_t r1[6] = { 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 };
        memcpy(out, r1, 6u);
        *out_len = 6u;
        return 0;
    }
    const char *colon = strchr(op_in, ':');
    if (!colon) {
        snprintf(err, err_sz, "ERR: line %u: unknown op '%s'", line_no, op_in);
        return -1;
    }
    size_t klen = (size_t)(colon - op_in);
    const char *val = colon + 1;
    while (*val == ' ' || *val == '\t') val++;

    if (klen == 3 && strncmp(op_in, "hex", 3) == 0) {
        if (parse_hex_bytes(val, out, max_len, out_len) != 0) {
            snprintf(err, err_sz, "ERR: line %u: invalid hex payload", line_no);
            return -1;
        }
        return 0;
    }
    if (klen == 3 && strncmp(op_in, "f32", 3) == 0) {
        errno = 0;
        char *end = NULL;
        float f = strtof(val, &end);
        uint32_t fbits = 0u;
        memcpy(&fbits, &f, 4u);
        if (errno != 0 || end == val || *end != '\0' || ((fbits & 0x7F800000u) == 0x7F800000u)) {
            snprintf(err, err_sz, "ERR: line %u: invalid finite f32 '%s'", line_no, val);
            return -1;
        }
        memcpy(out, &fbits, 4u);
        *out_len = 4u;
        return 0;
    }
    if (klen == 3 && strncmp(op_in, "u32", 3) == 0) {
        uint64_t v = 0;
        if (parse_u64_strict(val, &v) != 0 || v > 0xFFFFFFFFULL) {
            snprintf(err, err_sz, "ERR: line %u: u32 out of range '%s'", line_no, val);
            return -1;
        }
        uint32_t u = (uint32_t)v;
        memcpy(out, &u, 4u);
        *out_len = 4u;
        return 0;
    }
    if (klen == 3 && strncmp(op_in, "i32", 3) == 0) {
        int64_t v = 0;
        if (parse_i64_strict(val, &v) != 0 || v < -2147483648LL || v > 2147483647LL) {
            snprintf(err, err_sz, "ERR: line %u: i32 out of range '%s'", line_no, val);
            return -1;
        }
        int32_t i = (int32_t)v;
        memcpy(out, &i, 4u);
        *out_len = 4u;
        return 0;
    }
    if (klen == 3 && strncmp(op_in, "u64", 3) == 0) {
        uint64_t v = 0;
        if (parse_u64_strict(val, &v) != 0) {
            snprintf(err, err_sz, "ERR: line %u: invalid u64 '%s'", line_no, val);
            return -1;
        }
        memcpy(out, &v, 8u);
        *out_len = 8u;
        return 0;
    }
    if (klen == 3 && strncmp(op_in, "nop", 3) == 0) {
        uint64_t cnt = 0;
        if (parse_u64_strict(val, &cnt) != 0 || cnt == 0u || cnt > max_len) {
            snprintf(err, err_sz, "ERR: line %u: nop count out of range (1..%zu)", line_no, max_len);
            return -1;
        }
        memset(out, 0x90, (size_t)cnt);
        *out_len = (uint16_t)cnt;
        return 0;
    }
    snprintf(err, err_sz, "ERR: line %u: unsupported op '%s'", line_no, op_in);
    return -1;
}

static int copy_meta_str(char *dst, size_t cap, const char *src, uint32_t *seen_mask,
                         uint32_t bit, const char *key, char *err, size_t err_sz, unsigned line_no) {
    if (*seen_mask & bit) {
        snprintf(err, err_sz, "ERR: line %u: duplicate key '%s'", line_no, key);
        return -1;
    }
    size_t len = strlen(src);
    if (len == 0 || len >= cap) {
        snprintf(err, err_sz, "ERR: line %u: '%s' empty or too long (max %zu)", line_no, key, cap - 1u);
        return -1;
    }
    memcpy(dst, src, len + 1u);
    *seen_mask |= bit;
    return 0;
}

int g6_patch_parse(const char *text, size_t text_len, const char *expected_build,
                   g6_patch_t *out, char *err, size_t err_sz) {
    memset(out, 0, sizeof(*out));
    out->bridge_slot = -1;
    if (!text || text_len == 0 || text_len > G6_PATCH_MAX_FILE) {
        snprintf(err, err_sz, "ERR: .g6patch empty or exceeds %u B", G6_PATCH_MAX_FILE);
        return -1;
    }
    if (memchr(text, '\0', text_len) != NULL) {
        snprintf(err, err_sz, "ERR: NUL byte inside .g6patch");
        return -1;
    }

    int section = 0; /* 1=[g6patch], 2=[writes] */
    uint32_t sec_seen = 0u;
    uint32_t meta_seen = 0u;
    unsigned line_no = 0u;

    size_t pos = 0u;
    while (pos < text_len) {
        line_no++;
        size_t nl = pos;
        while (nl < text_len && text[nl] != '\n') nl++;
        size_t llen = nl - pos;
        if (llen >= 512u) {
            snprintf(err, err_sz, "ERR: line %u exceeds 511 bytes", line_no);
            return -1;
        }
        char buf[512];
        memcpy(buf, text + pos, llen);
        buf[llen] = '\0';
        pos = (nl < text_len) ? (nl + 1u) : text_len;

        char *line = trim_inplace(buf);
        if (line[0] == '\0' || line[0] == '#' || line[0] == ';') continue;

        if (line[0] == '[') {
            size_t n = strlen(line);
            if (n < 3 || line[n - 1] != ']') {
                snprintf(err, err_sz, "ERR: line %u: malformed section header", line_no);
                return -1;
            }
            line[n - 1] = '\0';
            char *sname = trim_inplace(line + 1);
            if (strcmp(sname, "g6patch") == 0) {
                if (sec_seen & 1u) { snprintf(err, err_sz, "ERR: line %u: duplicate [g6patch]", line_no); return -1; }
                sec_seen |= 1u;
                section = 1;
            } else if (strcmp(sname, "writes") == 0) {
                if (sec_seen & 2u) { snprintf(err, err_sz, "ERR: line %u: duplicate [writes]", line_no); return -1; }
                sec_seen |= 2u;
                section = 2;
            } else {
                snprintf(err, err_sz, "ERR: line %u: unknown section [%s]", line_no, sname);
                return -1;
            }
            continue;
        }

        if (section == 0) {
            snprintf(err, err_sz, "ERR: line %u: key outside section", line_no);
            return -1;
        }
        char *eq = strchr(line, '=');
        if (!eq) {
            snprintf(err, err_sz, "ERR: line %u: missing '='", line_no);
            return -1;
        }
        *eq = '\0';
        char *k = trim_inplace(line);
        char *v = trim_inplace(eq + 1);

        if (section == 1) {
            if (strcmp(k, "format") == 0) {
                if (meta_seen & (1u << 0)) { snprintf(err, err_sz, "ERR: line %u: duplicate format", line_no); return -1; }
                if (strcmp(v, "1") != 0) { snprintf(err, err_sz, "ERR: unsupported .g6patch format=%s", v); return -1; }
                meta_seen |= (1u << 0);
            } else if (strcmp(k, "id") == 0) {
                if (copy_meta_str(out->id, sizeof(out->id), v, &meta_seen, 1u << 1, k, err, err_sz, line_no) != 0) return -1;
            } else if (strcmp(k, "build") == 0) {
                if (copy_meta_str(out->build, sizeof(out->build), v, &meta_seen, 1u << 2, k, err, err_sz, line_no) != 0) return -1;
            } else if (strcmp(k, "name") == 0) {
                if (copy_meta_str(out->name, sizeof(out->name), v, &meta_seen, 1u << 3, k, err, err_sz, line_no) != 0) return -1;
            } else if (strcmp(k, "author") == 0) {
                if (copy_meta_str(out->author, sizeof(out->author), v, &meta_seen, 1u << 4, k, err, err_sz, line_no) != 0) return -1;
            } else if (strcmp(k, "version") == 0) {
                if (copy_meta_str(out->version, sizeof(out->version), v, &meta_seen, 1u << 5, k, err, err_sz, line_no) != 0) return -1;
            } else if (strcmp(k, "description") == 0) {
                if (copy_meta_str(out->description, sizeof(out->description), v, &meta_seen, 1u << 6, k, err, err_sz, line_no) != 0) return -1;
            } else if (strcmp(k, "category") == 0) {
                if (copy_meta_str(out->category, sizeof(out->category), v, &meta_seen, 1u << 7, k, err, err_sz, line_no) != 0) return -1;
            } else if (strcmp(k, "toggle") == 0) {
                if (meta_seen & (1u << 8)) { snprintf(err, err_sz, "ERR: line %u: duplicate toggle", line_no); return -1; }
                if (strcmp(v, "none") == 0) out->toggle_mode = G6_PATCH_TOG_NONE;
                else if (strcmp(v, "rw") == 0) out->toggle_mode = G6_PATCH_TOG_RW;
                else if (strcmp(v, "daemon") == 0) out->toggle_mode = G6_PATCH_TOG_DAEMON;
                else { snprintf(err, err_sz, "ERR: line %u: invalid toggle '%s'", line_no, v); return -1; }
                meta_seen |= (1u << 8);
            } else if (strcmp(k, "default") == 0) {
                if (meta_seen & (1u << 9)) { snprintf(err, err_sz, "ERR: line %u: duplicate default", line_no); return -1; }
                if (strcmp(v, "off") == 0) out->default_on = 0u;
                else if (strcmp(v, "on") == 0) out->default_on = 1u;
                else { snprintf(err, err_sz, "ERR: line %u: default must be on|off", line_no); return -1; }
                meta_seen |= (1u << 9);
            } else if (strcmp(k, "module") == 0) {
                if (strcmp(v, "eboot.bin") != 0) {
                    snprintf(err, err_sz, "ERR: line %u: unsupported module '%s' (only eboot.bin)", line_no, v);
                    return -1;
                }
            } else {
                snprintf(err, err_sz, "ERR: line %u: unknown metadata key '%s'", line_no, k);
                return -1;
            }
        } else if (section == 2) {
            if (out->write_count >= G6_PATCH_MAX_WRITES) {
                snprintf(err, err_sz, "ERR: line %u: too many writes (max %u)", line_no, G6_PATCH_MAX_WRITES);
                return -1;
            }
            uint64_t rva64 = 0;
            if (parse_u64_strict(k, &rva64) != 0 || rva64 == 0u || rva64 > 0xFFFFFFFFULL) {
                snprintf(err, err_sz, "ERR: line %u: invalid RVA '%s'", line_no, k);
                return -1;
            }
            /* Split value on '|' -> op | orig=... | segment=... */
            char *parts[6];
            int nparts = 0;
            char *cur = v;
            while (cur && nparts < 6) {
                char *bar = strchr(cur, '|');
                if (bar) *bar = '\0';
                parts[nparts++] = trim_inplace(cur);
                cur = bar ? (bar + 1) : NULL;
            }
            if (cur != NULL || nparts < 3) {
                snprintf(err, err_sz, "ERR: line %u: write must have 'OP | orig=HEX | segment=text|rw'", line_no);
                return -1;
            }

            g6_patch_write_t *w = &out->writes[out->write_count];
            memset(w, 0, sizeof(*w));
            w->rva = (uint32_t)rva64;
            if (parse_op(parts[0], w->patch, sizeof(w->patch), &w->len, err, err_sz, line_no) != 0)
                return -1;

            int has_orig = 0, has_seg = 0;
            uint16_t orig_len = 0;
            for (int pi = 1; pi < nparts; ++pi) {
                char *aeq = strchr(parts[pi], '=');
                if (!aeq) {
                    snprintf(err, err_sz, "ERR: line %u: bad attribute '%s'", line_no, parts[pi]);
                    return -1;
                }
                *aeq = '\0';
                char *ak = trim_inplace(parts[pi]);
                char *av = trim_inplace(aeq + 1);
                if (strcmp(ak, "orig") == 0) {
                    if (has_orig) { snprintf(err, err_sz, "ERR: line %u: duplicate orig=", line_no); return -1; }
                    if (parse_hex_bytes(av, w->orig, sizeof(w->orig), &orig_len) != 0) {
                        snprintf(err, err_sz, "ERR: line %u: invalid orig= hex", line_no);
                        return -1;
                    }
                    has_orig = 1;
                } else if (strcmp(ak, "segment") == 0) {
                    if (has_seg) { snprintf(err, err_sz, "ERR: line %u: duplicate segment=", line_no); return -1; }
                    if (strcmp(av, "text") == 0) { w->segment = G6_PATCH_SEG_TEXT; out->has_text_writes = 1u; }
                    else if (strcmp(av, "rw") == 0) w->segment = G6_PATCH_SEG_RW;
                    else { snprintf(err, err_sz, "ERR: line %u: segment must be text|rw", line_no); return -1; }
                    has_seg = 1;
                } else {
                    snprintf(err, err_sz, "ERR: line %u: unknown attribute '%s'", line_no, ak);
                    return -1;
                }
            }
            if (!has_orig || !has_seg) {
                snprintf(err, err_sz, "ERR: line %u: missing mandatory orig= or segment=", line_no);
                return -1;
            }
            if (orig_len != w->len) {
                snprintf(err, err_sz, "ERR: line %u: orig length (%u) != patch length (%u)",
                         line_no, (unsigned)orig_len, (unsigned)w->len);
                return -1;
            }
            if ((uint64_t)w->rva + (uint64_t)w->len > 0xFFFFFFFFULL) {
                snprintf(err, err_sz, "ERR: line %u: RVA+len overflow", line_no);
                return -1;
            }
            out->write_count++;
        }
    }

    if (meta_seen != 0x3FFu) {
        snprintf(err, err_sz, "ERR: missing required [g6patch] metadata field (mask=0x%x)", meta_seen);
        return -1;
    }
    if (expected_build && strcmp(out->build, expected_build) != 0) {
        snprintf(err, err_sz, "ERR: patch '%s' targets build '%s' (expected '%s')",
                 out->id, out->build, expected_build);
        return -1;
    }
    if (out->write_count == 0u) {
        snprintf(err, err_sz, "ERR: patch '%s' has no [writes] entries", out->id);
        return -1;
    }
    if (out->toggle_mode == G6_PATCH_TOG_RW) {
        const g6_patch_write_t *w = &out->writes[0];
        if (out->write_count != 1u || w->segment != G6_PATCH_SEG_RW ||
            (w->len != 4u && w->len != 8u) || (w->rva % w->len) != 0u) {
            snprintf(err, err_sz, "ERR: patch '%s': toggle=rw requires 1 aligned 4/8-byte rw write", out->id);
            return -1;
        }
    }
    return 0;
}

static int ranges_overlap(uint64_t a_lo, uint64_t a_hi, uint64_t b_lo, uint64_t b_hi) {
    return (a_lo < b_hi && a_hi > b_lo) ? 1 : 0;
}

int g6_patch_check_overlaps(const g6_patch_t *p,
                            const g6_rva_range_t *protected_ranges, size_t n_protected,
                            const g6_patch_t *loaded, size_t n_loaded,
                            char *err, size_t err_sz) {
    for (uint32_t i = 0u; i < p->write_count; ++i) {
        uint64_t lo = p->writes[i].rva;
        uint64_t hi = lo + p->writes[i].len;

        /* Protected loader / hook / cave / community regions */
        for (size_t r = 0; r < n_protected; ++r) {
            if (ranges_overlap(lo, hi, protected_ranges[r].start, protected_ranges[r].end)) {
                snprintf(err, err_sz, "ERR: '%s' write 0x%x overlaps protected '%s' [0x%x,0x%x)",
                         p->id, p->writes[i].rva, protected_ranges[r].label,
                         protected_ranges[r].start, protected_ranges[r].end);
                return -1;
            }
        }
        /* Self-overlap within same .g6patch */
        for (uint32_t j = i + 1u; j < p->write_count; ++j) {
            uint64_t jlo = p->writes[j].rva;
            uint64_t jhi = jlo + p->writes[j].len;
            if (ranges_overlap(lo, hi, jlo, jhi)) {
                snprintf(err, err_sz, "ERR: '%s' self-overlapping writes at 0x%x and 0x%x",
                         p->id, p->writes[i].rva, p->writes[j].rva);
                return -1;
            }
        }
        /* Overlap with any other already-loaded .g6patch */
        for (size_t k = 0; k < n_loaded; ++k) {
            if (loaded[k].id[0] == '\0' || strcmp(loaded[k].id, p->id) == 0) continue;
            for (uint32_t j = 0u; j < loaded[k].write_count; ++j) {
                uint64_t jlo = loaded[k].writes[j].rva;
                uint64_t jhi = jlo + loaded[k].writes[j].len;
                if (ranges_overlap(lo, hi, jlo, jhi)) {
                    snprintf(err, err_sz, "ERR: '%s' write 0x%x conflicts with loaded patch '%s'",
                             p->id, p->writes[i].rva, loaded[k].id);
                    return -1;
                }
            }
        }
    }
    return 0;
}

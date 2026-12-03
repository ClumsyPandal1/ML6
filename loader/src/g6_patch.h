/* SPDX-License-Identifier: MIT
 * ML6 Core — Verified Drop-In .g6patch Parser & Anti-Overlap Validator.
 * Pure C11 (zero PS5-only headers) so it can be unit-tested directly on host.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <gta6/memory_map.h>

#define G6_PATCH_MAX_FILE       (64u * 1024u)
#define G6_PATCH_MAX_WRITES     32u
#define G6_PATCH_MAX_BYTES      128u
#define G6_PATCH_MAX_LOADED     16u

#define G6_PATCH_SEG_TEXT       1u
#define G6_PATCH_SEG_RW         2u

#define G6_PATCH_TOG_NONE       0u
#define G6_PATCH_TOG_RW         1u
#define G6_PATCH_TOG_DAEMON     2u

typedef struct {
    uint32_t rva;
    uint16_t len;
    uint8_t  segment;                   /* G6_PATCH_SEG_TEXT or G6_PATCH_SEG_RW */
    uint8_t  pad;
    uint8_t  orig[G6_PATCH_MAX_BYTES];
    uint8_t  patch[G6_PATCH_MAX_BYTES];
} g6_patch_write_t;

typedef struct {
    char             id[32];
    char             build[32];
    char             name[48];
    char             author[32];
    char             version[16];
    char             description[80];
    char             category[16];
    uint8_t          toggle_mode;       /* G6_PATCH_TOG_* */
    uint8_t          default_on;        /* 0 or 1 */
    uint8_t          applied;           /* 1 if currently patched in target memory */
    uint8_t          has_text_writes;   /* 1 if any write targets segment=text */
    int8_t           bridge_slot;       /* 8..11 if registered in G6SB, else -1 */
    uint8_t          pad[3];
    uint32_t         bridge_owner;      /* G6SB owner_tag nonce */
    uint32_t         bridge_gen;        /* G6SB slot generation */
    uint32_t         write_count;
    g6_patch_write_t writes[G6_PATCH_MAX_WRITES];
} g6_patch_t;

typedef struct {
    uint32_t start;
    uint32_t end; /* exclusive */
    const char *label;
} g6_rva_range_t;

/* Parse and structurally validate a .g6patch text buffer for expected_build (e.g. "PPSA38500_01002001").
 * Returns 0 on success, -1 on error (with human-readable reason in err). */
int g6_patch_parse(const char *text, size_t text_len, const char *expected_build,
                   g6_patch_t *out, char *err, size_t err_sz);

/* Verify a parsed patch does not overlap any protected range, internal write, or already-loaded patch.
 * Returns 0 if completely clear, -1 on conflict (reason in err). */
int g6_patch_check_overlaps(const g6_patch_t *p,
                            const g6_rva_range_t *protected_ranges, size_t n_protected,
                            const g6_patch_t *loaded, size_t n_loaded,
                            char *err, size_t err_sz);

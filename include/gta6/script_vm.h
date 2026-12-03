/* SPDX-License-Identifier: MIT
 * ML6 SDK — No-Compiler Drop-In Script VM ABI (G6SC v1).
 *
 * Lets users drop plain-text `.g6s` scripts into `/data/gta6_mods/scripts/` (or USB
 * `gta6_mods/scripts/`, or push live via `gta6_push.py script`) with ZERO C compiler.
 *
 * The loader compiles `.g6s` text into compact verified bytecode (`loader/src/g6_script.c`)
 * and delivers it into `vice_script_vm.g6mod`'s RW mailbox (`G6S_MBOX_MAGIC`).
 * All waits (`WAIT_MS`) live in per-script context structs and execute on GTA VI's native
 * script-thread stack — zero stack switching, zero raw RVA execution, 256 insns/tick cap.
 */
#pragma once
#include <stdint.h>

#define G6S_PROG_MAGIC          0x43533647u /* "G6SC" */
#define G6S_PROG_VERSION        1u

/* 16-byte mailbox signature scanned by loader inside vice_script_vm's 16 KiB RW slice */
#define G6S_MBOX_MAGIC0         0x56533647u /* "G6SV" */
#define G6S_MBOX_MAGIC1         0x424D5F4Du /* "M_MB" */
#define G6S_MBOX_MAGIC2         0x565F584Fu /* "OX_V" */
#define G6S_MBOX_MAGIC3         0x00003130u /* "01\0\0" */
#define G6S_MBOX_SIG_LO         ((uint64_t)G6S_MBOX_MAGIC0 | ((uint64_t)G6S_MBOX_MAGIC1 << 32))

#define G6S_MAX_SCRIPTS         4u
#define G6S_MAX_INSNS           192u  /* 192 * 4 = 768 B per script */
#define G6S_MAX_STRTAB          512u  /* 512 B string table per script */
#define G6S_MAX_PROG_BYTES      (32u + G6S_MAX_INSNS * 4u + G6S_MAX_STRTAB) /* 1312 B */
#define G6S_MAX_STEPS_PER_TICK  256u
#define G6S_NUM_REGS            8u

/* Program flags */
#define G6S_FLAG_AUTOSTART      (1u << 0) /* run once automatically when loaded */
#define G6S_FLAG_LOOP           (1u << 1) /* restart from entry_pc on END */

/* Fixed 32-bit instruction packing: op:8 | a:8 | b:8 | c:8 */
#define G6S_PACK(op, a, b, c) \
    (((uint32_t)(uint8_t)(op)) | ((uint32_t)(uint8_t)(a) << 8) | \
     ((uint32_t)(uint8_t)(b) << 16) | ((uint32_t)(uint8_t)(c) << 24))
#define G6S_OP(w)  ((uint8_t)((w) & 0xFFu))
#define G6S_A(w)   ((uint8_t)(((w) >> 8) & 0xFFu))
#define G6S_B(w)   ((uint8_t)(((w) >> 16) & 0xFFu))
#define G6S_C(w)   ((uint8_t)(((w) >> 24) & 0xFFu))

/* Verified safe opcode set (NO arbitrary memory/RVA execution) */
enum {
    G6S_OP_END          = 0x00u, /* stop script cleanly */
    G6S_OP_NOP          = 0x01u,
    G6S_OP_LDI          = 0x02u, /* r[a] = next_word (imm32 int or float bits) */
    G6S_OP_MOV          = 0x03u, /* r[a] = r[b] */
    G6S_OP_ADD          = 0x04u, /* r[a] = (i32)r[b] + (i32)r[c] */
    G6S_OP_SUB          = 0x05u, /* r[a] = (i32)r[b] - (i32)r[c] */
    G6S_OP_MUL          = 0x06u, /* r[a] = (i32)r[b] * (i32)r[c] */
    G6S_OP_DIV          = 0x07u, /* r[a] = (r[c]!=0) ? (i32)r[b]/(i32)r[c] : 0 */
    G6S_OP_CMPLT        = 0x08u, /* r[a] = ((i32)r[b] < (i32)r[c]) ? 1 : 0 */
    G6S_OP_CMPEQ        = 0x09u, /* r[a] = (r[b] == r[c]) ? 1 : 0 */
    G6S_OP_JMP          = 0x0Au, /* pc = next_word */
    G6S_OP_JZ           = 0x0Bu, /* if (r[a] == 0) pc = next_word */
    G6S_OP_JNZ          = 0x0Cu, /* if (r[a] != 0) pc = next_word */
    G6S_OP_WAIT_MS      = 0x0Du, /* sleep r[a] ms (or imm32 ms if a==0xFF) on game_time_ms */
    G6S_OP_YIELD        = 0x0Eu, /* yield until next script tick */

    /* UI & Audio */
    G6S_OP_TOAST        = 0x10u, /* title=str[a<<2], body=str[b<<2], dur_tenths=c (0.1s..25.5s) */
    G6S_OP_SOUND        = 0x11u, /* play_sound_fe(next_word, "FRONTEND_MENU_SOUNDS") */
    G6S_OP_RUMBLE       = 0x12u, /* set_pad_shake(a*10 ms, b) */
    G6S_OP_HUD_BANNER   = 0x13u, /* show DIN-vector bottom-center HUD banner str[a<<2] (clipped to 28 chars) for b*5 ticks */

    /* World & Gameplay Natives (strictly whitelisted) */
    G6S_OP_SET_WANTED   = 0x20u, /* set_wanted_level(a if b==0 else r[a]) */
    G6S_OP_GET_WANTED   = 0x21u, /* r[a] = get_wanted_level() */
    G6S_OP_SET_WEATHER  = 0x22u, /* set_weather_type(next_word, 0.0f) */
    G6S_OP_SET_CLOCK    = 0x23u, /* set_clock_time(a, b, c) */
    G6S_OP_SET_TSCALE   = 0x24u, /* set_time_scale(f32_from_bits(next_word)) */
    G6S_OP_SET_HEALTH   = 0x25u, /* set_entity_health(player, a | (b<<8)) */
    G6S_OP_WP_OFFSET    = 0x26u, /* set_new_waypoint(player.x + (i8)a*4, player.y + (i8)b*4, player.z) */
    G6S_OP_WP_CLEAR     = 0x27u, /* clear_waypoint() */
    G6S_OP_VEH_FIX      = 0x28u, /* fix current vehicle deformation */
    G6S_OP_VEH_SPEED    = 0x29u, /* set current vehicle forward speed to (float)a */
    G6S_OP_SPAWN_VEH    = 0x2Au, /* queue vehicle spawn: next 2 words = lo32, hi32 Murmur3 hash */
    G6S_OP_MARK_POS     = 0x2Bu, /* save current player position into script anchor (x,y,z) */
    G6S_OP_WAIT_MOVE    = 0x2Cu, /* wait until player moves >= (float)a meters from saved anchor (timeout b sec) */
    G6S_OP_LOG          = 0x2Du  /* api->log(str[a<<2]) */
};

typedef struct {
    uint32_t magic;         /* +0x00: G6S_PROG_MAGIC ("G6SC") */
    uint16_t version;       /* +0x04: G6S_PROG_VERSION (1) */
    uint16_t flags;         /* +0x06: G6S_FLAG_* */
    uint32_t code_words;    /* +0x08: number of uint32_t words in code[] (<= G6S_MAX_INSNS) */
    uint32_t str_bytes;     /* +0x0C: number of bytes in strtab[] (<= G6S_MAX_STRTAB) */
    uint32_t crc32;         /* +0x10: FNV-1a 32 checksum over code[] + strtab[] */
    uint32_t hotkey_hold;   /* +0x14: G6_BTN_* hold mask (0 = none) */
    uint32_t hotkey_press;  /* +0x18: G6_BTN_* press mask (0 = none) */
    uint32_t entry_pc;      /* +0x1C: start word index (0) */
} g6s_prog_hdr_t;           /* 32 bytes */

/* Loader -> vice_script_vm mailbox embedded inside plugin RW slice */
typedef struct {
    uint32_t          magic[4];         /* G6S_MBOX_MAGIC0..3 */
    volatile uint32_t seq;              /* bumped LAST by loader after writing staging */
    volatile uint32_t ack_seq;          /* updated by VM after commit/reject */
    volatile uint32_t last_status;      /* 0=OK, non-zero=reject reason */
    volatile uint32_t cmd;              /* 1=LOAD_SLOT, 2=CLEAR_SLOT, 3=RUN_SLOT */
    uint32_t          target_slot;      /* 0..G6S_MAX_SCRIPTS-1 */
    uint32_t          loaded_mask;      /* bitmask of populated script slots */
    uint32_t          running_mask;     /* bitmask of actively executing slots */
    uint32_t          reserved;
    char              staging_name[32]; /* script display name */
    uint32_t          staging_bytes;    /* total bytes in staging[] */
    uint8_t           staging[G6S_MAX_PROG_BYTES]; /* 1312 B */
} g6s_mailbox_t;

#ifdef __cplusplus
static_assert(sizeof(g6s_prog_hdr_t) == 32u, "g6s_prog_hdr_t size mismatch");
#else
_Static_assert(sizeof(g6s_prog_hdr_t) == 32u, "g6s_prog_hdr_t size mismatch");
#endif

static inline uint32_t g6s_fnv1a(const uint8_t *data, uint32_t len) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0u; i < len; ++i) {
        h ^= data[i];
        h *= 16777619u;
    }
    return h;
}

/* SPDX-License-Identifier: MIT
 * ML6 SDK — Plugin ABI & Runtime API for GTA VI PS5 (.g6mod plugins).
 *
 * Modders write normal freestanding C code (string literals, floats, switch tables,
 * and static globals are automatically relocated into clean RW BSS by ML6 Core,
 * while .text lives in a verified ptrace-free DMAP XOM code cave).
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define G6MOD_MAGIC         0x47364D44u /* "G6MD" */
#define G6MOD_ABI_VERSION   1u
#define G6MOD_TITLE_ID      "PPSA38500"
#define G6MOD_TITLE_BUILD   0x01002001u /* v01.002.001 */

/* PS5 DualSense button bitmasks (ScePadData.buttons @ +0x00) */
#define G6_BTN_L3           0x00000002u
#define G6_BTN_R3           0x00000004u
#define G6_BTN_OPTIONS      0x00000008u
#define G6_BTN_UP           0x00000010u
#define G6_BTN_RIGHT        0x00000020u
#define G6_BTN_DOWN         0x00000040u
#define G6_BTN_LEFT         0x00000080u
#define G6_BTN_DPAD         (G6_BTN_UP | G6_BTN_RIGHT | G6_BTN_DOWN | G6_BTN_LEFT)
#define G6_BTN_L2           0x00000100u
#define G6_BTN_R2           0x00000200u
#define G6_BTN_L1           0x00000400u
#define G6_BTN_R1           0x00000800u
#define G6_BTN_TRIANGLE     0x00001000u
#define G6_BTN_CIRCLE       0x00002000u
#define G6_BTN_CROSS        0x00004000u
#define G6_BTN_SQUARE       0x00008000u
#define G6_BTN_TOUCHPAD     0x00100000u

/* RAGE 9 16-byte entity handle (NEVER 32-bit like GTA V) */
typedef struct {
    uint64_t lo;
    uint64_t hi;
} gta6_handle_t;

typedef struct {
    void    *args;
    void    *ret;
    int32_t  arg_count;
    int32_t  pad;
} rage9_native_ctx_t;

/* Per-frame DualSense input snapshot passed to plugin on_pad() */
typedef struct {
    uint32_t buttons;       /* current held bitmask (G6_BTN_*) */
    uint32_t prev_buttons;  /* previous frame held bitmask */
    uint32_t pressed;       /* rising-edge newly pressed buttons */
    uint32_t suppress_mask; /* OR bits here to swallow buttons from GTA VI */
    uint8_t  lx, ly;        /* Left stick  (0..255, center ~128) */
    uint8_t  rx, ry;        /* Right stick (0..255, center ~128) */
    uint8_t  l2, r2;        /* Analog triggers (0..255) */
    uint8_t  connected;     /* 1 = DualSense active, 0 = sleeping/disconnected */
    uint8_t  pad;
    uint32_t pad_frame;     /* monotonic pad-thread frame counter */
} gta6_pad_t;

/* Per-tick script-thread snapshot passed to plugin on_tick() (~30/60 Hz) */
typedef struct {
    uint64_t local_ped;     /* live CPed* (0 if not in Story Mode) */
    uint32_t script_frame;  /* monotonic script-thread tick counter */
    uint32_t game_frame;    /* fwTimer::sm_gameFrameCount (freezes while paused) */
    uint32_t game_time_ms;  /* fwTimer::sm_gameTimeInMilliseconds */
    uint32_t paused;        /* 1 if code/user/system paused */
    int32_t  ped_dead;      /* 1 if local player is dying/dead (lifeState 5 or 6) */
    uint32_t reserved;
} gta6_frame_t;

/* Shared engine API table populated by ML6 Hub */
typedef struct gta6_api_s {
    uint32_t abi_version;
    uint32_t title_build;
    uint64_t eboot_base;

    /* RAGE 9 native invocation (call ONLY from on_init / on_tick / on_unload on script thread) */
    void     (*nat_out)(uint32_t rva, void *args, void *ret);
    uint64_t (*nat)(uint32_t rva, void *args);
    uint64_t (*nat1)(uint32_t rva, uint64_t a0);

    /* Direct engine helpers (safe on script thread) */
    void     (*play_sound_fe)(uint32_t sound_hash, const char *soundset_str);
    void     (*create_object_raw)(uint64_t model_hash, const float pos3[3]);

    /* Script-thread-only: toast_show_bits and toast_dismiss share mutable staging. */
    /* Shared OEM Rockstar Type 1 Toast (channel 1, auto-resolved parent 0xb6f1fdc2) */
    /* dur_f32_bits: IEEE-754 float bits (0xBF800000 = -1.0f persistent, >0 = timed auto-fade) */
    uint32_t (*toast_show_bits)(const char *title, const char *body, uint32_t dur_f32_bits);
    void     (*toast_dismiss)(void);

    /* Direct memory readers assume valid live game state, not safe before game init.
     * Pointer checks do not pin engine objects or protect their lifetime. */
    uint32_t (*is_paused)(void);
    uint32_t (*game_frame)(void);
    uint64_t (*local_ped)(void);
    int      (*is_ped_dead)(uint64_t ped_ptr);

    /* Live in-game debug log ring buffer (view on PC via: gta6_push.py <IP> logs) */
    void     (*log)(const char *msg);

    /* Freestanding libc helpers provided by Hub (zero external linking needed) */
    void    *(*memcpy_fn)(void *dst, const void *src, size_t n);
    void    *(*memset_fn)(void *dst, int c, size_t n);
    void    *(*memmove_fn)(void *dst, const void *src, size_t n);
} gta6_api_t;

/* Plugin entry descriptor exported as `g6mod_desc` by every .g6mod.
 * `description` (at +0x40) is optional and backwards-compatible with 64-byte v1 plugins;
 * when set, it appears in the right-hand info panel of Pause -> Settings -> MODS on hover. */
#define G6MOD_DESC_MIN_SIZE 64u

typedef struct {
    uint32_t    magic;
    uint32_t    abi_version;
    const char *name;
    const char *version;
    const char *author;
    int  (*on_init)(const gta6_api_t *api, void **ctx);
    void (*on_pad)(const gta6_api_t *api, gta6_pad_t *pad, void *ctx);
    void (*on_tick)(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx);
    void (*on_unload)(const gta6_api_t *api, void *ctx);
    const char *description; /* optional short description + controls shown in Settings -> MODS */
} g6mod_desc_t;

/* Convenience wrapper converting float seconds -> IEEE-754 bits (zero SSE ABI mismatch with Hub) */
static inline uint32_t gta6_toast_show(const gta6_api_t *api, const char *title, const char *body, float duration_sec) {
    uint32_t bits = 0u;
    __builtin_memcpy(&bits, &duration_sec, sizeof(bits));
    return api->toast_show_bits(title, body, bits);
}

/* Hub-level UI Focus Lock (zero ABI break — reads Hub header @ G6_HUB_BSS_RVA + 0x40).
 * ui_owner_slot stores address-derived tokens for SDK menus; 0 = free, 0xFF = Mod Loader.
 * Menus must recheck ownership because the Mod Loader can take focus. */
static inline volatile uint32_t *g6_ui_owner_ptr(const gta6_api_t *api) {
#ifdef G6_HUB_BSS_RVA
    return (volatile uint32_t *)(uintptr_t)(api->eboot_base + G6_HUB_BSS_RVA + 0x40u);
#else
    return (volatile uint32_t *)(uintptr_t)(api->eboot_base + 0x0E0AC000u + 0x40u);
#endif
}

static inline uint32_t g6_ui_owner(const gta6_api_t *api) {
    return __atomic_load_n(g6_ui_owner_ptr(api), __ATOMIC_ACQUIRE);
}

static inline int g6_ui_is_owner(const gta6_api_t *api, uint32_t owner_id) {
    return owner_id != 0u && g6_ui_owner(api) == owner_id;
}

static inline int g6_ui_is_busy(const gta6_api_t *api) {
    return g6_ui_owner(api) != 0u;
}

static inline int g6_ui_try_acquire(const gta6_api_t *api, uint32_t owner_id) {
    uint32_t expected = 0u;
    return __atomic_compare_exchange_n(g6_ui_owner_ptr(api), &expected, owner_id,
                                       0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE) ? 1 : 0;
}

static inline void g6_ui_release(const gta6_api_t *api, uint32_t owner_id) {
    uint32_t expected = owner_id;
    __atomic_compare_exchange_n(g6_ui_owner_ptr(api), &expected, 0u,
                                0, __ATOMIC_RELEASE, __ATOMIC_RELAXED);
}

#ifdef __cplusplus
static_assert(sizeof(g6mod_desc_t) == 72u, "g6mod_desc_t size mismatch");
static_assert(__builtin_offsetof(g6mod_desc_t, description) == G6MOD_DESC_MIN_SIZE,
              "g6mod_desc_t::description must sit at +64 for v1 ABI compatibility");
#define G6MOD_EXTERN_C extern "C"
#else
_Static_assert(sizeof(g6mod_desc_t) == 72u, "g6mod_desc_t size mismatch");
_Static_assert(__builtin_offsetof(g6mod_desc_t, description) == G6MOD_DESC_MIN_SIZE,
               "g6mod_desc_t::description must sit at +64 for v1 ABI compatibility");
#define G6MOD_EXTERN_C
#endif

#define G6MOD_DEFINE(...)                                                                 \
    G6MOD_EXTERN_C __attribute__((visibility("default"), used))                           \
    const g6mod_desc_t g6mod_desc = {                                                     \
        .magic = G6MOD_MAGIC,                                                             \
        .abi_version = G6MOD_ABI_VERSION,                                                 \
        __VA_ARGS__                                                                       \
    }

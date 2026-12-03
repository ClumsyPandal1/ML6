/* SPDX-License-Identifier: MIT
 * ML6 SDK — Drop-In OEM Rockstar Type 1 Menu Builder for .g6mod Plugins (v1.2).
 *
 * Improvements:
 *   - Hub UI lease: plugin menus yield when the Mod Loader takes focus
 *   - Atomic packed (exec_idx, dir) handoff between Pad thread and Script thread
 *   - Supports single-button triggers (hold_btn == 0) and modifier + trigger-edge matching (additional buttons are allowed)
 *   - Automatic close + UI lease release on pause, death, lost ped, or g6_menu_close_with_toast()
 */
#pragma once
#include <stdint.h>
#include <gta6/plugin.h>
#include <gta6/natives.h>

#define G6_MENU_MAX_ITEMS   12u
#define G6_MENU_BUF_SIZE    512u

typedef struct {
    const char *label;
    const char *(*get_val)(void *user);
    void        (*on_exec)(int dir, void *user); /* dir: 0=Cross, -1=Left, +1=Right */
} g6_menu_item_t;

typedef struct {
    const char           *title;
    const char           *footer;
    const g6_menu_item_t *items;
    uint32_t              item_count;
    void                 *user;

    uint32_t              toggle_hold;  /* 0 for single-button toggle */
    uint32_t              toggle_press;

    volatile uint32_t     open;
    volatile uint32_t     sel;
    volatile uint32_t     dirty;        /* 1 = redraw, 2 = close */
    volatile uint32_t     pending_cmd;  /* packed: low16 = idx+1, high16 = dir+2 (1=-1,2=0,3=+1) */
    volatile uint32_t     pending_sfx;
    uint32_t              owner_id;     /* non-zero unique Hub UI lease token derived from menu addr */
    const gta6_api_t     *api;
    char                  buf[G6_MENU_BUF_SIZE];
} g6_menu_t;

static inline char *g6_menu_append(char *p, char *end, const char *s) {
    if (!s) return p;
    while (*s && p < end) *p++ = *s++;
    return p;
}

static inline void g6_menu_init(g6_menu_t *m, const char *title, const char *footer,
                                const g6_menu_item_t *items, uint32_t count,
                                uint32_t hold_btn, uint32_t press_btn, void *user) {
    m->title        = title;
    m->footer       = footer;
    m->items        = items;
    m->item_count   = (count <= G6_MENU_MAX_ITEMS) ? count : G6_MENU_MAX_ITEMS;
    m->user         = user;
    m->toggle_hold  = hold_btn;
    m->toggle_press = press_btn;
    __atomic_store_n(&m->pending_cmd, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&m->open, 0u, __ATOMIC_RELEASE);
    m->sel          = 0u;
    m->dirty        = 0u;
    __atomic_store_n(&m->pending_sfx, 0u, __ATOMIC_RELEASE);
    /* Unique owner token: the low 32 address bits, kept outside the reserved 0..0xFF range.
     * Never OR in a low bit: plugin slots are 16 KiB apart, so forcing bit 16 made menus at the
     * same offset in slots N and N+4 share one token (and thus both own the screen). */
    uint32_t tok    = (uint32_t)(uintptr_t)m;
    m->owner_id     = (tok > 0xFFu) ? tok : (tok | 0x80000000u);
    m->api          = NULL;
}

static inline int g6_menu_blocked(const gta6_api_t *api) {
    uint64_t ped = api->local_ped();
    return api->is_paused() || ped == 0u || api->is_ped_dead(ped);
}

static inline void g6_menu_force_close(g6_menu_t *m) {
    __atomic_store_n(&m->pending_cmd, 0u, __ATOMIC_RELEASE);
    if (__atomic_load_n(&m->open, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&m->open, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&m->dirty, 2u, __ATOMIC_RELEASE);
    }
}

/* Safe helper for callbacks that want to close the menu AND immediately show a feedback toast */
static inline void g6_menu_close_with_toast(g6_menu_t *m, const gta6_api_t *api,
                                            const char *title, const char *body, float dur_sec) {
    __atomic_store_n(&m->pending_cmd, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&m->open, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&m->dirty, 0u, __ATOMIC_RELEASE);
    g6_ui_release(api, m->owner_id);
    if (g6_ui_owner(api) == 0u)
        gta6_toast_show(api, title, body, dur_sec);
}

/* Call from plugin on_unload() to safely release UI lease and dismiss only if owned */
static inline void g6_menu_unload(g6_menu_t *m, const gta6_api_t *api) {
    if (!m || !api) return;
    int owned = g6_ui_is_owner(api, m->owner_id);
    __atomic_store_n(&m->pending_cmd, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&m->pending_sfx, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&m->open, 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&m->dirty, 0u, __ATOMIC_RELEASE);
    if (owned) {
        api->toast_dismiss();
        g6_ui_release(api, m->owner_id);
    }
}

/* Call from plugin on_pad() */
static inline void g6_menu_pad(g6_menu_t *m, gta6_pad_t *pad) {
    /* api is published by the first g6_menu_tick(): without it the UI lease cannot be acquired */
    const gta6_api_t *api = __atomic_load_n(&m->api, __ATOMIC_ACQUIRE);
    if (!api || !pad->connected || m->item_count == 0u) return;
    if (g6_menu_blocked(api)) { g6_menu_force_close(m); return; }

    /* If another menu or Hub Mod Manager holds UI focus, ignore all inputs */
    uint32_t owner = g6_ui_owner(api);
    if (owner != 0u && owner != m->owner_id) {
        if (__atomic_load_n(&m->open, __ATOMIC_ACQUIRE)) g6_menu_force_close(m);
        return;
    }

    int hold_ok = (m->toggle_hold == 0u) || ((pad->buttons & m->toggle_hold) == m->toggle_hold);
    if (hold_ok && (pad->pressed & m->toggle_press)) {
        uint32_t is_open = __atomic_load_n(&m->open, __ATOMIC_ACQUIRE);
        if (!is_open) {
            if (!g6_ui_try_acquire(api, m->owner_id)) return;
            __atomic_store_n(&m->open, 1u, __ATOMIC_RELEASE);
            __atomic_store_n(&m->dirty, 1u, __ATOMIC_RELEASE);
            __atomic_store_n(&m->pending_sfx, G6_SND_MENU_ENTER, __ATOMIC_RELEASE);
        } else {
            __atomic_store_n(&m->pending_cmd, 0u, __ATOMIC_RELEASE);
            __atomic_store_n(&m->open, 0u, __ATOMIC_RELEASE);
            __atomic_store_n(&m->dirty, 2u, __ATOMIC_RELEASE);
            __atomic_store_n(&m->pending_sfx, G6_SND_MENU_CLOSE, __ATOMIC_RELEASE);
        }
        pad->suppress_mask |= (m->toggle_hold | m->toggle_press);
        return;
    }

    if (!__atomic_load_n(&m->open, __ATOMIC_ACQUIRE)) return;

    uint32_t sel = __atomic_load_n(&m->sel, __ATOMIC_ACQUIRE);
    if (pad->pressed & (G6_BTN_UP | G6_BTN_DOWN)) {
        uint32_t s = sel + ((pad->pressed & G6_BTN_DOWN) ? 1u : (m->item_count - 1u));
        __atomic_store_n(&m->sel, (s >= m->item_count) ? (s - m->item_count) : s, __ATOMIC_RELEASE);
        __atomic_store_n(&m->dirty, 1u, __ATOMIC_RELEASE);
        __atomic_store_n(&m->pending_sfx, G6_SND_MENU_NAV, __ATOMIC_RELEASE);
    } else if (pad->pressed & (G6_BTN_LEFT | G6_BTN_RIGHT)) {
        if (m->items[sel].get_val != NULL) {
            uint32_t denc = (pad->pressed & G6_BTN_LEFT) ? 1u : 3u;
            __atomic_store_n(&m->pending_cmd, ((sel + 1u) & 0xFFFFu) | (denc << 16), __ATOMIC_RELEASE);
            __atomic_store_n(&m->pending_sfx, G6_SND_MENU_NAV, __ATOMIC_RELEASE);
        }
    } else if (pad->pressed & G6_BTN_CROSS) {
        __atomic_store_n(&m->pending_cmd, ((sel + 1u) & 0xFFFFu) | (2u << 16), __ATOMIC_RELEASE);
        __atomic_store_n(&m->pending_sfx, G6_SND_MENU_ENTER, __ATOMIC_RELEASE);
    } else if (pad->pressed & (G6_BTN_CIRCLE | G6_BTN_OPTIONS)) {
        __atomic_store_n(&m->pending_cmd, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&m->open, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&m->dirty, 2u, __ATOMIC_RELEASE);
        __atomic_store_n(&m->pending_sfx, G6_SND_MENU_CLOSE, __ATOMIC_RELEASE);
    }
    pad->suppress_mask |= (G6_BTN_DPAD | G6_BTN_CROSS | G6_BTN_CIRCLE);
}

/* Call from plugin on_tick() */
static inline void g6_menu_tick(g6_menu_t *m, const gta6_api_t *api) {
    __atomic_store_n(&m->api, api, __ATOMIC_RELEASE);
    if (g6_menu_blocked(api)) g6_menu_force_close(m);
    if (!g6_ui_is_owner(api, m->owner_id)) {
        __atomic_store_n(&m->open, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&m->pending_cmd, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&m->pending_sfx, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&m->dirty, 0u, __ATOMIC_RELEASE);
        return; /* Focus was taken: never dismiss the new owner's toast. */
    }

    uint32_t sfx = __atomic_exchange_n(&m->pending_sfx, 0u, __ATOMIC_ACQ_REL);
    if (sfx) {
        api->play_sound_fe(sfx, "FRONTEND_MENU_SOUNDS");
    }

    uint32_t cmd = __atomic_exchange_n(&m->pending_cmd, 0u, __ATOMIC_ACQ_REL);
    if (cmd && __atomic_load_n(&m->open, __ATOMIC_ACQUIRE) &&
        g6_ui_is_owner(api, m->owner_id) && !g6_menu_blocked(api)) {
        uint32_t idx = (cmd & 0xFFFFu) - 1u;
        int32_t  dir = (int32_t)(cmd >> 16) - 2;
        if (idx < m->item_count && m->items[idx].on_exec) {
            m->items[idx].on_exec(dir, m->user);
            if (__atomic_load_n(&m->open, __ATOMIC_ACQUIRE))
                __atomic_store_n(&m->dirty, 1u, __ATOMIC_RELEASE);
        }
    }

    uint32_t d = __atomic_exchange_n(&m->dirty, 0u, __ATOMIC_ACQ_REL);
    if (!d) return;

    if (d == 2u || !__atomic_load_n(&m->open, __ATOMIC_ACQUIRE)) {
        if (g6_ui_owner(api) == m->owner_id) {
            api->toast_dismiss();
            g6_ui_release(api, m->owner_id);
        }
        return;
    }

    uint32_t sel = __atomic_load_n(&m->sel, __ATOMIC_ACQUIRE);
    char *p = m->buf;
    char *end = m->buf + sizeof(m->buf) - 1u;
    for (uint32_t i = 0u; i < m->item_count; ++i) {
        p = g6_menu_append(p, end, (i == sel) ? "> " : "  ");
        p = g6_menu_append(p, end, m->items[i].label);
        if (m->items[i].get_val) {
            p = g6_menu_append(p, end, m->items[i].get_val(m->user));
        }
        if (i + 1u < m->item_count || m->footer) {
            p = g6_menu_append(p, end, "\n");
        }
    }
    if (m->footer) p = g6_menu_append(p, end, m->footer);
    *p = '\0';

    if (g6_ui_is_owner(api, m->owner_id))
        gta6_toast_show(api, m->title, m->buf, -1.0f);
}

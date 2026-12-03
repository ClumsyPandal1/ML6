#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_new_mod.py — GTA VI PS5 (.g6mod) plugin project generator.

Creates a compilable plugin skeleton.

Usage:
  python3 gta6_new_mod.py my_cool_mod --author ClumsyPandali
  python3 gta6_new_mod.py my_cool_mod --settings --author ClumsyPandali   # Hub v7 Settings -> MODS template
  cd my_cool_mod && make && make push PS5_HOST=192.168.1.50
"""
import argparse
import re
import sys
from pathlib import Path

SDK_ROOT = Path(__file__).resolve().parent.parent

# Windows refuses to create e.g. con.c or com1.c
WINDOWS_RESERVED = {"con", "prn", "aux", "nul"} | {f"{d}{n}" for d in ("com", "lpt") for n in range(1, 10)}

TEMPLATE_C = '''/* SPDX-License-Identifier: MIT
 * {mod_name} — GTA VI PS5 Plugin (.g6mod) built with ML6 SDK.
 *
 * String literals, floats and statics are fine here: the loader splits .text into an
 * execute-only cave and .rodata/.data/.bss into the slot's RW memory.
 */
#include <gta6/sdk.h>

typedef struct {{
    g6_menu_t menu;
    uint32_t  hello_count;
    char      count_buf[12];
}} my_mod_state_t;

static my_mod_state_t g_st;

static const char *get_count(void *user) {{
    my_mod_state_t *st = (my_mod_state_t *)user;
    g6_u32_to_str(st->count_buf, st->hello_count);
    return st->count_buf;
}}

/* Runs on the script thread, so natives are safe here. dir: 0=Cross, -1=Left, +1=Right */
static void do_hello(int dir, void *user) {{
    (void)dir;
    my_mod_state_t *st = (my_mod_state_t *)user;
    st->hello_count++;
    st->menu.api->log("[{mod_name}] Hello Vice City");
}}

static const g6_menu_item_t g_items[] = {{
    {{ "Say Hello: ", get_count, do_hello }},
}};

static int on_init(const gta6_api_t *api, void **ctx) {{
    api->memset_fn(&g_st, 0, sizeof(g_st));
    *ctx = &g_st;
    g6_menu_init(&g_st.menu, "{title_upper}", "X: Select   O: Close", g_items,
                 (uint32_t)(sizeof(g_items) / sizeof(g_items[0])),
                 G6_BTN_R3, G6_BTN_LEFT, &g_st); /* open with R3 + D-Pad Left */
    api->log("[{mod_name}] initialized (by {author})");
    return 0;
}}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {{
    (void)api;
    g6_menu_pad(&((my_mod_state_t *)ctx)->menu, pad);
}}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {{
    (void)fr;
    /* Call every tick, even while paused: it closes the menu on pause/death */
    g6_menu_tick(&((my_mod_state_t *)ctx)->menu, api);
}}

static void on_unload(const gta6_api_t *api, void *ctx) {{
    /* Releases the UI lease and dismisses the toast only if this menu owns it */
    g6_menu_unload(&((my_mod_state_t *)ctx)->menu, api);
}}

G6MOD_DEFINE(
    .name        = "{mod_name}",
    .version     = "1.0.0",
    .author      = "{author}",
    .description = "Custom GTA VI PS5 plugin. Press R3 + D-Pad Left to open menu.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);
'''

TEMPLATE_SETTINGS_C = '''/* SPDX-License-Identifier: MIT
 * {mod_name} — GTA VI PS5 Plugin (.g6mod) with Native Pause -> Settings -> MODS Controls (Hub v7).
 *
 * Demonstrates:
 *   - Native Bool Toggle, Float Slider, and Action Button in Pause -> Settings -> MODS (G6SB v2)
 *   - Bidirectional hotkey sync (R3 + D-Pad Left toggles feature & updates Settings without loops)
 *   - Pause-, death-, and unload-safe lifecycle
 */
#include <gta6/sdk.h>

#define MOD_TAG G6_TAG4('{t0}', '{t1}', '{t2}', '{t3}')

typedef struct {{
    int               tg_enabled;
    int               sl_power;
    int               act_trigger;
    uint32_t          seq_enabled;
    uint32_t          seq_power;
    uint32_t          seq_trigger;

    volatile uint32_t req_toggle;

    uint32_t          enabled;
    float             power;
    uint32_t          pending_action;
}} mod_state_t;

static mod_state_t g_st;

static void apply_toggle(const gta6_api_t *api, mod_state_t *st, uint32_t next) {{
    st->enabled = next ? 1u : 0u;
    if (st->tg_enabled >= 0) {{
        /* Updates Settings -> MODS value without bumping change_seq (safe bidirectional sync) */
        g6_settings_set_toggle(api->eboot_base, st->tg_enabled, (int)st->enabled,
                               st->enabled ? G6_EXT_APPLIED_ON : G6_EXT_APPLIED_OFF);
    }}
    api->play_sound_fe(st->enabled ? G6_SND_MENU_ENTER : G6_SND_MENU_CLOSE, "FRONTEND_MENU_SOUNDS");
    api->log(st->enabled ? "[{mod_name}] enabled" : "[{mod_name}] disabled");
}}

static int on_init(const gta6_api_t *api, void **ctx) {{
    api->memset_fn(&g_st, 0, sizeof(g_st));
    g_st.tg_enabled  = -1;
    g_st.sl_power    = -1;
    g_st.act_trigger = -1;
    g_st.power       = 1.0f;
    *ctx = &g_st;

    uint64_t base = api->eboot_base;
    g_st.tg_enabled = g6_settings_register_toggle(
        base, MOD_TAG, "{title_pretty}", "Toggle feature ON/OFF (or press R3 + D-Pad Left)",
        0, G6_EXT_FLAG_PLUGIN);
    g_st.sl_power = g6_settings_register_float_slider(
        base, MOD_TAG, "{title_pretty} Power", "Strength multiplier (0.5x - 3.0x)",
        1.0f, 0.5f, 3.0f, 0.25f, G6_EXT_FLAG_PLUGIN);
    g_st.act_trigger = g6_settings_register_action(
        base, MOD_TAG, "{title_pretty} Action", "One-shot action (fires once unpaused)",
        G6_EXT_FLAG_PLUGIN);

    api->log("[{mod_name}] ready (Pause -> Settings -> MODS + R3+D-Pad Left)");
    return 0;
}}

static void on_pad(const gta6_api_t *api, gta6_pad_t *pad, void *ctx) {{
    mod_state_t *st = (mod_state_t *)ctx;
    if (!pad->connected || api->is_paused()) return;
    if (g6_ui_owner(api) != G6_HUB_UI_OWNER_FREE) return;

    if ((pad->buttons & (G6_BTN_R3 | G6_BTN_L3 | G6_BTN_L1)) == G6_BTN_R3 &&
        (pad->pressed & G6_BTN_LEFT)) {{
        __atomic_store_n(&st->req_toggle, 1u, __ATOMIC_RELEASE);
        pad->suppress_mask |= G6_BTN_LEFT;
    }}
}}

static void on_tick(const gta6_api_t *api, const gta6_frame_t *fr, void *ctx) {{
    mod_state_t *st = (mod_state_t *)ctx;
    uint64_t base = api->eboot_base;

    /* 1. Always poll Settings -> MODS controls (works while paused) */
    if (st->tg_enabled >= 0) {{
        uint32_t seq = 0u;
        int v = g6_settings_read_toggle(base, st->tg_enabled, &seq);
        if (v >= 0 && seq != st->seq_enabled) {{
            st->seq_enabled = seq;
            apply_toggle(api, st, v ? 1u : 0u);
        }}
    }}
    if (st->sl_power >= 0) {{
        float val = 1.0f;
        uint32_t seq = 0u;
        if (g6_settings_read_float(base, st->sl_power, &val, &seq) == 0 && seq != st->seq_power) {{
            st->seq_power = seq;
            if (g6_sb_f32_finite(val)) st->power = g6_clampf(val, 0.5f, 3.0f);
        }}
    }}
    if (st->act_trigger >= 0 && g6_settings_poll_action(base, st->act_trigger, &st->seq_trigger)) {{
        st->pending_action = 1u;
        api->play_sound_fe(G6_SND_MENU_ENTER, "FRONTEND_MENU_SOUNDS");
    }}

    /* 2. Suspend world gameplay logic while paused, dead, or loading */
    if (fr->paused || !fr->local_ped || fr->ped_dead) {{
        __atomic_store_n(&st->req_toggle, 0u, __ATOMIC_RELEASE);
        return;
    }}

    if (__atomic_exchange_n(&st->req_toggle, 0u, __ATOMIC_ACQ_REL)) {{
        apply_toggle(api, st, st->enabled ? 0u : 1u);
    }}
    if (st->pending_action) {{
        st->pending_action = 0u;
        if (g6_ui_owner(api) == G6_HUB_UI_OWNER_FREE) {{
            gta6_toast_show(api, "{title_upper}", "Action triggered!", 2.5f);
        }}
    }}
    if (st->enabled) {{
        g6_draw_banner_micro(api, "{title_upper} ON", 0.88f, 0.05f, 0.014f, 80, 235, 255, 220);
    }}
}}

static void on_unload(const gta6_api_t *api, void *ctx) {{
    mod_state_t *st = (mod_state_t *)ctx;
    uint64_t base = api->eboot_base;
    g6_settings_unregister(base, st->tg_enabled,  MOD_TAG);
    g6_settings_unregister(base, st->sl_power,    MOD_TAG);
    g6_settings_unregister(base, st->act_trigger, MOD_TAG);
    st->tg_enabled = st->sl_power = st->act_trigger = -1;
}}

G6MOD_DEFINE(
    .name        = "{title_pretty}",
    .version     = "1.0.0",
    .author      = "{author}",
    .description = "Hub v7 Settings->MODS plugin (by {author}). Toggle in Settings or press R3+D-Pad Left.",
    .on_init     = on_init,
    .on_pad      = on_pad,
    .on_tick     = on_tick,
    .on_unload   = on_unload
);
'''

TEMPLATE_MK = '''MOD_NAME := {mod_name}
MOD_SRCS := {mod_name}.c
G6_ROOT  ?= {sdk_root}
include $(G6_ROOT)/mk/g6mod.mk
'''


def main() -> int:
    ap = argparse.ArgumentParser(description="Scaffold a new GTA VI PS5 (.g6mod) plugin project")
    ap.add_argument("name", help="Mod slug (e.g. vice_teleporter)")
    ap.add_argument("--author", default="Community", help="Author credit")
    ap.add_argument("--dir", default=".", help="Parent directory to create project in")
    ap.add_argument("--settings", action="store_true",
                    help="Use Hub v7 native Pause -> Settings -> MODS (toggle/slider/action) template")
    ap.add_argument("--force", action="store_true", help="Overwrite an existing project")
    args = ap.parse_args()

    slug = "".join(c if (c.isalnum() or c == "_") else "_" for c in args.name.lower())
    # The loader keeps 31 name bytes and skips files starting with '_'
    if not re.fullmatch(r"[a-z][a-z0-9_]{0,30}", slug):
        print(f"ERR: bad mod name {args.name!r}: need a letter first, then letters/digits/_ (31 max)", file=sys.stderr)
        return 2
    if any(ord(c) < 32 for c in args.author):
        print("ERR: --author must not contain control characters", file=sys.stderr)
        return 2
    if slug in WINDOWS_RESERVED:
        print(f"ERR: {slug!r} is a reserved file name on Windows", file=sys.stderr)
        return 2
    author = args.author.replace("\\", "\\\\").replace('"', '\\"')
    out_dir = Path(args.dir) / slug
    if not args.force and any((out_dir / n).exists() for n in (f"{slug}.c", "Makefile")):
        print(f"ERR: {out_dir} already holds a project (use --force to overwrite)", file=sys.stderr)
        return 2
    c_file = out_dir / f"{slug}.c"
    mk_file = out_dir / "Makefile"
    try:
        out_dir.mkdir(parents=True, exist_ok=True)
        title_upper = slug.replace("_", " ").upper()
        title_pretty = " ".join(w.capitalize() for w in slug.split("_") if w)[:24]
        tag_chars = (slug.upper().replace("_", "") + "MODS")[:4]
        if args.settings:
            c_text = TEMPLATE_SETTINGS_C.format(
                mod_name=slug,
                title_upper=title_upper[:20],
                title_pretty=title_pretty,
                author=author,
                t0=tag_chars[0], t1=tag_chars[1], t2=tag_chars[2], t3=tag_chars[3],
            )
        else:
            c_text = TEMPLATE_C.format(
                mod_name=slug,
                title_upper=title_upper,
                author=author,
            )
        c_file.write_text(c_text, encoding="utf-8")
        # as_posix: make treats a Windows backslash as an escape
        mk_file.write_text(TEMPLATE_MK.format(mod_name=slug, sdk_root=SDK_ROOT.as_posix()), encoding="utf-8")
    except OSError as e:
        print(f"ERR: cannot create {out_dir} ({e})", file=sys.stderr)
        return 2
    if " " in str(SDK_ROOT):
        print(f"WARN: make cannot handle the space in {SDK_ROOT}; move the SDK or the build will fail", file=sys.stderr)

    print(f"Created GTA VI .g6mod project at: {out_dir}")
    print(f"  1. cd {out_dir}")
    print("  2. make")
    print(f"  3. Drop {slug}.g6mod into /data/gta6_mods/ OR run: make push PS5_HOST=<PS5_IP>")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

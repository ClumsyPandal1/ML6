# Getting Started with ML6 (Core, Hub, SDK & Mesh)

How to write, build and hot-reload a `.g6mod` plugin (or drop-in `.g6patch` / `.g6s` script / `.g6mesh` 3D model) with **ML6 SDK** and **ML6 Core**. Read the status table and warnings in [`README.md`](../README.md) first: this project (`v0.1-alpha`) is tested on **PS5 FW 11.60** only (`PPSA38500 v01.002.001`), where **ML6 Hub (v7)** (dedicated **Pause → Settings → MODS** tab with hover descriptions, 14 simultaneous plugins, and live `.g6patch` toggling) is live-proven.

## Prerequisites

1. A jailbroken PS5 running `elfldr` (TCP:9021) with GTA VI `PPSA38500 v01.002.001`.
2. An installed [`ps5-payload-sdk`](https://github.com/ps5-payload-dev/sdk) prefix containing `bin/prospero-clang`, `bin/ld.lld`, and `toolchain/prospero.mk` (not an unbuilt source checkout).
3. Python 3.9+ (no pip packages), GNU Make and a Unix shell.

Set both of these. There are no personal defaults: the build falls back to `/opt/ps5-payload-sdk`, and the push targets stop if `PS5_HOST` is empty.

```bash
export PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk
export PS5_HOST=192.168.1.50    # your PS5's address
```

Back up your saves and disable autosave before testing.

---

## Step 1: Write a Plugin

```bash
python3 tools/gta6_new_mod.py vice_jumper --settings --author YourName
cd vice_jumper
```
*(Omit `--settings` if you prefer the lightweight Type-1 toast quick-menu starter template.)*

A plugin exports `g6mod_desc` through `G6MOD_DEFINE(...)`, with up to four callbacks:

| Callback | Thread | Use |
|---|---|---|
| `on_init(api, &ctx)` | Script | Set up state & register native Settings controls. Return 0 on success |
| `on_pad(api, pad, ctx)` | Pad | Read buttons and sticks; set `pad->suppress_mask` to hide buttons from the game. **Do not call natives here.** Set an atomic request flag and handle it in `on_tick()` |
| `on_tick(api, fr, ctx)` | Script | Call natives, drive fibers/2D HUD, play sounds, show toasts. Runs while paused too, so check `fr->paused`, `fr->local_ped` and `fr->ped_dead` |
| `on_unload(api, ctx)` | Script | Undo what you changed & unregister Settings controls. Not called if `on_init()` failed, so clean up there yourself |

Some natives need more than the script thread. See "Natives With Preconditions" in [`NATIVE_REFERENCE.md`](NATIVE_REFERENCE.md).

Use `__atomic_exchange_n` and `__atomic_store_n` for flags shared between `on_pad` and `on_tick`; `volatile` alone does not synchronize threads.

### Native Settings Controls (`Pause → Settings → MODS`)

With `<gta6/settings_bridge.h>` (`G6SB v2`, included by `<gta6/sdk.h>`), plugins share **8** live native control slots (`[0..7]`; slots `[8..11]` are reserved for daemon `.g6patch` / external payloads via `<gta6/external_bridge.h>`). Initialize slot handles to **`-1`** (since `0` is a valid slot index!) and always check `>= 0` on registration (names max 39 ASCII chars, descriptions max 63 ASCII chars; set `.description` up to 107 chars in `G6MOD_DEFINE` for your mod's right-panel hover text):

```c
#define MY_TAG G6_TAG4('M','Y','M','D')

// in on_init (initialize handles to -1 first!):
st->tg = st->sl = st->act = -1;
st->tg  = g6_settings_register_toggle(api->eboot_base, MY_TAG,
    "Chaos Mode", "ON/OFF switch (synced with hotkey)", 0, G6_EXT_FLAG_PLUGIN);
st->sl  = g6_settings_register_int_slider(api->eboot_base, MY_TAG,
    "Wanted Stars", "Live slider (0-6)", 0, 0, 6, 1, G6_EXT_FLAG_PLUGIN);
st->act = g6_settings_register_action(api->eboot_base, MY_TAG,
    "Heal Player", "Trigger full health restore", G6_EXT_FLAG_PLUGIN);

// in on_tick:
int32_t w = 0; uint32_t seq = 0;
if (st->sl >= 0 && g6_settings_read_int(api->eboot_base, st->sl, &w, &seq) == 0 && seq != st->last_seq) {
    st->last_seq = seq;
    g6_set_wanted_level(api, w);
}
if (st->act >= 0 && g6_settings_poll_action(api->eboot_base, st->act, &st->act_seq)) {
    st->pending_heal = 1; // latch while paused, execute when !fr->paused
}
// Bidirectional hotkey sync: g6_settings_set_toggle() updates Settings value/ext_dirty_seq
// WITHOUT incrementing change_seq, so polling change_seq never loops back on your own write.

// in on_unload (ALWAYS unregister your controls!):
g6_settings_unregister(api->eboot_base, st->tg,  MY_TAG);
g6_settings_unregister(api->eboot_base, st->sl,  MY_TAG);
g6_settings_unregister(api->eboot_base, st->act, MY_TAG);
```

For world-wide vehicle/ped/object scans, prefer the zero-allocation full-pool iterators `g6_world_for_each_vehicle()` / `g6_world_for_each_ped()` / `g6_world_for_each_object()` in `<gta6/pools.h>` instead of small fixed arrays (the game world routinely has 600+ live vehicles). See [`examples/vice_playground/vice_playground.c`](../examples/vice_playground/vice_playground.c) for a complete example combining native sliders, actions, Entity Pools (`<gta6/pools.h>`), 2D HUD (`<gta6/draw2d.h>`), and linear `WAIT()`-style cooperative fibers (`<gta6/fiber.h>`).

### An in-game text menu (Type 1 toast)

`<gta6/ui_menu.h>` draws a controller-driven menu in the game's Type 1 toast during gameplay:

```c
static const g6_menu_item_t ITEMS[] = {
    { "My Action",   NULL,          on_my_action },
    { "My Toggle: ", get_my_toggle, on_my_toggle },
};
// in on_init:
g6_menu_init(&g_menu, "MY MOD", "X: Select  O: Close", ITEMS, 2, G6_BTN_L3, G6_BTN_UP, &g_st);
// in on_pad:
g6_menu_pad(&g_menu, pad);
// in on_tick:
g6_menu_tick(&g_menu, api);
// in on_unload:
g6_menu_unload(&g_menu, api);
```

All plugins share one toast. Call `api->toast_dismiss()` only if your plugin owns the UI (`g6_menu_unload` checks this), and check `g6_ui_owner(api)` before posting a toast of your own.

---

## Step 2: Build

```bash
make
```

`mk/g6mod.mk` compiles with the required flags, links an `ET_REL` ELF, and runs `tools/gta6_xom_check.py --plugin`. A PASS means the file's structure looks loadable. It does not mean the plugin works on a PS5.

---

## Step 3: Deploy

### Option A: LAN hot reload & live `.g6patch`

> **Security:** the daemon runs any native code or byte patch it receives on TCP:9096, with no authentication. Without `/data/gta6_mods/daemon_peers.txt`, any device with a private LAN address can use it. The file is optional but recommended: list your PC's IPv4 address, one per line (up to 8). If the file exists but has no valid address, or cannot be read, every client is refused.

1. Build the loader with `make loader` in the repository root.
2. Load into the game, then send the daemon once per game launch:
   ```bash
   python3 tools/gta6_deploy.py "$PS5_HOST" loader/gta6_modloader_daemon.elf
   ```
3. Edit, then push from the plugin directory, or let the watcher do it on each save:
   ```bash
   make push
   make watch
   ```
   Pushing a plugin does not stop the game. Installing the Hub in step 2 does, briefly.
4. Manage plugins, `.g6patch`, `.g6s` scripts (requires `vice_script_vm.g6mod`), and custom `.g6mesh` 3D models (requires `mesh_importer.g6mod`) from the repository root:
   ```bash
   python3 tools/gta6_push.py "$PS5_HOST" list
   python3 tools/gta6_push.py "$PS5_HOST" unload vice_jumper
   python3 tools/gta6_push.py "$PS5_HOST" patch my_tweak.g6patch
   python3 tools/gta6_push.py "$PS5_HOST" patches
   python3 tools/gta6_push.py "$PS5_HOST" unpatch my.tweak
   python3 tools/gta6_push.py "$PS5_HOST" script examples/scripts/vice_escape.g6s
   python3 tools/gta6_mesh.py compile my_model.obj -o my_model.g6mesh --donor speargun
   python3 tools/gta6_push.py "$PS5_HOST" mesh my_model.g6mesh
   python3 tools/gta6_push.py "$PS5_HOST" unmesh speargun
   ```
5. Open **Pause → Settings → MODS** (press `R1` past `AUDIO`) to toggle mods, tweak sliders, or toggle `.g6patch` tweaks live.

### Option B: files on the PS5 (one-shot loader not yet live-tested)

1. Copy `.g6mod` plugins and `.g6patch` files to `/data/gta6_mods/`, or to `gta6_mods/` on a USB drive (`usb0` or `usb1`).
2. Load into the game and send `loader/gta6_modloader.elf`, once per game launch:
   ```bash
   python3 tools/gta6_deploy.py "$PS5_HOST" loader/gta6_modloader.elf
   ```
3. The loader waits for the game world to load, installs Hub v7, loads every `.g6mod` and `.g6patch` in name order, and posts a status toast pointing to **Pause → Settings → MODS**.
4. Any filename starting with `_` or `.` is skipped.

---

## RAGE 9 Pitfalls

1. **Entity handles are 16 bytes.** Use `gta6_handle_t`. Null is `h.lo == 0`.
2. **Vectors come back as 16 bytes.** `GET_ENTITY_COORDS` and `GET_WAYPOINT_COORDS` write a `g6_vec4_t`. Never pass an 8-byte buffer.
3. **Angles are radians**, including headings and `ATTACH_ENTITY_TO_ENTITY` rotations.
4. **Animation blend times are seconds**: `0.25f`, not GTA V's `8.0f`.
5. **Null peds are not harmless.** A task native given a null ped can append to a script's open task sequence. Check the handle first.
6. **Instant weather needs `p1 = p2 = 1`.** `g6_set_weather_type()` handles this. No weather change has been confirmed on a PS5 yet.
7. **HUD text is ASCII.** The HUD font has no emoji. Avoid raw `~` and `<...>` tags.
8. **Do not use `ptrace`, `pt_mmap` or `kernel_mprotect` on the running game.** In our testing they led to delayed texture corruption and crashes.
9. **Actions clicked inside `Settings → MODS` fire while paused.** Latch action triggers in `on_tick()` and run world-modifying natives once `!fr->paused && fr->local_ped`.

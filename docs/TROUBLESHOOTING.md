# GTA VI PS5 Modding Troubleshooting Guide

Crashes, linker errors and RAGE 9 quirks on `PPSA38500 v01.002.001`, tested on FW 11.60 only. See the status table in [`README.md`](../README.md) for what has been run on a PS5.

---

## 1. Build & XOM Audit Errors

### `forbidden reloc R_X86_64_GOTPCREL` / `R_X86_64_REX_GOTPCRELX`
- **Cause:** `prospero-clang` (clang 23.x) enables `-fno-plt` and default symbol visibility by default, emitting GOT indirections for static/global data.
- **Fix:** Always include `mk/g6mod.mk` instead of writing raw compiler flags. It sets:
  `-fPIE -fplt -fdirect-access-external-data -fvisibility=hidden -fvisibility-nodllstorageclass=hidden -fno-semantic-interposition -mno-red-zone`.
- **Hub code is different:** `loader/Makefile` builds it as a flat blob with `-fPIE -fno-plt -fno-jump-tables` and the audit must report `rw_data=0 B` (no `.rodata`, `.data` or `.bss`).

### `forbidden reloc R_X86_64_32` / `R_X86_64_32S`
- **Cause:** Absolute 32-bit relocation (typically from a non-PIE jump table or absolute address). The relocator does not apply 32-bit absolute relocations.
- **Fix:** Ensure `-fPIE` is set and avoid giant `switch` tables without `-fno-jump-tables` if one triggers `R_X86_64_32S`.

### `undefined external symbol`
- **Cause:** Clang may synthesize calls to `memcpy`/`memset`/`memmove` for large struct assignments.
- **Fix:** The loader resolves `memcpy`, `memset` and `memmove` to the Hub's versions. For explicit calls, prefer `api->memcpy_fn` / `api->memset_fn`. Never link against `libc` (`snprintf`, `malloc`, `sinf` are forbidden in `.g6mod` — use `<gta6/math.h>` helpers like `g6_sinf`, `g6_u32_to_str`, `g6_hex32_to_str`, `g6_f32_to_str`).

### `no free slot` / `.text exceeds slot budget` (slots hold 5,456 to 24,928 B of code and 16 KiB of RW data)
- **Fix:** Compile with `-Oz` (default in `mk/g6mod.mk`), mark helper functions `static`, and wrap large multi-call native helpers (like `g6_apply_force_to_entity()`, which builds a 104-byte args struct on the stack) in a single `static __attribute__((noinline))` wrapper — this often saves 1+ KiB of `.text` and reduces peak script-thread stack depth. Split very large mods into several plugins (there are 16 slots; 14 plugins have been run simultaneously on PS5 FW 11.60).

---

## 2. Loading & Connection Problems

### The Loader Will Not Send (port `9021`)
- **Cause:** `elfldr` is not listening on the PS5, or the IP is wrong. `9021` is for sending ELF payloads only.
- **Fix:** Start your jailbreak's ELF loader, then run `python3 tools/gta6_deploy.py <PS5_IP> loader/gta6_modloader.elf`.

### `ERR: cannot reach ML6 Core` (port `9096`)
- **Cause:** Port `9096` is served only by `gta6_modloader_daemon.elf`; the plain `gta6_modloader.elf` exits after loading your mods. After GTA VI exits, the daemon stops at the next request.
- **Fix:** Launch Story Mode, then send `loader/gta6_modloader_daemon.elf` again.

### `ERR: no reply from the daemon`
- **Cause:** Your PC's address is not allowed by `/data/gta6_mods/daemon_peers.txt` (if the daemon failed to start at all, `gta6_push.py` reports `ERR: cannot reach ML6 Core` instead). Without `daemon_peers.txt`, private LAN addresses (`10.x`, `172.16-31.x`, `192.168.x`) and loopback are accepted; with it, only listed IPv4 addresses (up to 8) are allowed, and an empty/unreadable file fails closed.
- **Fix:** Add your PC's IPv4 address to `/data/gta6_mods/daemon_peers.txt` and reload, or delete it on a trusted private LAN.

### No Mods Show Up
- **Cause:** Files are in the wrong folder, do not end in `.g6mod`, or start with `_` or `.` (both are skipped).
- **Fix:** Use `/data/gta6_mods/` (`.g6mod` / `.g6patch`), `/data/gta6_mods/meshes/` (`.g6mesh`), and `/data/gta6_mods/scripts/` (`.g6s`), or the same folders under `gta6_mods/` at the root of `usb0` or `usb1`. Mods live in RAM: send the loader again after each game launch.

### `Waiting for GTA VI Story Mode to load`
- **Cause:** The game is still at the title or loading screen. The loader gives up after 300 seconds.
- **Fix:** Load into Story Mode and send it again.

### `script thread not ticking`
- **Cause:** The Hub's script hook did not run in time. Script ticks continue while the game is paused, so pausing by itself is not the cause. Likely causes are a game that is still loading, hooks that are not installed, or a stalled game.
- **Fix:** Get into Story Mode and check `gta6_push.py <PS5_IP> status` twice: `scr_f` should increase. If it does not, close the game fully, relaunch it, and send the loader once.

### `binary context mismatch`
- **Cause:** The bytes around a hook site do not match. The loader attaches exclusively to **`PPSA38500`** (while `gta6_probe.elf` can inspect other title IDs) and verifies all six Hub v7 hook sites (`PAD`, `SCR1`, `SCR2`, `TEXT_FIND`, `SETTINGS_POP`, `SETTINGS_TAB`) plus a 16-byte signature at the Hub cave.
- **Fix:** Use `PPSA38500 v01.002.001`. Other titles and versions are not supported.

### Custom 3D `.g6mesh` Push Fails or Times Out
- **`mesh_importer.g6mod is not loaded`:** Load `examples/mesh_importer/mesh_importer.g6mod` first.
- **`timed out waiting for donor model to stream`:** Unpause Story Mode before pushing a `.g6mesh` whose donor model is not yet streamed into `DrawableStore` so `REQUEST_MODEL` can run.
- **`status=-1` / `-2` / `-3` / `-4`:** `-1` = GPU allocation failed, `-2` = donor archetype/drawable not found, `-3` = all 4 swap slots full (run `gta6_push.py <IP> unmesh` first), `-4` = malformed `.g6mesh` header (recompile with `tools/gta6_mesh.py`).

### `.g6s` Script Push Rejected
- **`vice_script_vm.g6mod is not loaded`:** Load `examples/vice_script_vm/vice_script_vm.g6mod` first.
- **Syntax / compile error:** Check supported commands and limits in [`examples/scripts/README.md`](../examples/scripts/README.md).

### Missing Controls in `Pause → Settings → MODS`
- **Cause:** `G6SB v2` reserves **8** plugin control slots (`[0..7]`) and **4** external/daemon `.g6patch` slots (`[8..11]`). If all 14 example plugins are loaded simultaneously, `vice_playground` (5) + `vice_tuner` (3) + `gravity_gun` (2) exceed the 8-slot plugin cap by 2 controls.
- **Fix:** Disable unused plugins in `MOD LOADER` (and re-enable the one whose Settings sliders you want), or use each plugin's DualSense hotkeys directly.

### `.g6patch` Rejected (`orig mismatch` or `overlaps protected range`)
- **Cause:** Either the bytes at the patch's RVA do not match `orig=` (wrong game version or already patched by another mod), or the patch touches a Hub/plugin/community reserved range.
- **Fix:** Validate patches on your PC against your decrypted `eboot.bin` with `python3 tools/gta6_patch.py validate my_patch.g6patch --eboot eboot.bin` before copying them to the PS5.

---

## 3. Runtime & In-Game Pitfalls

### Instant Crash on `GET_ENTITY_COORDS` or `GET_WAYPOINT_COORDS`
- **Cause:** Passing an 8-byte buffer (`float pos[3]` without padding, or `uint64_t ret`) to a native that returns a 16-byte `vec4`.
- **Fix:** Always use `g6_vec4_t` (16 bytes) or our typed wrappers (`g6_get_entity_coords`, `g6_get_waypoint_coords`).

### Entity Natives Do Nothing or Crash (`SET_ENTITY_COORDS`, `ATTACH_ENTITY_TO_ENTITY`, etc.)
- **Cause:** Passing a 32-bit or 64-bit handle instead of RAGE 9's **16-byte `gta6_handle_t` (`{ uint64_t lo, hi; }`)**.
- **Fix:** Always use `gta6_handle_t` and verify `ent.lo != 0` before calling natives.

### Headings / Spawns Point the Wrong Way
- **Cause:** RAGE 9 headings (`GET_ENTITY_HEADING`, `SET_ENTITY_HEADING`, `CREATE_VEHICLE`) use radians (`[0, 2*pi]`), not degrees.
- **Fix:** Convert degrees with `g6_deg2rad(deg)` or use `g6_sinf`/`g6_cosf` directly on `g6_get_entity_heading()`.

### `SET_WEATHER_TYPE` Does Nothing with `"EXTRASUNNY"` or `"FOGGY"`
- **Cause:** GTA VI uses different weather names. Also, the native writes nothing when `transition` is 0 and `p1` and `p2` are 0; older builds of `g6_set_weather_type()` called it that way.
- **Fix:** Pass a `G6_WEATHER_*` hash from `<gta6/natives.h>` to the current `g6_set_weather_type()`. The 15 hashes were found in the live `CWeather` table, but `SET_WEATHER_TYPE` is static-only: no weather change has been confirmed on a PS5.

### `CREATE_VEHICLE` Crashes the Game
- **Cause:** `CREATE_VEHICLE` (`0x06D98BF0`) passes its `prom_arg1` to the script promise constructor `0x032db970`, which crashes when the value is `0`. An earlier build of this project crashed the PS5 this way.
- **What to use instead:** Do not call `0x06D98BF0` with `prom_arg1 = 0`. `g6_create_vehicle()` and `g6_create_vehicle_raw()` call the engine helper `0x06DDD370`, which builds no script promise and was **live-confirmed spawning vehicles on PS5 FW 11.60** (`vehicle_spawner.g6mod`). A successful status means the request was queued cleanly. `GIVE_WEAPON_TO_PED` and `LAUNCH_UIAPP_BY_HASH` build the same promise, so treat them as unsafe directly too.

### Weapon Wheel or Pause Menu Is Detected as Always (or Never) Open
- **Cause:** Reading raw struct fields instead of calling Rockstar's `UiAppBase` virtual `IsOpen()` method.
- **Fix:** Use `g6_is_ui_app_active()` / `g6_is_weapon_wheel_open()` from `<gta6/ui_apps.h>`, which calls `vtbl[+0x38](app)` (live-verified on PS5 FW 11.60: `pauseUi=1` in Pause, `pauseUi=2` in Settings).

### A Plugin Menu Will Not Open
- **Cause:** Another plugin menu holds the UI focus lock, the game is paused, or the player is dead.
- **Fix:** Close the other menu first. Plugins must call `g6_menu_unload()` in `on_unload()` so the lock is released.

### Where Is the Mod Loader Menu?
- **Location:** Open **Pause → Settings**, then press **R1** past **AUDIO** to open the dedicated **`MODS`** tab (live-verified in Hub v7 on PS5 FW 11.60). If you do not see the `MODS` tab, check `gta6_push.py <PS5_IP> status` to confirm `Hub v7` is installed and `tab` increments when you enter Settings.

### Toast Appears as Blank Boxes or Missing Characters
- **Cause:** Scaleform HUD uses `font_lib_efigs.swf` (ASCII / Latin-1 EFIGS only — no Unicode emojis or CJK glyphs).
- **Fix:** Use plain printable ASCII in toast titles and menus.

### Persistent Menu Toast Disappears After 5 Seconds (or Never Closes)
- **Cause:** RAGE 9 UI Type 1 (`0x4ef5fd08`, parent `0xb6f1fdc2`) sets the persistent flag ONLY when duration is **exact `-1.0f`** (`0xBF800000`).
- **Fix:** Use `gta6_toast_show(api, title, body, -1.0f)` (or `<gta6/ui_menu.h>`) for menus, and a positive duration (e.g. `4.0f`) for auto-dismissing notifications.

### Calling Natives Inside `on_pad()` Crashes the Game
- **Cause:** `on_pad()` runs on the CPad update thread, NOT the RAGE script thread! Most natives acquire script mutex `0x0E6B6F10` and expect script thread TLS.
- **Fix:** In `on_pad()`, only read or suppress buttons and store a request with `__atomic_store_n`. Take it with `__atomic_exchange_n` in `on_tick()` and call natives there. `volatile` alone is not synchronization.

### `gta6_modloader.elf` Says "hook sites already patched by a standalone mod"
- **Cause:** A standalone mod ELF (such as standalone Money Spread v12) is already hooked at `CPad::Update` (`0x08412402`) or `GET_PLAYER_PED` (`0x06C7C29B`). The loader refuses to overwrite hooks that are already in place.
- **Fix:** Close and relaunch a clean GTA VI session before sending the loader. The standalone money-spread and this loader cannot run together: their memory ranges are separate, but they use the same hook sites.

### `Hub vN is already installed (this loader expects vM)`
- **Cause:** A different Hub version, or a different build of the same version (`a different build of Hub vN is already installed`), is already in the running game. It is not migrated.
- **Fix:** Close GTA VI fully, relaunch it, and send the loader again.

### Delayed GPU Texture Corruption / Artifacting After 5–15 Minutes
- **Possible cause:** In our testing this followed the use of `ptrace`, `pt_attach`, `pt_mmap` or `kernel_mprotect` on the running game. Other causes have not been ruled out.
- **Fix:** Relaunch GTA VI or reboot the PS5, and avoid tools that use those calls.

---

## 4. Live Debugging Tips

1. **Use `api->log("...")` + `gta6_push.py logs`:**
   When running `gta6_modloader_daemon.elf`, any plugin can log messages into the Hub's 2 KiB ring buffer with `api->log("hello")`. Read them live from your PC:
   ```bash
   python3 tools/gta6_push.py <PS5_IP> logs
   ```
2. **Use `gta6_probe.elf` (read-only):**
   Run `python3 tools/gta6_deploy.py <PS5_IP> tools/gta6_probe.elf` anytime to inspect live PID, pause flags, FPS, `CClock`, `LAW` wanted stars, player coordinates, Duo Manager (`meter`/`level`), `CWeather` count, live Entity Pool counts (`Veh`/`Ped`/`Obj`), and Hub v7 counters.

# Changelog

All notable changes to **ML6 — Native GTA VI Modding Framework** (`PPSA38500 v01.002.001`, PS5) are documented here.

## [0.1-alpha] - 2026-12-03

First public open-source alpha release of **ML6 — Native GTA VI Modding Framework**, introducing the core ecosystem: **ML6 Core** (loader), **ML6 Hub** (in-game `Settings → MODS` management, Hub v7), **ML6 SDK** (C/C++ libraries, databases, CLI tools), and **ML6 Mesh** (experimental `.obj → .g6mesh` 3D pipeline).

### Added

#### ML6 Core & ML6 Hub (Live-Verified on PS5 FW 11.60)
- **100% `ptrace`-free PS5 Mod Loader** (`loader/gta6_modloader.elf` one-shot disk/USB loader and `loader/gta6_modloader_daemon.elf` persistent LAN hot-reload daemon on TCP `9096`).
- **16-Slot Split-Section `ET_REL` `.g6mod` Relocator:** Places execute-only code (`.text`) inside 16 catalogued boot-only `.ctors` code caves (`180 KiB` total) and writable data (`.rodata`/`.data`/`.bss`/GOT) inside a 256 KiB RW arena (`16 KiB/slot`), verified via `tools/gta6_xom_check.py`.
- **Dedicated Native `Pause → Settings → MODS` + `MOD OPTIONS` Tabs (Hub v7):** Injects two native Rockstar tabs immediately after `AUDIO` — **`MODS`** (`MOD LOADER` plugin ON/OFF toggles + right-panel hover descriptions) and **`MOD OPTIONS`** (`G6SB v2` 12-slot bridge for plugin sliders, toggles, action buttons, and `.g6patch` switches right at the top with zero scrolling!).
- **Safe Default-OFF Loading & Persistent `/data/gta6_mods/config.ini`:** Plugins and `.g6patch` files scanned from `/data/gta6_mods/` or USB load in `OFF` state by default until enabled in **Pause → Settings → MODS**; daemon persists your ON/OFF selections in `config.ini` and supports `/data/gta6_mods/daemon_peers.txt` IPv4 allowlisting.
- **Verified `.g6patch` Binary Patch Engine:** Mandatory `orig=` verification, anti-overlap guards across Hub/plugin/community ranges, atomic `SIGSTOP` apply/revert with rollback, and live ON/OFF toggling in `Settings → MODS`.
- **Panic Reset (`L1 + Touchpad` hold):** Disables all active plugins cleanly and resets time scale to `1.0`.
- **Lock-Free `TextDb::Find` Custom Text Hook (`0x01F6B340`):** Serves synthetic UI labels (`0x66473600..0x6647363F`), including 3 public plugin custom text slots (`0x6647363D..0x6647363F`).

#### ML6 SDK (22 Headers in `include/gta6/`)
- `<gta6/sdk.h>` umbrella header covering `plugin.h`, `memory_map.h`, `natives.h`, `weapons.h`, `pools.h`, `protagonists.h`, `ui_apps.h`, `ui_menu.h`, `settings_bridge.h`, `draw2d.h`, `fiber.h`, `handling.h`, `mesh_swap.h`, `sim.h`, `math.h`, `models.h`, `bones.h`, `clips.h`, plus standalone `<gta6/external_bridge.h>`, `<gta6/script_vm.h>`, and `<gta6/ptwalk.h>`.
- **RAGE 9 Entity Pools & Script Globals (`pools.h`):** Zero-allocation full-pool iterators (`CPed`, `CVehicle`, `CObject`), sector-packed world coordinates, `fwScriptGuid` handle conversion, and per-program Script Globals.
- **2D On-Screen HUD & DIN Vector Typography (`draw2d.h`):** Screen quads (`0x06B7F960` in radians), textured sprites (`0x06B848F0`), crosshairs, progress bars, 7-segment display, 1080p-snapped DIN Hairline vector stroke font (`g6_draw_text_vec` / `g6_draw_banner_micro_ex`), and per-buffer draw guard (`0x0E6B6FE8`) preventing async double-draw flicker.
- **Cooperative x86-64 Script Fibers (`fiber.h`):** ScriptHookV-style `g6_fiber_wait_ms()` linear mission/script execution on the verified script thread.
- **Promise-Free Inventory Delivery (`weapons.h`):** Calls `AddWeaponToInventory` (`0x03914BF0`) directly without script promises (`0x032DB970`), plus `g6_weapon_rename_wheel_ex()` patching all 9 `CItemDatabase+0x110` label groups and all `textHashes[j]` indices with 48-slot reverse-order restore.
- **Direct Pool-Scan Prop Finder (`gravity_gun.c` `v1.5.2`):** Replaces `GET_CLOSEST_OBJECT_OF_TYPE` (`0x06C19A60`, which hard-codes `exclude mission entities = 1`) with direct `G6_POOL_OBJECT_RVA` lookup via `g6_pool_for_each()` so `create_object_raw` props are adopted reliably with zero leaks.
- **Live Vehicle Handling (`handling.h`):** `CHandlingDataMgr` (`0x0C57EE48`) live physics editing and Tier-1 `/download0/` `fiDeviceRelative` mount helper.
- **ML6 Mesh — Experimental Custom 3D Asset Pipeline (`mesh_swap.h` + `tools/gta6_mesh.py`):** Unified GPU allocation (`0x0E7911C0`), fresh bindless RDNA2 `V#` allocation (`0x0011FFF0`), split-X 64-bit quantized vertex packing, 6-frame LOD0 quiesce, and deferred GPU frees.

#### Reverse-Engineering Database & Developer Toolchain
- **8 Structured JSON/Text Databases (`database/`):** 6,828 dumped native handlers (186 documented in `natives_verified.json`), 28 catalogued `.ctors` caves (`234.45 KiB`), 349 curated models, 438 live hashes, 1,917 clip dicts, 43 bones, 15 live `CWeather` hashes, and 42 unique `eboot.bin` signatures.
- **12 Developer CLI Tools (`tools/`):** `gta6_deploy.py`, `gta6_push.py`, `gta6_watch.py`, `gta6_new_mod.py`, `gta6_xom_check.py`, `gta6_patch.py`, `gta6_mesh.py`, `gta6_hash.py`, `gta6_search.py`, `gta6_sigscan.py`, `gta6_docgen.py`, `gta6_bundle.py`, `gta6_sdk_doctor.py`, plus read-only `tools/gta6_probe.elf`.
- **16 Showcase `.g6mod` Plugins (`examples/`):** `hello_toast`, `vice_devtools`, `vehicle_spawner` (`v2.0.0`: 56 curated vehicles / 8 categories, vehicle-aware offset & heal), `npc_crowd_control` (`v2.0.0`: 8s focus latch + 22m `CROWD 22M` pool AI director), `gps_multistop` (`v2.1.0`: whisper-quiet DIN-vector corner HUD w/ 3s auto-dim & `HUD Pos` selector, Pause Map bottom-center pin toast, un-pin undo, deferred summary toast, NN+2-opt optimizer & 3 `MOD OPTIONS` controls), `rewind_vice` (`v2.1.0`: slim VHS overlay + bottom DIN tape gauge & consecutive rewind history retention), `bullet_time_cinema` (`v1.2.0`: slim Matrix green cinema filter & bottom `BULLET TIME` DIN label, `MOD OPTIONS` controls & pre-bullet time-scale restore), `dev_hud_inspector` (`v1.1.0`: non-blocking 750ms refresh), `money_spread_lite` (`v2.1.0`: full OG 8-pose / 5-prop edition with on-foot unarmed safety & `DELETE_OBJECT` cleanup), `vice_playground` (`v1.1.0`: off-compass bottom bar + mid-right 7-seg counter), `vice_tuner` (`v2.2.0`: dt-normalized Havok physics, debounced L3 Nitro pulsing hairline, quiet default HUD, despawn-safe stock restore), `gravity_gun` (`v1.7.0`: thin reticle + center-below `R1 GRAB` / `R2 LAUNCH` DIN caption & 5 live `MOD OPTIONS` controls), `vice_car_hud` (`v2.0.0`: aspect-exact radian RPM arc & `'R'` leg, 6 HDR-tuned themes defaulting to `OEM Rockstar`, `R3+Left` theme cycler + toast, frame draw guard & 4 `MOD OPTIONS` controls), `no_crash_slowmo` (`v1.0.0`: removes crash/impact/stunt/hitch auto slow-mo while preserving Bullet Time), `vice_script_vm` (`v1.1.0`: fading bottom-center DIN banners + `.g6s` scripts), and `mesh_importer` (experimental).
- **Automated Host Test Suite & CI:** `tests/test_sdk.py` (C11/C++17 header compilation, mocked host API runtime tests, live Linux x86-64 fiber execution, `.g6patch`/`.g6s`/`.g6mesh` round-trip tests, license & personal-path leak checks) + GitHub Actions CI.

### Live PS5 Test Results (FW 11.60, `PPSA38500 v01.002.001`)
- **Passed:** Hub v7 dedicated `MODS` tab, 14 simultaneous plugins, hover descriptions, live `.g6patch` toggling, `gta6_probe.elf` Entity Pools & Duo Manager, `vehicle_spawner` spawning, `rewind_vice` rollback, `bullet_time_cinema` slow-mo, `gravity_gun` promise-free Longarm Weapon Wheel delivery + all-9-group Weapon Wheel title/description rename (`g6_weapon_rename_wheel_ex`) + `LOCK OBJ R1 GRAB` 2D HUD + `TextDb::Find` custom text hits, and `mesh_importer` GPU allocation / fresh `V#` allocation / stock-clone & 1-meshlet swaps (`67,500+` frames on `pid=152`/`210`, `50,526+` frames / 30+ min soak on `pid=344`, `50,300+` frames on `pid=378`, zero crashes).

### Known Issues (Experimental)
- **Multi-meshlet custom `.g6mesh` swaps** currently cause an RDNA2 GPU wavefront hang (`dbggc_wfdebug` / `Unsignaled CrossQueueBarrier`) when rendered; held hero weapons also use a separate high-detail drawable path under active investigation.
- **One-shot `gta6_modloader.elf`**, cross-relaunch `config.ini` restore, and interactive gameplay of several example plugins are host-tested and pending full live PS5 confirmation (see [`docs/PS5_TEST_CHECKLIST.md`](docs/PS5_TEST_CHECKLIST.md)).

### Licensing
- SDK headers, examples, tools, and databases are **MIT** (`LICENSE`).
- `loader/src/ptwalk.c` and `include/gta6/ptwalk.h` (ported from `ps5debug-NG` by OpenSourcereR) are **GPL-3.0-only**, and compiled PS5 ELF binaries (`gta6_modloader.elf`, `gta6_modloader_daemon.elf`, `tools/gta6_probe.elf`) are **GPL-3.0** (`LICENSE-GPL3`).

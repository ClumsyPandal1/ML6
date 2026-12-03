# ML6 — Native GTA VI Modding Framework (`v0.1-alpha`)

**Made by ClumsyPandali**

**ML6** is an open-source, `ptrace`-free native modding framework, developer SDK, and RAGE 9 research ecosystem for **Grand Theft Auto VI** on jailbroken PlayStation 5 (`PPSA38500 v01.002.001`).

Built around a shared split-section plugin runtime, ML6 lets developers build gameplay mods, engine extensions, native UI controls, scripts, and custom assets without shipping a conflicting standalone payload for every mod — while players manage everything directly inside Rockstar's native **Pause → Settings → MODS** menu.

| Release | Plugins | Catalogued Natives | Documented Natives | SDK Headers | CLI Tools | Host Checks |
|---|---|---|---|---|---|---|
| **`v0.1-alpha`** | **`16`** bundled | **`6,828`** handlers | **`186`** (`24` live-tested) | **`22`** C/C++ | **`13`** Python + Probe | **`18/18`** passing |

## Quick Install (PS5 Release Zip — `ML6-v0.1-alpha.zip`)

Want to jump straight into playing? Grab **`ML6-v0.1-alpha.zip`** from [Releases](https://github.com/ClumsyPandal1/ML6/releases) — it contains only the PS5 launcher and the preloaded `ML6/` folder with the 7 core mods:

```text
ML6-v0.1-alpha/
├── ML6.elf                        # PS5 mod loader payload (ptrace-free Hub v7)
├── ML6/                           # Preloaded mods folder — copy straight to USB or PS5!
│   ├── gravity_gun.g6mod          # v1.7.0 — Half-Life 2 Gravity Gun
│   ├── vice_car_hud.g6mod         # v2.1.0 — Racing Cockpit HUD (6 themes, OEM Rockstar default)
│   ├── vehicle_spawner.g6mod      # v2.1.0 — 56-Vehicle Categorized Spawner
│   ├── no_crash_slowmo.g6mod      # v2.0.0 — Race-free Crash/Hitch Auto Slow-Mo Removal
│   ├── bullet_time_cinema.g6mod   # v1.2.0 — Matrix Bullet Time + Weather/Clock Cycler
│   ├── rewind_vice.g6mod          # v2.2.0 — 8-Second Forza Rewind
│   └── gps_multistop.g6mod        # v2.1.0 — Multi-Stop Map GPS Route Planner
├── README.txt
├── LICENSE
└── LICENSE-GPL3
```

1. **Copy `ML6/`** onto your USB drive root (`/ML6/` → `/mnt/usb0/ML6/` on PS5) or to `/data/ML6/` via FTP.
2. **Launch GTA VI** on jailbroken PS5 (FW 11.60, `PPSA38500 v01.002.001`) and load into **Story Mode**.
3. **Send `ML6.elf`** to your PS5 payload loader — toggle mods ON in **Pause → Settings → MODS**, tune options in **MOD OPTIONS**, or hold **L1 + Touchpad** anytime for Panic Reset.

| Preloaded Mod | Keybinds / Controls |
|---|---|
| **Gravity Gun** (`v1.7.0`) | `L1` Weapon Wheel (`L1 + L3`), hold **L2** + **R1** Grab, D-Pad Up/Down Push/Pull, **R2** Launch, **Circle** Drop |
| **Vice Car HUD** (`v2.1.0`) | Automatic in car (`R3 + R1` cycles 6 themes live; Units/Position/Scale in `MOD OPTIONS`) |
| **Vehicle Spawner** (`v2.1.0`) | **R3 + D-Pad Right** menu (56 cars, Fix/Heal, Nitro, Engine) |
| **No Crash Slow-Mo** (`v2.0.0`) | Automatic once enabled (+ optional `Real-Time Weapon Wheel` in `MOD OPTIONS`) |
| **Bullet Time Cinema** (`v1.2.0`) | Hold **L3 + R1** Matrix slow-mo, **L3 + L1** weather, **L3 + Square** time preset |
| **Rewind Vice** (`v2.2.0`) | Hold **R3 + D-Pad Left** on foot or driving (8s 2x rewind) |
| **GPS Multi-Stop** (`v2.1.0`) | Drop pins on Pause Map (up to 8 stops); **R3 + D-Pad Down** Route Planner |

*(Developers looking for headers, RAGE 9 databases, Python CLI tools, and all 16 plugin sources can download **`ml6-sdk-v0.1-alpha.zip`** or clone this repository.)*

## The ML6 Ecosystem

| Component | Role | Status (`v0.1-alpha`) |
|---|---|---|
| **ML6 Core** | Native `ptrace`-free plugin loader & runtime `.g6patch` manager (`gta6_modloader.elf`, `gta6_modloader_daemon.elf`, 16-slot `.g6mod` split-section relocator) | Live-proven on PS5 FW 11.60 |
| **ML6 Hub** | Integrated in-game mod management (`Hub v7`: dedicated **Pause → Settings → MODS** tab, hover descriptions, `G6SB v2` sliders/toggles/actions, `TextDb::Find` hook, Panic Reset) | Live-proven on PS5 FW 11.60 (`67,500+` / `50,526+` frames) |
| **ML6 SDK** | C/C++ development libraries (`include/gta6/sdk.h`, 22 headers), RAGE 9 research databases, and 13 developer CLI tools | Host-verified (0 errors/warnings) + live-tested components |
| **ML6 Script** | Zero-compiler plain-text `.g6s` gameplay scripting VM (`vice_script_vm.g6mod`, 4 concurrent scripts with `WAIT` & hotkeys) | Built & host-tested (pending full PS5 gameplay test) |
| **ML6 Mesh** | Experimental runtime custom 3D asset pipeline (`.obj → .g6mesh`, `tools/gta6_mesh.py`, `<gta6/mesh_swap.h>`, `mesh_importer.g6mod`) | Experimental (GPU alloc / fresh `V#` / stock clones live-proven; multi-meshlet WIP) |
| **ML6 Studio** | Planned desktop GUI mod manager, visual `.obj` previewer, live console inspector & project builder | Planned (roadmap — not included in `v0.1-alpha`) |

### Key Features

- **Native In-Game Mod Management:** Dedicated **`MODS`** tab injected directly after `AUDIO` in **Pause → Settings** with live ON/OFF toggles, hover descriptions, integer/float sliders, and action buttons.
- **16-Slot Multi-Plugin Runtime:** Load multiple `.g6mod` plugins simultaneously inside boot-only `.ctors` XOM code caves (`180 KiB` code + `256 KiB` RW arena) with zero `ptrace`, `pt_mmap`, or `kernel_mprotect`.
- **Sub-Second LAN Hot-Reload:** Edit C code on your PC and hot-push updated `.g6mod` plugins, `.g6patch` tweaks, `.g6s` scripts, or `.g6mesh` assets over Wi-Fi (`TCP:9096`) without restarting GTA VI.
- **Shared Third-Party UI Bridge (`G6SB v2`):** Standalone external PS5 payloads (such as FPS unlockers or frame-gen mods) can register native Settings toggles and sliders via `<gta6/external_bridge.h>`.
- **Full RAGE 9 SDK & Databases:** Entity Pool iterators (`CPed`/`CVehicle`/`CObject`), cooperative x86-64 Script Fibers (`WAIT(ms)`), DIN hairline vector 2D HUD typography & quads/sprites (`draw2d.h`), live `CHandlingDataMgr` tuning, promise-free vehicle/weapon spawning, and 6,828 catalogued native handlers.
- **Verified `.g6patch` & `.g6s` Engines:** Mandatory original-byte verification + atomic rollback for binary patches, plus plain-text `.g6s` scripting with no C compiler required.

## Compatibility

| Target | Status |
|---|---|
| **PS5 FW 11.60** | Live-tested (`v0.1-alpha`) |
| **Other PS5 Firmwares / PS5 Pro** | Untested |
| **GTA VI `PPSA38500 v01.002.001`** | Supported & live-tested |
| **Other GTA VI Title IDs / Patches** | Unsupported (loader rejects mismatched hook signatures) |
| **Story Mode** | Supported alpha environment |

> **Release: `v0.1-alpha` (early alpha).** **ML6 Core** + **ML6 Hub** (dedicated **Pause → Settings → MODS** tab with
> hover descriptions, **14 simultaneous `.g6mod` plugins**, live `.g6patch` toggling, `G6SB v2` 12-slot bridge,
> `TextDb::Find` custom text hook, Entity Pool reads, 2D HUD rendering, and promise-free weapon delivery)
> are **live-proven on PS5 FW 11.60** (`67,500+` frames on `pid=152`/`210`, `50,526+` frames / 30+ min continuous
> Story Mode soak on `pid=344`). **ML6 Mesh** multi-meshlet `.obj → .g6mesh` replacement is **experimental** (see [Known Issues](#known-issues--experimental-features)).
> Expect crashes. Back up your saves and disable autosave before testing.

## What Has and Has Not Been Tested

| Live-tested on PS5 FW 11.60 | Evidence |
|---|---|
| **Hub v7 Dedicated `MODS` + `MOD OPTIONS` Tabs, 16 Simultaneous Plugins, Hover Descriptions & Live `.g6patch` Toggling** | Live-proven on `pid=152`, `pid=210`, `pid=344`, and `pid=378` (`67,500+` frames / `50,526+` frames 30+ min soak, zero crashes): dedicated **`MODS`** tab (`page=0x66473601`) + **`MOD OPTIONS`** tab (`page=0x6647363C`, zero scrolling past loaded mods!) right after `AUDIO`, live `.g6patch` revert from Settings (`tog=1`, `rcx=0x4c`), analog R2/L2 trigger suppression, and 4 KiB pipe-safe `ptwalk_write` |
| **Gravity Gun (`gravity_gun.g6mod` v1.7.0), Weapon Wheel Rename (`g6_weapon_rename_wheel_ex`) & DIN Vector HUD** | Live-proven on `pid=344` & `pid=378` (30+ min soak): `AddWeaponToInventory` (`0x03914BF0`) delivered `LAUNCHER_01` cleanly into `weapon_container`, `g6_weapon_rename_wheel_ex()` (`n_lbl=9`) renamed the L1 Weapon Wheel card & description live, `draw2d.h` rendered thin reticle + center-below action caption (`R1 GRAB` / `R2 LAUNCH`), and levitation/launch physics + 5 `MOD OPTIONS` controls worked cleanly |
| **Vehicle Spawner (`vehicle_spawner` v2.1.0), Rewind Vice (`rewind_vice` v2.2.0) & Bullet Time Cinema (`bullet_time_cinema` v1.2.0)** | Live-confirmed gameplay on PS5 FW 11.60 (`pid=95` & `pid=378`): spawning curated vehicles (`0x06DDD370`, now expanded to 56 vehicles / 8 categories), 2x time-rewind rollback (with slim VHS overlay + post-rewind ring retention), and Matrix green Bullet Time slow-mo |
| **RAGE 9 Unified GPU Allocation (`0x0E7911C0`) & Fresh Bindless `V#` Allocation (`0x0011FFF0`)** | Live-proven on `pid=344` (30+ min, zero crashes): `mesh_importer.g6mod` allocated unified `mtype=0xB, prot=0xF3` GPU buffers + fresh 16-byte bindless `V#` slots (`0x0011FFF0`), swapped verbatim stock `w_lr_speargun` (`152v/94t/2m`) and 1-meshlet custom `.g6mesh` payloads (`56v/84t`, `40v/60t`) with clean restore. *(Multi-meshlet custom swaps remain experimental — see below)* |
| **Hub v6 Native Settings UI & live plugin ON/OFF toggling** | Live-proven on `pid=115` (`11,108+` frames, zero crashes): `tog=8`, `rcx=0x4c`, `rewind_vice` paused and resumed ticks cleanly when toggled OFF/ON |
| **RAGE 9 Entity Pool globals** (`0x0D827180`, `0x0DCECE80`, `0x0DCEBCB0`) | Live-confirmed via `gta6_probe.elf` on `pid=95`, `pid=115`, `pid=134`, `pid=210`, `pid=344` (`Veh=332-653/700`, `Ped=120-281/600`, `Obj=2580-9230/27500`) |
| **Pause UI detection** (`ui_apps.h` `vtbl+0x38`) | Live-confirmed in Hub v6 & v7 (`pauseUi=1` in Pause, `pauseUi=2` in Settings) |
| Hub **v4** & **v5** with the LAN daemon | Hub v4: ~26 min (`53,983` frames); Hub v5: 9 plugins at once (`15,071+` frames) |
| Vehicle spawn through `0x06DDD370` (`vehicle_spawner.g6mod`) | Live-confirmed spawning vehicles in Story Mode on PS5 FW 11.60 (`pid=95`) |
| `gta6_probe` Duo Manager (`0x0C31F340`) | Live-confirmed (`meter=90, level=3` on `pid=95` & `pid=134`) |
| Object spawn, animation and bone attachment | Through the **standalone** money-spread payload |

| Implemented or host-checked, **experimental or not yet live-tested on PS5** | Notes |
|---|---|
| **Multi-meshlet custom 3D `.obj → .g6mesh` rendering (`mesh_importer.g6mod`)** | **Experimental / Known Issue:** verbatim stock clones and 1-meshlet swaps are crash-free, and the split-X 64-bit vertex bit-packing is live-verified, but multi-meshlet custom `.g6mesh` swaps currently trigger an RDNA2 GPU wavefront hang on render (external shader/BVH invariants under active investigation) |
| **Hub v7 `MOD OPTIONS` 2nd tab + Showcase HUD, Race-Free Slow-Mo & R3/R1 Keybind Overhaul (`vice_car_hud` v2.1.0 w/ 6 themes, `no_crash_slowmo` v2.0.0, `gps_multistop` v2.1.0 corner HUD, `vice_tuner` v2.3.0, `rewind_vice` v2.2.0, `bullet_time_cinema` v1.2.0, `gravity_gun` v1.7.0, `money_spread_lite` v2.2.0, `vehicle_spawner` v2.1.0, `npc_crowd_control` v2.1.0, `vice_devtools` v1.2.0, `vice_script_vm` v1.1.0, `vice_playground` v1.1.0, `dev_hud_inspector` v1.1.0)** | Built, XOM-audited, host-tested (including DIN vector font, draw-guard & `MAX_MODE` slow-mo verification), and ready across all 16 slots |
| **`vice_script_vm` `.g6s` hotkeys & Fiber Mission (`fiber.h`) gameplay** | Host-tested (including live Linux x86-64 fiber & `.g6s` VM execution), interactive gameplay effects pending console confirmation |
| **`config.ini` persistence across full game relaunch** | Written automatically on Settings toggle by daemon; cross-relaunch restore pending test |
| `gta6_modloader.elf`: one-shot `/data` and USB loading | |
| Panic Reset (`L1 + Touchpad`, `SET_TIME_SCALE` `0x06BC4840`) | Needs running script ticks |
| Gameplay of `gps_multistop`, `npc_crowd_control`, `vice_devtools`, `dev_hud_inspector` | |
| `protagonists.h`, `UIPROMPT`, and `/download0/` `fiDeviceRelative` mount (`handling.h`) | Static disassembly |

## Known Issues & Experimental Features

- **Custom 3D `.g6mesh` multi-meshlet swaps (Experimental):** The GPU allocator (`0x0E7911C0`), bindless `V#` slot allocator (`0x0011FFF0`), and split-X 64-bit vertex encoder in `tools/gta6_mesh.py` are live-verified on PS5 FW 11.60, and verbatim stock-drawable clones run with zero crashes. However, swapping in a multi-meshlet custom `.g6mesh` currently causes an RDNA2 GPU wavefront hang (`dbggc_wfdebug` / `Unsignaled CrossQueueBarrier`) when rendered, and held hero weapons use a separate high-detail drawable path still being mapped. Keep `mesh_importer.g6mod` for R&D testing only until this is resolved.
- **Settings Bridge slot cap:** `G6SB v2` reserves 8 plugin control slots (`[0..7]`) and 4 external/daemon `.g6patch` slots (`[8..11]`). If multiple slider-heavy plugins are enabled simultaneously, disable unused plugins in **Settings → MODS** to free slots in **Settings → MOD OPTIONS**.

## Read This First

- **Mods start OFF by default.** Plugins and `.g6patch` files discovered in `/data/gta6_mods/` or USB load in the `OFF` state first — open **Pause → Settings → MODS** to enable the ones you want (and ML6 Core remembers your choices in `config.ini`).
- **Back up your saves and disable autosave.** Code patches live in RAM and go away when the game closes, but the game can save what a mod changed (position, wanted level, clock, vehicles).
- **The LAN daemon has no authentication.** TCP:9096 accepts native code and runs it inside the game. By default any device with a private (RFC1918) address can use it. To limit it, list your PC's IPv4 address in `/data/gta6_mods/daemon_peers.txt` before you send the daemon. If that file exists but holds no valid address, or cannot be read, every client is refused. An address list is not authentication: do not run the daemon on a shared or untrusted network.
- **Installing the Hub briefly stops the game** (`SIGSTOP`). Code is written with DMAP `ptwalk_write` (fallback `mdbg_copyin`), data with `mdbg_copyin` (fallback `kernel_proc_copyin`).
- **No runtime uninstall.** The hooks stay until the game fully closes.
- **Do not submit Sony crash reports.** Plugin data lives in the game's coredump scratch buffer (`0x0E068000`) and may end up in the dump.
- **UI & Native Settings:** Hub v7 injects TWO dedicated native tabs right after `AUDIO` in **Pause → Settings**: **`MODS`** (`MOD LOADER` plugin ON/OFF switches + right-panel hover descriptions) and **`MOD OPTIONS`** (`G6SB v2` 12-slot bridge for plugin sliders, toggles, action buttons, and `.g6patch` switches — right at the top with zero scrolling!). In-game plugin menus use Rockstar's Type 1 toast channel (`ui_menu.h`) or `draw2d.h` quads/sprites/micro-font HUD (no ImGui renderer).
- **186 documented natives** out of **6,828 dumped handlers** in `database/natives_ppsa38500_01002001.json`. Names are behavioral estimates; 24 are marked live-tested and the rest are static disassembly ([reference](docs/NATIVE_REFERENCE.md)).
- **GTA V / RDR2 parity analysis:** See [`docs/GTAV_PARITY.md`](docs/GTAV_PARITY.md) for what matches ScriptHookV / OpenIV / GoldHEN today and what is statically mapped next.
- **CI runs on Linux and checks headers, databases and Python tools only.** It does not build or run PS5 binaries.
- **Two licenses.** The compiled loader ELFs are GPL-3.0; see [Credits & Licensing](#credits--licensing).

---

## Installing Mods (Hub v7)

Requires a jailbroken PS5 with an ELF loader (`elfldr` on TCP `9021`) and Python 3 on your PC (or any PS5 payload sender).

1. Extract the release ZIP.
2. Copy files to `/data/gta6_mods/` (FTP) or `gta6_mods/` on an exFAT/FAT32 USB drive (`usb0` or `usb1`; scan order is `/data` → `usb0` → `usb1`, and names starting with `_` or `.` are skipped):
   - `plugins/*.g6mod` (and verified `.g6patch` files) → `gta6_mods/`
   - `examples/scripts/*.g6s` → `gta6_mods/scripts/` *(optional, for `vice_script_vm.g6mod`)*
   - `examples/meshes/gravity_gun.g6mesh` → `gta6_mods/meshes/` *(optional / experimental — for ML6 Mesh R&D testing with `mesh_importer.g6mod`)*
3. Start GTA VI in Story Mode without any standalone hook ELF, then send the loader (we recommend `gta6_modloader_daemon.elf` — it is live-tested, enables live `Settings → MODS` `.g6patch` toggles, persists ON/OFF choices in `/data/gta6_mods/config.ini`, and serves `gta6_push.py` on TCP `9096`; one-shot `gta6_modloader.elf` exits after disk load and is not yet live-tested):
   ```bash
   python3 tools/gta6_deploy.py <PS5_IP> loader/gta6_modloader_daemon.elf
   # Or one-shot disk/USB loader (no LAN port 9096, no config.ini persistence):
   # python3 tools/gta6_deploy.py <PS5_IP> loader/gta6_modloader.elf
   ```
4. Open **Pause → Settings → MODS** to enable/disable plugins (`MOD LOADER` with hover descriptions), and switch one tab right to **Pause → Settings → MOD OPTIONS** to adjust active mod sliders, toggles, actions, and `.g6patch` switches (`8` plugin slots + `4` external/patch slots) without scrolling!
5. **Panic Reset:** hold **L1 + Touchpad** for 120 pad samples (~2–3.5 s). It forces all mods OFF and resets time scale to `1.0`.

Send the loader again after each game launch (when using the daemon, your ON/OFF choices in Settings are automatically saved to `/data/gta6_mods/config.ini`).

---

## Example Plugins

None of these has had its gameplay confirmed on a PS5, except where the status table says otherwise. Sizes come from `gta6_xom_check.py --plugin` and change with each build.

| Plugin | `.text` / RW | Controls | What it does |
|---|---|---|---|
| [`hello_toast`](examples/hello_toast/) | 267 / 368 B | L3, then R3 | Toast, sound and rumble. Tutorial code |
| [`vice_devtools`](examples/vice_devtools/) | 3,563 / 1,760 B | R3 + D-pad Up | **DevTools v1.2.0:** waypoint teleport (no fall protection), wanted level, heal, vehicle boost and body fix, time scale, clock presets, POV, rumble test |
| [`vehicle_spawner`](examples/vehicle_spawner/) | 3,303 / 3,704 B | R3 + D-pad Right | **Spawner v2.1.0:** 56 curated vehicles across 8 categories via `0x06DDD370`, vehicle-aware spawn offset & `-200m` ground snap, named spawn toast, Fix & Full Heal Car, Nitro Boost (55 m/s), engine toggle (**live-tested spawning on PS5 FW 11.60**) |
| [`npc_crowd_control`](examples/npc_crowd_control/) | 4,699 / 1,560 B | R1 + D-pad Down | **NPC & Crowd Director v2.1.0:** 8s focus latch (`1 NPC`) or `CROWD 22M` pool director (up to 16 NPCs within 22m: hands up, stare, flee, combat, clear), SFX/haptics & infinite ammo toggle |
| [`gps_multistop`](examples/gps_multistop/) | 11,541 / 3,272 B | Map, R3 + D-pad Down, `Settings → MOD OPTIONS` | **GPS Multi-Stop v2.1.0:** up to 8 map pins with instant SFX/haptic/bottom-center map toast + un-pin undo + deferred summary toast, whisper-quiet DIN-vector corner Route HUD (`BOT-RIGHT`, `BOT-LEFT`, `TOP-RIGHT`, `OFF` w/ 3s auto-dim), NN + 2-opt optimizer, armed hysteresis + 2s debounce & 3 `MOD OPTIONS` controls |
| [`rewind_vice`](examples/rewind_vice/) | 4,434 / 4,880 B | Hold R3 + D-pad Left | **Rewind Vice v2.2.0:** slim VHS letterbox + scanlines + bottom-bar `-X.Xs` DIN tape gauge & hairline, 8s 2x position & heading rollback on foot or in vehicles, post-rewind history retention & 300ms cooldown |
| [`bullet_time_cinema`](examples/bullet_time_cinema/) | 3,168 / 1,936 B | L3 + R1 (hold), L3 + L1, L3 + Square; `Settings → MOD OPTIONS` | **Matrix Bullet Time v1.2.0:** slow-mo with slim Matrix-green cinema filter, letterbox bars & bottom `BULLET TIME` DIN label, restores pre-bullet time scale cleanly, speed slider + filter toggle, 15 weather & 4 clock presets |
| [`dev_hud_inspector`](examples/dev_hud_inspector/) | 1,947 / 924 B | L1 + R3, L1 + Triangle | **Dev HUD v1.1.0:** non-blocking 750ms refresh (`g6_ui_owner == FREE`) telemetry readout (XYZ, heading, clock, HP, wanted, timescale) & PC coord dumper |
| [`money_spread_lite`](examples/money_spread_lite/) | 7,533 / 2,848 B | R1 + D-pad Up; quick flex `L2 + R1` / `L2 + L1` | **Full OG Money Spread v2.2.0:** all 8 viral flexing poses (`In-Face 7-Bill Flex`, `Dual 10-Bill Flex`, `Dual Face Spread`, `Dual Cash Clap`, `Wipe Tears w/ Cash`, `Money Phone`, `Selfie Flex`, `10-Bill Make It Rain`), 5 live props, on-foot + unarmed quick-flex safety & clean `DELETE_OBJECT` cleanup |
| [`vice_playground`](examples/vice_playground/) | 4,656 / 9,744 B | `Pause → Settings → MOD OPTIONS` | **Vice Playground v1.1.0:** Hub v7 showcase with native Wanted Stars int slider, Time Scale float slider, thin crosshair + mid-right vehicle pool counter & bottom mission bar (`draw2d.h`), Boost Nearby Cars pool action (`pools.h`), and linear Vice Contract mission (`fiber.h`) |
| [`vice_tuner`](examples/vice_tuner/) | 9,950 / 3,784 B | `Settings → MOD OPTIONS`, R1 + D-pad Right, hold `L3` Nitro | **Deep Live Vehicle Tuner & Garage v2.3.0:** 5 instant Presets (`Stock`, `Hypercar`, `Drift Spec`, `Monster Ram`, `Lowrider CoM`), `CHandlingData` + dt-normalized Havok turbo/brakes/downforce/drift & debounced L3 Nitro (`R2`-safe) w/ bottom pulsing hairline, despawn-safe stock restore & toggleable bottom-center HUD |
| [`gravity_gun`](examples/gravity_gun/) | 15,018 / 3,648 B | L1 Wheel or L1 + L3; **hold L2** + R1 Grab, D-pad Up/Down Push/Pull, R2 Launch/Punt, Circle/release L2 Drop, L1+Left Prop, L1+Right Bind/Restore; `Settings → MOD OPTIONS` | **Half-Life 2 / GTA V Gravity Gun v1.7.0:** live-verified L1 Weapon Wheel auto-give (`0x03914BF0`) + all-9-group Weapon Wheel rename (`g6_weapon_rename_wheel_ex`), thin reticle + below-center `R1 GRAB` / `R2 LAUNCH` DIN caption, levitation/punt physics & 5 live `MOD OPTIONS` controls |
| [`vice_car_hud`](examples/vice_car_hud/) | 9,847 / 2,200 B | `R3 + R1` in car (cycle theme); `Settings → MOD OPTIONS` | **Vice Car HUD v2.1.0:** racing digital tachometer (aspect-exact radians) & 7-seg speed (`mph`/`kmh`), gear `R/N/1..6`, `T/B` bars, HP & tell-tales on dark HDR-tuned glass, **6 themes** defaulting to **`OEM Rockstar`** (`0`), 3 screen positions, frame write-buffer draw guard & 4 `MOD OPTIONS` controls |
| [`no_crash_slowmo`](examples/no_crash_slowmo/) | 1,279 / 472 B | Automatic (`Settings → MOD OPTIONS`) | **No Crash Slow-Mo v2.0.0:** removes forced vehicle crash, impact, stunt cam, alive-player reaction & streaming-hitch auto slow-mo (`fwTimer` layers `0,3,4,5,6`) with zero-race `MAX_MODE` protection while keeping Bullet Time & Weapon Wheel intact (+ optional `Real-Time Weapon Wheel` toggle) |
| [`vice_script_vm`](examples/vice_script_vm/) | 6,286 / 8,480 B | Push `.g6s` scripts or drop in `/data/ML6/scripts/` | **Vice Script VM v1.1.0:** Zero-compiler `.g6s` bytecode script VM supporting 4 concurrent scripts with `WAIT`, hotkeys, entity/weather/clock/wanted actions & fading bottom-center DIN banner ([syntax](examples/scripts/README.md)) |
| [`mesh_importer`](examples/mesh_importer/) | 7,798 / 4,280 B | `gta6_push.py <IP> mesh <file.g6mesh>` or `/data/ML6/meshes/` | **Experimental (ML6 Mesh):** live PS5 RAGE 9 `.obj → .g6mesh` GPU buffer & bindless `V#` swapper supporting 4 simultaneous donor slots with 6-frame quiesce, deferred GPU frees, and clean stock revert ([guide](examples/meshes/README.md)) |

Press the first button before the second. Right-stick (`R3`) and right-bumper (`R1`) combinations are mapped so every active menu/action opens cleanly with two hands without `L3 + D-Pad` conflicts (`bullet_time_cinema` and `vice_devtools` both set time scale, so the last one wins).

---

## For Mod Developers

Requirements: Python 3.9+, GNU Make and a Unix shell, and the [PS5 payload SDK](https://github.com/ps5-payload-dev/sdk). Host tests also need `clang` or `gcc`. Building is done on Linux; macOS and native Windows are untested.

```bash
git clone https://github.com/ClumsyPandal1/ML6.git
cd ML6
export PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk
make
python3 tests/test_sdk.py
make bundle
```

Create a plugin:

```bash
python3 tools/gta6_new_mod.py my_first_mod --author YourName
cd my_first_mod
make
```

Send `loader/gta6_modloader_daemon.elf` once per game launch (read the security warning above), then rebuild and push on each save:

```bash
make watch PS5_HOST=<PS5_IP>
```

[`docs/GETTING_STARTED.md`](docs/GETTING_STARTED.md) covers the callbacks and RAGE 9 pitfalls.

### SDK headers

`<gta6/sdk.h>` includes all of these except `external_bridge.h` and `script_vm.h` (include those explicitly when needed).

| Header | Contents |
|---|---|
| `natives.h` | Typed native wrappers and 15 `G6_WEATHER_*` hashes found in the live `CWeather` table (`SET_WEATHER_TYPE` itself is static-only) |
| `weapons.h` | Weapon groups, 32-bit weapon hashes (including live `G6_WPN_HASH_SPEARGUN`), promise-free `g6_give_weapon_direct()` (`0x03914BF0`), `CItemInfo`/`CItemDatabase` renaming & Hub v7 custom `TextDb::Find` slots |
| `protagonists.h` | Jason and Lucia hashes, partner ped, duo meter and level, ped groups |
| `ui_apps.h` | Is a UI app or the weapon wheel open (`vtbl+0x38`); UIPROMPT |
| `ui_menu.h` | Text menu over the Type 1 toast |
| `settings_bridge.h` | Shared Native Settings Bridge (`G6SB v2` at `0x0E0A8000`, 12 slots): bool toggles, int/float sliders & action buttons for plugins & standalone payloads |
| `external_bridge.h` | Zero-dependency single-header `G6SB v2` client for external standalone PS5 ELF payloads (e.g., frame-gen / FPS unlockers) |
| `script_vm.h` | Shared `.g6s` bytecode ISA (`G6SC`) & mailbox ABI for `vice_script_vm.g6mod` |
| `pools.h` | RAGE 9 Entity Pools (`CPed`, `CVehicle`, `CObject`), sector-packed world coords, `fwScriptGuid` handles, per-program Script Globals |
| `draw2d.h` | 2D screen quads (`0x06B7F960`), textured sprites (`0x06B848F0`), crosshairs, progress bars, DIN hairline vector font (`g6_draw_text_vec`), write-buffer draw guard (`0x0E6B6FE8`) & 7-segment HUD |
| `fiber.h` | x86-64 stackful cooperative Script Fibers (`g6_fiber_wait_ms()`) for linear ScriptHookV-style missions & scripts |
| `handling.h` | Live `CHandlingDataMgr` (`0x0C57EE48`), FPS/flip globals (`0x0E3BE220`/`0x0E7BBB08`), Tier-1 `fiDeviceRelative` mount (`0x008D3CA0`) |
| `mesh_swap.h` | **Experimental:** runtime PS5 RAGE 9 custom 3D mesh (`.g6mesh` MSLT + split-X 64-bit quantized VB) unified GPU allocator (`0x0E7911C0`), bindless `V#` allocator (`0x0011FFF0`) & drawable swapper |
| `sim.h`, `math.h` | Deadlines, RNG, distances, trig and number formatting without libc |
| `models.h`, `clips.h`, `bones.h` | Asset hashes |

### Tools

```bash
python3 tools/gta6_hash.py prop_am_com_cash_pile_pocket_01a HURRICANE        # JOAAT-32 and Murmur3-64
python3 tools/gta6_search.py natives waypoint                                # search the databases
python3 tools/gta6_mesh.py compile my_gun.obj -o my_gun.g6mesh --donor speargun  # compile any .obj to PS5 .g6mesh
python3 tools/gta6_mesh.py preset gravity_gun -o examples/meshes/gravity_gun.g6mesh # build bundled HL2 Gravity Gun
python3 tools/gta6_push.py <PS5_IP> mesh examples/meshes/gravity_gun.g6mesh  # live-inject custom 3D mesh to PS5 GPU!
python3 tools/gta6_push.py <PS5_IP> script examples/scripts/vice_escape.g6s  # live-push .g6s script to vice_script_vm
python3 tools/gta6_push.py <PS5_IP> list                                     # list / push / unload / patch / mesh / script / logs / status
python3 tools/gta6_watch.py <PS5_IP> examples/gps_multistop                  # rebuild, audit, push, tail logs
python3 tools/gta6_patch.py validate my_tweak.g6patch --eboot eboot.bin      # validate / compile / port .g6patch files
python3 tools/gta6_deploy.py <PS5_IP> tools/gta6_probe.elf                   # send an ELF to elfldr
python3 tools/gta6_sdk_doctor.py --eboot /path/to/decrypted_eboot.bin        # full SDK integrity & RVA doctor
python3 tools/gta6_sigscan.py /path/to/decrypted_eboot.bin                   # 42 signatures; only tried on v01.002.001
python3 tools/gta6_docgen.py --check                                         # are the generated docs current?
python3 tools/gta6_bundle.py --check                                         # check build output
```

`gta6_probe.elf` only reads game memory.

---

## How It Works

Code goes into boot-only `.ctors` initializers that the game does not run again: 16 plugin slots (180 KiB) plus 16 KiB for the Hub, out of 234.45 KiB catalogued by static analysis. Strings, constants and globals go into a 16 KiB RW slice per slot (256 KiB in total), because PS5 code pages cannot be read as data. The loader does not use `ptrace`, `pt_mmap` or `kernel_mprotect`; in our testing those led to texture corruption and crashes.

**Not compatible with the standalone money-spread payload at run time.** Their reserved memory ranges do not overlap, but both use the same hook sites, so the loader refuses to start if those are already patched. VI-Patch and HSgod FPS Unlocker ranges were checked statically; running together has not been tried.

Details: [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md), [`docs/TROUBLESHOOTING.md`](docs/TROUBLESHOOTING.md), and [`CHANGELOG.md`](CHANGELOG.md). Generated references: [`docs/NATIVE_REFERENCE.md`](docs/NATIVE_REFERENCE.md) and [`docs/ASSET_REFERENCE.md`](docs/ASSET_REFERENCE.md). To contribute: [`CONTRIBUTING.md`](CONTRIBUTING.md).

---

## Development Roadmap

Priorities are driven by hardware testing findings and contributor research (no fixed release dates).

- **`v0.1-alpha` — Foundation (Current):**
  - Native 16-slot `ptrace`-free plugin runtime (**ML6 Core**) & dedicated `Pause → Settings → MODS` UI (**ML6 Hub v7**)
  - 22-header C/C++ SDK, 6,828 catalogued / 186 documented natives, 13 CLI tools, `.g6patch` engine, `.g6s` script VM, and 16 bundled plugins
- **Alpha Stabilization Priorities:**
  - Complete live PS5 hardware verification across all 16 bundled plugins, `G6SB v2` sliders/actions, `config.ini` cross-relaunch persistence, and `g6_weapon_rename_wheel_ex()`
  - Community native naming sprint across the 6,828 dumped RAGE 9 handlers (`ADD_BLIP_*`, `SET_ENTITY_INVINCIBLE`, `TASK_GO_TO_COORD`, etc.)
- **ML6 Mesh Milestones:**
  - Validate the newly mapped non-meshlet classic Index-Buffer draw path (`geom+0x40 == NULL`, `0x2F1A65`/`0x2F17B5`) & stock-topology morph mode
  - Resolve multi-meshlet RDNA2 shader invariants (`128`-vertex alignment / `tc <= vc`) and finish held hero weapon drawable mapping
- **Future Ecosystem & ML6 Studio:**
  - Additional PS5 firmware and GTA VI game-build porting via `tools/gta6_sigscan.py`
  - **ML6 Studio** desktop environment for visual plugin management, `.obj` previewing, live console diagnostics, and project scaffolding

---

## Credits & Licensing

Created by **[ClumsyPandali (@ClumsyPandal1)](https://github.com/ClumsyPandal1)** and ML6 contributors.

- **`loader/src/ptwalk.c`** (and `include/gta6/ptwalk.h`) is a port of DMAP page-walk code from **ps5debug-NG by OpenSourcereR**, licensed **GPL-3.0-only**.
- The compiled PS5 ELF binaries (`gta6_modloader.elf`, `gta6_modloader_daemon.elf`, and `tools/gta6_probe.elf`) link that code and/or the **`ps5-payload-dev/sdk`** runtime (GPL-3.0-or-later), so **the compiled ELFs are GPL-3.0** ([`LICENSE-GPL3`](LICENSE-GPL3)). All repository source and build files ship in the release ZIP; the upstream SDK source is at <https://github.com/ps5-payload-dev/sdk>.
- SDK headers, examples, tools and databases are **MIT** ([`LICENSE`](LICENSE)), except the two `ptwalk` files above.

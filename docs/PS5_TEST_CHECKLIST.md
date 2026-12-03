# ML6 (`v0.1-alpha`) PS5 Live TV Test Checklist (`PPSA38500 v01.002.001`, FW 11.60)

Use this checklist on your TV to verify every feature of **ML6 Core + ML6 Hub (v7)** end-to-end before tagging a release.

> **Before starting:** Stay in **Offline Story Mode**, disable autosave, and back up your save.

---

## 1. Hub v7 Native `Pause → Settings → MODS` Tab & Hover Descriptions

- [ ] Open **Pause → Settings** and press **R1** past `AUDIO` to open the dedicated **`MODS`** tab.
- [ ] Hover over each of the **14** plugins in **`MOD LOADER`**: verify the right-hand Settings panel displays each mod's custom description + controls + `v<ver> by <author> - Active`.
- [ ] Scroll down to **`MOD CONTROLS & PATCHES`**: verify native toggles, sliders (`Wanted Stars`, `Game Time Scale`, `Grav Launch Speed`, `Car Top Speed Mult`, etc.), and controls (`Boost Nearby Cars`, `Vice Contract Mission`) appear cleanly. *(Note: `G6SB v2` reserves 8 plugin control slots + 4 external/patch slots; if all 14 plugins are loaded at once, disable one unused slider plugin if a control doesn't appear.)*
- [ ] Toggle a plugin OFF and back ON in `MOD LOADER`: confirm clean unload/reload with zero freeze.

---

## 2. Custom 3D Model Import (`.obj → .g6mesh`) — Experimental / R&D Only

> **Known Issue:** Verbatim stock clones and 1-meshlet custom `.g6mesh` swaps are crash-free on FW 11.60, but multi-meshlet custom `.g6mesh` swaps (including the 10-meshlet `gravity_gun.g6mesh` preset) currently cause an RDNA2 GPU wavefront hang when rendered. Skip this section during general SDK stability testing unless you are actively debugging `.g6mesh` rendering.

- [ ] Verify **`mesh_importer.g6mod`** is active (`python3 tools/gta6_push.py <PS5_IP> list`).
- [ ] *(R&D only)* Push a 1-meshlet test `.g6mesh` or the bundled preset (`576` verts, `546` tris, `10` meshlets):
  ```bash
  python3 tools/gta6_push.py <PS5_IP> mesh examples/meshes/gravity_gun.g6mesh
  ```
- [ ] Test live revert back to the stock Rockstar model:
  ```bash
  python3 tools/gta6_push.py <PS5_IP> unmesh
  ```

---

## 3. Gravity Gun (`v1.5.2`) Gameplay & L1 Weapon Wheel Delivery

- [ ] Unpause Story Mode: watch for the toast **`GRAVITY GUN EQUIPPED`** and confirm a launcher weapon is delivered cleanly into the Longarm slot on the L1 Weapon Wheel via promise-free `AddWeaponToInventory` (`0x03914BF0`). *(If missed or unarmed, press **L1 + D-Pad Right** while unarmed to add & equip it, or press **L1 + L3** for manual arm.)*
- [ ] Hold **L1** to open the native Weapon Wheel: confirm the equipped weapon sits cleanly in the Longarm slot. *(Note: overriding the bottom-right info card title string is still a known WIP item.)*
- [ ] Tap **R2** (both hip-fire and while holding **L2**): confirm **ZERO** live rockets/spears fire (Hub v7 digital + analog R2 suppression).
- [ ] **Vehicles:** **Keep holding L2** aimed at a nearby car → confirm cyan **`LOCK VEH R1 GRAB`** HUD banner → press **R1** to levitate (stay holding **L2**!) → **D-Pad Up/Down** to push/pull → press **R2** to launch (or release **L2** / press **Circle** to drop)!
- [ ] **NPCs:** Hold **L2** aimed at a pedestrian → confirm **`LOCK PED R1 GRAB`** → press **R1** to levitate → press **R2** to launch!
- [ ] **Props:** Hold **L2** aimed at a traffic cone / bin / chair → confirm **`LOCK OBJ R1 GRAB`** → grab & launch!
- [ ] **HL2 Instant Gravity Punt:** Hold **L2** until locked on a car/NPC/prop (without pressing R1) → tap **R2** → confirm instant blast impulse!
- [ ] **Clean Revert:** Toggle `Gravity Gun` OFF in **Pause → Settings → MODS**: confirm clean unload and label restore with zero crash.

---

## 4. Showcase Plugins (`vice_playground`, `vice_tuner`, `vice_script_vm`)

- [ ] **`vice_playground` (`Settings → MODS`):**
  - [ ] Adjust **Wanted Stars** integer slider (0 → 3 → 0) and confirm wanted level updates on unpause.
  - [ ] Adjust **Game Time Scale** float slider (1.0 → 0.3 → 1.0) and confirm slow-motion toggles cleanly.
  - [ ] Click **Boost Nearby Cars** action button and unpause: confirm nearby traffic surges forward.
  - [ ] Toggle **Vice Contract Mission** ON and unpause: confirm cooperative fiber mission (`fiber.h` `WAIT(ms)`) runs cleanly across waypoint + travel steps without hanging.
- [ ] **`vice_tuner`:** Get inside any car, press **R3 + D-Pad Right** to open the handling tuner menu (`Top Speed`, `Mass`, `Aero Drag` multipliers + dump/restore), or tweak **`Car Top Speed Mult`** in `Settings → MODS`, and confirm vehicle physics changes and restores cleanly on disable.
- [ ] **`vice_script_vm`:** Trigger bundled `.g6s` hotkeys (`vice_escape.g6s` / `midnight_heist.g6s`) or live-push a script:
  ```bash
  python3 tools/gta6_push.py <PS5_IP> script examples/scripts/vice_escape.g6s
  ```

---

## 5. `.g6patch`, `config.ini` Persistence, Panic Reset & `gta6_probe.elf`

- [ ] Test `tools/gta6_probe.elf`: confirm packed sector world coordinates (`Player pos=(x, y, z)` matches actual Vice City world meters, not tiny local `0..32` floats):
  ```bash
  python3 tools/gta6_deploy.py <PS5_IP> tools/gta6_probe.elf
  ```
- [ ] Push a verified `.g6patch`, toggle it OFF/ON in **Pause → Settings → MODS**, and confirm byte-exact restore.
- [ ] **Panic Reset:** Hold **L1 + Touchpad** for ~3 seconds during gameplay → confirm all mods switch OFF and `Time Scale` resets to `1.0`.
- [ ] **Cross-Relaunch Persistence:** Toggle 1–2 mods OFF in `Settings → MODS`, close GTA VI completely, relaunch Story Mode, send `gta6_modloader_daemon.elf`, and verify `/data/gta6_mods/config.ini` restores your exact ON/OFF selections.
- [ ] *(Optional — advanced)* Verify one-shot `loader/gta6_modloader.elf` loading from `/data/gta6_mods/` or USB (`gta6_mods/`).

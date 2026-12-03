# ML6 Core & ML6 Hub Architecture (`v0.1-alpha`, `PPSA38500 v01.002.001`)

Memory and cross-reference claims here come from static analysis of `eboot.bin` combined with live verification on PS5 FW 11.60 (**ML6 Core** + **ML6 Hub v7** + 14 `.g6mod` plugins + `.g6patch` + dedicated `MODS` tab). See the status table in [`README.md`](../README.md) for the exact live-tested vs. static-only split.

## 1. Memory Layout

The loader does not use `ptrace`, `pt_mmap` or `kernel_mprotect`. In our testing, using them on a running GTA VI led to delayed texture corruption and crashes.

Writes into the game use three paths:

| Target | First choice | Fallback |
|---|---|---|
| Code (`PT_LOAD[0]`) | `ptwalk_write` (kernel DMAP, 4 KiB chunks to stay below FreeBSD `PIPE_MINDIRECT`, read back after writing) | `mdbg_copyin` |
| Data (RW memory) | `mdbg_copyin` | `kernel_proc_copyin`, one 4 KiB page at a time |

**Installing the Hub stops the game briefly** with `SIGSTOP`: the loader writes Hub state, writes the Hub XOM blob, and patches **six** hook sites (`PAD`, `SCR1`, `SCR2`, `TEXT_FIND`, `SETTINGS_POP`, `SETTINGS_TAB`), then sends `SIGCONT`. If a write fails it restores the original bytes in reverse order; if rollback also fails it logs `[CRITICAL]` and leaves the game stopped so it can be closed cleanly from the PS5 menu. Loading or replacing a `.g6mod` plugin later does not stop the game; applying/reverting a `.g6patch` code patch stops the game briefly for atomic patching. Hub hooks stay until the game closes.

Before installing, the loader checks the title ID, the bytes around all six hook sites, a 16-byte signature at the Hub cave, and that the Hub state memory reads as zero. Plugin caves are not signature-checked.

### Code caves

`database/memory_map.json` catalogues 28 caves (234.45 KiB). Each lies inside a `.ctors` initializer that `DT_INIT` runs once at startup. Static analysis found no outside references, calls or branches in any of them. Indirect calls were not traced.

| Tier | Caves | Shape |
|---|---|---|
| A | 22 (183.03 KiB) | Straight-line constructors that end in `ret` |
| B | 6 (51.42 KiB) | Parts of constructors. B03, B04 and B05 stop before the end; B01, B02 and B06 start in the middle. Not `ret`-ended |

| Use | Range | Size |
|---|---|---|
| Hub v7 code | `0x04790000..0x04794000` (inside A01) | 16 KiB reserved, `8,531 B` used (`rw_data=0 B` strict XOM) |
| 16 plugin code slots | A01 upper 16 KiB (`0x04794000`), A02..A11, B01..B03, B05, B06 | 184,304 B = 180 KiB; 5.33 to 24.34 KiB each |

A12..A22 and B04 are not used.

### RW memory

- **Hub state:** `0x0E0AC000..0x0E0AE000` (8 KiB, immediately above the Settings UI inside the same static 496 KiB scratch buffer). Moved out of `PT_LOAD[3]` tail `0x0E7C6800` after live PS5 testing revealed PS5/GTA VI runtime allocator data (`MMENOL08`) at `0x0E7C6F80+`. The loader still checks that it reads as zero before installing.
- **Plugin arena:** `0x0E068000..0x0E0A8000`, 256 KiB active (16 KiB per slot), inside the game's 512 KiB coredump scratch buffer (`0x0E067570..0x0E0E7570`). On its first script tick the Hub touches every 4 KiB (`0x1000`) so the pages exist before a plugin is written. No direct code reference to the arena was found, but the crash handler (`0x0847C140`) reads the buffer. Plugin data can end up in a crash dump, so do not submit crash reports.
- **Native Settings UI & `G6SB v2` Bridge:** `0x0E0A8000..0x0E0AC000` (16 KiB, immediately above the plugin arena inside the same scratch buffer). Holds the `G6SB v2` shared bridge (`0x7C0` B, 12 total control slots: 8 plugin slots `[0..7]` + 4 external/daemon `.g6patch` slots `[8..11]`), cloned native Rockstar vtables (toggle, s32 slider, f32 slider) with no-op destructors and Restore-Defaults guards, synthetic text table for `TextDb::Find` (including 3 public custom slots `0x6647363D..0x6647363F`), hover description buffers, and live row descriptors for the dedicated **Pause → Settings → MODS** tab.

---

## 2. Native Settings UI & `G6SB v2` Bridge

Hub v7 hooks three Rockstar UI sites:
1. **`0x051D2470` (`SETTINGS_TAB`):** Appends a dedicated **`MODS`** tab (`page_hash = 0x66473601`, layout `JOAAT("default")`) immediately after `AUDIO`.
2. **`0x052BF070` (`SETTINGS_POP`):** When `SettingsPagePopulate` runs for `0x66473601`, injects two native Rockstar groups: **`MOD LOADER`** (every loaded `.g6mod` slot, with hover descriptions in the right-hand Settings panel) and **`MOD CONTROLS & PATCHES`** (up to 12 `G6SB v2` controls: 8 plugin + 4 external/patch).
3. **`0x01F6B340` (`TEXT_FIND`):** Resolves synthetic text hashes `0x66473600..0x6647363F` to live ASCII strings in RW memory for tab/group/row labels, right-hand hover descriptions, and 3 public plugin custom slots (`0x6647363D..0x6647363F`).

---

## 3. Plugin Relocator & `.g6patch` Engine

PS5 code pages are execute-only, so a cave cannot hold strings, float constants or jump tables. Code in a cave reaches the RW arena PC-relative: the distance is 84 to 155 MB, within the signed 32-bit range.

Loading a `.g6mod` (an `ET_REL` x86-64 ELF):

1. `SHF_ALLOC | SHF_EXECINSTR` sections go to the slot's code cave.
2. Other `SHF_ALLOC` sections go to the slot's 16 KiB RW slice.
3. Undefined `memcpy`, `memset` and `memmove` resolve to the Hub's versions. Any other undefined symbol is an error.
4. `SHT_RELA` entries of type `R_X86_64_64`, `PC32`, `PLT32` and `PC64` are applied. `GOTPCREL`, `GOTPCRELX` and `REX_GOTPCRELX` get an 8-byte entry in a synthetic GOT at the end of the RW slice. Other types are rejected.
5. Data and then code are written while the slot is inactive.

The relocator takes what `mk/g6mod.mk` produces, not any ELF: `SHT_REL` and TLS sections are rejected, and `.init_array` is not run. `tools/gta6_xom_check.py` is a structural check only. It does not disassemble the plugin.

Loading a `.g6patch` (verified INI patch file):
- Enforces build tag (`PPSA38500_01002001`), mandatory original-byte verification (`orig=`), anti-overlap against all protected Hub/plugin/community ranges and other active `.g6patch` writes, atomic `SIGSTOP` apply/revert with automatic rollback, and automatic registration as a live ON/OFF toggle in **Settings → MODS** (when using the daemon).

---

## 4. Slot Lifecycle

| State | Meaning | Next |
|---|---|---|
| `EMPTY` | No plugin | `PENDING_INIT` when the loader has written one |
| `PENDING_INIT` | Waiting for the script thread to call `on_init()` | `ACTIVE`, or `FAILED` if `on_init()` returned non-zero |
| `ACTIVE` | Gets `on_pad()` and `on_tick()` | `PENDING_DISABLE` (turned off in Settings or Panic Reset) or `PENDING_UNLOAD` (loader) |
| `FAILED` | `on_init()` failed. `on_unload()` is not called | `PENDING_UNLOAD` |
| `PENDING_DISABLE` | Waiting for pad callbacks to drain, then `on_unload()` | `DISABLED` |
| `DISABLED` | Off, still resident | `PENDING_INIT` (turned on again in Settings) or `PENDING_UNLOAD` |
| `PENDING_UNLOAD` | Waiting for pad callbacks to drain, then `on_unload()` if the plugin is initialized | `UNLOADED` |
| `UNLOADED` | The loader may reuse the slot | `EMPTY` |

- State changes that run plugin code happen on the script thread. Script ticks continue while the game is paused.
- Pad callbacks only go to `ACTIVE` slots, and a counter tracks callbacks still running.
- Panic Reset (`L1 + Touchpad` hold) turns `ACTIVE` slots to `PENDING_DISABLE`, `PENDING_INIT` slots to `DISABLED`, and resets time scale to `1.0`.
- Replacing a plugin unloads the old one first. If a write then fails, the old plugin is not restored.
- The design holds 16 plugins. **14 `.g6mod` plugins + 9 `G6SB v2` controls** (and `10` plugins + `.g6patch` on `pid=152`) have been loaded and ticked simultaneously on PS5 FW 11.60. The effect of a hot reload on frame time has not been measured.

---

## 5. Network and Trust

`gta6_modloader_daemon.elf` listens on TCP:9096 and runs the native code / patches it receives. There is no authentication or signature. Without `/data/gta6_mods/daemon_peers.txt` it accepts RFC1918 and loopback addresses; with the file, only the listed IPv4 addresses (up to 8). If the file exists but has no valid address, or cannot be read, the daemon accepts no one.

One loader at a time: there is no lock between two loader payloads. Wait for one to finish before you send another.

---

## ML6 Mesh — Custom 3D Asset Pipeline (`.obj` → `.g6mesh` Experimental Runtime PS5 GPU Swap)

GTA VI PS5 streams RAGE 9 drawables as `MSLT` meshlets paired with 64-bit quantized vertex streams (`166/166` live drawables verified on `pid=210`). Instead of repacking encrypted/AMPR `.rpf`/`.pdr` archives, `mesh_importer.g6mod` + `include/gta6/mesh_swap.h` + `tools/gta6_mesh.py` provide an experimental runtime GPU swap pipeline:

1. **PC Compile (`tools/gta6_mesh.py`):** Quantizes any Wavefront `.obj` into RAGE 9's 128-byte VB header + live-verified split-X 64-bit positions `(qy16 << 48) | ((qx24 >> 8) << 32) | (qz24 << 8) | (qx24 & 0xFF)` (verified against `eboot.bin`'s embedded `gfx1013` decoder at `0xA557200` and live stock `w_lr_speargun` triangles), packs normals/UVs/colors/weights with zero inter-stream gaps (`nverts % 8 == 0`, even `v_start`), clusters triangles into ≤128-vertex / ≤128-triangle RAGE 9 `MSLT` meshlets, and emits a self-contained `.g6mesh` (`G6MS`) file.
2. **PS5 Unified GPU Allocation & Fresh Bindless `V#` (`g6_gpu_alloc` / `g6_vsharp_alloc`):** The loader communicates with `mesh_importer.g6mod` via the `G6MMBOX1` mailbox. On the script thread, `mesh_importer` allocates 128-byte-aligned PS5 unified CPU+GPU memory (`SCE_KERNEL_MTYPE_C_SHARED`, `mtype=0xB`, `prot=0xF3`) through GTA VI's `GAME_PHYSICAL` `grcBuffer` allocator (`0x0E7911C0`; `0x0E7911B0` serves `GAME_VIRTUAL` buffers with flags bit 1). Before exposing new buffers to the GPU, `mesh_swap.h` performs a full `clflush` + `mfence` cache flush and allocates brand-new 16-byte bindless `V#` descriptor slots via `0x0011FFF0` (never mutating live `V#` slots in place).
3. **Quiesced Drawable Swap & Deferred Free:** After the loader writes and reads back the VB and MSLT buffers via `proc_write_rw`, `mesh_importer` pins the donor in `CStreaming` (`0x011B5490`), quiesces LOD0 for 6 frames (`drw+0x70 = -1e9f`), resolves `fwArchetype` (`0x0E561800` → `0x0E758058`) → `g_DrawableStore` (`0x0E792598`) / `g_FragmentStore` (`0x0E799630`) / `g_DwdStore` (`0x0E7924D0`), redirects all present `grcFvf` channels and 23 `VB_HDR` shader channel slots, updates `grcVertexBuffer`, `MSLT`, fresh `V#` pointers, and culling bounds, and defers `g6_gpu_free()` (`0x0E7911C0` `vtbl+0x10`) by 8 frames on swap/revert so in-flight GPU command buffers finish cleanly.
4. **Experimental Status:** Verbatim stock-drawable clones and 1-meshlet custom swaps ran 30+ minutes with zero crashes on PS5 FW 11.60 (`pid=344`), while multi-meshlet custom `.g6mesh` swaps currently trigger an RDNA2 GPU wavefront hang under active investigation.

## Native Weapon Wheel & Promise-Free Inventory (`include/gta6/weapons.h`)

- **Promise-Free Giving:** Raw `GIVE_WEAPON_TO_PED` (`0x06D860F0`) binds a script promise (`0x032DB970`) and crashes plugin threads. `g6_give_weapon_direct()` bypasses the script wrapper and calls the underlying pure C++ engine function `AddWeaponToInventory` (`0x03914BF0`) via `GetPedInventoryComponent` (`0x01ADFF60`), verified zero script promises and zero `scrThread` reads across 170 reachable callees.
- **Custom Weapon Wheel Labels:** Hub v7's lock-free `TextDb::Find` (`0x01F6B340`) detour reserves 3 public custom slots (`0x6647363D..0x6647363F`, `g6_text_set_custom()`). Plugins can update a weapon's `CItemDatabase+0x110` (`0x0DCEDB10`) `LABEL_TYPE_LABEL` / `LABEL_TYPE_ALT_NAME` / `LABEL_TYPE_DESC` / `LABEL_TYPE_BRAND` hashes via `g6_weapon_rename_wheel()` and restore originals cleanly on unload.

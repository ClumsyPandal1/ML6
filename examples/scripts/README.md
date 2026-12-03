# Drop-In `.g6s` Scripts (No C Compiler Required!)

Put plain-text `.g6s` scripts in `/data/gta6_mods/scripts/` (or `gta6_mods/scripts/` on a USB drive) alongside `vice_script_vm.g6mod`, or push one live over LAN:

```bash
python3 tools/gta6_push.py <PS5_IP> script examples/scripts/vice_escape.g6s
```

The PS5 loader compiles `.g6s` files directly into verified `G6SC v1` bytecode (with CRC32 + jump/register/string bounds checking) and delivers them into `vice_script_vm.g6mod` (up to 4 concurrent scripts). All `wait` timers run safely on GTA VI's native script-thread stack.

## Supported Instructions

| Directive / Command | Example | Effect |
|---|---|---|
| `name "<title>"` | `name "My Script"` | Script display name |
| `hotkey <BTN> [+ <BTN>]` | `hotkey L1 + SQUARE` | Trigger combo (`L1/R1/L2/R2/L3/R3/UP/DOWN/LEFT/RIGHT/CROSS/X/CIRCLE/O/SQUARE/TRIANGLE/TOUCHPAD`) |
| `autostart` / `loop` | `autostart` | Run automatically on load / loop on `end` (to stop a looping script, toggle `Vice Script VM` OFF in `Settings → MODS`) |
| `toast "<t>" "<b>" [sec]` | `toast "HI" "World" 3.0` | Show native Rockstar Type 1 toast |
| `hud "<text>" [ms]` | `hud "STAGE 1" 3000` | Show best-axis 3×5 micro-font HUD banner (duration rounded to 80 ms steps) |
| `sound <hex>` | `sound 0xB18082D7` | Play frontend menu sound |
| `rumble <ms> <freq>` | `rumble 180 220` | DualSense haptic feedback |
| `wait <ms\|r0..r7>` | `wait 2000` | Pause script on `game_time_ms` |
| `wanted <0..6\|r0..r7>` | `wanted 3` | Set wanted stars (`get_wanted r0` reads current stars into a register) |
| `weather <NAME\|hex>` | `weather THUNDER` | `CLEAR`/`SUNNY`, `CLOUDS`, `OVERCAST`, `RAIN`, `THUNDER`/`STORM`, `FOG`/`MIST`, `HURRICANE`, or 32-bit hex |
| `clock <h> <m> [s]` | `clock 23 30` | Set world clock |
| `timescale <0.1..2.5>` | `timescale 0.35` | Set game time scale |
| `health <1..500>` | `health 200` | Set player health |
| `fix_veh` / `veh_speed <0..120>` | `veh_speed 45` | Fix deformation / boost current vehicle (m/s, clamped `0..120`) |
| `spawn_veh <name\|0xhash>` | `spawn_veh banshee` | Queue vehicle spawn (`banshee`, `cheetah2`, `comet7`, `coquette4`, `emerus`, `infernus2`, `pmp700`, `dominator9`, `rhino`, `buzzard`, `lazer`, or any 64-bit hash from `tools/gta6_search.py models`) |
| `mark_pos` / `wait_move <m> [s]` | `wait_move 30 90` | Wait until player travels `m` meters (`1..250`) from saved anchor (timeout `5..255` s) |
| `waypoint_offset <dx> <dy>` | `waypoint_offset 0 60` | Place waypoint relative to player (4 m steps; `clear_waypoint` clears) |
| `set/add/sub/mul/div/cmplt/cmpeq` | `add r0 r0 r1` | 8 integer registers `r0..r7` |
| `<label>:` / `jmp` / `jz` / `jnz` | `jnz r0 loop_top` | Verified bounded control flow (up to 32 labels / 64 jumps) |
| `log "<msg>"` / `yield` / `end` | `end` | Log to Hub ring buffer / yield 1 tick / stop |

### Notes & Limits
- Comments start with `#` or `//`.
- Limits per script: **32 KiB** source file, **192** bytecode words, **512 B** string table, **4** concurrent VM slots (pushing a 5th wraps round-robin; toggle `Vice Script VM` OFF/ON in `Settings → MODS` to clear all slots cleanly).

# Contributing to ML6 (Native GTA VI Modding Framework)

## Rules

1. **Do not use `ptrace`, `pt_attach`, `pt_mmap` or `kernel_mprotect` on the running game.** In our testing they caused delayed texture corruption and crashes. Write code with `ptwalk_write` into a catalogued boot-only `.ctors` cave, and keep writable state in the ranges listed in `database/memory_map.json`.
2. **Respect execute-only memory.**
   - The Hub (`loader/src/g6_hub_rt.c`) is one flat `.text` blob: no `.rodata`, `.data`, `.bss` or GOT, at most 16,384 B. Build it through `loader/Makefile`, which runs the strict audit (`rw_data=0 B`). Strings and state go in `g6_hub_state_t`.
   - Plugins build with `mk/g6mod.mk` and must pass `tools/gta6_xom_check.py --plugin`. Limits: 24,928 B of code (largest slot) and 16,384 B of RW data.
3. **Do not reuse reserved memory.** Check `reserved_community_mods` in `database/memory_map.json` before you pick a fixed RVA: Money Spread (`0x04740000`, `0x0E7C5500`, `0x0E7C6400`), VI-Patch / Custom Radio (`0x0E7C6000`), HSgod FPS Unlocker (`0x0DC86000`).
4. **Check every RVA against `PPSA38500 v01.002.001`**, and include the disassembly evidence in your pull request.
5. **Say what you tested.** State the firmware, what you ran and what you saw. Do not write "verified" or "live-tested" for something only seen in disassembly.
6. **No personal paths or addresses.** `tests/test_sdk.py` checks for these.

## Adding a Native

1. Add it to `database/natives_verified.json` with `name`, `rva`, `category`, `args`, `ret` and `live_tested` (`hash` if known).
   - The name is a behavioral estimate. The hash function is unknown, so a name cannot be proved from a hash.
   - `live_tested` is `true` only if you ran it on a PS5 and saw the effect. Put the date, firmware and result in the pull request.
   - If it binds a script promise (a call to `0x032db970`), add `"direct_call_safe": false` and a `warning`.
   - If it is only safe under some condition, add a `caution` that states the condition.
2. Add the RVA macro and wrapper to `include/gta6/natives.h` (or `weapons.h`, `protagonists.h`, `ui_apps.h`). It must match the database and `database/signatures.json`.
3. Regenerate the references with `make docs`. Do not edit `docs/NATIVE_REFERENCE.md` or `docs/ASSET_REFERENCE.md` by hand.
4. Run:
   ```bash
   make clean && make PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk
   python3 tests/test_sdk.py
   python3 tools/gta6_docgen.py --check
   python3 tools/gta6_bundle.py --check
   ```

## Adding an Example Plugin

1. Scaffold it with `python3 tools/gta6_new_mod.py <name> --author <you>`.
2. Use only `<gta6/sdk.h>` (no libc), with no warnings under `-Wall -Wextra -Werror`.
3. In `on_unload`, undo only what your plugin changed. Reset the time scale only if you set it, delete props you spawned, and call `api->toast_dismiss()` only if you own the UI (`g6_menu_unload` checks).
4. Handle pause, death and player swap. Use atomic operations for flags shared between `on_pad` and `on_tick`.
5. Pick an unused combo (see the table in `README.md`). Add the plugin to that table, to `EXAMPLES` in the root `Makefile` and to `REQUIRED_PLUGINS` in `tools/gta6_bundle.py`. Mark it untested until it has been played on a PS5.

## What CI Covers

CI runs on Linux with no PS5 toolchain. It checks headers, databases, Python tools and generated docs. It does **not** build the loader or plugins, skips the binary gate, and runs nothing on a PS5. A green check says nothing about behavior on a console.

## Licensing

Contributions to headers, examples, tools and databases are MIT (`LICENSE`). `loader/src/ptwalk.c` and `include/gta6/ptwalk.h` are GPL-3.0-only, ported from ps5debug-NG by OpenSourcereR. Anything linked with them, including both loader ELFs, is distributed under GPL-3.0 (`LICENSE-GPL3`). Do not copy GPL code into the MIT files.

# Drop-In `.g6patch` Files (ML6 Core)

**ML6 Core** (with **ML6 Hub v7**) loads verified `.g6patch` files alongside `.g6mod` plugins from:
- `/data/gta6_mods/*.g6patch`
- `/mnt/usb0/gta6_mods/*.g6patch`
- `/mnt/usb1/gta6_mods/*.g6patch`

Files whose names start with `_` or `.` (such as `_example_template.g6patch`) are skipped automatically.

## Safety Guarantees

1. **Exact build gate:** `build=PPSA38500_01002001` is mandatory; mismatched builds are rejected.
2. **Mandatory `orig=` verification:** Every write entry must supply exact original bytes matching the replacement length. All entries are verified in pass 1 before a single byte is written.
3. **Anti-overlap protection:** Any write overlapping the Hub cave (`0x04790000..0x04794000`), Plugin RW Arena (`0x0E068000..0x0E0A8000`), Settings UI / G6SB (`0x0E0A8000..0x0E0AC000`), Hub v7 state BSS (`0x0E0AC000..0x0E0AE000`), any of the 16 plugin caves, any installed Hub hook, or another loaded `.g6patch` is rejected.
4. **Atomic apply & rollback:** Executable writes stop GTA VI (`SIGSTOP`), write via `ptwalk`/DMAP, read back to verify, and roll back in reverse order on any write failure.
5. **Reversible & Settings-integrated:** When `toggle=daemon` or `toggle=rw` is used with `gta6_modloader_daemon.elf`, the patch registers an ON/OFF toggle in GTA VI's **Pause → Settings → MODS → `MOD CONTROLS & PATCHES`** section via the Shared Settings Bridge (`G6SB v2`) and can also be pushed or reverted over LAN via `tools/gta6_push.py <PS5_IP> patch/unpatch`.

## Authoring & Porting Across Updates

Use [`tools/gta6_patch.py`](../../tools/gta6_patch.py) on your PC to validate `.g6patch` files against a decrypted `eboot.bin` or compile portable `.g6patch.in` AOB recipes into build-pinned `.g6patch` files:

```bash
python3 tools/gta6_patch.py validate my_tweak.g6patch --eboot eboot.bin
python3 tools/gta6_patch.py compile my_tweak.g6patch.in --eboot eboot.bin --build PPSA38500_01002001 -o my_tweak.g6patch
```

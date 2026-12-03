---
name: Bug Report
about: Report a crash, build failure, or bug in ML6
title: "[Bug] "
labels: bug
---

## Environment
- **GTA VI Build:** `PPSA38500 v01.002.001` *(other titles/versions are unsupported)*
- **PS5 Firmware:** *(e.g. FW 11.60)*
- **Console:** *(Standard PS5 / PS5 Slim / PS5 Pro)*
- **Loader Used:** `gta6_modloader_daemon.elf` / `gta6_modloader.elf`
- **Loaded Plugins / Patches:** *(paste output of `python3 tools/gta6_push.py <IP> list`)*

## What Happened
Describe the bug clearly and concisely.

## Steps to Reproduce
1.
2.
3.

## Logs / Diagnostics
Paste output of:
- `python3 tools/gta6_push.py <IP> status`
- `python3 tools/gta6_push.py <IP> logs`
- `python3 tools/gta6_sdk_doctor.py` (for build/SDK issues)

```text
(paste logs here)
```

## Checklist
- [ ] Running in **Story Mode** on `PPSA38500 v01.002.001`
- [ ] No standalone hook ELF (e.g., standalone Money Spread) loaded in the same session
- [ ] Did NOT submit a Sony crash report

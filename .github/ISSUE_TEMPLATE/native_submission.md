---
name: Native / RVA Submission
about: Contribute a newly reversed GTA VI RAGE 9 native or memory offset for PPSA38500 v01.002.001
title: "[RE] "
labels: enhancement, reverse-engineering
---

## Target Info
- **Build:** `PPSA38500 v01.002.001`
- **Proposed Name (behavioral estimate):**
- **Handler / Global RVA:** `0x`
- **Native Hash (if known from `database/natives_ppsa38500_01002001.json`):** `0x`
- **Category:** *(PLAYER / PED / VEHICLE / ENTITY / WORLD / HUD / WEAPON / SCRIPT / AUDIO / CAM)*

## Signature & Calling Convention
- **Arguments:** *(note 16-byte `gta6_handle_t` entities, 16-byte `g6_vec4_t` vectors, radians vs degrees)*
- **Return Value:**
- **Calls Script Promise Constructor (`0x032DB970`)?:** Yes / No *(if Yes, must be marked `"direct_call_safe": false`)*
- **Preconditions / Caveats:**

## Disassembly Evidence
```asm
(paste key disassembly lines from eboot.bin)
```

## Verification Status
- [ ] Static disassembly only (`"live_tested": false`)
- [ ] Live-tested on PS5 hardware (`"live_tested": true` — state FW version, date, and observed in-game result below)

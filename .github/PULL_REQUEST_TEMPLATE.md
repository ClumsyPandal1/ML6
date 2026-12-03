## Summary
Briefly describe what this PR adds or fixes.

## Verification
State clearly what was **host-tested** vs **live-tested on PS5 hardware** (include FW version and observed result; never mark static-only code as live-tested).

- [ ] `make clean && make` passes with `-Wall -Wextra -Werror` (if modifying PS5 C code)
- [ ] `python3 tests/test_sdk.py` passes
- [ ] `python3 tools/gta6_docgen.py --check` passes
- [ ] `python3 tools/gta6_bundle.py --check` passes (if binaries were rebuilt)
- [ ] No `ptrace`, `pt_attach`, `pt_mmap`, or `kernel_mprotect` calls added
- [ ] No personal paths or hardcoded IP addresses added
- [ ] License boundaries respected (`ptwalk` is GPL-3.0-only; SDK headers/examples/tools stay MIT)

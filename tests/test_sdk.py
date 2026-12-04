#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
tests/test_sdk.py — Automated Host Verification Suite for ML6 (Core, SDK, Hub, Mesh).

Verifies:
  1. JSON database schemas, uniqueness, and zero-overlap memory map math
  2. Rockstar hash test vectors (JOAAT-32 & MurmurHash3-64)
  3. C math helpers (g6_sinf / g6_cosf accuracy & g6_wrap_pi non-hanging on Inf/NaN/1e9)
  4. Hub binary layout (pad@0x00, str_get@0xA0, script@0xC0) & ELF embedding
  5. Structural XOM audit of all 16 .g6mod plugins & negative fail on malformed inputs
  6. gta6_new_mod.py scaffolder safety (empty name rejected, overwrite blocked, valid build passes)
  7. database/signatures.json RVAs match the G6_* header defines (stale RVA guard)
  8. Every include/gta6/*.h compiles alone & together (C11 + C++17, -Wall -Wextra -Werror)
  9. weapons.h / protagonists.h / ui_menu.h regressions and models.h hash presence
 10. Dev tool edge cases (CLI validation, partial replies, log wraparound, sigscan on a tiny ELF)
 11. Menu ownership, weather arguments and rewind timing against a mocked api (host only)
 12. Release hygiene: license files, no personal paths, database claims, generated docs
 13. DIN hairline vector stroke font geometry, rotation signs, draw guard & banner plate against mocked nat()

Everything here runs on the host. Nothing is run on a PS5.
"""
from __future__ import annotations
import json
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import gta6_hash  # noqa: E402
import gta6_watch  # noqa: E402

INC = ROOT / "include" / "gta6"
WARN_FLAGS = ["-Wall", "-Wextra", "-Werror", "-Wstrict-aliasing=2", "-O2", f"-I{ROOT}/include"]
COMPILERS = [c for c in ("clang", "gcc") if shutil.which(c)]
TOOL_ENV = {k: v for k, v in os.environ.items() if k != "PS5_MOD_PORT"}


def run_tool(name: str, *args: str, **env: str) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, str(ROOT / "tools" / name), *args],
                          capture_output=True, text=True, env={**TOOL_ENV, **env}, timeout=60)


def hub_version() -> int:
    text = (ROOT / "loader/src/g6_hub_shared.h").read_text(encoding="utf-8")
    return int(re.search(r"^#define\s+G6_HUB_VERSION\s+(\d+)u?", text, re.M)[1])


def run_c(src: str) -> str:
    """Compile a host C11 program against the SDK headers, run it and return its stdout."""
    with tempfile.TemporaryDirectory() as td:
        cfile, exe = Path(td) / "t.c", Path(td) / "t"
        cfile.write_text(src, encoding="utf-8")
        subprocess.run([COMPILERS[0], "-std=c11", *WARN_FLAGS, str(cfile), "-o", str(exe)], check=True)
        return subprocess.check_output([str(exe)], text=True)


def header_defines() -> dict[str, int]:
    """All numeric G6_* defines; fails if two headers disagree about one name."""
    out: dict[str, int] = {}
    for h in sorted(INC.glob("*.h")):
        for name, val in re.findall(r"^#define\s+(G6_\w+)\s+(0x[0-9A-Fa-f]+)", h.read_text(encoding="utf-8"), re.M):
            assert out.setdefault(name, int(val, 16)) == int(val, 16), f"{h.name}: conflicting {name}"
    return out


def test_databases_and_memory_map() -> None:
    nat_db = json.loads((ROOT / "database/natives_verified.json").read_text())
    names = [n["name"] for n in nat_db["natives"]]
    assert len(names) >= 100, f"Expected at least 100 natives, got {len(names)}"
    assert len(set(names)) == len(names), "Duplicate native names in natives_verified.json"
    assert len(nat_db["engine_globals"]) >= 17

    wx_db = json.loads((ROOT / "database/weather_types.json").read_text())
    assert len(wx_db["verified_presets"]) == 15
    for w in wx_db["verified_presets"]:
        assert gta6_hash.joaat(w["name"]) == int(w["joaat"], 16), f"Weather JOAAT mismatch: {w}"

    mem_db = json.loads((ROOT / "database/memory_map.json").read_text())
    # Verify zero overlap across all 28 caves & 5 community mod reservations
    ranges: list[tuple[int, int, str]] = []
    caves = mem_db["executable_code_caves"]
    for group in ("tier_a_primary_gt_2kib", "tier_a_small_1_to_2kib", "tier_b_overflow_callfree"):
        for c in caves[group]:
            s = int(c["start_rva"], 16)
            e = int(c["end_rva"], 16)
            assert e - s == c["size_bytes"] and s < e, f"Bad cave size: {c}"
            ranges.append((s, e, c["id"]))
    for r in mem_db["reserved_community_mods"]:
        ranges.append((int(r["start_rva"], 16), int(r["end_rva"], 16), r["mod"]))
    ranges.sort()
    for i in range(len(ranges) - 1):
        assert ranges[i][1] <= ranges[i + 1][0], f"Memory overlap: {ranges[i]} vs {ranges[i+1]}"
    arena = next(b for b in mem_db["clean_rw_bss"] if b["id"] == "BSS_MODLOADER_ARENA_496K")
    assert arena["default_active_bytes"] == 256 * 1024

    nats = {n["name"]: n for n in nat_db["natives"]}
    assert "pos@0x00, f32 radius@0x10, u64 model@0x18" in nats["GET_CLOSEST_OBJECT_OF_TYPE"]["args"]
    for name in ("UI_PROMPT_REG_BEGIN", "GET_CHARACTER_HASH", "DELETE_ENTITY", "SET_FIRST_PERSON_MODE",
                 "IS_FIRST_PERSON_MODE_ACTIVE", "FORCE_FIRST_PERSON_CAMERA"):
        assert nats[name].get("caution"), f"{name} lost its precondition"
    for name in ("UI_TOAST_POST_TYPE_3", "PLAY_PED_AMBIENT_SPEECH_NATIVE", "GET_INTERACT_TARGET",
                 "SET_FIRST_PERSON_MODE", "GET_VEHICLE_PED_IS_IN", "SET_WEATHER_TYPE", "CREATE_VEHICLE"):
        assert nats[name]["live_tested"] is False, f"{name}: no confirmed PS5 run"
    duo = next(g for g in nat_db["engine_globals"] if int(g["rva"], 16) == header_defines()["G6_DUO_MGR_RVA"])
    assert duo["type"].startswith("CDuoMgr**"), "G6_DUO_MGR_RVA is a pointer global"
    live = sum(n["live_tested"] for n in nat_db["natives"])
    readme = (ROOT / "README.md").read_text(encoding="utf-8")
    assert f"**{len(names)} documented natives**" in readme and f"{live} are marked live-tested" in readme, \
        f"README native counts are stale ({len(names)} total, {live} live-tested)"
    print(f"[PASS] databases & zero-overlap memory map verified ({len(names)} natives, 15 weather, 28 caves)")


def test_hash_vectors() -> None:
    assert gta6_hash.murmur3_x64_128_lo64("prop_am_com_cash_pile_pocket_01a") == 0xEFFFD54F1D2716A5
    assert gta6_hash.joaat("HURRICANE") == 0x320D0951
    assert gta6_hash.joaat("UpperBodyFeathered_Filter") == 0x0FCDD409
    assert gta6_hash.joaat("Jason") == 0x257E5BAC
    assert gta6_hash.joaat("Lucia") == 0x2FE5AF54
    print("[PASS] Rockstar JOAAT-32 & MurmurHash3-64 test vectors verified")


def test_math_header_host() -> None:
    src = r"""
#include <math.h>
#include <stdio.h>
#include <gta6/math.h>
int main(void) {
    float max_sin = 0.0f, max_cos = 0.0f;
    for (int i = -3141; i <= 3141; ++i) {
        float x = (float)i * 0.001f;
        float es = fabsf(g6_sinf(x) - sinf(x));
        float ec = fabsf(g6_cosf(x) - cosf(x));
        if (es > max_sin) max_sin = es;
        if (ec > max_cos) max_cos = ec;
    }
    if (max_sin > 0.002f || max_cos > 0.002f) {
        fprintf(stderr, "trig error too large: sin=%f cos=%f\n", max_sin, max_cos);
        return 1;
    }
    /* Must not loop forever on huge floats, NaN or Inf */
    volatile float big = 1e9f;
    volatile float inf = INFINITY;
    volatile float nanv = NAN;
    (void)g6_wrap_pi(big);
    (void)g6_wrap_pi(-big);
    (void)g6_wrap_pi(inf);
    (void)g6_wrap_pi(nanv);
    char buf[32];
    g6_f32_to_str(buf, -31.64f, 2);
    if (buf[0] != '-' || buf[1] != '3' || buf[2] != '1') return 2;
    /* g6_sqrtf accuracy + edge-case safety (0, negative, NaN, Inf) */
    if (fabsf(g6_sqrtf(0.0f)) > 1e-6f || fabsf(g6_sqrtf(-4.0f)) > 1e-6f ||
        fabsf(g6_sqrtf(nanv)) > 1e-6f || fabsf(g6_sqrtf(inf)) > 1e-6f) return 3;
    if (fabsf(g6_sqrtf(2.0f) - sqrtf(2.0f)) > 1e-5f ||
        fabsf(g6_sqrtf(65536.0f) - 256.0f) > 1e-3f) return 4;
    /* g6_str_append truncation & NUL termination */
    char sbuf[8];
    char *sp = g6_str_append(sbuf, sbuf + sizeof(sbuf) - 1, "HI ");
    sp = g6_str_append(sp, sbuf + sizeof(sbuf) - 1, "VICE_CITY");
    if (sbuf[7] != '\0' || sbuf[0] != 'H' || sbuf[3] != 'V' || sp != sbuf + 7) return 5;
    printf("max_sin=%.6f max_cos=%.6f f32=%s\n", max_sin, max_cos, buf);
    return 0;
}
"""
    with tempfile.TemporaryDirectory() as td:
        cfile = Path(td) / "t.c"
        exe = Path(td) / "t"
        cfile.write_text(src, encoding="utf-8")
        subprocess.run([COMPILERS[0], "-Wall", "-Wextra", "-Werror", f"-I{ROOT}/include", str(cfile), "-lm", "-o", str(exe)], check=True)
        out = subprocess.check_output([str(exe)], text=True).strip()
    print(f"[PASS] host math.h accuracy & Inf/NaN safety verified ({out})")


def test_bundle_and_xom_gate() -> None:
    r = subprocess.run([sys.executable, str(ROOT / "tools/gta6_bundle.py"), "--check"], capture_output=True, text=True)
    assert r.returncode == 0, f"gta6_bundle --check failed:\n{r.stdout}\n{r.stderr}"
    # Negative XOM test: truncated garbage file must fail cleanly (no traceback)
    with tempfile.NamedTemporaryFile(suffix=".g6mod") as tf:
        tf.write(b"\x7fELF\x00\x00")
        tf.flush()
        bad = subprocess.run([sys.executable, str(ROOT / "tools/gta6_xom_check.py"), "--plugin", tf.name], capture_output=True, text=True)
        assert bad.returncode != 0 and "Traceback" not in bad.stderr
    # A linked ELF has no relocations to audit and must not pass vacuously
    linked = run_tool("gta6_xom_check.py", str(ROOT / "loader/gta6_modloader.elf"))
    assert linked.returncode != 0 and "Traceback" not in linked.stderr, linked.stdout
    print(f"[PASS] Hub v{hub_version()} offsets, ELF embedding, all 16 .g6mod plugins & negative XOM check verified")


def test_scaffolder_guards() -> None:
    with tempfile.TemporaryDirectory() as td:
        # Empty name must fail
        r_bad = subprocess.run([sys.executable, str(ROOT / "tools/gta6_new_mod.py"), "", "--dir", td], capture_output=True, text=True)
        assert r_bad.returncode != 0, "Empty mod name should be rejected"
        # Valid scaffold succeeds
        r_ok = subprocess.run([sys.executable, str(ROOT / "tools/gta6_new_mod.py"), "ci_probe_mod", "--author", 'Dev "X"', "--dir", td], capture_output=True, text=True)
        assert r_ok.returncode == 0, f"Scaffold failed: {r_ok.stderr}"
        # Second scaffold without --force must refuse overwrite
        r_dup = subprocess.run([sys.executable, str(ROOT / "tools/gta6_new_mod.py"), "ci_probe_mod", "--dir", td], capture_output=True, text=True)
        assert r_dup.returncode != 0, "Duplicate scaffold should refuse overwrite without --force"
        r_res = run_tool("gta6_new_mod.py", "con", "--dir", td)
        assert r_res.returncode == 2, "Windows reserved names should be rejected"
        (Path(td) / "a_file").write_text("x")
        r_file = run_tool("gta6_new_mod.py", "m", "--dir", str(Path(td) / "a_file"))
        assert r_file.returncode == 2 and "Traceback" not in r_file.stderr, r_file.stderr

        # The template must compile cleanly, release its menu and (with the PS5 SDK) pass the XOM audit
        proj = Path(td) / "ci_probe_mod"
        src = proj / "ci_probe_mod.c"
        assert "g6_menu_unload(" in src.read_text(encoding="utf-8")
        for cc in COMPILERS:
            subprocess.run([cc, "-std=c11", "-ffreestanding", *WARN_FLAGS, "-fsyntax-only", str(src)], check=True)
        mk = (ROOT / "mk/g6mod.mk").read_text(encoding="utf-8")
        sdk = os.environ.get("PS5_PAYLOAD_SDK") or re.search(r"^PS5_PAYLOAD_SDK \?= (.+)$", mk, re.M)[1].strip()
        if (Path(sdk) / "bin/prospero-clang").is_file():
            b = subprocess.run(["make", "-C", str(proj)], capture_output=True, text=True)
            assert b.returncode == 0 and "XOM AUDIT PASS" in b.stdout, f"{b.stdout}\n{b.stderr}"
        else:
            print("[SKIP] scaffold PS5 build (PS5 payload SDK not installed)")

        # Hub v7 --settings template must also compile cleanly & pass XOM audit
        r_set = run_tool("gta6_new_mod.py", "ci_settings_mod", "--settings", "--author", "CI", "--dir", td)
        assert r_set.returncode == 0, f"--settings scaffold failed: {r_set.stderr}"
        sproj = Path(td) / "ci_settings_mod"
        ssrc = sproj / "ci_settings_mod.c"
        stxt = ssrc.read_text(encoding="utf-8")
        assert "g6_settings_register_toggle(" in stxt and "g6_settings_unregister(" in stxt
        for cc in COMPILERS:
            subprocess.run([cc, "-std=c11", "-ffreestanding", *WARN_FLAGS, "-fsyntax-only", str(ssrc)], check=True)
        if (Path(sdk) / "bin/prospero-clang").is_file():
            bs = subprocess.run(["make", "-C", str(sproj)], capture_output=True, text=True)
            assert bs.returncode == 0 and "XOM AUDIT PASS" in bs.stdout, f"{bs.stdout}\n{bs.stderr}"
    print("[PASS] gta6_new_mod.py validation & overwrite guards verified")


# signatures.json names that differ from the header define they describe
SIG_ALIASES = {
    "HOOK_CPAD_UPDATE": "G6_PAD_HOOK_RVA",
    "HOOK_GET_PLAYER_PED": "G6_NAT_GET_PLAYER_PED",
    "HOOK_PLAYER_PED_ID": "G6_NAT_PLAYER_PED_ID",
    "FN_PLAY_SOUND_FE_STR": "G6_FN_PLAY_SOUND_FE_RVA",
    "FN_SETTINGS_PAGE_POPULATE": "G6_FN_SETTINGS_PAGE_POP_RVA",
    "NAT_ATTACH_ENTITY_TO_ENT": "G6_NAT_ATTACH_ENTITY",
    "NAT_GET_VEHICLE_PED_IN": "G6_NAT_GET_VEHICLE_PED_IS_IN",
    "NAT_SET_VEHICLE_DEFORM": "G6_NAT_SET_VEHICLE_DEFORM_FIXED",
    "NAT_SET_INF_AMMO_CLIP": "G6_NAT_SET_INFINITE_AMMO_CLIP",
    "NAT_SET_INF_AMMO": "G6_NAT_SET_INFINITE_AMMO",
}


def test_signatures_match_headers() -> None:
    defs = header_defines()
    db = json.loads((ROOT / "database/signatures.json").read_text(encoding="utf-8"))
    sigs = db["signatures"]
    assert len(sigs) == db["total_signatures"], "signatures.json total_signatures is stale"
    assert len({s["name"] for s in sigs}) == len(sigs), "Duplicate signature names"
    for s in sigs:
        name = s["name"]
        define = SIG_ALIASES.get(name) or (f"G6_{name}_RVA" if name.startswith("FN_") else f"G6_{name}")
        assert define in defs, f"signatures.json {name}: no header defines {define} (add it or a SIG_ALIASES entry)"
        rva = int(s["rva_01002001"], 16)
        assert defs[define] == rva, f"Stale RVA: {define}=0x{defs[define]:08X}, signatures.json {name}=0x{rva:08X}"
    nats = sum(s["name"].startswith("NAT_") for s in sigs)
    print(f"[PASS] {len(sigs)} signatures ({nats} NAT_*) match the header RVAs")


def test_headers_compile() -> None:
    names = sorted(h.name for h in INC.glob("*.h"))
    sources = [f"#include <gta6/{n}>\n" for n in names]
    sources += ["".join(sources), "".join(reversed(sources))]
    for cc in COMPILERS:
        for lang, std in (("c", "c11"), ("c++", "c++17")):
            for src in sources:
                r = subprocess.run([cc, "-x", lang, f"-std={std}", *WARN_FLAGS, "-fsyntax-only", "-"],
                                   input=src, capture_output=True, text=True)
                assert r.returncode == 0, f"{cc} {std} failed for:\n{src}\n{r.stderr}"
    print(f"[PASS] {len(names)} headers compile alone & together (C11 + C++17: {', '.join(COMPILERS)})")


def test_release_hygiene() -> None:
    hub = re.search(r"^#define\s+HUB_NAT_SET_TIMESCALE\s+(0x[0-9A-Fa-f]+)",
                    (ROOT / "loader/src/g6_hub_rt.c").read_text(encoding="utf-8"), re.M)
    assert hub and int(hub[1], 16) == header_defines()["G6_NAT_SET_TIME_SCALE"], \
        "HUB_NAT_SET_TIMESCALE differs from G6_NAT_SET_TIME_SCALE"

    assert "GNU GENERAL PUBLIC LICENSE" in (ROOT / "LICENSE-GPL3").read_text(encoding="utf-8")
    assert not (ROOT / "database/scans").exists(), "database/scans/ must not ship"

    # Reject hardcoded local user home paths or hardcoded PS5_HOST defaults in shippable files
    home_rx = re.compile(rb"/home/[A-Za-z0-9_.-]+/")
    host_rx = re.compile(rb"PS5_HOST\s*\?=\s*\d+\.\d+\.\d+\.\d+")
    for dirpath, dirs, files in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in (".git", "dist", "__pycache__")]
        for name in files:
            if name.endswith((".g6.d", ".o", ".pyc", ".elf", ".g6mod")):
                continue
            path = Path(dirpath) / name
            data = path.read_bytes()
            assert not home_rx.search(data), f"{path.relative_to(ROOT)} contains a hardcoded /home/<user>/ path"
            assert not host_rx.search(data), f"{path.relative_to(ROOT)} contains a hardcoded PS5_HOST IP"

    # --help and --check must never write
    docs = [ROOT / "docs/NATIVE_REFERENCE.md", ROOT / "docs/ASSET_REFERENCE.md"]
    before = [d.stat().st_mtime_ns for d in docs]
    assert run_tool("gta6_docgen.py", "--help").returncode == 0
    r = run_tool("gta6_docgen.py", "--check")
    assert r.returncode == 0, f"generated docs are stale:\n{r.stdout}{r.stderr}"
    assert run_tool("gta6_docgen.py", "--bogus").returncode == 2
    assert [d.stat().st_mtime_ns for d in docs] == before, "docgen --help/--check wrote a file"
    print("[PASS] time scale RVA, licenses, no personal paths, generated docs verified")


# Host stand-in for the game image: header helpers read fixed RVAs below 0x0E800000
MOCK_C = r"""
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gta6/sdk.h>
static uint8_t *g_mem;
int g_shows, g_dismisses, g_execs, g_paused; /* not static: each test uses a subset */
static float g_pos[4];
static uint64_t g_wx[7];
static void m_nat_out(uint32_t rva, void *args, void *ret) {
    (void)args;
    gta6_handle_t h = { 0, 0 };
    if (rva == G6_NAT_GET_ENTITY_COORDS) { memcpy(ret, g_pos, 16); return; }
    if (rva == G6_NAT_PLAYER_PED_ID) h.lo = 0x1234u;
    memcpy(ret, &h, sizeof(h));
}
static uint64_t m_nat(uint32_t rva, void *args) {
    if (rva == G6_NAT_SET_WEATHER_TYPE) memcpy(g_wx, args, sizeof(g_wx));
    if (rva == G6_NAT_SET_ENTITY_COORDS) memcpy(g_pos, (uint8_t *)args + 16, 12);
    return 0;
}
static uint64_t m_nat1(uint32_t rva, uint64_t a) { (void)rva; (void)a; return 0; }
static void m_sound(uint32_t h, const char *s) { (void)h; (void)s; }
static uint32_t m_show(const char *t, const char *b, uint32_t d) { (void)t; (void)b; (void)d; g_shows++; return 1; }
static void m_dismiss(void) { g_dismisses++; }
static uint32_t m_paused(void) { return (uint32_t)g_paused; }
static uint64_t m_ped(void) { return 0x400000u; }
static int m_dead(uint64_t p) { (void)p; return 0; }
static void m_log(const char *s) { (void)s; }
static gta6_api_t mock_api(void) {
    gta6_api_t a;
    memset(&a, 0, sizeof(a));
    g_mem = calloc(1, 0x0E800000u);
    assert(g_mem);
    a.eboot_base = (uint64_t)(uintptr_t)g_mem;
    a.nat_out = m_nat_out; a.nat = m_nat; a.nat1 = m_nat1; a.play_sound_fe = m_sound;
    a.toast_show_bits = m_show; a.toast_dismiss = m_dismiss; a.is_paused = m_paused;
    a.local_ped = m_ped; a.is_ped_dead = m_dead; a.log = m_log;
    a.memcpy_fn = memcpy; a.memset_fn = memset; a.memmove_fn = memmove;
    return a;
}
"""


def test_menu_and_weather_host() -> None:
    run_c(MOCK_C + r"""
static void on_exec(int dir, void *user) { (void)dir; (void)user; g_execs++; }
static void press(g6_menu_t *m, uint32_t btn) {
    gta6_pad_t pad;
    memset(&pad, 0, sizeof(pad));
    pad.connected = 1;
    pad.buttons = pad.pressed = btn;
    g6_menu_pad(m, &pad);
}
int main(void) {
    gta6_api_t api = mock_api();
    static const g6_menu_item_t items[] = { { "x", 0, on_exec } };
    static g6_menu_t m, other;
    g6_menu_init(&m, "t", "f", items, 1u, 0u, G6_BTN_TRIANGLE, 0);
    g6_menu_init(&other, "o", "f", items, 1u, 0u, G6_BTN_TRIANGLE, 0);
    g6_menu_tick(&m, &api);
    g6_menu_tick(&other, &api);

    press(&m, G6_BTN_TRIANGLE);
    g6_menu_tick(&m, &api);
    assert(m.open && g6_ui_owner(&api) == m.owner_id && g_shows == 1);
    press(&other, G6_BTN_TRIANGLE);                     /* one owner at a time */
    assert(!other.open && g6_ui_owner(&api) == m.owner_id);
    press(&m, G6_BTN_CROSS);
    g6_menu_tick(&m, &api);
    assert(g_execs == 1);

    /* Closing before the script tick drops the queued action, for each way of closing */
    const uint32_t closers[] = { G6_BTN_TRIANGLE, G6_BTN_CIRCLE, G6_BTN_OPTIONS };
    for (int i = 0; i < 3; ++i) {
        if (!m.open) { press(&m, G6_BTN_TRIANGLE); g6_menu_tick(&m, &api); }
        assert(m.open);
        press(&m, G6_BTN_CROSS);
        press(&m, closers[i]);
        assert(m.pending_cmd == 0u);                    /* cleared at once, not only ignored later */
        g6_menu_tick(&m, &api);
        assert(g_execs == 1 && !m.open && g6_ui_owner(&api) == 0u);
    }

    /* Ownership taken by the Hub (0xFF): no action, no draw, no dismiss, lease untouched */
    press(&m, G6_BTN_TRIANGLE);
    g6_menu_tick(&m, &api);
    press(&m, G6_BTN_CROSS);
    *g6_ui_owner_ptr(&api) = 0xFFu;
    int shows = g_shows, dismisses = g_dismisses;
    g6_menu_tick(&m, &api);
    assert(!m.open && g_execs == 1 && g_shows == shows && g_dismisses == dismisses);
    m.open = 1u;                                        /* a stale flag is not ownership */
    g6_menu_unload(&m, &api);
    assert(g_dismisses == dismisses && g6_ui_owner(&api) == 0xFFu);

    /* 0x06BC52E0 writes nothing unless p1/p2 are set (instant) or bTrans and seconds (transition) */
    g6_set_weather_type(&api, G6_WEATHER_HAIL, 0, 0.0f);
    assert(g_wx[0] == G6_WEATHER_HAIL && g_wx[1] == 1 && g_wx[2] == 1 && g_wx[3] == 0);
    g6_set_weather_type(&api, G6_WEATHER_HAIL, 1, 0.0f);
    assert(g_wx[1] == 1 && g_wx[2] == 1 && g_wx[3] == 0);
    g6_set_weather_type(&api, G6_WEATHER_HAIL, 1, 5.0f);
    float sec;
    memcpy(&sec, &g_wx[4], 4);
    assert(g_wx[1] == 0 && g_wx[2] == 0 && g_wx[3] == 1 && sec == 5.0f);
    return 0;
}
""")
    print("[PASS] menu ownership, close-clears-command & weather arguments verified (mocked host api)")


def test_rewind_timing_host() -> None:
    src = (ROOT / "examples/rewind_vice/rewind_vice.c").as_posix()
    run_c(MOCK_C + f'#include "{src}"\n' + r"""
/* Drive at 10 m/s for 4 s, then hold rewind for 1 s: 2x playback goes back 2 s = 20 m at any tick rate */
static void run(const gta6_api_t *api, double hz) {
    void *ctx = 0;
    assert(g6mod_desc.on_init(api, &ctx) == 0);
    gta6_frame_t fr;
    memset(&fr, 0, sizeof(fr));
    fr.local_ped = 0x400000u;
    gta6_pad_t pad;
    memset(&pad, 0, sizeof(pad));
    pad.connected = 1;
    double ms = 10000.0, step = 1000.0 / hz;
    g_pos[0] = 0.0f;
    for (int i = 0; i < (int)(4.0 * hz); ++i, ms += step) {
        g_pos[0] = (float)((ms - 10000.0) * 0.010);
        fr.game_time_ms = (uint32_t)ms;
        g6mod_desc.on_pad(api, &pad, ctx);
        g6mod_desc.on_tick(api, &fr, ctx);
    }
    float start = g_pos[0];
    pad.buttons = G6_BTN_R3 | G6_BTN_LEFT;
    for (int i = 0; i <= (int)hz; ++i, ms += step) {
        fr.game_time_ms = (uint32_t)ms;
        g6mod_desc.on_pad(api, &pad, ctx);
        g6mod_desc.on_tick(api, &fr, ctx);
    }
    float back = start - g_pos[0];
    printf("%.0f Hz: %.2f m\n", hz, (double)back);
    assert(fabsf(back - 20.0f) < 1.5f);
    /* Unloading mid-rewind must give the shared UI back */
    g6mod_desc.on_unload(api, ctx);
    assert(g6_ui_owner(api) == 0u);
}
int main(void) {
    gta6_api_t api = mock_api();
    run(&api, 30.0);
    run(&api, 60.0);
    return 0;
}
""")
    print("[PASS] rewind_vice plays back at 2x at 30 and 60 Hz (mocked host api)")


def test_slowmo_and_hud_host() -> None:
    ncsm_src = (ROOT / "examples/no_crash_slowmo/no_crash_slowmo.c").as_posix()
    run_c(MOCK_C + f'#include "{ncsm_src}"\n' + r"""
static void wr_f(uint32_t rva, float v) {
    *(volatile float *)(uintptr_t)(g_mem + rva) = v;
}
static float rd_f(uint32_t rva) {
    return *(const volatile float *)(uintptr_t)(g_mem + rva);
}
static void wr_i32(uint32_t rva, int32_t v) {
    *(volatile int32_t *)(uintptr_t)(g_mem + rva) = v;
}
static int32_t rd_i32(uint32_t rva) {
    return *(const volatile int32_t *)(uintptr_t)(g_mem + rva);
}
int main(void) {
    gta6_api_t api = mock_api();
    void *ctx = 0;
    assert(g6mod_desc.on_init(&api, &ctx) == 0);
    wr_f(G6_TIMESCALE_CAM_RVA,     0.50f);
    wr_f(G6_TIMESCALE_SCR_RVA,     0.28f);
    wr_f(G6_TIMESCALE_WHEEL_RVA,   0.30f);
    wr_f(G6_TIMESCALE_ABILITY_RVA, 0.35f);
    wr_f(G6_TIMESCALE_FOCUS_RVA,   0.25f);
    wr_f(G6_TIMESCALE_EVENT_RVA,   0.40f);
    wr_f(G6_TIMESCALE_HITCH_RVA,   0.60f);
    wr_f(G6_TIMESCALE_EFF_RVA,     0.25f);
    wr_i32(G6_TIMESCALE_MAX_MODE_RVA, 0);
    gta6_frame_t fr;
    memset(&fr, 0, sizeof(fr));
    fr.local_ped = 0x400000u;
    fr.script_frame = 1u;
    g6mod_desc.on_tick(&api, &fr, ctx);
    assert(fabsf(rd_f(G6_TIMESCALE_CAM_RVA)     - 1.00f) < 1e-4f);
    assert(fabsf(rd_f(G6_TIMESCALE_EVENT_RVA)   - 1.00f) < 1e-4f);
    assert(fabsf(rd_f(G6_TIMESCALE_HITCH_RVA)   - 1.00f) < 1e-4f);
    assert(fabsf(rd_f(G6_TIMESCALE_ABILITY_RVA) - 0.35f) < 1e-4f);
    assert(fabsf(rd_f(G6_TIMESCALE_FOCUS_RVA)   - 0.25f) < 1e-4f);
    assert(fabsf(rd_f(G6_TIMESCALE_WHEEL_RVA)   - 0.30f) < 1e-4f);
    assert(fabsf(rd_f(G6_TIMESCALE_SCR_RVA)     - 0.28f) < 1e-4f);
    assert(rd_i32(G6_TIMESCALE_MAX_MODE_RVA) == 0);
    assert(fabsf(rd_f(G6_TIMESCALE_EFF_RVA)     - 0.25f) < 1e-4f);

    /* Focus ONLY (layer 3 or layer 4 active, no Bullet Time/wheel): must release MAX_MODE = 0 and preserve Focus */
    wr_f(G6_TIMESCALE_SCR_RVA,     1.00f);
    wr_f(G6_TIMESCALE_WHEEL_RVA,   1.00f);
    wr_f(G6_TIMESCALE_ABILITY_RVA, 0.35f);
    wr_f(G6_TIMESCALE_FOCUS_RVA,   1.00f);
    wr_f(G6_TIMESCALE_HITCH_RVA,   0.20f);
    fr.script_frame = 2u;
    g6mod_desc.on_tick(&api, &fr, ctx);
    assert(fabsf(rd_f(G6_TIMESCALE_HITCH_RVA)   - 1.00f) < 1e-4f);
    assert(fabsf(rd_f(G6_TIMESCALE_ABILITY_RVA) - 0.35f) < 1e-4f);
    assert(rd_i32(G6_TIMESCALE_MAX_MODE_RVA) == 0);
    assert(fabsf(rd_f(G6_TIMESCALE_EFF_RVA)     - 0.35f) < 1e-4f);

    /* Normal gameplay (no Focus / Bullet Time / wheel): unwanted layers clamp AND MAX_MODE locks = 1 */
    wr_f(G6_TIMESCALE_ABILITY_RVA, 1.00f);
    wr_f(G6_TIMESCALE_FOCUS_RVA,   1.00f);
    wr_f(G6_TIMESCALE_EVENT_RVA,   0.40f);
    wr_f(G6_TIMESCALE_HITCH_RVA,   0.20f);
    wr_f(G6_TIMESCALE_EFF_RVA,     0.20f);
    fr.script_frame = 3u;
    g6mod_desc.on_tick(&api, &fr, ctx);
    assert(fabsf(rd_f(G6_TIMESCALE_EVENT_RVA) - 1.00f) < 1e-4f);
    assert(fabsf(rd_f(G6_TIMESCALE_HITCH_RVA) - 1.00f) < 1e-4f);
    assert(rd_i32(G6_TIMESCALE_MAX_MODE_RVA) == 1);
    assert(fabsf(rd_f(G6_TIMESCALE_EFF_RVA)   - 1.00f) < 1e-4f);

    g6mod_desc.on_unload(&api, ctx);
    assert(rd_i32(G6_TIMESCALE_MAX_MODE_RVA) == 0);
    return 0;
}
""")
    hud_src = (ROOT / "examples/dev_hud_inspector/dev_hud_inspector.c").as_posix()
    run_c(MOCK_C + f'#include "{hud_src}"\n' + r"""
int main(void) {
    gta6_api_t api = mock_api();
    void *ctx = 0;
    assert(g6mod_desc.on_init(&api, &ctx) == 0);
    gta6_pad_t pad;
    memset(&pad, 0, sizeof(pad));
    pad.connected = 1;
    pad.prev_buttons = G6_BTN_L1;
    pad.buttons = G6_BTN_L1 | G6_BTN_R3;
    pad.pressed = G6_BTN_R3;
    g6mod_desc.on_pad(&api, &pad, ctx);
    gta6_frame_t fr;
    memset(&fr, 0, sizeof(fr));
    fr.local_ped = 0x400000u;
    fr.game_time_ms = 1000u;
    g6mod_desc.on_tick(&api, &fr, ctx);
    assert(g_shows >= 1 && g6_ui_owner(&api) == 0u);
    g6mod_desc.on_unload(&api, ctx);
    assert(g6_ui_owner(&api) == 0u);
    return 0;
}
""")
    print("[PASS] no_crash_slowmo preserves Bullet Time & dev_hud_inspector leaves UI owner FREE")


def test_header_regressions() -> None:
    # GIVE_WEAPON_TO_PED binds a script promise: no wrapper may call it
    for h in INC.glob("*.h"):
        assert not re.search(r"nat(?:_out|1)?\(\s*(?:G6_NAT_GIVE_WEAPON_TO_PED|0x06D860F0)", h.read_text(encoding="utf-8"), re.I), \
            f"{h.name} calls GIVE_WEAPON_TO_PED (script promise crash)"
    run_c(r"""
#include <assert.h>
#include <string.h>
#include <gta6/sdk.h>
static uint8_t arena[16 * 0x4000];
int main(void) {
    /* G6_DUO_MGR_RVA is a pointer: NULL reads as 0, otherwise it is dereferenced */
    static uint8_t mgr[0x200];
    static uint64_t slot;
    int32_t meter = 77, level = 3;
    memcpy(mgr + G6_DUO_OFF_METER, &meter, 4);
    memcpy(mgr + G6_DUO_OFF_LEVEL, &level, 4);
    gta6_api_t api;
    memset(&api, 0, sizeof(api));
    api.eboot_base = (uint64_t)(uintptr_t)&slot - G6_DUO_MGR_RVA;
    assert(g6_get_duo_meter(&api) == 0 && g6_get_duo_level(&api) == 0);
    *(volatile uint64_t *)&slot = (uint64_t)(uintptr_t)mgr;
    assert(g6_get_duo_meter(&api) == 77 && g6_get_duo_level(&api) == 3);

    /* Menus at the same offset in different 16 KiB slots need distinct UI lease tokens */
    uint32_t ids[16];
    for (int i = 0; i < 16; ++i) {
        g6_menu_t *m = (g6_menu_t *)(void *)(arena + i * 0x4000);
        g6_menu_init(m, "t", 0, 0, 0u, 0u, 0u, 0);
        ids[i] = m->owner_id;
        assert(ids[i] > 0xFFu);
        for (int k = 0; k < i; ++k) assert(ids[k] != ids[i]);
    }

    /* Before the first tick there is no api, so the menu must not open without a lease */
    g6_menu_item_t item = { "x", 0, 0 };
    g6_menu_t *m = (g6_menu_t *)(void *)arena;
    g6_menu_init(m, "t", 0, &item, 1u, 0u, G6_BTN_CROSS, 0);
    gta6_pad_t pad;
    memset(&pad, 0, sizeof(pad));
    pad.connected = 1;
    pad.buttons = pad.pressed = G6_BTN_CROSS;
    g6_menu_pad(m, &pad);
    assert(m->open == 0u && pad.suppress_mask == 0u);

    char b[16];
    g6_hex32_to_str(b, 0x09AF1B2Cu);
    assert(strcmp(b, "0x09AF1B2C") == 0);
    return 0;
}
""")
    live = {int(ln.split()[1], 16) for ln in (ROOT / "database/live_hashes.txt").read_text(errors="replace").splitlines()
            if re.fullmatch(r"A [0-9a-f]{16}", ln)}
    models = re.findall(r"#define\s+G6_(\w+)\s+(0x[0-9a-f]{16})ULL", (INC / "models.h").read_text(encoding="utf-8"))
    for name, val in models:
        assert int(val, 16) in live, f"models.h G6_{name} {val} is not in live_hashes.txt"
        if name.startswith("VEH_"):
            assert gta6_hash.murmur3_x64_128_lo64(name[4:].lower()) == int(val, 16), f"models.h G6_{name} is not murmur3(name)"
    print(f"[PASS] promise guard, duo pointer, menu lease & {len(models)} live model hashes verified")


def test_dev_tools() -> None:
    old = "".join(f"line {i}\n" for i in range(20))
    assert gta6_watch.new_log_text(old, old + "new\n") == "new\n"
    assert gta6_watch.new_log_text(old, old[30:] + "wrapped\n") == "wrapped\n"
    assert gta6_watch.new_log_text(old, "unrelated\n") == "unrelated\n"

    for bad in ("0", "70000", "abc"):
        r = run_tool("gta6_push.py", "127.0.0.1", "list", PS5_MOD_PORT=bad)
        assert r.returncode == 2 and "Traceback" not in r.stderr, r.stderr
    for args in (("127.0.0.1", "push", str(ROOT / "README.md")), ("127.0.0.1", "push"), ("127.0.0.1", "unload")):
        r = run_tool("gta6_push.py", *args)
        assert r.returncode == 2 and "Traceback" not in r.stderr, r.stderr
    r = run_tool("gta6_watch.py", "--build-only", "--interval", "-1", str(ROOT))
    assert r.returncode == 2 and "Traceback" not in r.stderr, r.stderr
    for args in ((str(ROOT / "README.md"),), (str(ROOT / "missing.bin"),), (str(ROOT / "README.md"), "--filter", "zzz")):
        r = run_tool("gta6_sigscan.py", *args)
        assert r.returncode == 2 and "Traceback" not in r.stderr, r.stderr

    for args in (("127.0.0.1", str(ROOT / "README.md")), ("--port", "70000", "127.0.0.1", "x.elf"),
                 ("--timeout", "nan", "127.0.0.1", "x.elf"), ("--timeout", "-1", "127.0.0.1", "x.elf"),
                 ("127.0.0.1", "a.elf", "extra"), (str(ROOT / "README.md"),)):
        r = run_tool("gta6_deploy.py", *args, PS5_HOST="")
        assert r.returncode == 2 and "Traceback" not in r.stderr, (args, r.stderr)
    r = run_tool("gta6_deploy.py", "127.0.0.1", "x.elf", PS5_PORT="abc")
    assert r.returncode == 2 and "Traceback" not in r.stderr, r.stderr
    for args in (("natives", "x", "--limit", "0"), ("clips", "x", "--limit", "-3")):
        r = run_tool("gta6_search.py", *args)
        assert r.returncode == 2 and "Traceback" not in r.stderr, r.stderr
    assert run_tool("gta6_search.py", "natives", "waypoint").returncode == 0
    assert run_tool("gta6_hash.py", "Jason").returncode == 0

    # A missing or invalid database is an error, not an empty result
    with tempfile.TemporaryDirectory() as td:
        for tool in ("gta6_search.py", "gta6_hash.py"):
            (Path(td) / "tools").mkdir(exist_ok=True)
            shutil.copy(ROOT / "tools" / tool, Path(td) / "tools" / tool)
        (Path(td) / "database").mkdir()
        (Path(td) / "database/natives_verified.json").write_text("{bad")
        for cat in ("natives", "clips"):
            r = subprocess.run([sys.executable, str(Path(td) / "tools/gta6_search.py"), cat, "x"],
                               capture_output=True, text=True)
            assert r.returncode == 2 and "Traceback" not in r.stderr, r.stderr
        r = subprocess.run([sys.executable, str(Path(td) / "tools/gta6_hash.py"), "x"], capture_output=True, text=True)
        assert r.returncode == 0 and "WARN" in r.stderr and "not checked" in r.stdout, r

    # sigscan: a successful scan of a tiny ELF64, header output, and ELF/pattern validation
    with tempfile.TemporaryDirectory() as td:
        code = bytes(64) + bytes.fromhex("4889E5AABBCC90") + bytes(64)
        eh = b"\x7fELF\x02\x01\x01" + bytes(9) + struct.pack("<HHIQQQIHHHHHH", 2, 62, 1, 0, 64, 0, 0, 64, 56, 1, 0, 0, 0)
        ph = struct.pack("<IIQQQQQQ", 1, 5, 120, 0x1000, 0x1000, len(code), len(code), 0x1000)
        elf, sigs, out = Path(td) / "e.bin", Path(td) / "s.json", Path(td) / "o.h"
        elf.write_bytes(eh + ph + code)
        sig = {"name": "T", "rva_01002001": "0x1040", "pattern": "48 89 E5 ? BB CC", "note": "a */ b"}
        sigs.write_text(json.dumps({"signatures": [sig]}))
        r = run_tool("gta6_sigscan.py", str(elf), "--sigs", str(sigs), "--emit-header", str(out))
        assert r.returncode == 0 and "EXACT" in r.stdout, f"{r.stdout}{r.stderr}"
        assert "0x00001040u /* a * / b */" in out.read_text()
        sigs.write_text(json.dumps({"signatures": [{**sig, "pattern": "48 ?? E5"}]}))
        r = run_tool("gta6_sigscan.py", str(elf), "--sigs", str(sigs))
        assert r.returncode == 2 and "Traceback" not in r.stderr, r.stderr
        for off, val, word in ((4, 1, "ELF64"), (5, 2, "little-endian"), (18, 3, "x86-64")):
            bad_elf = bytearray(eh + ph + code)
            bad_elf[off] = val
            elf.write_bytes(bad_elf)
            r = run_tool("gta6_sigscan.py", str(elf))
            assert r.returncode == 2 and word in r.stderr, r.stderr

    # A reply split over several segments is reassembled, and an ERR reply sets the exit code
    for reply, rc in (([b"OK: a", b"b\n"], 0), ([b"ERR: ", b"no\n"], 1), ([], 1), ([b"WARN: staged\n"], 3)):
        with socket.create_server(("127.0.0.1", 0)) as srv:
            srv.settimeout(30)

            def serve() -> None:
                conn, _ = srv.accept()
                with conn:
                    while conn.recv(4096):
                        pass
                    for part in reply:
                        conn.sendall(part)

            th = threading.Thread(target=serve, daemon=True)
            th.start()
            r = run_tool("gta6_push.py", "127.0.0.1", "list", "--port", str(srv.getsockname()[1]))
            th.join(30)
        assert r.returncode == rc and "Traceback" not in r.stderr, (reply, r)
        if reply:
            assert b"".join(reply).decode().strip() in r.stdout, r
    print("[PASS] push/watch/sigscan argument, reply & log-wrap handling verified")


def test_g6patch_engine_host() -> None:
    """Compile and unit-test loader/src/g6_patch.c + tools/gta6_patch.py on host."""
    patch_c = (ROOT / "loader/src/g6_patch.c").as_posix()
    harness = r"""
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "g6_patch.h"

int main(void) {
    char err[256];
    g6_patch_t p;

    /* 1. Valid multi-op patch (hex, f32, u32, i32, u64, nop, ret, ret0, ret1) */
    const char *good =
        "[g6patch]\n"
        "format=1\n"
        "id=test.multi\n"
        "build=PPSA38500_01002001\n"
        "name=Multi Op Test\n"
        "author=CI\n"
        "version=1.0\n"
        "description=Tests all typed ops\n"
        "category=graphics\n"
        "toggle=daemon\n"
        "default=off\n"
        "[writes]\n"
        "0x00100000=hex:AABBCC | orig=112233 | segment=text\n"
        "0x00100010=f32:1.5 | orig=0000803F | segment=rw\n"
        "0x00100020=u32:0x12345678 | orig=00000000 | segment=rw\n"
        "0x00100030=i32:-42 | orig=01000000 | segment=rw\n"
        "0x00100040=u64:0x0102030405060708 | orig=0000000000000000 | segment=rw\n"
        "0x00100050=nop:5 | orig=E811223344 | segment=text\n"
        "0x00100060=ret | orig=55 | segment=text\n"
        "0x00100070=ret0 | orig=554889 | segment=text\n"
        "0x00100080=ret1 | orig=554889E54157 | segment=text\n";
    assert(g6_patch_parse(good, strlen(good), "PPSA38500_01002001", &p, err, sizeof(err)) == 0);
    assert(p.write_count == 9u && p.has_text_writes == 1u);
    float fv = 0.0f; memcpy(&fv, p.writes[1].patch, 4); assert(fv == 1.5f);
    uint32_t u32v = 0; memcpy(&u32v, p.writes[2].patch, 4); assert(u32v == 0x12345678u);
    int32_t i32v = 0; memcpy(&i32v, p.writes[3].patch, 4); assert(i32v == -42);
    assert(p.writes[5].len == 5u && p.writes[5].patch[0] == 0x90 && p.writes[5].patch[4] == 0x90);
    assert(p.writes[6].len == 1u && p.writes[6].patch[0] == 0xC3);
    assert(p.writes[7].len == 3u && p.writes[7].patch[0] == 0x31 && p.writes[7].patch[2] == 0xC3);
    assert(p.writes[8].len == 6u && p.writes[8].patch[0] == 0xB8 && p.writes[8].patch[5] == 0xC3);

    /* 2. Protected-region overlap & cross-patch overlap rejection */
    static const g6_rva_range_t prot[] = { { 0x04790000u, 0x04794000u, "Hub cave" } };
    assert(g6_patch_check_overlaps(&p, prot, 1, NULL, 0, err, sizeof(err)) == 0);

    g6_patch_t conflict = p;
    snprintf(conflict.id, sizeof(conflict.id), "test.other");
    assert(g6_patch_check_overlaps(&conflict, prot, 1, &p, 1, err, sizeof(err)) != 0);

    g6_patch_t bad_prot = p;
    bad_prot.writes[0].rva = 0x04790010u;
    assert(g6_patch_check_overlaps(&bad_prot, prot, 1, NULL, 0, err, sizeof(err)) != 0);

    /* 3. Negative parse tests: wrong build, NaN f32, missing orig, length mismatch */
    assert(g6_patch_parse(good, strlen(good), "PPSA99999_00000001", &p, err, sizeof(err)) != 0);
    const char *bad_nan =
        "[g6patch]\nformat=1\nid=b\nbuild=PPSA38500_01002001\nname=B\nauthor=C\nversion=1\n"
        "description=D\ncategory=g\ntoggle=rw\ndefault=off\n"
        "[writes]\n0x00100010=f32:nan | orig=00000000 | segment=rw\n";
    assert(g6_patch_parse(bad_nan, strlen(bad_nan), "PPSA38500_01002001", &p, err, sizeof(err)) != 0);
    const char *bad_len =
        "[g6patch]\nformat=1\nid=b\nbuild=PPSA38500_01002001\nname=B\nauthor=C\nversion=1\n"
        "description=D\ncategory=g\ntoggle=none\ndefault=off\n"
        "[writes]\n0x00100010=nop:4 | orig=9090 | segment=text\n";
    assert(g6_patch_parse(bad_len, strlen(bad_len), "PPSA38500_01002001", &p, err, sizeof(err)) != 0);
    return 0;
}
"""
    with tempfile.TemporaryDirectory() as td:
        cfile, exe = Path(td) / "t_patch.c", Path(td) / "t_patch"
        cfile.write_text(harness, encoding="utf-8")
        subprocess.run([COMPILERS[0], "-std=c11", *WARN_FLAGS, f"-I{ROOT}/loader/src",
                        str(cfile), patch_c, "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)

    # Host Python compiler/validator tests on template & synthetic ELF64 AOB compile
    tpl = ROOT / "examples/patches/_example_template.g6patch"
    r = run_tool("gta6_patch.py", "validate", str(tpl))
    assert r.returncode == 0 and "OK:" in r.stdout, f"{r.stdout}{r.stderr}"
    with tempfile.TemporaryDirectory() as td:
        code = bytes(64) + bytes.fromhex("E81122334485C07405") + bytes(64)
        eh = b"\x7fELF\x02\x01\x01" + bytes(9) + struct.pack("<HHIQQQIHHHHHH", 2, 62, 1, 0, 64, 0, 0, 64, 56, 1, 0, 0, 0)
        ph = struct.pack("<IIQQQQQQ", 1, 5, 120, 0x100000, 0x100000, len(code), len(code), 0x1000)
        elf = Path(td) / "e.bin"
        elf.write_bytes(eh + ph + code)
        rec = Path(td) / "r.g6patch.in"
        rec.write_text(
            "[g6patch]\nformat=1\nid=ci.aob\nbuild=PPSA38500_01002001\nname=AOB\nauthor=CI\n"
            "version=1\ndescription=AOB compile test\ncategory=graphics\ntoggle=daemon\ndefault=off\n"
            "[aob.target]\nsegment=text\npattern=E8 ? ? ? ? 85 C0 74\nresolve=match\noffset=0\n"
            "[writes]\naob:target=nop:5 | segment=text\n", encoding="utf-8"
        )
        out = Path(td) / "out.g6patch"
        rc = run_tool("gta6_patch.py", "compile", str(rec), "--eboot", str(elf),
                      "--build", "PPSA38500_01002001", "-o", str(out))
        assert rc.returncode == 0 and out.is_file(), f"{rc.stdout}{rc.stderr}"
        txt = out.read_text(encoding="utf-8")
        assert "0x00100040=hex:9090909090 | orig=E811223344 | segment=text" in txt, txt
        rv = run_tool("gta6_patch.py", "validate", str(out), "--eboot", str(elf))
        assert rv.returncode == 0, f"{rv.stdout}{rv.stderr}"
    print("[PASS] C .g6patch parser/anti-overlap & tools/gta6_patch.py AOB compiler verified")


def test_settings_bridge_and_pools_host() -> None:
    """Verify G6SB Shared Settings Bridge & RAGE 9 Entity Pool snapshot helpers against mocked memory."""
    run_c(MOCK_C + r"""
static int count_ped_cb(uint64_t ent, uint32_t slot, void *user) {
    uint64_t *acc = (uint64_t *)user;
    acc[acc[0] + 1u] = ent + slot;
    acc[0]++;
    return 0;
}
int main(void) {
    gta6_api_t api = mock_api();

    /* Bridge unavailable before Hub v6 + ready */
    assert(g6_settings_bridge_get(api.eboot_base) == NULL);

    /* Simulate Hub v7 bootstrap header + ready G6SB v2 */
    uint32_t *hub = (uint32_t *)(g_mem + G6_HUB_BSS_RVA);
    hub[0] = 0x47364842u; /* G6HB */
    hub[1] = 7u;          /* Hub v7 */
    hub[3] = 1u;          /* arena_ready */

    g6_settings_bridge_t *sb = (g6_settings_bridge_t *)(g_mem + G6_SETTINGS_UI_RVA);
    sb->magic = G6_SETTINGS_BRIDGE_MAGIC;
    sb->abi_version = G6_SETTINGS_BRIDGE_ABI;
    sb->max_toggles = G6_MAX_EXT_TOGGLES;
    sb->ready = 1u;

    assert(g6_settings_bridge_get(api.eboot_base) == sb);
    int idx = g6_settings_register_toggle(api.eboot_base, G6_TAG4('L','P','Z','F'),
                                          "Frame Gen", "External GPU toggle", 1, G6_EXT_FLAG_EXTERNAL);
    assert(idx == 0);
    uint32_t seq = 99;
    assert(g6_settings_read_toggle(api.eboot_base, idx, &seq) == 1 && seq == 0);
    assert(g6_settings_set_toggle(api.eboot_base, idx, 0, G6_EXT_APPLIED_OFF) == 0);
    assert(g6_settings_read_toggle(api.eboot_base, idx, NULL) == 0);

    int si = g6_settings_register_int_slider(api.eboot_base, G6_TAG4('T','E','S','T'),
                                             "Stars", "Int slider", 3, 0, 6, 1, G6_EXT_FLAG_PLUGIN);
    int sf = g6_settings_register_float_slider(api.eboot_base, G6_TAG4('T','E','S','T'),
                                               "Scale", "Float slider", 1.25f, 0.2f, 2.0f, 0.2f, G6_EXT_FLAG_PLUGIN);
    int sa = g6_settings_register_action(api.eboot_base, G6_TAG4('T','E','S','T'),
                                         "Boom", "Action", G6_EXT_FLAG_PLUGIN);
    assert(si == 1 && sf == 2 && sa == 3);
    int32_t iv = -1; float fv = 0.0f;
    assert(g6_settings_read_int(api.eboot_base, si, &iv, NULL) == 0 && iv == 3);
    assert(g6_settings_read_float(api.eboot_base, sf, &fv, NULL) == 0 && fabsf(fv - 1.25f) < 1e-5f);
    uint32_t aseq = 0u;
    assert(g6_settings_poll_action(api.eboot_base, sa, &aseq) == 0);
    sb->ext[sa].change_seq = 1u;
    assert(g6_settings_poll_action(api.eboot_base, sa, &aseq) == 1 && aseq == 1u);
    assert(g6_settings_poll_action(api.eboot_base, sa, &aseq) == 0);

    g6_settings_unregister(api.eboot_base, idx, G6_TAG4('L','P','Z','F'));
    assert(g6_settings_read_toggle(api.eboot_base, idx, NULL) == -1);

    /* Entity pool snapshot test (3 slots, 2 used of type PED) */
    static uint8_t items[3 * 0x100];
    static uint32_t states[3] = { 0x0001FFFFu, 0x00020001u, 0x0003FFFFu };
    static g6_pool_t ped_pool;
    memset(items, 0, sizeof(items));
    *(uint64_t *)(items + 0 * 0x100) = 0x500000ULL;
    items[0 * 0x100 + 0x30] = G6_ENTITY_TYPE_PED;
    *(uint64_t *)(items + 2 * 0x100) = 0x500000ULL;
    items[2 * 0x100 + 0x30] = G6_ENTITY_TYPE_PED;
    ped_pool.base = items;
    ped_pool.item_size = 0x100u;
    ped_pool.max_size = 3u;
    ped_pool.used = 2u;
    ped_pool.state = states;
    ped_pool.in_use_mask = 0x1FFFFu;
    *(uint64_t *)(g_mem + G6_POOL_PED_RVA) = (uint64_t)(uintptr_t)&ped_pool;

    uint64_t out_ptrs[8];
    uint32_t n = g6_world_get_all_ped_ptrs(&api, out_ptrs, 8u);
    assert(g6_pool_used_count(&api, G6_POOL_PED_RVA) == 2u);
    assert(n == 2u && out_ptrs[0] == (uint64_t)(uintptr_t)&items[0] &&
           out_ptrs[1] == (uint64_t)(uintptr_t)&items[2 * 0x100]);
    uint64_t iter_acc[4] = { 0, 0, 0, 0 };
    uint32_t visited = g6_world_for_each_ped(&api, count_ped_cb, iter_acc);
    assert(visited == 2u && iter_acc[0] == 2u &&
           iter_acc[1] == (uint64_t)(uintptr_t)&items[0] + 0u &&
           iter_acc[2] == (uint64_t)(uintptr_t)&items[2 * 0x100] + 2u);
    return 0;
}
""")
    # Cooperative x86-64 Script Fiber (WAIT(ms)) real execution test on Linux host
    run_c(MOCK_C + r"""
static int g_stages[4];
static int g_stage_n;
static void test_fiber_fn(g6_fiber_t *fb, const gta6_api_t *api, void *user) {
    (void)api;
    /* Verify strict SysV 16-byte stack alignment (aligned SSE/AVX movaps must never #GP!) */
    volatile uint8_t aligned_probe[16] __attribute__((aligned(16)));
    assert(((uintptr_t)aligned_probe & 15u) == 0u);
    __asm__ volatile("movaps %%xmm0, (%0)" :: "r"(aligned_probe) : "memory");
    int *acc = (int *)user;
    g_stages[g_stage_n++] = 1;
    *acc += 10;
    g6_fiber_wait_ms(fb, 500u);
    assert(((uintptr_t)aligned_probe & 15u) == 0u);
    __asm__ volatile("movaps %%xmm0, (%0)" :: "r"(aligned_probe) : "memory");
    g_stages[g_stage_n++] = 2;
    *acc += 20;
    g6_fiber_wait_ms(fb, 0u);
    g_stages[g_stage_n++] = 3;
    *acc += 30;
}
int main(void) {
    gta6_api_t api = mock_api();
    static g6_fiber_t fb;
    static uint8_t stack[3072] __attribute__((aligned(16)));
    int acc = 0;
    assert(g6_fiber_start(&fb, stack, sizeof(stack), test_fiber_fn, &acc) == 0);
    gta6_frame_t fr;
    memset(&fr, 0, sizeof(fr));
    fr.game_time_ms = 1000u;
    assert(g6_fiber_tick(&fb, &api, &fr) == 1 && acc == 10 && g_stage_n == 1);
    fr.game_time_ms = 1400u; /* still waiting (needs 1500) */
    assert(g6_fiber_tick(&fb, &api, &fr) == 1 && acc == 10 && g_stage_n == 1);
    fr.game_time_ms = 1500u; /* wakes! */
    assert(g6_fiber_tick(&fb, &api, &fr) == 1 && acc == 30 && g_stage_n == 2);
    fr.game_time_ms = 1516u; /* wait(0) resumes next tick and finishes */
    assert(g6_fiber_tick(&fb, &api, &fr) == 0 && acc == 60 && g_stage_n == 3);
    assert(g_stages[0] == 1 && g_stages[1] == 2 && g_stages[2] == 3);
    return 0;
}
""")
    print("[PASS] G6SB v2 (toggles/sliders/actions), Entity Pools & x86-64 Cooperative Fibers verified")


def test_mesh_compiler_and_format() -> None:
    """Verify tools/gta6_mesh.py (.obj -> .g6mesh RAGE 9 MSLT + 64-bit quantized VB) round-trip."""
    gg_mesh = ROOT / "examples/meshes/gravity_gun.g6mesh"
    assert gg_mesh.is_file() and gg_mesh.stat().st_size > 0x90
    ri = run_tool("gta6_mesh.py", "inspect", str(gg_mesh))
    assert ri.returncode == 0 and "HL2 Gravity Gun" in ri.stdout, f"{ri.stdout}{ri.stderr}"

    with tempfile.TemporaryDirectory() as td:
        obj = Path(td) / "prism.obj"
        obj.write_text(
            "v 0.0 0.0 0.0\n"
            "v 0.5 0.0 0.0\n"
            "v 0.0 0.25 0.0\n"
            "v 0.0 0.0 0.4\n"
            "f 1 2 3\n"
            "f 1 2 4\n"
            "f 2 3 4\n"
            "f 1 3 4\n",
            encoding="utf-8",
        )
        out = Path(td) / "prism.g6mesh"
        rc = run_tool("gta6_mesh.py", "compile", str(obj), "-o", str(out), "--donor", "speargun", "--name", "CI Prism")
        assert rc.returncode == 0 and out.is_file(), f"{rc.stdout}{rc.stderr}"
        data = out.read_bytes()
        magic, ver, donor, nv, nt, nm, flags, vb_sz, mslt_sz = struct.unpack_from("<IIQIIIIII", data, 0)
        assert magic == 0x534D3647 and ver == 1 and donor == 0x66A4CE75755E9EA6
        assert nv > 0 and nt == 4 and nm >= 1 and flags == 1
        assert len(data) == 0x90 + vb_sz + mslt_sz

        # Verify 128-byte RAGE 9 VB header, zero stream gaps, and live-verified split-X 64-bit positions
        offs = struct.unpack_from("<6I", data, 0x28)
        assert nv % 8 == 0 and offs[0] == 0x80
        assert offs[1] == offs[0] + nv * 8 and offs[2] == offs[1] + nv * 4
        assert offs[3] == offs[2] + nv * 4 and offs[4] == offs[3] + nv * 4 and offs[5] == offs[4] + nv * 4
        vb = data[0x90:0x90 + vb_sz]
        min_z, min_x, min_y, mode = struct.unpack_from("<fffI", vb, 0x60)
        sc_z, sc_x, sc_y, _uvs = struct.unpack_from("<ffff", vb, 0x70)
        assert mode == 1
        xs, ys, zs = [], [], []
        for i in range(nv):
            q64, = struct.unpack_from("<Q", vb, 0x80 + i * 8)
            qx = (((q64 >> 32) & 0xFFFF) << 8) | (q64 & 0xFF)
            qy = (q64 >> 48) & 0xFFFF
            qz = (q64 >> 8) & 0xFFFFFF
            zs.append(min_z + qz * sc_z)
            xs.append(min_x + qx * sc_x)
            ys.append(min_y + qy * sc_y)
        assert abs(min(xs) - 0.0) < 0.001 and abs(max(xs) - 0.5) < 0.001
        assert abs(min(ys) - 0.0) < 0.001 and abs(max(ys) - 0.25) < 0.001
        assert abs(min(zs) - 0.0) < 0.001 and abs(max(zs) - 0.4) < 0.001

        # Verify MSLT header, even v_start, & 7-bit local vertex indices
        mslt = data[0x90 + vb_sz:]
        h0, h_nt, h_nv = struct.unpack_from("<III", mslt, 0)
        assert h0 == (0x80000000 | nm) and h_nt == nt and h_nv == nv
        for m in range(nm):
            _w0, w1 = struct.unpack_from("<II", mslt, 12 + m * 16)
            assert (w1 & 1) == 0, f"meshlet {m} v_start must be even"
        tri_off = 12 + nm * 16
        for t in range(nt):
            tw, = struct.unpack_from("<I", mslt, tri_off + t * 4)
            i0, i1, i2, m_idx = tw & 0x7F, (tw >> 7) & 0x7F, (tw >> 14) & 0x7F, tw >> 21
            assert m_idx < nm and i0 < 128 and i1 < 128 and i2 < 128
    print("[PASS] tools/gta6_mesh.py (.obj -> .g6mesh RAGE 9 VB & MSLT round-trip) verified")


def test_g6script_and_weapons_host() -> None:
    """Verify loader/src/g6_script.c compiler + weapons.h Wheel rename + pools sector unpack."""
    script_c = (ROOT / "loader/src/g6_script.c").as_posix()
    s1 = (ROOT / "examples/scripts/vice_escape.g6s").as_posix()
    s2 = (ROOT / "examples/scripts/midnight_heist.g6s").as_posix()
    harness = f"""
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "g6_script.h"

static void check_file(const char *path) {{
    FILE *f = fopen(path, "rb");
    assert(f);
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)calloc(1, (size_t)n + 1);
    assert(fread(buf, 1, (size_t)n, f) == (size_t)n);
    fclose(f);
    g6s_compiled_t prog;
    char err[256];
    int rc = g6s_compile_text(buf, (size_t)n, &prog, err, sizeof(err));
    assert(rc == 0);
    assert(prog.total_bytes >= sizeof(g6s_prog_hdr_t));
    const g6s_prog_hdr_t *hdr = (const g6s_prog_hdr_t *)(const void *)prog.bytes;
    assert(hdr->magic == G6S_PROG_MAGIC && hdr->code_words > 0u);
    free(buf);
}}

int main(void) {{
    check_file("{s1}");
    check_file("{s2}");
    g6s_compiled_t bad;
    char err[128];
    /* Trailing immediate whose low byte is 0x00 (G6S_OP_END) must STILL append a real END opcode! */
    const char *imm0_src = "name ImmEnd\\nset r0 0x12345600\\n";
    assert(g6s_compile_text(imm0_src, strlen(imm0_src), &bad, err, sizeof(err)) == 0);
    const g6s_prog_hdr_t *ih = (const g6s_prog_hdr_t *)(const void *)bad.bytes;
    const uint32_t *ic = (const uint32_t *)(const void *)(bad.bytes + sizeof(g6s_prog_hdr_t));
    assert(ih->code_words == 3u && ic[1] == 0x12345600u && ic[2] == G6S_PACK(G6S_OP_END, 0, 0, 0));

    /* Invalid opcode must be rejected cleanly */
    const char *bad_src = "[script]\\nname=Bad\\n[actions]\\nBOGUS_OP 1 2 3\\n";
    assert(g6s_compile_text(bad_src, strlen(bad_src), &bad, err, sizeof(err)) != 0);
    return 0;
}}
"""
    with tempfile.TemporaryDirectory() as td:
        cfile, exe = Path(td) / "t_scr.c", Path(td) / "t_scr"
        cfile.write_text(harness, encoding="utf-8")
        subprocess.run([COMPILERS[0], "-std=c11", *WARN_FLAGS, f"-I{ROOT}/loader/src",
                        str(cfile), script_c, "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)

    # Host test for weapons.h TextDb custom slots, CItemDatabase Wheel rename/restore & packed sector coords
    run_c(MOCK_C + r"""
int main(void) {
    gta6_api_t api = mock_api();

    /* Packed RAGE 9 sector coordinates: +0x70 = {local_x, local_y, local_z, i16 sx, i16 sy} */
    uint8_t ent[0x90];
    memset(ent, 0, sizeof(ent));
    float lx = 2.5f, ly = 14.0f, lz = 35.25f;
    int16_t sx = -10, sy = 5;
    memcpy(ent + 0x70, &lx, 4); memcpy(ent + 0x74, &ly, 4); memcpy(ent + 0x78, &lz, 4);
    memcpy(ent + 0x7C, &sx, 2); memcpy(ent + 0x7E, &sy, 2);
    g6_vec4_t wp = g6_entity_get_pos_fast((uint64_t)(uintptr_t)ent);
    assert(fabsf(wp.x - (-317.5f)) < 1e-4f && fabsf(wp.y - 174.0f) < 1e-4f && fabsf(wp.z - 35.25f) < 1e-4f);

    /* Custom TextDb::Find slot registration requires Hub v7 + arena_ready + bridge.ready */
    assert(g6_text_set_custom(&api, 0u, "GRAVITY GUN") == 0u);
    uint32_t *hub = (uint32_t *)(g_mem + G6_HUB_BSS_RVA);
    hub[0] = 0x47364842u;
    hub[1] = 7u;
    hub[3] = 1u;
    g6_settings_bridge_t *sb = (g6_settings_bridge_t *)(g_mem + G6_SETTINGS_UI_RVA);
    sb->magic = G6_SETTINGS_BRIDGE_MAGIC;
    sb->abi_version = G6_SETTINGS_BRIDGE_ABI;
    sb->ready = 1u;

    uint32_t h0 = g6_text_set_custom(&api, 0u, "GRAVITY GUN");
    assert(h0 == 0x6647363Du);
    uint64_t *te0 = (uint64_t *)(g_mem + G6_SETTINGS_UI_RVA + G6_TEXT_ENTRIES_OFF + 61u * 16u);
    assert(te0[0] == api.eboot_base + G6_TEXT_ENTRY_VTBL_RVA);
    assert(strcmp((const char *)(uintptr_t)te0[1], "GRAVITY GUN") == 0);
    g6_text_set_custom(&api, 0u, NULL);
    assert(te0[1] == 0ULL);

    /* CItemDatabase+0x110 rename & clean revert */
    static uint8_t db_obj[0x130];
    static uint8_t b2_row[0x30];
    static uint8_t lbl_grps[2 * 0x18];
    static uint32_t th_lbl = 0x9C7767FEu, th_brand = 0x2AC4081Fu;
    memset(db_obj, 0, sizeof(db_obj));
    memset(b2_row, 0, sizeof(b2_row));
    memset(lbl_grps, 0, sizeof(lbl_grps));
    *(uint32_t *)(lbl_grps + 0x00) = G6_LABEL_TYPE_LABEL;
    *(uint64_t *)(lbl_grps + 0x08) = (uint64_t)(uintptr_t)&th_lbl;
    *(uint16_t *)(lbl_grps + 0x10) = 1u;
    *(uint32_t *)(lbl_grps + 0x18) = G6_LABEL_TYPE_BRAND;
    *(uint64_t *)(lbl_grps + 0x20) = (uint64_t)(uintptr_t)&th_brand;
    *(uint16_t *)(lbl_grps + 0x28) = 1u;
    *(uint32_t *)(b2_row + 0x00)   = G6_WPN_HASH_SPEARGUN;
    *(uint64_t *)(b2_row + 0x10)   = (uint64_t)(uintptr_t)lbl_grps;
    *(uint16_t *)(b2_row + 0x18)   = 2u;
    *(uint64_t *)(db_obj + 0x110)  = (uint64_t)(uintptr_t)b2_row;
    *(uint16_t *)(db_obj + 0x118)  = 1u;
    *(uint64_t *)(g_mem + G6_ITEM_DATABASE_RVA) = (uint64_t)(uintptr_t)db_obj;

    g6_wpn_label_backup_t bk;
    memset(&bk, 0, sizeof(bk));
    int patched = g6_weapon_rename_wheel(&api, G6_WPN_HASH_SPEARGUN, 0x6647363Du, 0u, 0x6647363Fu, &bk);
    assert(patched == 2 && th_lbl == 0x6647363Du && th_brand == 0x6647363Fu);
    /* Repeat rename on the same active backup must preserve original stock hashes */
    int patched2 = g6_weapon_rename_wheel(&api, G6_WPN_HASH_SPEARGUN, 0x6647363Eu, 0u, 0x6647363Fu, &bk);
    assert(patched2 == 2 && th_lbl == 0x6647363Eu && th_brand == 0x6647363Fu);
    g6_weapon_restore_wheel(&bk);
    assert(th_lbl == 0x9C7767FEu && th_brand == 0x2AC4081Fu && bk.active == 0u);

    /* Micro-font banner draws cleanly with zero crash */
    g6_draw_banner_micro(&api, "HOLD VEH R2 LAUNCH 09", 0.5f, 0.06f, 0.017f, 255, 255, 255, 240);
    return 0;
}
""")
    # Verify every Python tool declares an SPDX license header and unmesh presets match gta6_mesh.py
    for pyf in sorted((ROOT / "tools").glob("*.py")):
        assert "SPDX-License-Identifier:" in pyf.read_text(encoding="utf-8")[:240], f"{pyf.name} missing SPDX"
    import gta6_mesh
    push_txt = (ROOT / "tools/gta6_push.py").read_text(encoding="utf-8")
    for k, h in gta6_mesh.DONOR_PRESETS.items():
        assert f'"{k}": "0x{h:016x}"' in push_txt, f"gta6_push.py unmesh preset mismatch for {k}"

    print("[PASS] g6_script.c compiler, weapons.h Wheel rename/revert, packed sector coords & micro-font verified")


def test_draw2d_vector_host() -> None:
    """Verify DIN vector stroke font, rotation sign convention, draw guard & dark-glass banners."""
    run_c(MOCK_C + r"""
typedef struct {
    float cx, cy, w, h, rot;
    int r, g, b, a;
} qlog_t;
static qlog_t g_qlog[256];
static uint32_t g_qn;

static uint64_t qlog_nat(uint32_t rva, void *args) {
    if (rva == G6_NAT_DRAW_QUAD_RVA && g_qn < 256u) {
        const uint64_t *a = (const uint64_t *)args;
        union { uint32_t u; float f; } ux = { (uint32_t)a[1] }, uy = { (uint32_t)a[2] },
            uw = { (uint32_t)a[3] }, uh = { (uint32_t)a[4] }, ur = { (uint32_t)a[5] };
        qlog_t *q = &g_qlog[g_qn++];
        q->cx = ux.f; q->cy = uy.f; q->w = uw.f; q->h = uh.f; q->rot = ur.f;
        q->r = (int)(uint32_t)a[6]; q->g = (int)(uint32_t)a[7];
        q->b = (int)(uint32_t)a[8]; q->a = (int)(uint32_t)a[9];
    }
    return 0;
}

int main(void) {
    gta6_api_t api = mock_api();
    api.nat = qlog_nat;

    /* 1. g6_draw_text_vec emits quads for GPS readout and respects *budget */
    g_qn = 0u;
    uint32_t cap = 80u;
    uint32_t drawn = g6_draw_text_vec(&api, "0.3 mi  NE  1/5", 0.962f, 0.955f, 0.0135f,
                                      g6_tx_rgba(0xF2, 0xF2, 0xEE, 215),
                                      G6_TX_RIGHT | G6_TX_SHADOW, &cap);
    assert(drawn > 0u && drawn <= 80u && drawn == g_qn && cap == 80u - drawn);

    uint32_t tight = 5u;
    uint32_t clipped = g6_draw_text_vec(&api, "0.3 mi  NE  1/5", 0.5f, 0.5f, 0.016f,
                                        g6_tx_rgba(255, 255, 255, 255), G6_TX_LEFT, &tight);
    assert(clipped == 5u && tight == 0u);

    /* 2. Diagonal rotation sign matches 0x06E39785 (+v = (+sin r, +cos r)) */
    g_qn = 0u;
    uint32_t b = 16u;
    g6_draw_text_vec(&api, "/", 0.5f, 0.5f, 0.018f, 0xFFFFFFFFu, G6_TX_LEFT, &b);
    assert(g_qn == 1u && g_qlog[0].rot < -0.1f);

    g_qn = 0u;
    b = 16u;
    g6_draw_text_vec(&api, "N", 0.5f, 0.5f, 0.018f, 0xFFFFFFFFu, G6_TX_LEFT, &b);
    int has_pos_diag = 0;
    for (uint32_t i = 0u; i < g_qn; ++i) {
        if (g_qlog[i].rot > 0.1f) has_pos_diag = 1;
    }
    assert(has_pos_diag == 1);

    /* 3. Proportional advance: narrow 'I' vs wide 'M' */
    float wi = g6_text_vec_width("III", 0.016f);
    float wm = g6_text_vec_width("MMM", 0.016f);
    assert(wi > 0.0f && wi < wm * 0.5f);

    /* 4. g6_draw_guard_begin stops same-(game_frame, write_buf) double-draw flash */
    g6_draw_guard_t gd;
    memset(&gd, 0, sizeof(gd));
    volatile uint32_t *wbuf = (volatile uint32_t *)(g_mem + G6_DRAW_WRITE_BUF_RVA);
    *wbuf = 0u;
    assert(g6_draw_guard_begin(&api, &gd, 100u) == 1);
    assert(g6_draw_guard_begin(&api, &gd, 100u) == 0);
    *wbuf = 1u; /* render flip while paused keeps game_frame constant */
    assert(g6_draw_guard_begin(&api, &gd, 100u) == 1);
    assert(g6_draw_guard_begin(&api, &gd, 100u) == 0);
    assert(g6_draw_guard_begin(&api, &gd, 101u) == 1);

    /* 5. g6_draw_banner_micro_ex plate_a=0 vs dark pure-black plate_a=56 */
    g_qn = 0u;
    uint32_t q_no_plate = g6_draw_banner_micro_ex(&api, "NITRO", 0.5f, 0.958f, 0.0135f,
                                                  242, 242, 238, 205, 0);
    assert(q_no_plate > 0u && q_no_plate == g_qn);
    for (uint32_t i = 0u; i < g_qn; ++i) assert(g_qlog[i].w < 0.05f); /* only glyph strokes */

    g_qn = 0u;
    uint32_t q_with_plate = g6_draw_banner_micro_ex(&api, "NITRO", 0.5f, 0.958f, 0.0135f,
                                                    242, 242, 238, 205, 56);
    assert(q_with_plate == q_no_plate + 1u);
    assert(g_qlog[0].r == 0 && g_qlog[0].g == 0 && g_qlog[0].b == 0 && g_qlog[0].a == 56);
    return 0;
}
""")
    print("[PASS] draw2d.h DIN vector font, rotation signs, draw guard & dark-glass banners verified")


def main() -> int:
    test_databases_and_memory_map()
    test_hash_vectors()
    test_math_header_host()
    test_signatures_match_headers()
    test_headers_compile()
    test_release_hygiene()
    test_menu_and_weather_host()
    test_rewind_timing_host()
    test_slowmo_and_hud_host()
    test_header_regressions()
    test_g6patch_engine_host()
    test_settings_bridge_and_pools_host()
    test_mesh_compiler_and_format()
    test_g6script_and_weapons_host()
    test_draw2d_vector_host()
    test_dev_tools()
    test_scaffolder_guards()
    if (ROOT / "loader/gta6_modloader.elf").is_file():
        test_bundle_and_xom_gate()
    else:
        print("[SKIP] binary bundle gate (loader ELFs not built in host-only CI)")
    print("All host tests passed. Nothing was run on a PS5.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

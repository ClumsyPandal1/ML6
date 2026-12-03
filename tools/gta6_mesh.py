#!/usr/bin/env python3
"""SPDX-License-Identifier: MIT
Made by ClumsyPandali.
gta6_mesh.py — Custom 3D Model (.obj -> .g6mesh) Compiler for GTA VI PS5 (PPSA38500 v01.002.001).

Compiles any standard Wavefront .obj 3D mesh (from Blender, Maya, etc.) into GTA VI PS5's
native RAGE 9 Meshlet (MSLT) + 64-bit Quantized Vertex Buffer (VB) format (.g6mesh), ready
to hot-inject live into GTA VI's unified PS5 GPU memory via ML6 Core (`gta6_push.py mesh`)
or `<gta6/mesh_swap.h>` — with ZERO RPF9 archive repacking and ZERO console reboot!

Also includes a built-in procedural Half-Life 2 Gravity Gun generator (`preset gravity_gun`)
that exports both an editable `.obj` and a ready-to-inject `.g6mesh`.

Usage:
  python3 tools/gta6_mesh.py compile my_model.obj -o my_model.g6mesh --donor speargun
  python3 tools/gta6_mesh.py preset gravity_gun -o examples/meshes/gravity_gun.g6mesh --export-obj examples/meshes/gravity_gun.obj
  python3 tools/gta6_mesh.py inspect examples/meshes/gravity_gun.g6mesh
"""
from __future__ import annotations
import argparse
import math
import struct
import sys
from pathlib import Path

G6_MESH_MAGIC = 0x534D3647  # "G6MS"
G6_MESH_VERSION = 1

# Curated 100% live-verified donor model hashes (MSLT + 6-stream FVF verified on PS5)
DONOR_PRESETS = {
    "speargun":      0x66A4CE75755E9EA6,  # w_lr_speargun
    "flaregun":      0xA28C51B248EBEF6E,  # w_lr_flaregun_01
    "drill":         0x99D2AE3F5C3FAC90,  # prop_am_tool_drill_01a
    "blowtorch":     0xD06EB4D2BCA80540,  # prop_am_tool_blowtorch_01a
    "metaldetector": 0xC4DC79AA0AAA98BE,  # prop_am_metaldetector_01a
    "cone":          0x3505FBFE0F42198F,  # prop_am_roadcone_01a
    "cash":          0xEFFFD54F1D2716A5,  # prop_am_com_cash_pile_pocket_01a
}

# Verified RAGE 9 PS5 VB header channel format tags (from live w_lr_speargun / cone dumps)
# Stored at VB+0x00..+0x20 as ((offset_bytes >> 1) << 8) | fmt_tag
#   e.g. speargun slot2 0x0002A021 -> NORMAL @ 0x540, cone slot2 0x000C4C21 -> NORMAL @ 0x1898
HDR_SLOT_POS  = (0, 0x42)  # ch0:  POSITION    (8 B/vtx: 24b Z | 24b X | 16b Y)
HDR_SLOT_COL  = (1, 0x26)  # ch24: COLOR0      (4 B/vtx: RGBA8)
HDR_SLOT_NRM  = (2, 0x21)  # ch4:  NORMAL      (4 B/vtx: packed 10-10-10-2)
HDR_SLOT_UV0  = (3, 0x28)  # ch28: TEXCOORD0   (4 B/vtx: uint16x2)
HDR_SLOT_BW   = (6, 0x26)  # ch16: BLENDWEIGHT (4 B/vtx: unorm8x4 = 0x000000FF)
HDR_SLOT_BI   = (8, 0x25)  # ch20: BLENDINDEX  (4 B/vtx: uint8x4  = 0x00000000)

# Stock PS5 meshlets go up to 128 verts / 128 tris (w0 7-bit "count - 1" fields), we stay at
# 64/64 for margin. Any value 1..128 is legal as long as w0 encodes the true per-meshlet counts.
MAX_MESHLET_VERTS = 64
MAX_MESHLET_TRIS  = 64
assert 1 <= MAX_MESHLET_VERTS <= 128 and 1 <= MAX_MESHLET_TRIS <= 128

# Meshlet descriptor w2/w3: 12-bit quantized sphere center, 0x800 = centered (stock values are
# all within a few LSB of 0x800). w3[31:12] = normal cone (0 = no cone culling, as in stock).
MSLT_W2_CENTER = 0x00800800
MSLT_W3_CENTER = 0x00000800
MSLT_MIN_RADIUS = 0.5  # meters; generous floor so meshlet culling can never drop geometry


def vb_hdr_slot_word(off: int, fmt_tag: int) -> int:
    """RAGE 9 VB header channel word: ((byte_offset >> 1) << 8) | fmt_tag."""
    if off % 32 != 0:
        raise ValueError(f"VB stream offset 0x{off:x} is not 32-byte aligned")
    if not (0 <= off < 0x2000000):
        raise ValueError(f"VB stream offset 0x{off:x} exceeds header field range")
    return ((off >> 1) << 8) | (fmt_tag & 0xFF)


def fp16_bits_ceil(v: float) -> int:
    """IEEE-754 binary16 bits of the smallest half-float >= v (v must be finite, > 0)."""
    if not (math.isfinite(v) and v > 0.0):
        raise ValueError(f"meshlet radius must be finite positive (got {v})")
    if v > 65504.0:
        raise ValueError(f"meshlet radius {v} exceeds fp16 range")
    bits, = struct.unpack("<H", struct.pack("<e", v))
    if struct.unpack("<e", struct.pack("<H", bits))[0] < v:
        bits += 1  # positive halves are monotonic in their bit pattern
    if bits >= 0x7C00:
        raise ValueError(f"meshlet radius {v} rounds to fp16 inf")
    return bits


def pack_meshlet_w0(v_cnt: int, t_cnt: int, radius: float) -> int:
    """w0 = fp16(radius) << 16 | (t_cnt - 1) << 7 | (v_cnt - 1)  (bits 15:14 = 0)."""
    if not (1 <= v_cnt <= 128 and 1 <= t_cnt <= 128):
        raise ValueError(f"meshlet counts out of range (verts={v_cnt}, tris={t_cnt}; 1..128)")
    return (fp16_bits_ceil(radius) << 16) | (((t_cnt - 1) & 0x7F) << 7) | ((v_cnt - 1) & 0x7F)


def align_up(n: int, a: int) -> int:
    return (n + a - 1) & ~(a - 1)


def norm3(x: float, y: float, z: float) -> tuple[float, float, float]:
    l = math.sqrt(x * x + y * y + z * z)
    if l < 1e-8:
        return (0.0, 0.0, 1.0)
    return (x / l, y / l, z / l)


def pack_pos_rage9(qx: int, qy: int, qz: int) -> int:
    """Pack quantized (qx:24, qy:16, qz:24) into RAGE 9 PS5 64-bit split-X vertex layout.
    Verified against eboot.bin gfx1013 decoder (0xA557200) & live stock w_lr_speargun geometry:
      bits[7:0]   = qx[7:0]
      bits[31:8]  = qz[23:0]
      bits[47:32] = qx[23:8]
      bits[63:48] = qy[15:0]"""
    qx &= 0xFFFFFF
    qy &= 0xFFFF
    qz &= 0xFFFFFF
    return (qy << 48) | ((qx >> 8) << 32) | (qz << 8) | (qx & 0xFF)


def unpack_pos_rage9(q64: int) -> tuple[int, int, int]:
    """Unpack RAGE 9 PS5 64-bit split-X vertex word into quantized (qx:24, qy:16, qz:24)."""
    qx = (((q64 >> 32) & 0xFFFF) << 8) | (q64 & 0xFF)
    qy = (q64 >> 48) & 0xFFFF
    qz = (q64 >> 8) & 0xFFFFFF
    return qx, qy, qz


def pack_normal_rage9(nx: float, ny: float, nz: float) -> int:
    """Pack unit normal into RAGE 9 32-bit fmt=0x21 word (t2=2, 3x10-bit unsigned)."""
    nx, ny, nz = norm3(nx, ny, nz)
    c0 = max(0, min(1023, int(round((nz * 0.5 + 0.5) * 1023.0))))
    c1 = max(0, min(1023, int(round((ny * 0.5 + 0.5) * 1023.0))))
    c2 = max(0, min(1023, int(round((nx * 0.5 + 0.5) * 1023.0))))
    return (2 << 30) | (c2 << 20) | (c1 << 10) | c0


def pack_uv_rage9(u: float, v: float) -> int:
    """Pack UV into uint16x2 (scaled by 1/4 in shader via VB+0x7C=4.0 -> 0..16383 = 0..1)."""
    u = max(0.0, min(1.0, u - math.floor(u) if u > 1.0 or u < 0.0 else u))
    v = max(0.0, min(1.0, v - math.floor(v) if v > 1.0 or v < 0.0 else v))
    iu = max(0, min(65535, int(round(u * 16383.0))))
    iv = max(0, min(65535, int(round(v * 16383.0))))
    return (iv << 16) | iu


def pack_rgba(r: int, g: int, b: int, a: int = 255) -> int:
    return ((a & 0xFF) << 24) | ((b & 0xFF) << 16) | ((g & 0xFF) << 8) | (r & 0xFF)


def _check_finite3(x: float, y: float, z: float, label: str) -> tuple[float, float, float]:
    if not (math.isfinite(x) and math.isfinite(y) and math.isfinite(z)):
        raise ValueError(f"Non-finite coordinate in {label}: ({x}, {y}, {z})")
    return (x, y, z)


def _clamp_u8(v: int) -> int:
    return max(0, min(255, v))


def load_obj_text(text: str, source_name: str = "<memory>",
                  default_color=(210, 215, 225, 255)):
    """Parse Wavefront .obj text into indexed triangle streams with normals, UVs, and colors."""
    raw_v: list[tuple[float, float, float]] = []
    raw_vt: list[tuple[float, float]] = []
    raw_vn: list[tuple[float, float, float]] = []
    raw_vc: list[tuple[int, int, int, int] | None] = []
    tris: list[tuple[tuple[int, int, int], tuple[int, int, int], tuple[int, int, int], tuple[int, int, int, int]]] = []
    cur_color = default_color

    # Optional inline color comment `# g6color R G B` or `usemtl` tinting
    mtl_colors = {
        "orange": (255, 130, 20, 255),
        "glow":   (255, 175, 45, 255),
        "core":   (255, 145, 25, 255),
        "claw":   (240, 120, 20, 255),
        "dark":   (55, 60, 68, 255),
        "metal":  (135, 145, 160, 255),
        "grip":   (40, 42, 46, 255),
        "steel":  (175, 185, 195, 255),
    }

    for lineno, line in enumerate(text.splitlines(), 1):
        s = line.strip()
        if not s:
            continue
        if s.startswith("# g6color "):
            parts = s.split()
            if len(parts) < 5:
                raise ValueError(f"{source_name}:{lineno}: malformed # g6color directive")
            cur_color = (
                _clamp_u8(int(parts[2])),
                _clamp_u8(int(parts[3])),
                _clamp_u8(int(parts[4])),
                _clamp_u8(int(parts[5])) if len(parts) >= 6 else 255,
            )
            continue
        if s.startswith("#"):
            continue
        # Strip inline '#' comments
        if "#" in s:
            s = s.split("#", 1)[0].strip()
            if not s:
                continue
        parts = s.split()
        tag = parts[0]
        if tag == "usemtl" and len(parts) >= 2:
            mn = parts[1].lower()
            cur_color = default_color
            for k, col in mtl_colors.items():
                if k in mn:
                    cur_color = col
                    break
        elif tag == "v" and len(parts) >= 4:
            raw_v.append(_check_finite3(float(parts[1]), float(parts[2]), float(parts[3]),
                                        f"{source_name}:{lineno}"))
            if len(parts) >= 7:
                # Blender / MeshLab extended `v x y z r g b` vertex colors (0..1 or 0..255)
                r, g, b = _check_finite3(float(parts[4]), float(parts[5]), float(parts[6]),
                                         f"{source_name}:{lineno} color")
                if 0.0 <= r <= 1.0 and 0.0 <= g <= 1.0 and 0.0 <= b <= 1.0:
                    raw_vc.append((_clamp_u8(int(round(r * 255))), _clamp_u8(int(round(g * 255))),
                                   _clamp_u8(int(round(b * 255))), 255))
                else:
                    raw_vc.append((_clamp_u8(int(round(r))), _clamp_u8(int(round(g))),
                                   _clamp_u8(int(round(b))), 255))
            else:
                raw_vc.append(None)
        elif tag == "vt" and len(parts) >= 3:
            u, v = float(parts[1]), float(parts[2])
            if not (math.isfinite(u) and math.isfinite(v)):
                raise ValueError(f"{source_name}:{lineno}: non-finite UV")
            raw_vt.append((u, v))
        elif tag == "vn" and len(parts) >= 4:
            raw_vn.append(norm3(*_check_finite3(float(parts[1]), float(parts[2]), float(parts[3]),
                                                f"{source_name}:{lineno} normal")))
        elif tag == "f" and len(parts) >= 4:
            face = []
            for tok in parts[1:]:
                sp = tok.split("/")
                vi_raw = int(sp[0])
                if vi_raw == 0:
                    raise ValueError(f"{source_name}:{lineno}: invalid 0 vertex index in face")
                vi = vi_raw - 1 if vi_raw > 0 else len(raw_v) + vi_raw
                if not (0 <= vi < len(raw_v)):
                    raise ValueError(f"{source_name}:{lineno}: vertex index {vi_raw} out of range (verts={len(raw_v)})")
                ti = -1
                ni = -1
                if len(sp) >= 2 and sp[1]:
                    t_raw = int(sp[1])
                    if t_raw == 0:
                        raise ValueError(f"{source_name}:{lineno}: invalid 0 UV index in face")
                    ti = t_raw - 1 if t_raw > 0 else len(raw_vt) + t_raw
                    if not (0 <= ti < len(raw_vt)):
                        ti = -1
                if len(sp) >= 3 and sp[2]:
                    n_raw = int(sp[2])
                    if n_raw == 0:
                        raise ValueError(f"{source_name}:{lineno}: invalid 0 normal index in face")
                    ni = n_raw - 1 if n_raw > 0 else len(raw_vn) + n_raw
                    if not (0 <= ni < len(raw_vn)):
                        ni = -1
                face.append((vi, ti, ni))
            # Fan-triangulate convex n-gons
            for k in range(1, len(face) - 1):
                tris.append((face[0], face[k], face[k + 1], cur_color))

    if not raw_v or not tris:
        raise ValueError(f"OBJ '{source_name}' contains no geometry (verts={len(raw_v)}, tris={len(tris)})")

    # Compute smooth fallback vertex normals if OBJ lacks `vn`
    smooth_n = [[0.0, 0.0, 0.0] for _ in range(len(raw_v))]
    for a, b, c, _ in tris:
        pa, pb, pc = raw_v[a[0]], raw_v[b[0]], raw_v[c[0]]
        ux, uy, uz = pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]
        vx, vy, vz = pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2]
        nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
        for idx in (a[0], b[0], c[0]):
            smooth_n[idx][0] += nx
            smooth_n[idx][1] += ny
            smooth_n[idx][2] += nz
    smooth_n_unit = [norm3(n[0], n[1], n[2]) for n in smooth_n]

    # Deduplicate (vi, ti, ni, color) into indexed vertices and drop degenerate/zero-area triangles
    vmap: dict[tuple, int] = {}
    out_pos: list[tuple[float, float, float]] = []
    out_nrm: list[tuple[float, float, float]] = []
    out_uv:  list[tuple[float, float]] = []
    out_col: list[tuple[int, int, int, int]] = []
    out_tris: list[tuple[int, int, int]] = []

    for a, b, c, fcol in tris:
        pa, pb, pc = raw_v[a[0]], raw_v[b[0]], raw_v[c[0]]
        ux, uy, uz = pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]
        vx, vy, vz = pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2]
        cx = uy * vz - uz * vy
        cy = uz * vx - ux * vz
        cz = ux * vy - uy * vx
        if cx * cx + cy * cy + cz * cz < 1e-16:
            continue
        tri_idx = []
        for vi, ti, ni in (a, b, c):
            col = raw_vc[vi] if raw_vc[vi] is not None else fcol
            key = (vi, ti, ni, col)
            idx = vmap.get(key)
            if idx is None:
                idx = len(out_pos)
                vmap[key] = idx
                p = raw_v[vi]
                out_pos.append(p)
                out_nrm.append(raw_vn[ni] if 0 <= ni < len(raw_vn) else smooth_n_unit[vi])
                if 0 <= ti < len(raw_vt):
                    out_uv.append(raw_vt[ti])
                else:
                    out_uv.append((p[0] * 1.5 + 0.5, p[2] * 1.5 + 0.5))
                out_col.append(col)
            tri_idx.append(idx)
        if tri_idx[0] != tri_idx[1] and tri_idx[1] != tri_idx[2] and tri_idx[2] != tri_idx[0]:
            out_tris.append((tri_idx[0], tri_idx[1], tri_idx[2]))

    if not out_tris:
        raise ValueError(f"OBJ '{source_name}' has no non-degenerate triangles")

    return out_pos, out_nrm, out_uv, out_col, out_tris


def load_obj(path: Path, default_color=(210, 215, 225, 255)):
    """Load Wavefront .obj into flat triangle vertex list with normals, UVs, and vertex colors."""
    return load_obj_text(path.read_text(encoding="utf-8", errors="replace"),
                         source_name=str(path), default_color=default_color)


def transform_mesh(pos, nrm, scale: float, rot_deg: tuple[float, float, float],
                   offset: tuple[float, float, float]):
    rx, ry, rz = (math.radians(a) for a in rot_deg)
    cx, sx = math.cos(rx), math.sin(rx)
    cy, sy = math.cos(ry), math.sin(ry)
    cz, sz = math.cos(rz), math.sin(rz)

    def xform_vec(x, y, z):
        # X -> Y -> Z Euler
        y1, z1 = y * cx - z * sx, y * sx + z * cx
        x2, z2 = x * cy + z1 * sy, -x * sy + z1 * cy
        x3, y3 = x2 * cz - y1 * sz, x2 * sz + y1 * cz
        return (x3, y3, z2)

    out_p = []
    out_n = []
    for (x, y, z), (nx, ny, nz) in zip(pos, nrm):
        px, py, pz = xform_vec(x * scale, y * scale, z * scale)
        out_p.append((px + offset[0], py + offset[1], pz + offset[2]))
        out_n.append(norm3(*xform_vec(nx, ny, nz)))
    return out_p, out_n


def build_meshlets(pos, nrm, uv, col, tris):
    """Partition indexed triangles into PS5 RAGE 9 meshlets
    (<= MAX_MESHLET_VERTS verts, <= MAX_MESHLET_TRIS tris each).
    Returns duplicated-per-meshlet vertex streams (so vmap is strictly 0..N-1 like native PS5 MSLT!)
    and meshlet descriptors [(v_start, v_cnt, t_start, t_cnt, packed_tris)]."""
    # Spatial sort triangles by centroid X so nearby triangles pack tightly into meshlets
    tris_sorted = sorted(
        tris,
        key=lambda t: (
            pos[t[0]][0] + pos[t[1]][0] + pos[t[2]][0],
            pos[t[0]][2] + pos[t[1]][2] + pos[t[2]][2],
            pos[t[0]][1] + pos[t[1]][1] + pos[t[2]][1],
        ),
    )

    m_pos: list[tuple[float, float, float]] = []
    m_nrm: list[tuple[float, float, float]] = []
    m_uv:  list[tuple[float, float]] = []
    m_col: list[tuple[int, int, int, int]] = []
    meshlets = []

    cur_vmap: dict[int, int] = {}
    cur_vlist: list[int] = []
    cur_tris: list[tuple[int, int, int]] = []

    def flush():
        nonlocal cur_vmap, cur_vlist, cur_tris
        if not cur_tris:
            return
        # Keep every meshlet's vertex count even so all v_start offsets stay even (matches stock PS5 MSLT)
        if len(cur_vlist) % 2 == 1:
            cur_vlist.append(cur_vlist[-1])
        v_start = len(m_pos)
        for gvi in cur_vlist:
            m_pos.append(pos[gvi])
            m_nrm.append(nrm[gvi])
            m_uv.append(uv[gvi])
            m_col.append(col[gvi])
        meshlets.append((v_start, len(cur_vlist), list(cur_tris)))
        cur_vmap = {}
        cur_vlist = []
        cur_tris = []

    for a, b, c in tris_sorted:
        new_verts = sum(1 for v in (a, b, c) if v not in cur_vmap)
        if len(cur_tris) >= MAX_MESHLET_TRIS or len(cur_vlist) + new_verts > MAX_MESHLET_VERTS:
            flush()
        loc = []
        for v in (a, b, c):
            li = cur_vmap.get(v)
            if li is None:
                li = len(cur_vlist)
                cur_vmap[v] = li
                cur_vlist.append(v)
            loc.append(li)
        cur_tris.append((loc[0], loc[1], loc[2]))
    flush()

    # Pad total vertex count to a multiple of 8 so every 8B/4B SoA stream is 32-byte aligned
    # with ZERO inter-stream gap bytes (matches stock PS5 VBs).
    pad_n = (8 - (len(m_pos) % 8)) % 8
    if pad_n and meshlets:
        vs_last, vc_last, tris_last = meshlets[-1]
        if vc_last + pad_n <= 128:
            for _ in range(pad_n):
                m_pos.append(m_pos[-1])
                m_nrm.append(m_nrm[-1])
                m_uv.append(m_uv[-1])
                m_col.append(m_col[-1])
            meshlets[-1] = (vs_last, vc_last + pad_n, tris_last)

    if len(m_pos) > 65535 or sum(len(m[2]) for m in meshlets) > 65535:
        raise ValueError(
            f"Mesh exceeds 16-bit MSLT offset cap (verts={len(m_pos)}, "
            f"tris={sum(len(m[2]) for m in meshlets)}). Decimate below ~45,000 tris."
        )
    return m_pos, m_nrm, m_uv, m_col, meshlets


def encode_rage9_g6mesh(name: str, donor_hash: int, pos, nrm, uv, col, tris,
                        hide_extra_geoms: bool = True) -> bytes:
    """Encode mesh into a complete `.g6mesh` binary with pre-built PS5 RAGE 9 VB & MSLT blobs."""
    m_pos, m_nrm, m_uv, m_col, meshlets = build_meshlets(pos, nrm, uv, col, tris)
    nverts = len(m_pos)
    ntris = sum(len(m[2]) for m in meshlets)
    nmesh = len(meshlets)
    if nmesh == 0 or nmesh > 2048:
        raise ValueError(f"Meshlet count {nmesh} out of valid range (1..2048)")

    # Bounding box & cull sphere
    min_x = min(p[0] for p in m_pos)
    max_x = max(p[0] for p in m_pos)
    min_y = min(p[1] for p in m_pos)
    max_y = max(p[1] for p in m_pos)
    min_z = min(p[2] for p in m_pos)
    max_z = max(p[2] for p in m_pos)
    cx, cy, cz = 0.5 * (min_x + max_x), 0.5 * (min_y + max_y), 0.5 * (min_z + max_z)
    rad = max(math.dist((cx, cy, cz), p) for p in m_pos) + 0.05

    # Exact quantization parameters (avoid zero range on flat axes)
    dx = max(max_x - min_x, 1e-4)
    dy = max(max_y - min_y, 1e-4)
    dz = max(max_z - min_z, 1e-4)
    sx = dx / 16777215.0  # 24-bit X
    sy = dy / 65535.0     # 16-bit Y
    sz = dz / 16777215.0  # 24-bit Z

    # 6 SoA streams aligned to 0x20 (32 B), starting at VB + 0x80
    off_pos = 0x80
    off_nrm = align_up(off_pos + nverts * 8, 0x20)
    off_bw  = align_up(off_nrm + nverts * 4, 0x20)
    off_bi  = align_up(off_bw  + nverts * 4, 0x20)
    off_col = align_up(off_bi  + nverts * 4, 0x20)
    off_uv0 = align_up(off_col + nverts * 4, 0x20)
    vb_bytes = align_up(off_uv0 + nverts * 4, 0x20)

    vb = bytearray(vb_bytes)
    # 128-byte RAGE 9 GPU Vertex Stream Header
    hdr_slots = [
        (HDR_SLOT_POS, off_pos),
        (HDR_SLOT_COL, off_col),
        (HDR_SLOT_NRM, off_nrm),
        (HDR_SLOT_UV0, off_uv0),
        (HDR_SLOT_BW,  off_bw),
        (HDR_SLOT_BI,  off_bi),
    ]
    for (slot_idx, fmt_tag), off in hdr_slots:
        struct.pack_into("<I", vb, slot_idx * 4, vb_hdr_slot_word(off, fmt_tag))

    struct.pack_into("<I", vb, 0x5C, 0x00000200)
    # +0x60: (minZ, minX, minY, mode=1), +0x70: (scaleZ, scaleX, scaleY, uvScale=4.0)
    struct.pack_into("<3fI", vb, 0x60, min_z, min_x, min_y, 1)
    struct.pack_into("<4f",  vb, 0x70, sz, sx, sy, 4.0)

    for i in range(nverts):
        px, py, pz = m_pos[i]
        qx = max(0, min(0xFFFFFF, int(round((px - min_x) / sx))))
        qy = max(0, min(0xFFFF,   int(round((py - min_y) / sy))))
        qz = max(0, min(0xFFFFFF, int(round((pz - min_z) / sz))))
        q64 = pack_pos_rage9(qx, qy, qz)
        struct.pack_into("<Q", vb, off_pos + i * 8, q64)
        struct.pack_into("<I", vb, off_nrm + i * 4, pack_normal_rage9(*m_nrm[i]))
        struct.pack_into("<I", vb, off_bw  + i * 4, 0x000000FF)  # 100% root bone 0
        struct.pack_into("<I", vb, off_bi  + i * 4, 0x00000000)  # bone index 0
        struct.pack_into("<I", vb, off_col + i * 4, pack_rgba(*m_col[i]))
        struct.pack_into("<I", vb, off_uv0 + i * 4, pack_uv_rage9(*m_uv[i]))

    # Build RAGE 9 PS5 MSLT buffer (bitfields verified 9/9 against live cone + w_lr_speargun)
    # [0..2]: hdr = { 0x80000000 | nmesh, ntris, nverts }
    # [3 .. 3+4*nmesh-1]: meshlet descriptors {
    #     w0 = fp16(radius) << 16 | (t_cnt - 1) << 7 | (v_cnt - 1),
    #     w1 = (t_start << 16) | v_start,
    #     w2 = (qy12 << 12) | qx12 (0x800 = centered),
    #     w3 = (cone << 12) | qz12 (cone 0 = no cone culling) }
    # [tri_base .. tri_base+ntris-1]: packed 7-7-7 tri dwords with (m << 21)
    # [vmap_base ..]: uint16 identity vertex remap 0..nverts-1, padded to 16 B
    #
    # The meshlet sphere center is left at the quantized midpoint, so the radius must enclose
    # every meshlet vertex measured from BOTH the object origin and the model bbox center
    # (whichever frame the shader decodes against), with a generous floor.
    mslt_words: list[int] = [0x80000000 | nmesh, ntris, nverts]
    tri_words: list[int] = []
    t_cursor = 0
    for m_idx, (v_start, v_cnt, mtris) in enumerate(meshlets):
        t_cnt = len(mtris)
        if any(not (0 <= i < v_cnt) for tri in mtris for i in tri):
            raise ValueError(f"meshlet {m_idx}: local vertex index out of range (v_cnt={v_cnt})")
        m_rad = 0.0
        for p in m_pos[v_start:v_start + v_cnt]:
            m_rad = max(m_rad, math.dist((0.0, 0.0, 0.0), p), math.dist((cx, cy, cz), p))
        m_rad = max(MSLT_MIN_RADIUS, m_rad * 1.05 + 0.05)
        mslt_words.append(pack_meshlet_w0(v_cnt, t_cnt, m_rad))
        mslt_words.append(((t_cursor & 0xFFFF) << 16) | (v_start & 0xFFFF))
        mslt_words.append(MSLT_W2_CENTER)
        mslt_words.append(MSLT_W3_CENTER)
        for a, b, c in mtris:
            tri_words.append(((m_idx & 0x7FF) << 21) | ((c & 0x7F) << 14) | ((b & 0x7F) << 7) | (a & 0x7F))
        t_cursor += len(mtris)
    mslt_words.extend(tri_words)

    mslt = bytearray(struct.pack(f"<{len(mslt_words)}I", *mslt_words))
    # Append uint16 vertex remap table (0..nverts-1)
    for i in range(nverts):
        mslt.extend(struct.pack("<H", i))
    # Pad MSLT to 16-byte alignment (matches native PS5 trailing zero dwords)
    while len(mslt) % 16 != 0:
        mslt.append(0)
    assert len(mslt) == align_up(12 + 16 * nmesh + 4 * ntris + 2 * nverts, 16)

    # Pack G6MS v1 header (0x90 = 144 bytes)
    name_bytes = name.encode("ascii", errors="replace")[:31].ljust(32, b"\x00")
    hdr = struct.pack(
        "<IIQIIIIII6I4f4f4f32s",
        G6_MESH_MAGIC,
        G6_MESH_VERSION,
        donor_hash,
        nverts,
        ntris,
        nmesh,
        1 if hide_extra_geoms else 0,
        len(vb),
        len(mslt),
        off_pos, off_nrm, off_bw, off_bi, off_col, off_uv0,
        cx, cy, cz, rad,
        min_x, min_y, min_z, 0.0,
        max_x, max_y, max_z, 0.0,
        name_bytes,
    )
    assert len(hdr) == 0x90
    return hdr + bytes(vb) + bytes(mslt)


# ==================== Procedural Half-Life 2 Gravity Gun Generator ====================

def _gen_gravity_gun_obj() -> str:
    """Generate a detailed, multi-part Half-Life 2 Gravity Gun (Zero-Point Energy Field
    Manipulator) Wavefront .obj scaled & oriented along +X (matching GTA VI w_lr_speargun
    hand grip coordinates: grip near X=0, barrel extending to +X ~ 0.62 m)."""
    lines = [
        "# ML6 Mesh Procedural Half-Life 2 Gravity Gun (Zero-Point Energy Field Manipulator)",
        "# Oriented in GTA VI right-hand weapon space (+X = forward barrel, +Z = up, +/-Y = left/right)",
    ]
    v_count = 0

    def add_box(x0, x1, y0, y1, z0, z1, mtl):
        nonlocal v_count
        lines.append(f"usemtl {mtl}")
        pts = [
            (x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
            (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1),
        ]
        b = v_count + 1
        for px, py, pz in pts:
            lines.append(f"v {px:.5f} {py:.5f} {pz:.5f}")
        v_count += 8
        quads = [
            (0, 3, 2, 1), (4, 5, 6, 7),
            (0, 1, 5, 4), (2, 3, 7, 6),
            (1, 2, 6, 5), (3, 0, 4, 7),
        ]
        for a, b2, c, d in quads:
            lines.append(f"f {b+a} {b+b2} {b+c} {b+d}")

    def add_cyl_x(x0, x1, cy, cz, r0, r1, segs, mtl, cap0=True, cap1=True):
        nonlocal v_count
        lines.append(f"usemtl {mtl}")
        b = v_count + 1
        for i in range(segs):
            th = 2.0 * math.pi * i / segs
            ct, st = math.cos(th), math.sin(th)
            lines.append(f"v {x0:.5f} {cy + r0 * ct:.5f} {cz + r0 * st:.5f}")
            lines.append(f"v {x1:.5f} {cy + r1 * ct:.5f} {cz + r1 * st:.5f}")
        v_count += segs * 2
        for i in range(segs):
            ni = (i + 1) % segs
            i0, i1 = b + i * 2, b + i * 2 + 1
            j0, j1 = b + ni * 2, b + ni * 2 + 1
            lines.append(f"f {i0} {i1} {j1} {j0}")
        if cap0:
            c0 = v_count + 1
            lines.append(f"v {x0:.5f} {cy:.5f} {cz:.5f}")
            v_count += 1
            for i in range(segs):
                ni = (i + 1) % segs
                lines.append(f"f {c0} {b + ni*2} {b + i*2}")
        if cap1:
            c1 = v_count + 1
            lines.append(f"v {x1:.5f} {cy:.5f} {cz:.5f}")
            v_count += 1
            for i in range(segs):
                ni = (i + 1) % segs
                lines.append(f"f {c1} {b + i*2 + 1} {b + ni*2 + 1}")

    def add_claw(angle_deg: float):
        """One iconic curved HL2 Gravity Gun front claw radiating from the emitter collar."""
        nonlocal v_count
        th = math.radians(angle_deg)
        cy, cz = math.cos(th), math.sin(th)
        ty, tz = -math.sin(th), math.cos(th)
        # 4-segment bent arm: base collar -> flare out -> forward reach -> inward hook tip
        profile = [
            (0.36, 0.068, 0.015, 0.014, "steel"),
            (0.45, 0.118, 0.013, 0.012, "metal"),
            (0.56, 0.125, 0.011, 0.010, "claw"),
            (0.65, 0.072, 0.007, 0.007, "glow"),
        ]
        rings = []
        for x, rad, hw, ht, _ in profile:
            b = v_count + 1
            for sy, sz in ((-hw, -ht), (hw, -ht), (hw, ht), (-hw, ht)):
                py = (rad + sz) * cy + sy * ty
                pz = 0.055 + (rad + sz) * cz + sy * tz
                lines.append(f"v {x:.5f} {py:.5f} {pz:.5f}")
            v_count += 4
            rings.append(b)
        for k in range(len(rings) - 1):
            lines.append(f"usemtl {profile[k + 1][4]}")
            rA, rB = rings[k], rings[k + 1]
            for s in range(4):
                ns = (s + 1) % 4
                lines.append(f"f {rA + s} {rB + s} {rB + ns} {rA + ns}")
        # Cap claw tip
        lines.append("usemtl glow")
        t = rings[-1]
        lines.append(f"f {t} {t+1} {t+2} {t+3}")

    # 1. Rear Pistol Grip & Trigger Guard (anchored right at Lucia/Jason's hand origin X=0, Z=0!)
    add_box(-0.045, 0.025, -0.020, 0.020, -0.105, 0.025, "grip")
    add_box(0.025, 0.095, -0.014, 0.014, -0.042, -0.028, "dark")
    add_box(0.082, 0.098, -0.014, 0.014, -0.042, 0.012, "dark")

    # 2. Main Rear Chassis & Battery Housing
    add_cyl_x(-0.14, 0.12, 0.0, 0.055, 0.068, 0.078, 12, "dark")
    add_cyl_x(-0.17, -0.14, 0.0, 0.055, 0.052, 0.068, 12, "metal")
    add_box(-0.12, 0.09, -0.062, 0.062, -0.005, 0.030, "dark")

    # 3. Top Carry Handle (classic HL2 Gravity Gun silhouette!)
    add_box(-0.08, -0.045, -0.016, 0.016, 0.115, 0.175, "metal")
    add_box(0.115, 0.150, -0.016, 0.016, 0.115, 0.175, "metal")
    add_box(-0.085, 0.155, -0.018, 0.018, 0.165, 0.192, "grip")

    # 4. Glowing Zero-Point Energy Crystal Chamber (open ribbed cage + glowing orange core!)
    add_cyl_x(0.13, 0.31, 0.0, 0.055, 0.042, 0.042, 12, "glow")
    add_cyl_x(0.18, 0.26, 0.0, 0.055, 0.054, 0.054, 12, "orange")
    # 4 protective steel cage rails around the glowing core
    for ang in (45.0, 135.0, 225.0, 315.0):
        th = math.radians(ang)
        ry, rz = 0.072 * math.cos(th), 0.055 + 0.072 * math.sin(th)
        add_box(0.11, 0.34, ry - 0.010, ry + 0.010, rz - 0.010, rz + 0.010, "steel")

    # 5. Front Emitter Collar & Glowing Muzzle Cone
    add_cyl_x(0.32, 0.40, 0.0, 0.055, 0.082, 0.070, 14, "metal")
    add_cyl_x(0.40, 0.44, 0.0, 0.055, 0.055, 0.036, 12, "orange")
    add_cyl_x(0.44, 0.47, 0.0, 0.055, 0.030, 0.016, 10, "glow")

    # 6. Three Iconic Curved Front Gravity Claws (top + lower-left + lower-right, 120 deg apart!)
    add_claw(90.0)
    add_claw(210.0)
    add_claw(330.0)

    return "\n".join(lines) + "\n"


def parse_donor(s: str) -> int:
    key = s.strip().lower()
    if key in DONOR_PRESETS:
        return DONOR_PRESETS[key]
    try:
        val = int(s, 0)
    except ValueError as e:
        raise ValueError(
            f"Unknown donor '{s}'. Use a preset ({', '.join(DONOR_PRESETS)}) or a 64-bit hex hash."
        ) from e
    if not (1 <= val <= 0xFFFFFFFFFFFFFFFF):
        raise ValueError(f"Donor hash out of 64-bit range: {s}")
    return val


def _parse_vec3(s: str, label: str) -> tuple[float, float, float]:
    parts = [p.strip() for p in s.split(",")]
    if len(parts) != 3:
        raise ValueError(f"--{label} expects 3 comma-separated numbers (got '{s}')")
    vals = tuple(float(p) for p in parts)
    return _check_finite3(vals[0], vals[1], vals[2], f"--{label}")


def _parse_rgb(s: str) -> tuple[int, int, int, int]:
    parts = [p.strip() for p in s.split(",")]
    if len(parts) != 3:
        raise ValueError(f"--color expects R,G,B (3 integers 0..255, got '{s}')")
    vals = tuple(int(p) for p in parts)
    if any(v < 0 or v > 255 for v in vals):
        raise ValueError(f"--color channels must be 0..255 (got '{s}')")
    return (vals[0], vals[1], vals[2], 255)


def inspect_g6mesh(path: Path) -> None:
    data = path.read_bytes()
    if len(data) < 0x90:
        raise ValueError("File too small to be a .g6mesh")
    fields = struct.unpack_from("<IIQIIIIII6I4f4f4f32s", data, 0)
    magic, ver, donor, nv, nt, nm, flg, vb_b, ms_b = fields[:9]
    offs = fields[9:15]
    cs = fields[15:19]
    bmin = fields[19:23]
    bmax = fields[23:27]
    name = fields[27].split(b"\x00", 1)[0].decode("ascii", errors="replace")
    if magic != G6_MESH_MAGIC:
        raise ValueError(f"Bad magic: 0x{magic:08x} (expected 0x{G6_MESH_MAGIC:08x})")
    print(f"=== G6MS v{ver}: {name} ({len(data):,} bytes) ===")
    print(f"  Donor Hash : 0x{donor:016x}")
    print(f"  Geometry   : {nv} verts, {nt} tris, {nm} meshlet(s) (flags=0x{flg:x})")
    print(f"  Buffers    : VB={vb_b:,} B, MSLT={ms_b:,} B (expected total={0x90 + vb_b + ms_b:,} B)")
    print(f"  FVF Offsets: pos=0x{offs[0]:x} nrm=0x{offs[1]:x} bw=0x{offs[2]:x} bi=0x{offs[3]:x} col=0x{offs[4]:x} uv0=0x{offs[5]:x}")
    print(f"  Bounds     : X=[{bmin[0]:.3f}..{bmax[0]:.3f}] Y=[{bmin[1]:.3f}..{bmax[1]:.3f}] Z=[{bmin[2]:.3f}..{bmax[2]:.3f}]")
    print(f"  CullSphere : ({cs[0]:.3f}, {cs[1]:.3f}, {cs[2]:.3f}) r={cs[3]:.3f}m")
    if len(data) < 0x90 + vb_b + ms_b:
        print("  WARNING    : file truncated (buffers extend past EOF)")
        return
    vb = data[0x90:0x90 + vb_b]
    if offs[4] + nv * 4 <= vb_b:
        cols = {struct.unpack_from("<I", vb, offs[4] + i * 4)[0] for i in range(nv)}
        print(f"  Colors     : {len(cols)} distinct RGBA8 vertex color(s)")
    mslt = data[0x90 + vb_b:0x90 + vb_b + ms_b]
    if len(mslt) >= 12 + 16 * nm:
        bad = 0
        vmax = tmax = 0
        rmin, rmax = math.inf, 0.0
        for m in range(nm):
            w0, = struct.unpack_from("<I", mslt, 12 + m * 16)
            vc, tc = (w0 & 0x7F) + 1, ((w0 >> 7) & 0x7F) + 1
            r = struct.unpack("<e", struct.pack("<H", w0 >> 16))[0]
            vmax, tmax = max(vmax, vc), max(tmax, tc)
            rmin, rmax = min(rmin, r), max(rmax, r)
            if (w0 >> 14) & 3 or not (math.isfinite(r) and r > 0.0):
                bad += 1
        print(f"  Meshlets   : max {vmax} verts / {tmax} tris per meshlet, "
              f"radius {rmin:.3f}..{rmax:.3f}m{'' if not bad else f' ({bad} MALFORMED w0!)'}")


def _run(args: argparse.Namespace) -> int:
    if args.cmd == "inspect":
        inspect_g6mesh(args.mesh)
        return 0

    if not math.isfinite(args.scale) or args.scale <= 0.0:
        raise ValueError(f"--scale must be a finite positive number (got {args.scale})")

    if args.cmd == "preset":
        obj_txt = _gen_gravity_gun_obj()
        if args.export_obj:
            args.export_obj.parent.mkdir(parents=True, exist_ok=True)
            args.export_obj.write_text(obj_txt, encoding="utf-8")
        pos, nrm, uv, col, tris = load_obj_text(obj_txt, source_name=f"preset:{args.preset_name}")
        if args.scale != 1.0:
            pos, nrm = transform_mesh(pos, nrm, args.scale, (0.0, 0.0, 0.0), (0.0, 0.0, 0.0))
        donor = parse_donor(args.donor)
        blob = encode_rage9_g6mesh("HL2 Gravity Gun", donor, pos, nrm, uv, col, tris)
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_bytes(blob)
        print(f"[gta6-mesh] compiled preset '{args.preset_name}' -> {args.out} ({len(blob):,} B)")
        if args.export_obj:
            print(f"[gta6-mesh] exported editable OBJ -> {args.export_obj}")
        inspect_g6mesh(args.out)
        return 0

    if args.cmd == "compile":
        col_def = _parse_rgb(args.color)
        rot = _parse_vec3(args.rot, "rot")
        off = _parse_vec3(args.offset, "offset")
        pos, nrm, uv, col, tris = load_obj(args.obj, default_color=col_def)
        if args.scale != 1.0 or rot != (0.0, 0.0, 0.0) or off != (0.0, 0.0, 0.0):
            pos, nrm = transform_mesh(pos, nrm, args.scale, rot, off)
        donor = parse_donor(args.donor)
        name = args.name or args.obj.stem
        blob = encode_rage9_g6mesh(name, donor, pos, nrm, uv, col, tris)
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_bytes(blob)
        print(f"[gta6-mesh] compiled '{args.obj}' -> {args.out} ({len(blob):,} B)")
        inspect_g6mesh(args.out)
        return 0

    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="GTA VI PS5 Custom 3D Model (.obj -> .g6mesh) Compiler")
    sub = ap.add_subparsers(dest="cmd", required=True)

    pc = sub.add_parser("compile", help="Compile any Wavefront .obj into a PS5 .g6mesh")
    pc.add_argument("obj", type=Path, help="Input .obj file")
    pc.add_argument("-o", "--out", type=Path, required=True, help="Output .g6mesh file")
    pc.add_argument("--donor", default="speargun",
                    help="Donor preset (speargun, flaregun, drill, blowtorch, metaldetector, cone, cash) or 64-bit hex hash")
    pc.add_argument("--name", default=None, help="Display name stored inside .g6mesh")
    pc.add_argument("--scale", type=float, default=1.0, help="Uniform scale factor")
    pc.add_argument("--rot", default="0,0,0", help="Euler XYZ rotation in degrees (e.g. 0,0,90)")
    pc.add_argument("--offset", default="0,0,0", help="XYZ translation offset in meters")
    pc.add_argument("--color", default="210,215,225", help="Default R,G,B vertex tint (0..255)")

    pp = sub.add_parser("preset", help="Generate a built-in custom 3D model preset")
    pp.add_argument("preset_name", choices=["gravity_gun"], help="Preset name")
    pp.add_argument("-o", "--out", type=Path, required=True, help="Output .g6mesh path")
    pp.add_argument("--donor", default="speargun", help="Donor model preset or 64-bit hex hash")
    pp.add_argument("--export-obj", type=Path, default=None, help="Also save the editable .obj mesh")
    pp.add_argument("--scale", type=float, default=1.0)

    pi = sub.add_parser("inspect", help="Inspect a compiled .g6mesh file")
    pi.add_argument("mesh", type=Path)

    args = ap.parse_args()
    try:
        return _run(args)
    except (ValueError, OSError) as e:
        print(f"[gta6-mesh] error: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())

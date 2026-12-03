# ML6 Mesh — Custom 3D Asset Pipeline (`.obj` → `.g6mesh`) *(Experimental)*

Experimental runtime 3D mesh pipeline for **ML6** on GTA VI PS5 (`PPSA38500 v01.002.001`) with **zero `.rpf`/`.pdr` archive repacking**.

> **Experimental / Known Issue:**
> - **Live-verified on PS5 FW 11.60:** Unified GPU allocation (`0x0E7911C0`), fresh bindless `V#` descriptor allocation (`0x0011FFF0`), split-X 64-bit vertex position packing (`eboot.bin` `0xA557200`), verbatim stock-drawable clones, and 1-meshlet custom `.g6mesh` swaps run with zero crashes.
> - **Active R&D issue:** Multi-meshlet custom `.g6mesh` swaps (including the 10-meshlet `gravity_gun.g6mesh` preset) currently trigger an RDNA2 GPU wavefront hang (`dbggc_wfdebug` / `Unsignaled CrossQueueBarrier`) when rendered, and held hero weapons use a separate high-detail drawable path still being mapped. Use `mesh_importer.g6mod` for R&D testing only until resolved.

## Quick Start (Bundled HL2 Gravity Gun)

1. Ensure **`mesh_importer.g6mod`** (and **`gravity_gun.g6mod`**) are loaded in **ML6 Core**.
2. Copy `examples/meshes/gravity_gun.g6mesh` to `/data/gta6_mods/meshes/` on your PS5 (or USB `gta6_mods/meshes/`) for automatic loading, **or** push it live while Story Mode is **unpaused**:
   ```bash
   python3 tools/gta6_push.py <PS5_IP> mesh examples/meshes/gravity_gun.g6mesh
   ```
3. To revert back to the stock Rockstar model live:
   ```bash
   python3 tools/gta6_push.py <PS5_IP> unmesh speargun   # or omit donor to revert all swaps
   ```

## Compiling Your Own Blender `.obj` Model

```bash
python3 tools/gta6_mesh.py compile my_model.obj -o my_model.g6mesh \
    --donor speargun --name "My Custom Gun" --scale 1.0 --rot 0,0,0 --offset 0,0,0
python3 tools/gta6_mesh.py inspect my_model.g6mesh
```

### Blender Export & Orientation Rules

- **Coordinate system (GTA VI right-hand weapon space):**
  - **`+X`** = forward along the barrel
  - **`+Z`** = up
  - **`±Y`** = left / right
  - **Units:** meters; **Origin `(0, 0, 0)`** = hand grip center
  - Blender exports Y-up / -Z forward by default. Either select **Forward: `+X`, Up: `+Z`** in Blender's Wavefront OBJ exporter, or adjust with `--rot RX,RY,RZ` and `--offset X,Y,Z`.
- **Triangulation:** Check **Triangulate Mesh** in Blender (concave n-gons will not fan-triangulate cleanly).
- **Colors & Materials:** Custom `.mtl` files / external textures are **not** loaded — the mesh uses the donor's Rockstar PBR shader tinted by **vertex colors**:
  - Blender extended OBJ vertex colors (`v x y z r g b`),
  - Global tint flag `--color R,G,B`,
  - Inline `# g6color R G B` comments, or
  - `usemtl` names containing keywords (`orange`, `glow`, `core`, `claw`, `dark`, `metal`, `grip`, `steel`).

### Donor Presets & Limits

| Preset | Donor Model | How to preview in-game |
|---|---|---|
| `speargun` (default) | `w_lr_speargun` (`0x66a4ce75755e9ea6`) | Equip **`GRAVITY GUN`** on L1 Weapon Wheel (or `gravity_gun.g6mod` default prop) |
| `drill` | `prop_am_tool_drill_01a` | `gravity_gun.g6mod` → press `L1 + D-Pad Left` |
| `blowtorch` | `prop_am_tool_blowtorch_01a` | `gravity_gun.g6mod` → press `L1 + D-Pad Left` |
| `flaregun` | `w_pi_flaregun_01` | `gravity_gun.g6mod` → press `L1 + D-Pad Left` |
| `metaldetector` | `prop_am_metaldetector_01a` | `gravity_gun.g6mod` → press `L1 + D-Pad Left` |
| `cash` | `prop_am_com_cash_pile_pocket_01a` | `money_spread_lite.g6mod` → `R3 + D-Pad Up` |
| `cone` | Street traffic cone | World props on Vice City roads |
| Custom hash | Any 64-bit hex `0x...` Murmur3 hash | Any streamed drawable in `DrawableStore` / `FragmentStore` / `DwdStore` |

- **Hard limits:** Up to **65,535** duplicated meshlet vertices/triangles (~45,000 indexed triangles), **4 MiB** `.g6mesh` file cap, and **4 simultaneous donor swaps** in `mesh_importer.g6mod`.
- **Tip:** Keep GTA VI **unpaused** when pushing a `.g6mesh` whose donor model isn't already streamed into memory so `REQUEST_MODEL` can finish streaming within the 6-second timeout.

## R&D Notes & Alternative Import Paths (For Contributors)

Static disassembly of `eboot.bin` (`PPSA38500 v01.002.001`) and all 725 embedded `gfx1013` shaders established:
- Both embedded MSLT shaders (`0xA553200` RT BLAS build and `0xA558E00` async BVH refit) have strictly bounded loops; the multi-meshlet hang lives in an external async-compute shader pack (`meshlet_culling` / NGG raster, `Unsignaled CrossQueueBarrier`).
- Leading MSLT invariants to test next: stock models fill 128-vertex meshlets first (`v_start % 128 == 0`) with `tc <= vc` on non-first meshlets.
- **Alternative 1 — Classic non-meshlet Index Buffer (`geom+0x40 == NULL`):** `grmGeometry::Draw` (`0x2F0E30`) still contains a classic VB+IB fallback (`0x2F0FDC → 0x2F1A65`, `0x2F17B5`, `0x2003AF4`, `0x62E480C`, plus a non-MSLT BLAS branch) that clears bit 31 and draws `[ib+8]` vertices directly from `geom+0x10`, potentially bypassing the meshlet pipeline entirely.
- **Alternative 2 — Stock-topology morph:** Reusing the proven 0-hang stock `MSLT_DATA` verbatim while rewriting vertex positions/normals/colors/UVs inside the donor's stock bounding box.

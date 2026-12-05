# Converting OBJ meshes

`tools/obj_to_asm.py` converts polygon OBJ geometry into a ca65 include for
`vex_transform` and `vex_draw_mesh_wire`. It needs only Python 3.8+ and the standard
library. `--materials` additionally converts MTL diffuse colors for 8bpp rendering.
`--texture-colors` requires Pillow (also used by the GIF tools) and implies
`--materials`: it bakes texture samples into flat colors, not runtime texture mapping.

```sh
python3 tools/obj_to_asm.py path/to/model.obj build/model.inc --prefix model
```

On WSL, use the mounted path for a Windows file, for example
`"/mnt/c/path/to/model.obj"`. Quote paths containing spaces.

## Geometry and options

- Triangles, quads and simple concave polygons are supported. Ear clipping uses
  the polygon's dominant-axis projection, rather than a fan that can fill outside
  a concave face. Nonplanar polygons do not define a unique surface; the dominant
  projection determines their triangulation.
- Faces can use `v`, `v/vt`, `v//vn` or `v/vt/vn` references. Positive position
  indices are absolute; negative ones are relative to the vertices defined at the
  face. Comments and backslash line continuations are accepted.
- Unreferenced vertices are removed. Remaining vertices keep their OBJ identity:
  coincident positions are not welded and geometry is not simplified.
- The referenced bounding box is centered at zero. `--radius 100` (the default)
  scales the farthest vertex to 100 engine units before rounding coordinates to
  integers. Rounding can slightly increase the final radius. A triangle that
  collapses after rounding is an error; increase the radius rather than silently
  losing that face.
- `--axes x,-y,z` is the default, matching the teapot generator: x is unchanged,
  y is flipped into the engine's downward axis, and z is unchanged. A signed axis
  permutation, such as `--axes x,-y,-z`, can change the model's orientation.
  Reflections automatically reverse triangle winding to preserve outward normals;
  the source OBJ must already have consistent outward winding.
- `--prefix model` chooses the labels and constants below. The prefix must be
  an ASCII assembly identifier.
- `--normals` also emits per-triangle outward unit normals, scaled to 127 and
  rounded to signed integers. These are computed from the final triangulated,
  quantized geometry, not from the OBJ's possibly smoothed vertex normals.
- `--feature-edges DEGREES` optionally removes shared edges whose adjacent
  outward normals differ by at most that angle (finite, `0 <= DEGREES < 180`).
  Angles are measured from the final quantized geometry using unrounded unit
  normals. Boundary edges always remain; vertices, faces, normals and material
  assignments are unchanged. `--feature-edges 0` removes coplanar diagonals.
  Filtering is off by default, especially for curved meshes such as the teapot.

OBJ texture coordinates and normals are read but not emitted. With `--materials`,
`mtllib` files are resolved relative to the OBJ, and MTL `newmtl` / `Kd` diffuse RGB
values are read. Missing files or undefined used materials are errors. `Kd` must
contain three finite values in 0..1; omitted `Kd` defaults to neutral 0.8.
Other MTL records (including textures, transparency and specular lighting) are
ignored. Per-triangle assignments survive triangulation and axis reflection.
Without this flag the original geometry-only output remains available.

With `--texture-colors`, plain `map_Kd` filenames are resolved relative to their
MTL. Each triangulated face samples its UV centroid, with OBJ's upward V axis
flipped for image coordinates and out-of-range UVs clamped to the image border.
Negative UV references and per-corner UV seams are retained. Missing/unreadable
textures, missing/invalid UV references on textured faces, and absent `map_Kd`
records are explicit errors. Map options are not supported. Untextured materials
retain `Kd`; textured faces use the image RGB directly (not multiplied by `Kd`).
Pillow median-cut quantization shares at most `--texture-color-budget 31` colors
(valid range 1..31), including untextured faces, reusing the existing eight-shade
material ramps. One sample cannot retain within-triangle patterns, transparency,
or fine detail; this is a flat-color approximation of the original texture.

The indexed palette reserves entries 0..7 as black, then eight shades per used
material (ambient 50% through full diffuse intensity), rounded to VERA RGB444.
At most 31 used materials fit; unassigned faces use neutral gray.

The current mesh API accepts **248 referenced vertices** and **254 triangles**,
after triangulation. Oversized meshes are rejected, not partitioned or decimated.
Self-intersecting/degenerate polygons, inconsistent shared-edge winding and edges
with more than two adjacent faces are errors with source locations. Free-form
surfaces, line/point primitives and weighted vertices are not supported.

## Output layout

Include the generated data in your program's `RODATA` segment:

```asm
.segment "RODATA"
.include "model.inc"
.segment "CODE"
```

| Name | Contents / destination |
|---|---|
| `MODEL_NVERT` | Vertex count; `vex_xf_n` and `vex_mesh_nv` |
| `MODEL_NFACE` | Triangle count; `vex_mesh_nf` |
| `MODEL_NEDGE` | Edge count (16-bit); `vex_mesh_ne` |
| `model_src` | Six contiguous byte arrays: x low/high, y low/high, z low/high; `vex_xf_src` |
| `model_faces` | Three byte-sized vertex indices per triangle; `vex_mesh_faces` |
| `model_edges` | `a,b,face0,face1` per edge, `$FF` for a missing face; `vex_mesh_edges` |
| `model_normals` | Optional (`--normals`): six contiguous x/y/z low/high arrays of `MODEL_NFACE` entries, in triangle order; `vex_xf_src` |
| `model_face_material` | Optional (`--materials`): one base palette index per triangle (8, 16, ...); add a light level 0..7 |
| `model_material_palette` / `_end` | Optional: VERA `$GB,$0R` bytes starting at palette entry 0 |
| `MODEL_NMATERIAL` | Number of used material shade ramps |

The vertex layout matches the teapot's `tp_src`. Use
[the teapot demo](../demos/asm/teapot.s) as the caller example: replace its `TP_*`
constants and `tp_*` labels with the generated names, then transform into the
strip arrays and call `vex_draw_mesh_wire`. Pass both bytes of `MODEL_NEDGE`.
Keep transformed depths within the projection range and coordinates within the
renderer limits; a source radius near 32767 is not suitable for the default
camera/projection setup.

Edges include triangulation diagonals unless feature-edge filtering removes them. Wireframe rendering uses back-face
culling, not full hidden-surface removal. The spaceship demo also shows how to
project the vertex pool and fill depth-sorted triangles. This is demo code,
not a new library filled-mesh API.

## Spaceship demos

### Depth-cued wireframes

```sh
make run-teapot-shaded
make gif-teapot-shaded
python3 tools/obj_to_asm.py path/to/model.obj build/spaceship.inc --prefix ship --feature-edges 1
make run-spaceship-shaded
make gif-spaceship-shaded
```

Both demos also have `build-` and `bench-` targets. Shaded PRGs are
`build/TEAPOTSHADED.PRG` and `build/SPACESHIPSHADED.PRG`; recordings are
`build/teapot-shaded.gif` and `build/spaceship-shaded.gif`, with corresponding
`-raw.gif` captures. Run/GIF builds use 480 VSYNCs, benchmarks 600.
Ordinary teapot, spaceship and filled targets keep their original behavior.
`make all` still needs no external model.

`WIRE_SHADED` is the assemble-time switch. The shared demo helper computes one
shade per transformed vertex, relative to camera depth 330 and radius 100:
`clamp(3 + floor((430 - z) / 16), 3, 15)`. Edges average endpoint shades,
not nibble-duplicated colors. Gray is the default; `WIRE_HUE` is an assembly
R/G/B bit mask (1 red, 2 green, 4 blue, 7 white), and the renderer itself accepts
any caller-provided shade-to-color map. Palette entries 0..15 are programmed
once, with 0 black and 3..15 the visible ramp, and restored on exit.

For Makefile-driven import, set `SPACESHIP_FEATURE_EDGES=1` alongside
`SPACESHIP_OBJ`. Reimport an existing include explicitly when changing the
filter angle; changing the variable alone does not invalidate generated data.
Import with `--normals --materials` as well if the same include is used by the
filled demos. Feature filtering is not applied to the teapot.

These targets are depth cueing only; face lighting uses the separate targets below.

### Face-lit wireframes (phase 2)

```sh
make run-teapot-lit
make gif-teapot-lit
python3 tools/obj_to_asm.py path/to/model.obj build/spaceship.inc --prefix ship --normals --feature-edges 1
make run-spaceship-lit
make gif-spaceship-lit
make profile-mesh-lit
```

Both demos also have `build-` and `bench-` targets. Programs are
`build/TEAPOTLIT.PRG` and `build/SPACESHIPLIT.PRG`; recordings are
`build/teapot-lit.gif` and `build/spaceship-lit.gif` (and `-raw.gif`).
Run/GIF builds use 480 VSYNCs, benchmarks 600, as for the depth-cued variants.

`WIRE_LIT` selects face lighting and implies the shared palette initialization.
The teapot generator emits triangle normals behind this assembly define, so
ordinary and depth-cued programs do not link the extra data. Spaceship imports
require `--normals`; missing normals are an assembly error. All 254 faces are
supported, unlike the filled demo's single normal-transform batch ceiling of 248.
Use `--materials` too if the same include serves the indexed filled demo.

The demo computes a camera-facing directional headlight in object space once
per frame, then one VERA three-term dot product per face, producing shades 3..15
with ambient intensity and saturation. It does not rotate any edge normals or
transform a face-normal pool each frame. Both front faces are averaged; silhouettes
use only the front face, and boundaries their sole front face. This is lighting
instead of depth cueing, not their combination. Gray remains the default;
`WIRE_HUE` selects one hue using the same R/G/B bits and one-time palette.
4bpp and 8bpp lit-model frames are tested pixel-exactly.

The optional `vex_draw_mesh_wire_face_shaded` library entry consumes the caller's
face shades and color map only. Lights and normals remain outside the renderer.

### Sputnik satellite

Model attribution: Sputnik satellite by Poly by Google [CC-BY].

The optional [Sputnik demo](../demos/asm/sputnik.s) shares the spaceship's filled
renderer, camera depth 330 and default import radius 100. It uses a separate
8bpp library and generated model in `build/sputnik`: a centered 180x120 window
in a double-buffered bitmap, not sprites. The supplied `PUSHILIN_satellite.obj`
fits with 60 vertices, 92 triangles and 138 edges. Its companion MTL supplies
one gray diffuse material and references `PUSHILIN_satellite.png`. The Sputnik
recipe opts into texture-to-flat colors so its atlas colors become shaded ramps
instead of importing only gray. Changes to companion PNG files trigger reimport.

```sh
make build-sputnik SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj
make run-sputnik SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj
make bench-sputnik SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj
make gif-sputnik SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj
```

Keep the OBJ, its relative MTL and referenced PNG together outside the repository. None is
bundled or required by `make all`. Alternatively pre-import
`build/sputnik/sputnik.inc` using `--prefix ship --normals --materials --texture-colors`; the
shared renderer intentionally uses the `ship` labels. Run/GIF builds rotate
for six seconds and report counters; the benchmark uses ten seconds.
Programs are `build/sputnik/SPUTNIK{,BENCH,GIF}.PRG`; GIF output is
`build/sputnik.gif` (retimed) and `build/sputnik-raw.gif` (original capture).
The same painter-ordering and near-plane limitations described below apply.
The texture-colored stable-emulator capture measured 120 presented frames / 360 VSYNCs (**19.84 fps**);
the retimed GIF lasts 5.95 s. Four rotation phases were visually inspected.
Sputnik has not yet been validated on hardware.

#### Filled target-clipping demonstration

```sh
make build-sputnik-clip SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj
make run-sputnik-clip SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj
make bench-sputnik-clip SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj
make gif-sputnik-clip SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj
```

[`sputnik-clip.s`](../demos/asm/sputnik-clip.s) opts into a camera-space
translation path in the existing filled renderer. Eight 64-VSYNC legs take the
rotating model center → left → center → right → center → top → center → bottom
→ center. Horizontal excursions reach ±384 camera units, vertical ones ±256.
The actual transformed/projected vertices cross the fixed 180x120 target;
`vex_draw_triangle` clips its filled faces, not a shifted viewport or a fake
crop. Each excursion includes partial visibility, complete disappearance, and
reentry. Depth remains 330 plus the radius-100 rotated model, safely ahead of
the near plane and below the projection table limit. Materials, normal lighting,
back-face culling, painter sorting and bitmap double buffering are unchanged.

Run/GIF builds finish one 512-VSYNC cycle (~8.6 seconds); the benchmark runs two
cycles (1024 VSYNCs). Programs are
`build/sputnik/SPUTNIKCLIP{,BENCH,GIF}.PRG`; captures are
`build/sputnik-clip.gif` and `build/sputnik-clip-raw.gif`.
Normal-speed stable-emulator capture: **172 presented frames / 513 VSYNCs =
19.96 fps**, 177 GIF pictures / 8.52 seconds after retiming. GIF pictures are not
rendered-frame FPS. A 16-phase contact sheet was visually inspected, including
all four clipping boundaries, blank outside intervals and reentries.

`make test TESTS=spaceship` covers the shared clipping path with generated
material-colored geometry, including exact shaded/clipped pixels in both buffers,
all four last-row/column boundaries, row margins and the trailing guard row.
To additionally verify the externally built satellite itself:

```sh
SPUTNIK_CLIP_PRG="$PWD/build/sputnik/SPUTNIKCLIP.PRG" make test TESTS=spaceship
```

No hardware validation yet; the renderer still has no near-plane clipping or
Z-buffer, and painter ordering is approximate for overlapping faces.

### Spaceship variants

Model attribution: Spaceship by Liz Reddington [CC-BY].

The optional [spaceship demo](../demos/asm/spaceship.s) uses `build/spaceship.inc`,
generated with `--prefix ship --normals` and the default radius 100. The filled
targets build an independent 8bpp library under `build/indexed` (120 rows, double
buffered bitmap, not sprites), leaving ordinary 4bpp builds unchanged:

```sh
python3 tools/obj_to_asm.py path/to/Lo_poly_Spaceship.obj build/spaceship.inc --prefix ship --normals
make run-spaceship
make gif-spaceship
make bench-spaceship
make run-spaceship-filled SPACESHIP_OBJ=path/to/Lo_poly_Spaceship.obj
make gif-spaceship-filled SPACESHIP_OBJ=path/to/Lo_poly_Spaceship.obj
make bench-spaceship-filled SPACESHIP_OBJ=path/to/Lo_poly_Spaceship.obj
```

Both variants run for approximately six seconds, rotating once, then print
frame/VSYNC counters. Their benchmarks run for ten seconds. Wireframe uses the
existing mesh API. Filled (`--asm-define FILLED`) projects each vertex once, sorts
triangles by summed camera-space depth with two stable byte radix passes, and
calls `vex_draw_triangle` from far to near. Rotated unit normals select material
shades with ambient and camera-facing directional lighting; back faces are culled.
Alternatively import `build/indexed/spaceship.inc` explicitly with
`--prefix ship --normals --materials` before running the filled targets.
More than 32 visible triangles require full-buffer erasing.

The indexed filled spaceship doubles each material palette RGB channel,
saturating at 15, to brighten the imported colors. Lighting and material
assignments are unchanged. The 4bpp gray, wireframe and Sputnik demos retain
their original palettes.

The filled demo's camera depth 330 and default radius 100 keep every vertex ahead
of the near plane and within projection range. It does not implement near-plane
polygon clipping or a Z-buffer. Centroid-depth painter's ordering can be wrong
for intersecting triangles or overlapping triangles whose depth ranges cross.
Its single normal-transform batch supports at most 248 triangles; the supplied
242-triangle model fits.

GIFs use the existing normal-speed recorder and `tools/retime_gif.py`:
`build/spaceship.gif` and `build/spaceship-filled.gif` are playback-corrected;
the corresponding `*-raw.gif` files retain the original recordings.

Measured in the stable emulator at 8 MHz:

| Variant | Presented frames / VSYNCs | Frame rate | Retimed GIF duration |
|---|---|---|---|
| Wireframe | 120 / 360 | 19.84 fps | 5.95 s |
| Filled (8bpp brighter MTL colors) | 61 / 361 | 10.06 fps | 5.86 s |

Rates use `frames / VSYNCs * (25_000_000 / (800 * 525))`. GIF capture starts
after the second presentation, so its duration is slightly shorter than the
whole run. GIF picture counts are not renderer frame counts: the raw encoder's
slight gray quantization changes create extra pictures in the filled recording.
Neither new demo has been validated on hardware yet.

The source OBJ is not bundled, so this demo is not part of `make all`; after
`make clean`, reimport it before building the demo. Rerun the converter after
changing the source model or converter settings. Copy `build/SPACESHIP.PRG` to
hardware to run the six-second wireframe demo there; use
`build/SPACESHIPFILLED.PRG` for the filled version.

### Interactive filled spaceship

The separate [interactive demo](../demos/asm/spaceship-interactive.s) uses the
same imported indexed model and brighter filled renderer. Existing rotating
demos, benchmarks and GIF targets remain unchanged:

```sh
make build-spaceship-interactive SPACESHIP_OBJ=path/to/Lo_poly_Spaceship.obj
make run-spaceship-interactive
```

The program is `build/indexed/SPACESHIPINTERACTIVE.PRG`. It starts at the
rotating demo's initial pose (yaw 0, pitch 14/256 turns, roll 0), with the same
camera and target, and does not rotate until a control key is held.

| Key | Action |
|---|---|
| W / S | Pitch down / up |
| A / D | Roll left (counter-clockwise) / right (clockwise) |
| Q / E | Yaw left / right |
| Escape | Exit and restore keyboard, IRQ and video/palette state |

Pitch and yaw directions are inverted from the initial interactive implementation;
roll directions are unchanged.

Controls use the physical US-layout key positions and support simultaneous
keys; opposite directions on one axis cancel. Each active axis rotates at
approximately 60 degrees/second (60.16 at the VGA VSYNC rate), independent of
the rendering frame rate. Key-down/up events are captured through the KERNAL
keyboard hook rather than keyboard repeat. The VSYNC IRQ accumulates rotation
steps, including short holds that end before the next rendered frame.

Rotations are about the ship's current **local axes**, not fixed camera axes.
Pending pitch, yaw and roll steps are applied in that order each frame.
A normalized Q14 quaternion prevents accumulated scale drift and Euler-angle
gimbal lock; the existing renderer consumes its 8.8 rotation matrix. Rendering
still uses the 180x120 target and its usual triangle clipping at extreme poses.
Validated in the stable R49 emulator; hardware validation remains outstanding.

## Testing the tool

```sh
python3 -m unittest discover -s tests -p test_obj.py
```

These host-side tests cover concave faces, winding, OBJ references, topology,
rounding, mesh limits, generated normals and output binary layout. The binary-layout check uses
ca65/ld65 when available. The suite is also included in `make test TESTS=obj`.
`make test TESTS='obj spaceship'` additionally checks the filled demo in the
emulator using generated geometry: 240-face stable sorting, lighting, preserved
projection/depth arrays and two pixel-exact shaded frames. No external OBJ is
needed for these tests.

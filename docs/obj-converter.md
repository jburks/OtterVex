# Converting OBJ meshes

`tools/obj_to_asm.py` converts polygon OBJ geometry into a ca65 include for
`vex_transform` and `vex_draw_mesh_wire`. It needs only Python 3.8+ and the standard
library. It does not render the model or convert material colors yet.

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

OBJ texture coordinates and normals are read but not emitted. Material names are
reported in the include's comments; MTL files, textures and per-face color
assignments are not converted. The filled demo uses generated normals for neutral
lighting rather than the source material colors.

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

The vertex layout matches the teapot's `tp_src`. Use
[the teapot demo](../demos/asm/teapot.s) as the caller example: replace its `TP_*`
constants and `tp_*` labels with the generated names, then transform into the
strip arrays and call `vex_draw_mesh_wire`. Pass both bytes of `MODEL_NEDGE`.
Keep transformed depths within the projection range and coordinates within the
renderer limits; a source radius near 32767 is not suitable for the default
camera/projection setup.

Edges include triangulation diagonals. Wireframe rendering uses back-face
culling, not full hidden-surface removal. The spaceship demo also shows how to
project the vertex pool and fill depth-sorted triangles. This is demo code,
not a new library filled-mesh API; material/palette conversion remains separate work.

## Spaceship demos

The optional [spaceship demo](../demos/asm/spaceship.s) uses `build/spaceship.inc`,
generated with `--prefix ship --normals` and the default radius 100:

```sh
python3 tools/obj_to_asm.py path/to/Lo_poly_Spaceship.obj build/spaceship.inc --prefix ship --normals
make run-spaceship
make gif-spaceship
make bench-spaceship
make run-spaceship-filled
make gif-spaceship-filled
make bench-spaceship-filled
```

Both variants run for approximately six seconds, rotating once, then print
frame/VSYNC counters. Their benchmarks run for ten seconds. Wireframe uses the
existing mesh API. Filled (`--asm-define FILLED`) projects each vertex once, sorts
triangles by summed camera-space depth with two stable byte radix passes, and
calls `vex_draw_triangle` from far to near. Rotated unit normals select gray
shades with ambient and camera-facing directional lighting; back faces are culled.
More than 32 visible triangles require full-buffer erasing.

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
| Filled | 61 / 364 | 9.98 fps | 5.91 s |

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

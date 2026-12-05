# Performance

Work figures are from the emulator, in 65C02 cycles per frame of *work* (the
KERNAL's VSYNC interrupt costs about 3,200 cycles more per VSYNC). A 30 fps frame
has a budget of about 267,000 cycles; a 60 fps frame about 134,000. The
previously existing demos have also run on hardware and closely match the emulator by visual inspection; pixel-exact
agreement and hardware cycle timings have not been measured. The new filled-triangle
clipping path and spaceship demos have not yet been exercised on hardware.

## What the demos achieve

| Demo | Content | Work per frame | Rate |
|---|---|---|---|
| `main.s` | 7-ring tunnel, 6 flying shapes, crystals, ship, 4 triangles | ~213,000 | 30 fps |
| `strips.s` | filled twisting ribbon + wireframe ring | ~243,000 | 30 fps |
| `strips.s` (ring only) | wireframe ring | ~106,000 | 60 fps |
| `icosa.s` | perspective icosahedron crossing the near plane | ~66,000 (with `ERASE_AUTO`; ~80,000 with the full clear) | ~60 fps |
| `teapot.s` | 129 vertices, 218 faces, 347 edges | ~260,000 (with `ERASE_RECT`; ~284,000 with the full clear) | ~29.6 fps (299 frames in 601 VSYNCs; 30 fps needs about 260,000 every frame) |
| `spaceship.s` | 162 vertices, 242 faces, 389 wireframe edges | Not cycle-profiled | 19.84 fps (120 frames / 360 VSYNCs) |
| `spaceship.s` (`FILLED`) | Same mesh, centroid-depth sorting, rotated-normal gray shading, full clear | Not cycle-profiled | 9.98 fps (61 frames / 364 VSYNCs) |
| `spaceship.s` (`FILLED`, 8bpp) | Same mesh, brighter material palette, centroid-depth sorting and rotated-normal lighting, full clear | Not cycle-profiled | 10.06 fps (61 frames / 361 VSYNCs) |
| `cube.s` | filled cube, 6 strips, in a 64x64 sprite | ~42,000 (was ~52,000) | 60 fps |
| `sphere.s` | filled checker sphere, radius 28, 26 vertices, 48 triangles, in a 64x64 sprite | ~113,000 (~108,000 at radius 24; was ~160,000) | 60 fps (was ~30) |

Use these as rough scale for your own scenes. (Before `vex_transform` and the faster
vertex projection the icosahedron took ~94,500 and the teapot ~446,000 cycles, 15 fps:
the teapot's vertex rotation alone was ~145,000 of that.)

The optional imported spaceship demos run for about six seconds; see
[OBJ conversion](obj-converter.md) for import, run, benchmark and GIF commands.
Their rates above are measured presentations, using the VGA rate 59.5238095 Hz,
not the GIF's encoded picture count. `tools/retime_gif.py` corrects both recordings
to real emulated time (5.95 s wireframe, 5.91 s filled). The filled demo is a
painter's-order example, not a general hidden-surface or near-plane-clipping API.

**Layout.** A read indexed by X or Y costs a cycle more when it crosses a page. The library
keeps its vertex arrays, line records and lookup tables a page each and page-aligned, which
removes those crossings, but only when the linker configuration aligns the data segments
(`lib/cx16-ottervex-asm.cfg`, `lib/c/cx16-ottervex.cfg`). With plain `cx16-asm.cfg` the
speed depends on where the program's code and data happen to push the arrays: the same
teapot code measured 293 frames in 601 VSYNCs in one build and 244 in another, after an
unrelated change moved its data by ~900 bytes. The figures above are with alignment.

## Where a 3D frame goes

`make profile-mesh` times the phases of `vex_draw_mesh_wire` on the teapot (129 vertices,
218 faces, 347 edges), cycle-exact over the emulator's MCP interface:

| Phase | Cycles | Share of the mesh |
|---|---|---|
| Project every vertex | ~34,000 (~260 a vertex; was ~65,000) | 15% |
| Decide every face's facing | ~44,000 (~200 a face; was ~56,000) | 23% |
| Edge loop: select, cut at the near plane, clip, make line records | ~82,000 (~240 an edge; was ~102,000) | 43% |
| Plot the lines (`vex_lines_flush`) | ~29,000 | 13% |
| **Total** | **~190,000** (was ~253,000) | |

A teapot frame is that plus the transform (~50,000), the erase (~30,000) and the frame loop.

### Depth-cued wireframes (2026-12-05)

Normal-speed stable-emulator captures, same 480-VSYNC run:

| Demo | Drawn frames / VSYNCs | Presentation rate |
|---|---|---|
| Original teapot | 239 / 481 | 29.58 fps |
| Gray depth-cued teapot | 179 / 481 | 22.15 fps |
| Gray depth-cued spaceship (389 edges, unfiltered) | 160 / 480 | 19.84 fps |

Rates are `drawn / VSYNCs * 59.5238095`, not GIF picture counts. The teapot
loses 25.1% presentation rate: about 10k extra work cycles push many frames
over its two-VSYNC budget. Four captured rotation phases of each model were
visually inspected; the ramp remains gray and rear edges are dimmer.

`make profile-mesh` and `make profile-mesh-shaded`, mean of the same five angles:
original mesh 188,068 cycles, shaded mesh 193,778 (+5,710, 3.0%).
The edge phase rises from 81,983 to 87,637 (+5,654); shading costs
28 cycles per visible edge before indexed-load page crossings, plus 54 cycles
of enabled setup. Culled edges do not pay the shade lookup.
The demo's per-vertex depth cue costs 4,529 cycles for 129 vertices
(about 35 per vertex). Total added work is about 10,239 cycles per frame.
Shade/map page alignment avoids extra indexed-load crossings.

The unshaded entry point has no added instructions or linked shader object.
Calling the optional entry with its shade pointer set to zero costs 13 cycles
and produces identical pixels and line records. Feature-edge filtering in the
OBJ converter can remove coplanar diagonals without runtime work or face loss.

### Face-lit wireframes (phase 2, 2026-12-05)

Normal-speed stable-emulator captures, 480-VSYNC runs:

| Demo | Drawn frames / VSYNCs | Presentation rate |
|---|---|---|
| Original teapot, rechecked | 239 / 481 | 29.58 fps |
| Face-lit gray teapot | 160 / 480 | 19.84 fps |
| Face-lit gray spaceship (389 edges, unfiltered) | 160 / 480 | 19.84 fps |

The lit teapot is 32.9% below the original and 10.4% below the depth-cued
variant's measured rate. Lighting replaces depth cueing in these targets.
Four rotation phases of each lit recording were visually inspected: one gray
hue, bright facing surfaces and dimmer sides, with silhouettes not averaged
against back-face intensities. Neither lit demo has been checked on hardware.

`make profile-mesh-lit`, the same five angles as the baseline:
mesh draw 194,595 cycles versus 188,068 (+6,527, 3.5%); edge phase
88,438 versus 81,983 (+6,455). Enabled face-shade setup costs 70 cycles;
per visible edge, face-shade selection/map costs 36 cycles with both faces
front, 29 with only f0 front, or 20 with only f1 front (before page crossings).
Culled edges pay no shade lookup. Off dispatch costs 13 cycles, as for vertex shading.

Demo face lighting costs 31,258 cycles for 218 faces, about 143 per face
including setup. The object-space headlight is computed once from the
rotation matrix's third row; each face then uses one three-term VERA dot
product with its static normal. Added work versus an original teapot frame
is about 37,785 cycles; the normal pool is not rotated every frame.

## Transforming vertices

Measured by `make profile-xform` (exact cycle counts over the emulator's MCP interface)
on the teapot's vertices, yaw then pitch, against the way the demos used to do it (eight
`vex_smul7` per vertex, results truncated to 8 bits at every step):

| Vertices | Software, per vertex | `vex_transform` per vertex | + `vex_xf_rotate` | Speed-up |
|---|---|---|---|---|
| 12 | ~1,130 | ~376 (+ ~600 setup per call) | ~800 | 2.2x |
| 129 | ~1,130 | ~376 | ~800 | 2.9x |

The software version's error against exact rotation is up to 2.9 pixels (mean 0.65); the
multiplier version's is under 1.3 (mean 0.5: it rounds down). `vex_transform` is
bit-exact against its model in `tests/test_transform.py`.

## Guidelines

- **Batch lines.** A batch costs two FX mode switches however many lines it holds.
  `vex_draw_line` is one batch per line; shapes, strips, meshes and wireframe
  triangles are one batch each. Call `vex_line_core`/`vex_clip_line` yourself for many
  loose lines, then `vex_lines_flush` once.
- **Keep the list within 255 lines and 32 filled triangles per frame.** Past that
  the library still draws, but falls back to a full clear of that buffer.
- **Pick the erase mode for the scene.** `ERASE_FILL` costs about 32,500 cycles
  regardless; `ERASE_REDRAW` costs about what you drew; `ERASE_RECT` costs by the area
  of the rectangle you declare (8,200 cycles for 113 x 68 pixels); `ERASE_AUTO` the same
  plus ~36 cycles a line for tracking. Scene covering part of the window: auto (or rectangle,
  if you know the bounds more cheaply). Sparse scene of many small things: redraw. Busy scene: fill. You can
  switch at run time. (`make profile-erase` times them.)
- **Make shapes' bounding radius tight.** Shapes entirely off screen cost almost
  nothing; shapes entirely on screen skip per-vertex clipping tests.
- **Prefer on-target triangles when speed matters.** They retain the direct fill
  path. Off-target filled triangles pay for CPU rectangle clipping and up to five
  fan triangles (and erase records). Intersection coordinates are rounded to integers.
- **3D is the expensive part.** Transform whole vertex lists with `vex_transform`
  (about 376 cycles a vertex, against ~1,150 for software rotation), not vertex by
  vertex in your own code. Fewer, larger faces are cheaper, and objects should be
  convex or near-convex because only back-face culling is done.
- **Frame skipping is free to use.** `elapsed` tells `animate` how many VSYNCs a
  frame took, so a slow scene runs at lower rate rather than slow motion.

## Filled-triangle clipping

Cycle-exact samples on the default 180x240 screen, with interrupts disabled
(2026-12-04). The clipping/dispatch overhead is measured against directly filling
the same rounded polygon's fan; the total also includes filling and erase-record setup.
These are examples, not worst-case bounds.

| Triangle | Polygon vertices | Total draw cycles | Clipping/dispatch overhead |
|---|---:|---:|---:|
| On-target `(60,10), (20,60), (100,60)` | 3 | 14,044 | 117 (target checks only) |
| One edge `(-50,20), (40,180), (120,30)` | 4 | 81,641 | 7,933 |
| Seven-vertex result `(302,-89), (23,53), (-35,382)` | 7 | 227,951 | 18,134 |
| Covers window `(-1000,-1000), (90,1000), (1000,-1000)` | 4 | 234,054 | 16,517 |
| Entirely left `(-20,0), (-20,240), (-10,40)` | 0 | 1,026 | 1,026 |

Clipping also introduces extra fan-triangle setup compared with filling one triangle.
No camera-space clipping or depth sorting is included.

## Measuring your own program

For a single routine, `tests/x16mcp.py` drives the emulator's MCP server (`-mcp -nowindow
-zeroram`): load a program, set the pc to an entry point, run between two breakpoints and
subtract the exact `cycles` counts. `tests/profile_transform.py` is an example (`make
profile-xform`). Don't use `-warp` when you care about individual frames: it renders only
one in 64.

Build with `--asm-define AUTOEXIT=600` and run with `x16emu -echo`. After 600
VSYNCs (10 seconds) it prints

```
FRAMES DRAWN $a IN $b VSYNCS, IDLE $c, LINES $d, MAX $e
```

Frames divided by VSYNCs is your rate. Work per frame, in CPU cycles, can be had two
ways; both include about 3,200 cycles per VSYNC for the KERNAL interrupt, which you
may subtract.

- **Scan lines** (any build with `AUTOEXIT`, `WAI` or not). Each frame, the
  time from the VSYNC to the end of drawing is read from VERA's scan line, in lines of
  256 cycles. `LINES` is the total over all frames, so work per frame is
  `LINES * 256 / frames`, and `MAX` is the longest frame, in lines. This measures the
  program as it ships, with the CPU sleeping in `WAI`. Resolution is one line (256
  cycles) per frame, which averages out over hundreds of frames. VERA's scan line is
  9 bits and reads 511 for lines 511-524, so a frame that ends 31-44 lines after the
  VSYNC (8,000-11,000 cycles of work) is placed in the middle of that range: up to 7
  lines (1,800 cycles) off for that one frame. The emulator reads lines 512-524 as
  0-12 instead, 13 lines too long. VGA timing (525 lines) is assumed.
- **Idle count** (with `--asm-define SPIN_WAIT`). The frame loop then waits for VSYNC
  in a counting loop, and `IDLE` is the number of iterations, 14 cycles each: work per
  frame is `(vsyncs * 134,400 - idle * 14) / frames`. Without `SPIN_WAIT` the loop
  sleeps (`WAI`) and `IDLE` is 0. The two methods agree within 0.5% on all the demos
  (and the `WAI` and spin builds agree with each other within about 1%).

`make bench`, `bench-strips`, `bench-icosa` and `bench-teapot` use `SPIN_WAIT`, so
`IDLE` is comparable with earlier results.

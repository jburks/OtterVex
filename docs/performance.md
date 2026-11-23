# Performance

All numbers are from the emulator, in 65C02 cycles per frame of *work* (the
KERNAL's VSYNC interrupt costs about 3,200 cycles more per VSYNC). A 30 fps frame
has a budget of about 267,000 cycles; a 60 fps frame about 134,000. Real hardware
has not been tested.

## What the demos achieve

| Demo | Content | Work per frame | Rate |
|---|---|---|---|
| `main.s` | 7-ring tunnel, 6 flying shapes, crystals, ship, 4 triangles | ~213,000 | 30 fps |
| `strips.s` | filled twisting ribbon + wireframe ring | ~243,000 | 30 fps |
| `strips.s` (ring only) | wireframe ring | ~106,000 | 60 fps |
| `icosa.s` | perspective icosahedron crossing the near plane | ~66,000 (with `ERASE_AUTO`; ~80,000 with the full clear) | ~60 fps |
| `teapot.s` | 129 vertices, 218 faces, 347 edges | ~260,000 (with `ERASE_RECT`; ~284,000 with the full clear) | ~29.6 fps (299 frames in 601 VSYNCs; 30 fps needs about 260,000 every frame) |
| `cube.s` | filled cube, 6 strips, in a 64x64 sprite | ~42,000 (was ~52,000) | 60 fps |
| `sphere.s` | filled checker sphere, radius 28, 26 vertices, 48 triangles, in a 64x64 sprite | ~113,000 (~108,000 at radius 24; was ~160,000) | 60 fps (was ~30) |

Use these as rough scale for your own scenes. (Before `vex_transform` and the faster
vertex projection the icosahedron took ~94,500 and the teapot ~446,000 cycles, 15 fps:
the teapot's vertex rotation alone was ~145,000 of that.)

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
- **Fill only on-screen triangles.** Filled triangles are not clipped; clip them
  yourself or use wireframe.
- **3D is the expensive part.** Transform whole vertex lists with `vex_transform`
  (about 376 cycles a vertex, against ~1,150 for software rotation), not vertex by
  vertex in your own code. Fewer, larger faces are cheaper, and objects should be
  convex or near-convex because only back-face culling is done.
- **Frame skipping is free to use.** `elapsed` tells `animate` how many VSYNCs a
  frame took, so a slow scene runs at lower rate rather than slow motion.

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

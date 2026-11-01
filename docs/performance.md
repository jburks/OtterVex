# Performance

All numbers are from the emulator, in 65C02 cycles per frame of *work* (the
KERNAL's VSYNC interrupt costs about 3,200 cycles more per VSYNC). A 30 fps frame
has a budget of about 267,000 cycles; a 60 fps frame about 134,000. Real hardware
has not been tested.

## What the demos achieve

| Demo | Content | Work per frame | Rate |
|---|---|---|---|
| `main.s` | 7-ring tunnel, 6 flying shapes, crystals, ship, 4 triangles | ~221,000 | 30 fps |
| `strips.s` | filled twisting ribbon + wireframe ring | ~243,000 | 30 fps |
| `strips.s` (ring only) | wireframe ring | ~106,000 | 60 fps |
| `icosa.s` | perspective icosahedron crossing the near plane | ~91,000 | ~57 fps |
| `teapot.s` | 129 vertices, 218 faces, 347 edges | ~432,000 | 15 fps |

Use these as rough scale for your own scenes. Individual primitives have not been
timed separately.

## Guidelines

- **Batch lines.** A batch costs two FX mode switches however many lines it holds.
  `vex_draw_line` is one batch per line; shapes, strips, meshes and wireframe
  triangles are one batch each. Call `vex_line_core`/`vex_clip_line` yourself for many
  loose lines, then `vex_lines_flush` once.
- **Keep the list within 255 lines and 32 filled triangles per frame.** Past that
  the library still draws, but falls back to a full clear of that buffer.
- **Pick the erase mode for the scene.** `ERASE_FILL` costs about 30,000 cycles
  regardless; `ERASE_REDRAW` costs about what you drew. Sparse scene: redraw.
  Busy scene: fill. You can switch at run time.
- **Make shapes' bounding radius tight.** Shapes entirely off screen cost almost
  nothing; shapes entirely on screen skip per-vertex clipping tests.
- **Fill only on-screen triangles.** Filled triangles are not clipped; clip them
  yourself or use wireframe.
- **3D is the expensive part.** The teapot's cost is dominated by transforming
  vertices in software (six multiplies per vertex in the demo); the library
  projects, culls and clips but does not rotate. Fewer, larger faces are cheaper,
  and objects should be convex or near-convex because only back-face culling is
  done.
- **Frame skipping is free to use.** `elapsed` tells `animate` how many VSYNCs a
  frame took, so a slow scene runs at lower rate rather than slow motion.

## Measuring your own program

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

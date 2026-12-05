# OtterVeX: vector engine for Commander X16 / OtterX — checkpoint

Status as of 2026-12-05. This records what exists, how to build and test it,
how the engine works, what was measured, and what to do next. (Kept up to date by the
session that owns the library; the repo's markdown files are updated with it.)

The project is an **original vector graphics engine** for the X16/OtterX, with
several demos.

### Interactive filled spaceship (2026-12-05)

- Separate `spaceship-interactive.s` entry / `make {build,run}-spaceship-interactive`
  produces `build/indexed/SPACESHIPINTERACTIVE.PRG` with the brighter material
  palette. Existing rotating, wireframe and Sputnik demos remain unchanged.
- Held physical US-layout W/S pitch down/up; A/D roll counter-clockwise/clockwise;
  Q/E yaw left/right. Opposite keys cancel; simultaneous axes are supported.
  Initial pose matches the rotating demo; Escape restores keyboard/IRQ/video state.
  Pitch and yaw directions were inverted after user feedback; roll is unchanged.
- Demo-only normalized Q14 quaternion supplies the existing 8.8 transform.
  Rotations right-multiply about local ship axes; pending pitch/yaw/roll apply
  in that order. IRQ-timed 1/256-turn steps run at about 60 degrees/second
  (60.16 at VGA VSYNC), including short holds between rendered frames.
- `make all` and `make test TESTS=spaceship` passed (157 s), including held/released
  keys, repeat, simultaneous local axes, speed, 5,000-step norm/orthogonality,
  projected geometry, static idle pose, and real PS/2 events through the R49
  KERNAL hook. Escape restores both hooks and the full palette.
  The actual 242-face model also passed the live keyboard/exit checks; a combined
  yaw/pitch pose was visually inspected.
  Python editor checks were unavailable; the test file executed successfully.

### Brighter filled spaceship (2026-12-05)

- The regular 8bpp filled spaceship doubles material RGB channels, saturating
  at 15. Lighting and material assignments are unchanged. The 4bpp gray,
  wireframe and Sputnik demos retain their original palettes.
- `build/spaceship-filled.gif` records the brighter version at normal speed:
  **61 frames / 361 VSYNCs = 10.06 fps**, 5.86 s GIF. Preview inspected and
  normal indexed PRG rebuilt.
- Tests cover muted channels, saturation, exact pixels and full palette
  restoration in the regular filled demo, without requiring the overlay.
  `make all` and `make test TESTS=spaceship` passed (209 s) after separating
  the overlay experiment.

### Face-lit wireframes: phase 2 (2026-12-05)

- Optional `mesh_face_shaded` module / `vex_draw_mesh_wire_face_shaded` consumes
  caller-provided `vex_mesh_face_shade` and `vex_mesh_face_shade_map` pointers.
  Two front faces average intensities; a silhouette uses only its front face;
  a boundary uses its sole front face; two back faces are culled. `$FF` never
  reads a shade. Zero pointer delegates to the original (+13 cycles).
  Original and vertex-depth shading paths remain unchanged.
- Demo-only `wire_lighting.inc` derives a camera headlight in object space once
  per frame (negative rotation row 2), then computes one VERA dot product per
  face with static normals. Ambient-to-diffuse shades 3..15 use the same
  one-time palette/hue ramp. No per-edge or per-face normal rotation.
  Teapot normals are generated behind `WIRE_LIT`; spaceship needs `--normals`.
  All 254 faces are supported; camera vertex arrays are preserved.
- `make {build,run,bench,gif}-teapot-lit` and corresponding spaceship targets;
  `make profile-mesh-lit`. These are lighting-only variants, not depth+light.
  `build/teapot-lit.gif` and `build/spaceship-lit.gif` are retimed normal-speed
  captures, with raw files retained. Four rotation views of each were inspected.
- Five-angle mean: face-shaded mesh 194,595 versus original 188,068 cycles
  (+6,527), plus lighting 31,258 cycles for 218 faces (~143/face). Original
  teapot 239/481 VSYNCs = 29.58 fps; lit teapot and unfiltered lit spaceship
  each 160/480 = 19.84 fps. Teapot rate is 32.9% below original, 10.4% below
  phase 1 depth cue. GIF picture counts are not presentation FPS.
- Focused tests pass: front/front, both silhouettes, both boundary orientations,
  both-back culling, near/screen clipping, REDRAW erase and zero-hook equivalence;
  exact normal geometry, signed dot products, ambient/saturation and face bounds;
  254-face lit models compared pixel-exactly in both 4bpp and 8bpp.
  Final validation: `make all` passed; `make test` passed all 23 suites
  (765 s), including the existing renderer, clipping, palette and C API checks.

### Shaded wireframes (2026-12-05)

- Phase 1 implemented: optional `mesh_shaded` module and
  `vex_draw_mesh_wire_shaded`, per-vertex `0..15` shades and a 16-byte color map.
  Edge shade is the floor of the endpoint average. The original routine is
  unchanged; optional shade pointer zero gives identical output (+13 cycles).
  Both 4bpp duplicated-nibble colors and 8bpp palette indices are tested.
- Shared demo-only depth cue and one-time gray palette in
  `demos/asm/wire_shading.inc`; `WIRE_SHADED` gates teapot/spaceship variants.
  `make {build,run,bench,gif}-teapot-shaded` and corresponding spaceship targets;
  `make profile-mesh-shaded`. Palette 0 stays black; visible shades use 3..15.
  Both video modes restore every changed entry. Optional `WIRE_HUE` R/G/B bits
  choose one hue; gray/white (7) is the default.
- OBJ `--feature-edges DEGREES` removes shared edges within a dihedral tolerance,
  retaining boundary edges and all faces/material assignments. Default remains
  unfiltered; `SPACESHIP_FEATURE_EDGES` opts into Makefile imports. No teapot
  filtering. Ordinary `make all` still needs no external OBJ.
- Exact five-angle mean: mesh 188,068 -> 193,778 cycles (+5,710), plus demo
  depth cue 4,529 cycles for 129 vertices. Normal-speed captures: original
  teapot 239/481 VSYNCs = 29.58 fps, shaded 179/481 = 22.15 fps (-25.1%);
  unfiltered shaded spaceship 160/480 = 19.84 fps. Four rotation views of
  each were visually inspected. GIF picture counts are not presentation FPS.
  `build/teapot-shaded.gif`, `build/spaceship-shaded.gif`; raw captures retained.
- Focused tests cover pixel-exact edge colors on fast/near/screen paths,
  REDRAW erase, zero-hook equivalence, signed/clamped depth for all 248 slots,
  actual teapot shade variation, palette restoration, 8bpp and converter CLI.
  Final validation: `make all` passed; `make test` passed all 23 suites
  (562 s), including the existing filled/clipped spaceship and C API checks.
  Face-intensity shading was subsequently implemented in phase 2 above.

### Previous update (2026-12-04)

- New `demos/asm/sputnik-clip.s` / `make {build,run,bench,gif}-sputnik-clip`
  demonstration uses the existing Sputnik model and filled renderer, not sprites.
  `SPUTNIK_OBJ` import workflow and the separate `build/sputnik` 8bpp library
  are unchanged. A `TARGET_CLIP` demo option translates actual camera-space
  vertices through left/right/top/bottom boundaries of the fixed 180x120 target:
  eight 64-VSYNC legs, center/outside/center for each edge, x ±384 / y ±256,
  partial and complete disappearance followed by reentry. Camera z remains 330
  plus the radius-100 rotated model; near/far projection limits stay safe.
  Existing demos retain their original path, materials, lighting and behavior.
  Normal/GIF builds run 512 VSYNCs; benchmark runs two cycles (1024).
- All three clipping programs built with the supplied external
  `/mnt/c/Users/joe_b/dev/Models/PUSHILIN_satellite.obj` and existing MTL/PNG.
  Hardware program: `build/sputnik/SPUTNIKCLIP.PRG`.
  Normal-speed `../x16-emu-stable` capture: **172 frames / 513 VSYNCs =
  19.96 fps**; `build/sputnik-clip.gif`, 177 pictures / 8.52 s, retimed by the
  standard workflow; raw: `build/sputnik-clip-raw.gif`.
  Visually inspected 16 phases in `build/sputnik-clip-inspection.png`: shaded
  geometry cuts at all four fixed target edges, empty outside intervals,
  clean reentry and no bottom-border spill. Normal-speed benchmark:
  **344 frames / 1024 VSYNCs = 20.00 fps**, idle `$18DCCF`, lines `$06D5B5`,
  maximum `$0775` (`build/sputnik-clip-bench.log`). Picture count is not program FPS.
- Final validation: `SPUTNIK_CLIP_PRG=$PWD/build/sputnik/SPUTNIKCLIP.PRG
  TMPDIR=$PWD/build make test TESTS='indexed spaceship'` passed both suites
  (264 s): existing 4bpp/8bpp renderer frames, indexed bitmap/palette/vertical
  restoration, generated 144-vertex/240-face clipping fixture and actual
  60-vertex/92-face satellite. Each clipping model checks all 512 single-VSYNC
  path steps plus batched elapsed counts across leg/cycle boundaries; 25 frames
  compare projected coordinates, camera depths, painter order, material lighting
  and every byte of both buffers (row margins and trailing guard row included).
  Coverage requires partially/fully outside frames and last-row/column pixels
  on all four edges, with nonempty center/reentries. `make all`, Python syntax
  check and `git diff --check` pass. Full library suite was not rerun (no library
  code changed); no hardware validation yet. Filled near-plane clipping and
  exact hidden-surface ordering remain existing limitations. Unrelated untracked
  emulator documents and `bitmagic/` were left untouched; no commits made.

- Sputnik rebuilt with the supplied `PUSHILIN_satellite.png` using
  `--materials --texture-colors`: UV-centroid samples produce flat per-face
  colors, not full texture mapping. The updated `build/sputnik.gif` lasts
  5.95 s; 120 presented frames / 360 VSYNCs remain **19.84 fps**.
  Four animation phases were visually inspected; the hardware PRG was rebuilt.

- Optional Sputnik demo: `demos/asm/sputnik.s` reuses the filled spaceship
  renderer with `build/sputnik/sputnik.inc` (shared `ship` labels).
  `make build-sputnik`, `run-sputnik`, `bench-sputnik`, `gif-sputnik` accept
  `SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj`; the external OBJ/MTL remain
  outside the repository. Default radius 100: 60 vertices, 92 triangles,
  138 edges, one MTL material. Independent `build/sputnik` 8bpp library:
  180x120 centered, double-buffered bitmap, no sprites.
  Stable-emulator GIF verified visually at four rotation phases:
  `build/sputnik.gif`, 5.95 s; 120 presented frames / 360 VSYNCs = **19.84 fps**.
  All three Sputnik programs build; `TMPDIR=$PWD/build make test
  TESTS='obj indexed spaceship'` passes three suites (37 s), including both
  shared-renderer variants pixel-exactly. `git diff --check` passes.
  No hardware validation of Sputnik yet.
- All demos have been run on real hardware and closely match the emulator by
  subjective visual inspection (user report). Pixel-exact agreement and hardware
  cycle timings have not been measured. The new clipping implementation below
  and the new spaceship demos have not yet been tested on hardware.
- Automatic filled-triangle clipping is implemented in `vex_draw_triangle`,
  `vex_draw_strip` and `vex_draw_strips_indexed`. Signed coordinates within
  +/-16,383 are clipped against the target's `[0,width] x [0,height]` rectangle,
  including sprites. CPU Sutherland-Hodgman clipping produces at most seven
  vertices, filled as at most five triangles with the existing VERA filler.
  On-target triangles retain the direct path. Integer-rounded intersections can
  slightly alter edge pixels. Input triangle arrays and vertex slots are preserved.
- New modules: `tri_clip` (polygon clipping/fans), `clip_edge` (the rounded
  intersection helper shared with line clipping, without linking line records).
  The filler supports boundary x=256, 256-pixel spans and dy=240. Fan pieces use
  ordinary erase records; overflow still triggers a full clear. Automatic erase
  bounds are clamped to actual target pixels; sprites keep no records.
- C `vex_triangle` coordinates are now signed `int`, not unsigned bytes.
  Existing source calls work, but callers must rebuild against the new header
  and library because argument passing changed.
- New regression cases cover clipping at all edges, a seven-vertex result,
  whole-window coverage, the last row/column, +/-16,383, reversed/degenerate
  inputs, both buffers, fill/replay/automatic erasing, record overflow, sprite
  boundaries, 256-wide targets, strip parity and C argument/stack equivalence.
  Targeted validation and timing results are recorded below.
- Final validation: `make test` passed all 20 suites in 484 s (25 engine modules),
  including the relocated helpers and C stack checks. `make all` builds every
  demo; Python syntax checks and `git diff --check` pass.
- Cycle-exact clipping samples (180x240, interrupts disabled): one-edge triangle
  81,641 cycles total, 7,933 above directly filling its rounded fan; seven-vertex
  result 227,951 total, 18,134 overhead; whole-window coverage 234,054 total,
  16,517 overhead; wholly outside 1,026. These are samples, not worst-case bounds;
  see `docs/performance.md`. All engine objects total 28.5 KiB before linker padding.
- The all-API C test now ends at `$9076`, beyond the old helper variables at
  `$8F00`. Test helpers moved to `$9400` (variables `$9300`), below the C software
  stack's reserved `$9700-$9EFF` area; `Machine` refuses any image reaching `$9300`.
  Test tables and VRAM readback remain in banked RAM, bank 1.
- The previous checkpoint's "uncommitted" VRAM-layout work was subsequently
  committed as `0690728`, followed by the sphere shadow/grid in `ba69b99`.

### OBJ import (2026-12-04)

- `tools/obj_to_asm.py` converts polygon OBJ geometry into ca65 data for
  `vex_transform` / `vex_draw_mesh_wire`. It supports triangles, quads and simple
  concave polygons (dominant-axis ear clipping), signed OBJ indices and the
  usual position/UV/normal reference forms. Default centering and radius 100
  match the teapot workflow; default axes are x,-y,z, with winding corrected
  for reflections. No geometry simplification or partitioning.
- Limits are enforced after triangulation: 248 referenced vertices, 254
  triangles. Invalid polygons, non-manifold edges, inconsistent winding and
  triangles collapsed by integer rounding produce explicit errors.
- The supplied `Lo_poly_Spaceship.obj` fits: 162 vertices, 125 source faces
  (117 quads, 8 triangles), 242 output triangles, 389 edges (52 boundary edges),
  three materials. Converted as `build/spaceship.inc` with `--prefix ship`.
  Diffuse colors and per-face assignments are now available with `--materials`
  for the indexed filled demo; textures remain unsupported. Geometry-only
  output is still usable with the wireframe and neutral 4bpp mesh demos.
- Validated the actual generated include by assembling it and rendering through
  the library: all 162 vertices / 242 faces passed to the renderer, 1,047 nonzero
  bitmap bytes at yaw 37 / pitch 14 / depth 330. A new host-side `test_obj`
  suite has eight passing tests, including the assembled binary data layout.
  `make test TESTS=obj`, Python diagnostics/syntax checks and whitespace checks
  pass. This brings the suite count to 21; the last full rendering-suite run
  remains the 20-suite pass recorded above.
- Usage and output fields are in `docs/obj-converter.md`. The original OBJ/MTL
  are not copied into the repository.

### Spaceship demos

#### Indexed material extension (2026-12-04)

- `BPP=8` is an opt-in library configuration; ordinary builds remain 4bpp.
  `VEX_BPP` is link-checked, and the generated C configuration matches it.
  The indexed window defaults to 180x120, with 320-byte bitmap rows and
  two 38,720-byte buffers at the existing VRAM addresses. Each buffer includes
  one blank trailing guard row for the composer's phase at nonzero `VSTART`.
  The default multiplier scratch moves to `$13800` in 8bpp to avoid this row.
  `VSTART`/`VSTOP` center the window; shutdown restores them and all 256 colors.
  4bpp sprite targets remain available in 4bpp; 8bpp rejects them with `VEX_ERR_SIZE`.
- `obj_to_asm.py --materials` loads OBJ-relative MTL `newmtl`/`Kd` values,
  preserves per-face assignments through triangulation, and emits eight
  RGB444 light levels per used material (31 materials maximum). Textures,
  transparency and specular lighting remain unsupported.
- Filled run/bench/GIF targets build under `build/indexed`, using material
  ramps instead of neutral gray. Pass `SPACESHIP_OBJ=path/to/model.obj` for
  automatic `--normals --materials` import. Default wireframe/4bpp builds
  and the original geometry-only converter output remain supported.
- The matching 162-vertex/242-triangle model was recovered from the supplied
  Windows Downloads archive (`Spaceship by Liz Reddington - 6eRDOiTxvOo.zip`),
  with OBJ/MTL copied only into ignored `build/assets` for this verification.
  No emulator source was changed; all emulator runs use `../x16-emu-stable`.
- Final validation: `TMPDIR=$PWD/build make test TESTS='obj indexed spaceship
  init line_records triangles rect_erase sprites vram'` passed all 10 selected
  suites in 310 s (including 11 importer tests, 8bpp span/line/rectangle pixels,
  full palette/vertical-limit restoration, and two material-colored frames
  pixel-exactly). `make all`, default wireframe/filled spaceship builds, all
  three indexed filled builds, indexed C minimal and an explicit 100-row
  indexed library build passed. Invalid BPP/oversized heights and mismatched
  BPP links were rejected; Python syntax/signature and whitespace checks passed.
- `build/spaceship-filled.gif` was recorded without warp and retimed by the
  existing workflow: **640x480, 107 pictures, 5.93 s**, from **62 presented
  frames / 365 VSYNCs (10.11 fps)**. Six inspected orientations show filled
  gray/red/dark material colors and a clean black bottom boundary.
  `build/indexed/SPACESHIPFILLED.PRG` is the new hardware program. Hardware
  validation remains outstanding; there are no implementation blockers.

The older measurements below describe the previous neutral-gray 4bpp filled
build, not the new default filled-demo targets.

- `demos/asm/spaceship.s` has wireframe and `FILLED` builds for the imported
  162-vertex, 242-triangle spaceship. Both rotate once in approximately six
  seconds and return to BASIC with presented-frame/VSYNC counters; benchmark
  builds run for ten seconds. The external OBJ is optional, not part of `make all`.
- `make run-spaceship` / `gif-spaceship`: monochrome wireframe using the existing
  mesh API and automatic erase bounds. Measured **120 frames / 360 VSYNCs =
  19.84 fps**. `build/SPACESHIP.PRG` is the hardware demo; the retimed
  `build/spaceship.gif` lasts **5.95 s**.
- `make run-spaceship-filled` / `gif-spaceship-filled`: projected triangles,
  stable two-pass radix sorting of summed camera depths, back-face culling,
  neutral gray lighting from rotated face normals, and full-buffer clearing.
  Measured **61 frames / 364 VSYNCs = 9.98 fps**. Hardware program
  `build/SPACESHIPFILLED.PRG`; retimed `build/spaceship-filled.gif` lasts **5.91 s**.
- Reimport with `--prefix ship --normals` for the filled variant. The converter's
  optional normals are generated from final quantized geometry, scaled to 127,
  in the same six-array transform layout; default geometry output is unchanged.
  The legacy 4bpp filled build ignores material colors; the indexed extension
  above uses diffuse colors. Textures remain unsupported.
- Depth sorting and lighting belong to the demo, not a new library mesh API.
  Radius 100 / camera depth 330 keep the mesh ahead of the near plane. There
  is no filled near-plane clipping or Z-buffer; centroid painter ordering is
  approximate for intersecting or depth-overlapping triangles. The normal
  transform batch supports at most 248 faces, enough for this model.
- Both GIFs were recorded without `-warp` in the stable emulator and retimed
  with `tools/retime_gif.py`; inspected frames show the rotating ship. GIF
  picture count is not program FPS (small gray quantization differences add
  pictures to the filled recording). Neither new demo is hardware-validated.
- Validation: nine converter tests pass, including generated normals and both
  binary layouts. `make test TESTS='obj spaceship'` passes both suites in 12 s;
  the filled-demo suite uses a generated 240-face model, tests stable 16-bit
  ordering and lighting, and compares two shaded frames pixel-exactly while
  checking that normal transforms preserve projected slots and camera depths.
  The suite count is now 22; the last full library regression remains the
  earlier 20-suite pass. All six spaceship program variants build.

---

## 1. Environment

| Item | Where / how |
|---|---|
| Emulator | **`~/dev/x16-emu-stable`** (since 2026-11-21; `~/dev/x16-emulator` belongs to other work: don't use it). One setting, `X16EMU_DIR` (the repo folder; default `../x16-emu-stable`; the Makefile exports it as an absolute path, `tests/emulator.py` reads it). Build: `PATH=~/.local/bin:$PATH cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PROJECT_INCLUDE=$PWD/build/sdl2-shim.cmake && cmake --build build -j8` (cmake is a per-user pip install in `~/.local/bin`; the shim in the clone's untracked `build/` defines the `SDL2::SDL2` target that Ubuntu 20.04's SDL 2.0.10 lacks). |
| ROM | `x16-emu-stable/build/rom.bin`: the official **R49** release ROM. The ROM source is in `~/x16-rom` (r49) for reference only. |
| Assembler | cc65 in `~/cc65/bin` (not on PATH: use `PATH=~/cc65/bin:$PATH make`) |
| Docs | `~/dev/x16-docs` (VERA and VERA FX references used heavily). Don't read the ROM source unless the docs are unclear or the observed behaviour differs from them. |
| Bank registers | (From the user, 2026-11-21.) Reading `$00` (RAM bank) or `$01` (ROM bank) returns the current bank, *except* that after a reset or an IRQ the ROM bank latch is reset to 0 without updating the shadow RAM, and after a system reset the RAM bank latch is reset without updating it either. The KERNAL ISR relies on this: on entry it reads `$01` to get the interrupted ROM bank, and restores it on exit. So `$01` read inside an ISR is the *interrupted* bank, not the latch (which is 0). The library doesn't switch banks; any future code that does must save and restore `$00` (and mind this quirk for `$01`). Data the library reads through pointers may be in banked RAM (reference: Memory). |
| Emulator MCP server | `x16emu -mcp` (see `~/dev/x16-emu-stable/MCP.md`): memory/VRAM reads, registers with an **exact CPU cycle count**, breakpoints, `run_frames`, `load_prg`, `load_symbols`. `tests/x16mcp.py` is a small Python client; the `tests/profile_*.py` profilers use it. Run `-nowindow -zeroram`; host paths are limited to `X16EMU_MCP_ROOT` (the client sets it to the project). **`-warp` renders only 1 frame in 64**: never use it when individual frames matter (GIFs, screenshots, pixel checks). `-mcp` can't be combined with `-testbench` (the test suites use the testbench; profiling uses MCP). |
| VERA RTL docs | `~/dev/agent-docs/` (from the RTL maintainer's agent): `VERA_{OVERVIEW,DESIGN_GUIDE,LINE_DRAW_HELPER,POLYGON_FILL_HELPER,AFFINE_TRANSFORM_HELPER,MULTIPLY_ACCUMULATE,TIMING_AND_ASYNC_BUS}.md`. The local RTL, not upstream chapter 10, is authoritative. Only known emulator/RTL disagreement (per the maintainer): the emulator doesn't limit sprite rendering per scanline under heavy VRAM load. Points that matter here: reading the accumulate command commits a product, and the output `R` includes the last product again (what `transform` relies on); CPU bus events reach VERA through a CDC mailbox with variable latency, so dependent back-to-back accesses (a read of a multi-cycle result right after the DATA read that launched it: the affine helper is the documented case) are only validated functionally; **none of our timing is confirmed on hardware**. Open question for the RTL side: does writing X-increment-high in line mode clear position bits above the overflow bit (our bit-16 workaround in `plot_list` stays until answered). |
| VERA RTL | The user maintains the VERA RTL; the docs above come from it. The Verilog repo is available locally on request but is large: avoid unless necessary. |

**WSLg note (seen again 2026-11-21: a *windowed* x16emu started but printed nothing and ignored SIGTERM):** if the emulator window is invisible, WSLg's shared memory has
broken (`/mnt/wslg/weston.log` fills with `rdp_allocate_shared_memory ...
Input/output error`). Fix: `wsl --shutdown` from Windows, then reopen. Updating
WSL (`wsl --update`) may help; it was WSL 2.5.7 / WSLg 1.0.66.

---

## 2. Project layout (`OtterVeX/`; the library was split out of `vector.s` on 2026-10-31)

| File | Purpose |
|---|---|
| `lib/src/` | **The library source**, assembled as one object, `build/ottervex.o` (`ottervex.s` includes `vex.inc`, which includes `vex_config`, `vex_zp`, `vertex`, `math`, `target`, `buffer`, `line`, `clip`, `triangle`, `triangle_wire`, `strip`, `strip3d`, `project`, `mesh`, `transform`, `shape`, in that order, then `video.inc` and `exports.inc`). Only the `vex_`-prefixed names in `exports.inc` leave the object. |
| `lib/inc/` | **What a program needs**: `ottervex.inc` (imports of every public name, `VEX_*` constants, link-time check of the screen size) and `vera.inc` (VERA register equates, plain constants; see the macro pitfall in §7) |
| `lib/src/video.inc` | Video setup and restore, VSYNC interrupt, `vex_wait_vsync` (WAI), `flip`: public as `vex_save_state` ... `vex_restore_state` |
| `lib/src/gen_tables.py` | Generates `build/tables.inc`: multiply, sine, row, slope, reciprocal and projection tables, plus `FOCAL`, `Z_NEAR`, `PROJ_SIZE` |
| `lib/cx16-ottervex-asm.cfg` | Linker config for asm programs: `cx16-asm.cfg` + `align = $100` on RODATA/DATA/BSS (page alignment of the library's arrays and tables; 2026-11-22). Demos use it; `sprite-demo.cfg` and the C config align too. |
| `lib/c/` | C interface (cc65): `ottervex_c.s` (wrappers, assembled as its own object `build/ottervex_c.o`; a client of `ottervex.inc`), `cx16-ottervex.cfg` (library zero page in EXTZP = `$A9-$EE`; page-aligned RODATA/DATA/BSS, BSS area start rounded up to a page), `gen_config_h.py` (→ `build/ottervex_config.h`). Both objects are archived in `build/ottervex.lib`. |
| `include/ottervex.h` | The C API; `docs/c-guide.md` documents it |
| `demos/asm/system.inc` | The demos' frame loop and frame report (built on the public video routines; not part of the library) |
| `docs/` | User documentation: getting started, concepts, reference, performance |
| `demos/asm/minimal.s` | Smallest complete program (line, filled and wire triangle, shape); basis of `docs/getting-started.md` |
| `demos/asm/sprites.s` | Sprite demo: 64x64 and 32x32 sprite targets, two images each (no tearing), attributes written by the demo |
| `demos/c/` | C ports of minimal, sprites and icosa (`demo.h` has the test and benchmark hooks), and `lines.c`, the first spike |
| `demos/asm/main.s` | Main demo: tunnel, flying shapes, ship, filled and wireframe triangles |
| `demos/asm/strips.s` | Triangle strip demo: twisting two-sided ribbon (filled) and tumbling ring (wireframe) |
| `demos/asm/icosa.s` | 3D icosahedron: perspective, near-plane clipping, swooping path |
| `demos/asm/teapot.s` | Utah teapot wireframe mesh |
| `demos/asm/shapes.inc` | 2D shapes for the main demo (original geometric shapes) |
| `demos/asm/gen_demo_tables.py` | The main demo's depth tables → `build/demo_tables.inc` |
| `demos/asm/gen_teapot.py` | Tessellates the teapot patches into a mesh → `build/teapot.inc` |
| `demos/asm/assets/teapot_bezier` | Original Utah teapot Bézier data (28 patches), unchanged, from the University of Utah model repository (users.cs.utah.edu/~dejohnso/models/teapot.html); header credits Martin Newell and Jim Blinn, file by Thomas V Thompson II (2000). No licence is stated. |
| `tests/` | Test suite (§6); `tests/profile_transform.py` + `tests/profile/xform.s` + `tests/x16mcp.py`: cycle-exact transform profiling over MCP (`make profile-xform`) |
| `build/` | **Everything generated** (programs, `.lst`, `.sym`, `.map`, `.dbg`, tables, GIFs, test helpers). `make clean` removes it. |

---

## 3. Build and run

```
cd ~/dev/OtterVeX
export PATH=~/cc65/bin:$PATH
make                    # all four demos
make run | run-strips | run-icosa | run-teapot
make bench | bench-redraw | bench-strips | bench-ring | bench-icosa | bench-teapot
make gif | gif-strips | gif-icosa | gif-teapot     # 8 s recordings in build/
make test               # all suites;  make test TESTS=clip  (name filter)
make clean
```

- **Every program** also gets a listing, VICE labels (`.sym`, with locals),
  a linker map and cc65 debug info (`.dbg`). The bundled x16emu debugger
  doesn't load `.sym` or `.dbg`; other tools can.
- **VSYNC wait** sleeps the CPU with `WAI` (`vex_wait_vsync` in `lib/src/video.inc`: SEI, check, WAI, CLI, so a
  VSYNC cannot be missed). Benchmark builds use `--asm-define SPIN_WAIT` (a counting loop) so IDLE means something.
- **Benchmarks** run 600 VSYNCs and print `FRAMES DRAWN $x IN $y VSYNCS,
  IDLE $z, LINES $l, MAX $m`. Work per frame ≈ `(vsyncs × 134,400 − idle × 14) / frames`
  (spin builds) or `LINES × 256 / frames` (any build, from VERA's scan line; IEN bit 6 is its bit 8), minus
  about 3,200 cycles per VSYNC for the KERNAL interrupt. The two agree within 0.5%.
- **GIFs** record at normal speed: in `-warp` the emulator renders only 1
  frame in 64. The program starts and stops the recorder itself (`$9FB5`), and
  the Makefile closes the emulator with SIGTERM once the report appears.
- **Build options** (`--asm-define`):
  - `AUTOEXIT=n` quits after n VSYNCs and prints the report;
  - `GIFREC` controls the GIF recorder;
  - `ERASE_MODE=0` makes erase-by-redraw the default (`demos/asm/main.s`);
  - `NO_RIBBON` draws the ring only (`demos/asm/strips.s`).

---

## 4. The engine (`lib/src/`)

Names in this section are the library's **internal** names (`vex_draw_line`, `lx0`, ...);
the public ones are the same with a `vex_` prefix (`vex_draw_line`, `vex_lx0`).

### Packaging (since 2026-11-01)
- **Linked, not included.** `build/ottervex.lib` holds `ottervex.o` (the engine) and
  `ottervex_c.o` (the C wrappers). Programs `.include "ottervex.inc"` and link the lib, so
  the library's names can no longer clash with a program's. The engine is still one
  assembly unit inside (shared zero page and macros are where the speed comes from).
- **Public names** are listed once in `lib/src/exports.inc` (`.export vex_x = x`) and
  declared by `lib/inc/ottervex.inc`; `test_interface` checks that the two agree, that
  every export is `vex_`-prefixed, and that a program defining all the old generic names
  links.
- **Zero page** is the `EXTZP` segment for both asm and C (70 bytes at `$A9-$EE`;
  `cx16-asm.cfg`, `lib/cx16-ottervex-asm.cfg` and `cx16-ottervex.cfg` all map it).
- **Page alignment** (2026-11-22): vertex arrays (`vsxl`..`vfront`, a page each), strip arrays (`vex_strip_x`..`vex_strip_zh`, a
  page each, DATA), `mface`, line records (now per buffer: `lr0_*`/`lr1_*` a page each, `lr2_*` 64 bytes each after them;
  the `LINE_CORE`/`PLOT_LIST` macro parameter `o` is the buffer number), `plot_entry` and every generated table are
  `.align 256`. Effective only with a cfg that aligns the segments; with plain `cx16-asm.cfg` ld65 warns "isn't aligned
  properly ... might not be functional", which is harmless here (speed only). `plot_entry` and `recip` shrunk to 256
  entries (read with X; entries above 255 were unreachable).
- **Configuration** (`SCREEN_W`, `SCREEN_H`) is fixed when the library is built
  (`make VEX_DEFINES=...`); the library exports its values and `ottervex.inc` asserts at
  link time that the program's `VEX_SCREEN_W/H` match.
- **Symbols in tests:** the library is assembled with `-g`, so `.sym` files still contain
  its internal names, which the tests look up (`vex_curbuf`, `vex_ln`, `vex_line_lr0_inc0`, ...).
- **Naming (2026-11-22, user decision: keep `vex_`, prefix internals; 2026-11-23: internals were first given a
  separate `ovx_` prefix, which the user rejected — one prefix, `vex_`, for everything; `ovx*.inc` -> `vex*.inc`):**
  every file-scope label in the library is either public, defined directly under its `vex_` name (`exports.inc` is
  plain `.export vex_x` lines, no aliases), or internal `vex_<area>_<name>`: areas `buf`, `clip`, `line`, `math`, `mesh`, `proj`, `shape`, `strip`, `s3d`, `tgt`,
  `tri`, `vtx`, `video`, `xf`, `tab` (generated tables); the shared zero page is `vex_<name>` (`vex_t`, `vex_ln`,
  `vex_cur`). Constants (`VSLOTS`, `MAXREC`...) and `.proc`-local labels are not prefixed (they never reach the linker).
  `test_interface` checks the rule with `od65 --dump-dbgsyms` (338 labels; with one prefix it can no longer catch a public name missing from `ottervex.inc`). Renamed: `tslope` -> `vex_tri_slope`,
  `set_line_core` -> `vex_line_set_core`, `track_tri` -> `vex_tri_track`, `erase_triangles` -> `vex_tri_erase`,
  `edge_clip` -> `vex_clip_edge`. Every program built byte-identical before/after. Purpose: lets the library be
  split into several objects (memory, see the §9 backlog) without names reaching programs. Older notes below were converted
  where a name was distinctive; short ones (`t`, `ln`, `cur`, `face`, `next`) are as they were.

### Display
- **Bitmap:** 4bpp, 2× scaled; rows stay 320 pixels wide (160 bytes), but
  VERA's HSTART/HSTOP show a **centred 180×240 window**
  (`SCREEN_W`/`SCREEN_H`).
- **Double buffering:** buffers at VRAM `$00000` and `$0A000`, swapped on VSYNC.
  Scratch for multiplier results is at `$13600`.
- **Frame loop** (`demos/asm/system.inc`): `vex_begin_frame` → `draw_scene` → `vex_end_frame` →
  wait for VSYNC → flip → `animate` (which advances by the number of VSYNCs
  elapsed).

### C interface (`lib/c/`, `include/ottervex.h`, `docs/c-guide.md`)
- **One object:** `ottervex.s` includes `vex.inc` and `video.inc` and exports `vex_*`
  wrappers (cc65 `__fastcall__`: last argument in A/X, the others on the C stack,
  popped by the callee). Drawing routines are reached by a jump; only the argument
  copying is extra. Library zero page goes in `EXTZP` (`$A9-$EC`) via `VEX_EXTZP`.
- **Vertex arrays** (`vex_strip_x` ...) are the library's own arrays, exported.
- **Settings** are fixed when the object is built (`make VEX_DEFINES='SCREEN_W=160'`);
  `build/ottervex_config.h` is generated from the same files.

### Lines
- **Plotting:** the VERA FX line helper in 4-bit mode.
- **Setup (`vex_line_core`):**
  - order the ends left to right;
  - work out the octant;
  - find the slope: a 256-entry table for short lines (major axis ≤ 16), and a
    reciprocal multiply on VERA for longer ones, rounded so lines end on the
    right pixel.
- **Line records:** each line becomes a record (address, increments, slope,
  plot-run entry, colour) in a **per-buffer line list**, stored as separate
  arrays per field with code generated per buffer.
- **Plotting a batch:** a list is plotted in one batch by `plot_list`. Each
  line jumps into a 320× unrolled `sta VERA_DATA1` run, 4 cycles per pixel.
- **`vex_draw_line`:** a single on-screen line.

### Erasing (`vex_erase_mode`, changeable at run time)
- **`ERASE_RECT` (2026-11-21, caller-supplied rectangle):** `vex_begin_frame` clears only the rectangle the buffer's last
  frame declared (`dirty_x0/y0/x1/y1`, public `vex_dirty_*`, inclusive window pixels; `vex_begin_frame` resets them to the
  whole window, `vex_end_frame` clamps and saves them per buffer in `rc_*`, initialised to the whole window so any mode
  switch is safe; empty rectangle clears nothing). `vex_buf_clear_rect`: per row, ADDR0 = row start + 4 * (x0 >> 3), then jump
  into an unrolled run of `sta DATA0` (entry from `rect_entry_lo/hi`, indexed by group count - 1; the run is
  `VIS_WRITES` long). Measured `vex_begin_frame` (`make profile-erase`): FILL 32,591; RECT whole window 35,807 (+3.2k:
  per-row overhead); 113 x 68 8,183; 64 x 64 5,903; 32 x 32 2,583; one pixel 370. C: `vex_set_dirty_rect`,
  `VEX_ERASE_RECT`. `vex_clear_visible` now shares `vex_buf_clear_setup`/`vex_buf_clear_finish` with it.
- **`ERASE_AUTO` (2026-11-21, automatic tracking):** `vex_begin_frame` sets `vex_buf_trk_on` ($80) when the mode is `ERASE_AUTO`, empties
  `trk_x0..y1` (zero page; empty = x0 > x1) and the `dirty_*` rectangle; `vex_line_set_core` (called by `vex_target_screen`) then picks
  tracking copies of `vex_line_core` (`vex_line_core0t`/`1t`: the `LINE_CORE` macro's `trk` parameter, which widens `trk_*` with
  both ends; the x and y compares reuse loads the routine makes anyway), and `vex_draw_triangle` calls `vex_tri_track` for
  screen triangles. `vex_end_frame` stores union(tracked, `dirty_*`) for the buffer; `vex_buf_clear_rect` clears it as for
  `ERASE_RECT`. Other modes run the untracked copies, so they pay nothing. Cost: **~36 cycles a line** (measured: teapot mesh
  draw +7.8k..+8.3k for ~223 lines). Sprite drawing is not tracked. The mode takes effect at `vex_begin_frame`.
  Code: +~450 bytes (two more `vex_line_core` copies). Icosa demo (asm and C) uses it: 80.4k -> 65.6k (-18%), C 114k -> 98.7k.
  The teapot keeps `ERASE_RECT` with its own bounds loop (~5k, cheaper than tracking 223 lines).
- The teapot demo declares the bounds of its projected vertices (a 129-iteration loop, ~5k cycles) and uses
  `ERASE_RECT`: frame 305k -> 281k (-8%), 22 fps (218 frames in 601 VSYNCs; 30 fps needs ~260k).
- **`ERASE_FILL` (default):** clears the visible window with 32-bit cache
  writes, about 30,000 cycles per frame.
- **`ERASE_REDRAW`:** replays the previous frame's line and triangle lists
  in colour 0. Its cost scales with what was drawn.
- **Overflow:** if a list overflows (255 lines or 32 triangles per buffer),
  that buffer gets a full clear next time.

### Clipping
- **2D (`vex_clip_line`):** Cohen–Sutherland, with exact crossing points
  `v + round(dv·n/du)` via `vex_muldiv` (a 32-bit VERA product, then a 32/16
  division). Coordinates up to ±16,383.
- **Near plane (z = `Z_NEAR` = 32):** edges are cut in 3D before projection
  (`vex_proj_near_point`). Triangles crossing the plane are cut, and the part in front
  decides their facing.

### 2D shapes (`vex_draw_shape`)
- **Shape format:** `.byte n, radius`; then `.word x, y` vertex pairs (masked
  with `& $FFFF`); then path ops (`$80|i` = move, `i` = draw, `$FF` = end).
- **Transform:** rotation and scale on the VERA multiplier.
- **Bounding-circle cull:** shapes entirely off-screen are skipped; shapes
  entirely on-screen skip the per-vertex checks.

### Triangles (counter-clockwise *on screen* = front-facing, as OpenGL/Vulkan)
- **`vex_draw_triangle`:** filled, using the FX polygon filler with the OpenGL fill
  rule. Vertices must be on screen.
- **`vex_draw_triangle_wire`:** three edges, clipped. Back-facing triangles are
  culled.
- **Inputs:** `tx`/`txh`, `ty`/`tyh` (16-bit) and `tcolor`. The high bytes
  start at 0.

### Strips (OpenGL rule: odd triangles swap their first two vertices)
- **`vex_draw_strip`:** filled, per triangle.
- **`vex_draw_strip_wire`:** 2D wireframe; each edge once, drawn if any triangle
  that has it faces front; one flush.
- **`vex_draw_strip3d_wire`:** camera-space vertices (`vex_strip_z` added), with
  perspective and near-plane clipping.
- **Inputs:** `strip_x/xh`, `strip_y/yh`, `strip_z/zh`, `vex_strip_n`,
  `vex_strip_color`. At most 48 vertices per strip.

### Vertex transform (`transform.inc`, since 2026-11-21)
- **`transform`:** `out = floor((M v) / 256) + t` for n vertices (n <= 248), `M` 3x3 in 8.8 fixed point
  (`vex_xf_m`, row-major), `t` 16-bit (`vex_xf_t`), source = six byte arrays one after the other (x lo/hi, y lo/hi,
  z lo/hi) at `vex_xf_src`, output = six arrays whose addresses are in `vex_xf_dst` (`vex_xf_dst_strip` points them at
  the strip arrays). Public: `vex_transform`, `vex_xf_rotate`, `vex_xf_dst_strip`, `vex_xf_m/t/n/src/dst/yaw/pitch`.
- **How it works:** nine multiply-accumulates per vertex on the VERA multiplier. Per output coordinate:
  reset the accumulator (read `FX_ACCUM_RESET`), load the cache (vertex coordinate into L/M, matrix element
  into H/U), `lda FX_ACCUM` twice, and the third product is the cache write (`stz DATA0`) that stores
  accumulator + product at `SCRATCH`; bytes 1 and 2 of that 32-bit result are the 16-bit answer (no shift or
  rounding in software), and the translation is added on the way into the output array. The row order (x,y,z;
  z,y,x; x,y,z) leaves each row's last coordinate in the cache for the next row to start with, so only seven
  of nine vertex loads happen.
- **Self-modifying:** matrix, translation, source and destination addresses and the count are patched as
  immediates / absolute operands into the loop each call (~600 cycles), so the loop has no indexing arithmetic.
  The code is in RAM; not usable from ROM or an interrupt. ca65 macro arguments are textual: parenthesise
  `arr` in `2 * (arr)` (a bug found this way: `2 * 2 * c + 1` addressed the wrong array).
- **Cost:** ~376 cycles per vertex (the old demos' software yaw+pitch: ~1,130). Rounds down (a constant
  half-pixel bias); adding rounding would cost ~18 cycles a vertex (read byte 0 for the carry).
- **`vex_xf_rotate`:** yaw then pitch matrix from a 16-bit sine table (`sin16lo/hi`, 256 = 1.0), four rounded products;
  ~800 cycles.

### 3D
- **`project`:** `screen = centre + coord × FOCAL / z`, with FOCAL = 200, using
  a 1,024-entry reciprocal table and one rounded VERA multiply. Depth must be
  between 32 and 1,023; coordinates within ±2,047.
- **`vex_draw_mesh_wire`:** a whole mesh in one pass.
  - **Inputs:**
    - vertices (≤ 248) in the strip arrays;
    - faces, 3 indices each, counter-clockwise from outside, at most 254;
    - edges, each a, b, face0, face1 (`$FF` = no face).
  - **One pass:** each vertex is projected once, each face's facing decided
    once, and each edge drawn once if either of its faces is front-facing.
    Then one flush.
- **Vertex slots:** 0–247 are for shapes, strips and meshes. The special slots
  sit above them: `LV0/1` (248–249, `vex_draw_line`), `TV0–2` (250–252, wireframe
  triangle), `NV0/1` (253–254, near-plane crossing points).

### Zero page
Nearly full. Prefer RAM for new engine variables.

---

## 5. Demos and performance (work cycles per frame, KERNAL interrupt excluded)

| Demo | Content | Result |
|---|---|---|
| `main.s` | 7-ring tunnel, 6 flying shapes, crystals, ship, 2 filled and 2 wireframe triangles (one clipped), 180-pixel window | ~213k (fill; was ~221k) / ~222k (redraw, not re-measured); 30 fps |
| `strips.s` | Two-sided twisting ribbon + tumbling wireframe ring | ~243k, 30 fps; ring only: ~106k, 60 fps |
| `icosa.s` | Perspective icosahedron, swoops to ~94 units deep and 60 to the side, crossing the near plane | ~66k with `ERASE_AUTO`, ~60 fps (was ~94.5k before the 2026-11-21 work) |
| `teapot.s` | Utah teapot mesh: 129 vertices, 218 faces, 347 edges | ~260k with `ERASE_RECT` (~284k with the full clear), **~29.6 fps** (299 frames in 601 VSYNCs, page-aligned, 2026-11-22; was ~446k, 15 fps; 30 fps needs ~260k *every* frame) |

**Targets:** 30 fps for 2D (with frame skipping if needed); 15–20 fps
acceptable for 3D. At 30 fps the frame budget is about 267k cycles.

**History of the main 2D line engine** (164 lines, simpler scene), in work
cycles per frame:

| Change | Result |
|---|---|
| Software multiply, division slope | ~253k |
| FX multiplier | ~215k |
| Reciprocal slope | ~181k |
| Unrolled pixel run | ~174k |
| Erase by replay | ~172k |
| Separate record arrays | ~157k |
| 16-bit vertices | ~151k |
| Streamlined `vex_line_core` | ~141k |
| Alternating transform + bounding cull | ~133k |
| Dedicated erase plotter | ~128.5k |

**Vertex transform (2026-11-21), cycle-exact via MCP** (`make profile-xform`, teapot vertices): software yaw+pitch
~1,130 cycles/vertex (129 vertices: ~145k, about a third of the teapot frame) -> `vex_transform` ~376/vertex
(129: ~48.8k) + `vex_xf_rotate` ~800: **2.9x** at 129 vertices, 2.2x at 12 (setup ~600 per call). Whole demos:
teapot 446k -> 345k (-23%, 15 -> 20 fps), icosa 94.5k -> 88k (-7%; it is mostly line drawing); C icosa 136.5k -> 122k
(46 -> 56 fps). Accuracy vs exact rotation: old up to 2.9 px (mean 0.65), new up to 1.3 px (mean 0.5).
Ideas not taken (each ~10% of the transform or less): VRAM-resident vertices read with cache fill (ports conflict with
result readback); biasing vertices/matrix to make M or U constant (the correction costs as much as it saves).

**Where a teapot frame goes (2026-11-21, `make profile-mesh`, cycle-exact; mean of 5 angles):**
`vex_draw_mesh_wire` 253k of the ~345k frame: projecting the 129 vertices (`vex_mult_begin` + `vex_project_verts`) 64.9k
(~503 cycles a vertex, 26%), `vex_proj_facing3d` for 218 faces 56.3k (~258 a face, 22%), the edge loop for 347 edges
(selection, near-plane cut, clip, line records) 102.5k (40%), `vex_lines_flush` plotting 29.5k (12%). The rest: the
transform ~50k, the fill erase ~30k, KERNAL interrupt and loop. A 10% win (~34k) needs the equivalent of
`vex_project_verts` at ~250 a vertex plus a cheaper facing test, or a leaner edge loop.

**Projection optimised (2026-11-21):** `vex_project_verts` rewritten as one fused loop (no copying through `px3..`,
`proj[z]` pages patched into the two table loads, x*16 from two nibble tables `nib_lo/nib_hi`, accumulator reset
once, on-screen test inline; bit-exact with `project`): ~503 -> ~262 cycles a vertex, mesh `project` phase
64.9k -> 33.8k. Teapot frame 345k -> 318k (-8%; 446k at the start: -29% in all), icosa 88k -> 82k, C icosa
122k -> 115k. Mesh phases now: project 34k, faces 56k, edges 102k, flush 29k.

**Edge-loop trace (2026-11-21, `tests/profile_trace.py`, one teapot frame at yaw 100 / pitch 20, 33,003 instructions, ~3 min):**
the edge loop was 106,836 cycles for 347 edges: **`vex_line_core` 69,426 (65%), 223 calls at 311 cycles each**; the loop in
`vex_draw_mesh_wire` itself 30,483 (28.5%, ~88 an edge, including the 124 edges skipped because neither face is front);
`edge3` 6,927 (6.5%, 31 a call). All 223 drawn edges were wholly on screen, so none went through `vex_clip_line` or
`vex_proj_near_point` in this frame. Inside `vex_line_core` (by label): dx/x-half/nibble ("ordered") 21%, row step and start address
("down") 24%, slope 14%, plot entry and record 14.5%, the ordering test 7%, the curbuf dispatch 4%.
**Finding:** `vex_line_core` did 16-bit arithmetic on x though its ends are always on the target (a window is at most 256
wide), so the high bytes of x, the `majh`/`dxh` major-axis high byte and the 256-entry second halves of the slope and plot
tables were dead weight. Made it 8-bit (`dxh` and `majh` removed from the zero page: 66 bytes, `$A9-$EA`): edge loop
102.0k -> 93.4k, mesh 221k -> 216k, teapot frame 318k -> 305k (-3.9%), `main.s` 221k -> 213k (-3.8%), icosa
82k -> 80k, C icosa 115k -> 114k. `test_line_records` now keeps x within 0..255 (it used to draw to x = 319, outside the
contract). `vex_line_plot_run` still has 320 stores (could shrink to 256: 192 bytes); `plot_entry`/`recip` shrunk to 256 (2026-11-22).
*Measurement caveat:* the change moved code and data, and some phases got a little slower for no code reason (`facing`
+2.4k, strips demo 243k -> 248k): indexed loads cost a cycle when they cross a page, so layout shifts of +-1-3k are noise
at this level.
**Page alignment experiment (negative):** `.align 256` on the vertex-slot, strip, `mface` and table arrays: ld65 warns
"Segment ... isn't aligned properly" because cc65's own `cx16-asm.cfg` doesn't align segments, and the numbers didn't
move (217.7k vs 216.4k). Making it work needs `align = 256` in the linker configuration, i.e. a cfg every user has to
adopt: not worth it. (Reverted.)
**Correction (2026-11-22): that experiment was invalid, and layout matters more than measured then.** ld65 ignored the
`.align` (the warning above), so nothing was aligned and nothing could move. Re-running `bench-teapot` after `778d186`
(filled-triangle work, no wireframe code touched) gave **244 frames in 601 VSYNCs (~24 fps), down from 293 (~29 fps)**.
Fixed-rotation profile, frame .. `sample_lines`, 8 samples: 263.1k -> 270.6k (+7.4k, +2.8%), spread over every hot loop
(face +3.1k, ordered +0.9k, pl2 +0.5k, edge +0.5k ...). Cause: BSS moved from `$5D4A` to `$60E8`, so the vertex arrays
went from starting low in their pages (`vsxl` `$5D54`, `vsy` `$5F52`: teapot indices 0..128 never crossed) to starting
near the end (`vsxl` `$60F2`, `vsy` `$62F0`: every index above ~14 crosses, +1 cycle on each `abs,X` read). The 29 fps
was partly luck of layout; the teapot sits just over the 2-VSYNC budget, so +3% costs 5 fps. Same code at `1a311d8`: 244.
**Fixed by page alignment (2026-11-22, user chose a library linker config):** see "Page alignment" in §3. Teapot bench
**299 frames in 601 VSYNCs (~29.6 fps)**; profile 259.9k (vs 263.1k lucky layout, 270.6k regressed): face 44.0k, next
28.5k, pl2 25.2k, edge 19.3k. Cost: ~1.9 KB more image (segment padding ~0.6 KB, line-record/strip/vertex pages; offset by
shrinking `plot_entry`/`recip`). The sphere demo now ends at `$9E6C`, ~150 bytes under `$9F00`.

**Face and edge loops reworked (2026-11-21):** `vex_draw_mesh_wire` now takes a fast path when no vertex is behind the near
plane (`vex_project_verts` sets `vex_proj_pv_behind`): each face's facing is the sign of the area (`STRIP_AREA_CORE` macro in
`strip.inc`, inlined, vertex indices fetched straight into registers, no `vex_proj_facing3d`/`jsr`/`jmp` layers, no vfront
tests); with a vertex behind the plane the old per-face `vex_proj_facing3d` loop runs. The edge loop ends by comparing the
pointer with a precomputed end (`vex_mesh_eol`) instead of a 16-bit counter, loads the two `mface` bytes with `ora
mface,y`, and calls `vex_line_core` directly when both ends are in front and on screen (else `edge3`). Mesh phases:
faces 58.8k -> 46.1k, edges 93.4k -> 85.6k, total 216k -> 196k (the edge gain was less than the 11k I estimated).
`test_mesh` gained empty-list cases (no faces; no edges). Note: library-internal names appear in the `.sym` files the
profilers read, so a new internal label can shadow a harness label of the same name (`mesh_end` did).

**`vex_line_core` dispatch (2026-11-21):** `vex_line_core` is now one `jmp` whose operand `vex_target_screen` and `vex_target_sprite` patch
(`vex_line_set_core`, table `lc_lo/hi`) whenever `curbuf` changes: edges phase -1.4k to -1.9k.
**Fused transform + projection (built, measured, reverted):** `vex_transform` with a flag projected each vertex as it made it
(patched loads of the results, `jmp` hook, `xf_projected` so the mesh/strip draws skipped `vex_project_verts`). Tested
bit-exact against `transform` + `vex_project_verts` (for z < 1024: beyond the table the two read whatever follows
`vex_tab_proj_hi`). Measured on the mesh harness: transform 49.2k -> 82.5k (+33.3k), mesh draw -33.9k: **net 0.6k**, because the
fused loop does the same loads and multiplies as `vex_project_verts`; the saved loop overhead is eaten by the hook and the
per-vertex accumulator reset. A new API flag with a "don't touch the vertices" contract for 0.2% of a frame: reverted.
**Test RAM collision (found while doing this):** the library grew until the test program image (`VECDEMO.PRG`,
now to `$770C`) overlapped `read_rows`' copy buffer at `$5000`, which silently corrupted the program's data
(filled-triangle and strip tests failed with "pixels written outside"). **Test RAM map (since 2026-11-21, after `ERASE_AUTO` grew the
program past `$7800`):** all test scratch (read-back buffers, mesh/transform/C-API tables) is in banked RAM `$A000-$BFFF`,
bank 1 (`common.SCRATCH`; `Machine` selects bank 1), which no test program uses; `read_rows` copies 48 rows at a time
there; program images may grow up to `$8F00` (helper variables; helper code at `$9000`), and `Machine` refuses a program
whose linker map reaches `$8F00`. Program ends now: VECDEMO `$78CC`, C test builds up to `$8032` (CICOSATEST).

**Sprite demos (cube, sphere; from `~/dev/Transfer/mcpTest`, 2026-11-22):** filled geometry in a 64x64 sprite over a
320x240 display, own linker config (`demos/asm/sprite-demo.cfg`), own library build (`build/vex256/`, SCREEN_W=256,
SCREEN_H=200), background from `gen_background.py` (port of the PowerShell generator: same 43 tiles).
`tests/profile_sprites.py` draws 16 frames at fixed rotations (poked at `frame`, so builds compare equal work) and
times stages with breakpoints plus the emulator's profiler (`profile_start/stop/report`), and hashes each drawn sprite.
Baseline (cycles a frame, frame .. vex_wait_vsync): **cube 52,379** (clear 5.4k, transform+project 12.2k, faces 34.8k);
**sphere 159,898** (156,644 without interrupts; clear 5.4k, transform+project 38.6k, faces 115.9k).
**`vex_project_verts` exported** (with `vex_von`, `vex_vfront`) and both demos project their vertex pool in one call and
gather faces from the slots: sphere 159,898 -> 159,295 (-603, -0.4%; transform stage -792), cube 52,379 -> 52,134
(-245, -0.5%); sprite images identical at every sample. Small because the demos already called `vex_project` with
little overhead (~30 cycles a vertex saved, not the ~140 estimated).
**Where the sphere's time goes (profiler, self time per frame):** the triangle edge-slope division in `tslope`
(`div`/`sub` labels in triangle.inc, a 16-step restoring division, ~62 calls a frame) ~31.5k (20%); software rotation
(`smul8`, `smul7`, `transform_vertex`) ~22k; face gathering (`copy_vertex` in the demo, `vertex` in `vex_draw_strip`) ~13k;
`vex_tri_front` area ~6.8k; `vex_tri_check` ~5k; span filling (`row`, `have`, `next` in `vex_tri_fill`, `vex_line_plot_run`) the rest of the fill.

**Sphere to 60 fps (2026-11-22), three steps, measured with `tests/profile_sprites.py` (16 fixed rotations;
cycles per frame, frame .. vex_wait_vsync):**

| Step | Sphere | Cube | Images |
|---|---:|---:|---|
| Baseline (mcpTest demos, per-vertex `vex_project`) | 159,898 | 52,379 | |
| `vex_project_verts` | 159,295 (-0.4%) | 52,134 (-0.5%) | identical |
| 1. Exact slopes by reciprocal multiply (`tslope`) | 136,913 (-14.1%) | 47,712 (-8.5%) | identical |
| 2. Demos use `vex_transform` + `vex_xf_rotate` | 116,681 (-14.8%) | 43,190 (-9.5%) | geometry within 2 px of exact (was 127/128-scaled smul7) |
| 3. `vex_draw_strips_indexed` (faces from the slots) | 107,894 (-7.5%) | 41,705 (-3.4%) | identical to step 2 |
| **Total** | **-32.5%** | **-20.4%** | |

Presentation (profiler count of `frame_shown` over 600 VSYNCs after 120 frames): **sphere 600 frames = 60 fps** with 18%
of the CPU idle in `WAI`; cube 60 fps, 65% idle. **Radius 28 (2026-11-23, user: back to 24 if it drops to 30 fps):** vertices
scaled 24/17/12 -> 28/20/14, `BALL_RADIUS` 28; worst projected reach 28.57 px (+ ~1.5 px rounding <= 31, the sprite's
right/bottom margin from centre 32); `test_sprite_demos` samples the four worst rotations. 113.3k mean / 118.3k max
cycles (was 107.8k), still 600 frames in 600 VSYNCs, 13% idle. (mcpTest measured the sphere at ~30 fps.)
- **`tslope`:** q = floor((|dx|*256 + dy/2) / dy) is now q0 = floor(N * R / 65536), R = ceil(65536/dy) (`trecip_lo/hi`,
  dy >= 3; dy 1 and 2 are shifts), N*R accumulated as 2*(N/2)*R + (N&1)*R because N doesn't fit a signed operand; q0
  is q or q+1, and one multiply back (q0*dy > N) corrects it. Exhaustively checked in Python (all |dx| 0..255, dy
  1..239), and `test_triangles` now calls `tslope` on 8,843 edges against the model (mutation-checked: without the
  correction, 1,562 failures). ~62 calls a sphere frame, ~500 -> ~150 cycles each.
- **`vex_draw_strips_indexed`** (strip.inc): strips of slot numbers (`vex_istrip_n`, `_sizes`, `_index`, `_colors`; at
  most 256 indices), loading each triangle's vertices straight from the slots into `tx/ty`; table addresses patched in.
  `test_strips` compares it with gather-then-`vex_draw_strip` on 30 random sets (off-target vertices, sizes 0..7, both
  buffers) by VRAM hash and triangle count (mutation-checked: no odd swap fails).
- **`test_sprite_demos`** (MCP): both demos at 12 rotations; every projected vertex within 2 px of exact rotation and
  perspective (floor in the transform < 1 unit x FOCAL/z ~1.15, projection 0.68), all in front and on the sprite; drawn
  pixels inside the vertices' bounds. Worst seen: cube 1.34, sphere 1.51.
- Remaining sphere profile: span filling and `vex_tri_front`/`vex_tri_check` per triangle are now the largest parts.
- `make test` now takes ~8 min (the slope sweep ~55 s, indexed strips ~30 s): item 12 (parallel suites) matters more.

**Tried and reverted:** skipping unchanged ADDR0 increments (+2.3k: consecutive
lines rarely share one). Product-table transforms were rejected on analysis
(only ~5k gain, and slower for small shapes).

---

## 6. Tests (`tests/`, run with `make test`; 21 suites, about 8 min)

Rendering suites run the built program in the emulator's headless testbench mode,
calls routines directly, and compares with **bit-exact Python models** in
`tests/common.py`, plus exact-geometry checks where they apply.
`tests/helpers.s` (→ `build/helpers.bin`, loaded at `$9400`) reads VRAM back,
because testbench memory reads don't advance VERA's address, and hashes it (`vram_hash`)
to compare whole buffers quickly. The testbench has no VSYNC, so the C test builds flip
without waiting (`-DNOVSYNC`); VSYNC waiting is checked in a real emulator run.

| Suite | Covers |
|---|---|
| `test_obj` | Host-side OBJ parsing, concave triangulation, winding, topology and rounding errors, exact mesh limits, CLI errors and emitted ca65 binary layout |
| `test_line_records` | Every line-record field, in both buffers |
| `test_clip` | 2D clipping, including the ±16,383 range, against the model and exact geometry |
| `test_shapes` | Transform, conservative culling, line counts including clipped lines, shape radii |
| `test_triangles` | Filled: exact pixels, coverage (to 1/8 px at edges), culling, target clipping (including 256-wide targets), final row/column, nothing outside, erasing and record overflow; edge slopes through dy=240 |
| `test_wire_triangles` | On-screen and clipped wireframe triangles |
| `test_strips` | Swap rule, filled pixels, wireframe each-edge-once |
| `test_project` | Projection: matches the model, ≤ 0.68 px from true projection |
| `test_strips3d` | 3D strips with near-plane clipping |
| `test_mesh` | `vex_draw_mesh_wire`, including a 150-vertex mesh |
| `test_transform` | `transform` bit-exact against the model (random 16-bit vertices, random/extreme/negative matrices, 1-248 vertices, strip and custom destinations, nothing written past the end); `vex_xf_rotate`'s matrix against the model and the rotation against exact maths (<= 2 px) |
| `test_sprite_demos` | Cube and sphere (MCP, their own frame loop) at 12 rotations: projected vertices within 2 px of exact geometry, in front and on the sprite, drawn pixels within the vertices' bounds |
| `test_rect_erase` | `ERASE_AUTO`: 50 frames of random lines and front-facing filled triangles, mode switches to fill, a declared rectangle added; the stored rectangle equals the bounds of what was drawn (empty when nothing), and markers below it survive the next erase. Mutation-checked (untracked y1; untracked triangles). `ERASE_RECT`: 60 frames of lines in random rectangles (corners, odd edges, one pixel, full width, past the window, empty, undeclared), mode switches; the buffer is blank after each `vex_begin_frame` except planted markers just below the previous rectangle (so it clears exactly its rectangle). Mutation-checked: clearing the whole window, and one group too few |
| `test_frame_erase` | The real frame loop erases cleanly (fill, redraw, switching) |
| `test_sprites` | Drawing into 32x32 and 64x64 sprite images: lines, triangles, clipping, shapes, projection, nothing outside the image, the screen's lists undisturbed |
| `test_interface` | The assembly interface: only `vex_` names exported, `ottervex.inc` matches the exports, generic names coexist with the library, a wrong `VEX_SCREEN_W` is refused at link time |
| `test_c` | The first C spike (`demos/c/lines.c`): same VRAM as the assembly library; 120 frames with the real VSYNC wait finish |
| `test_c_api` | **Every C wrapper against the assembly routines**, 19 scenarios (lines, both triangles, shapes, three strip kinds, a mesh, sprite targets, erase modes, arithmetic, `vex_rotate`/`vex_translate`/`vex_transform`/`vex_transform_to`, `vex_set_dirty_rect` with rectangle erase): identical VRAM hashes, C stack pointer unchanged, program zero page (`$3C-$7F`) untouched, `vex_smul7` sign-extended. Data is built independently in Python (`tests/ctest_data.py`) so the C macros' layout is checked too |
| `test_c_demos` | (`make test` rebuilds the `*TEST.PRG` builds; running `run_tests.py` alone uses stale ones.) The C ports of minimal (5 frames), sprites (40) and icosa (300, past the near plane) leave bit-identical VRAM to the assembly demos, sprite attributes included |

- **Other programs:** point the suite at another build with `TEST_PRG=…
  TEST_SYM=…`. The frame-erase test also works against `STRIPS`, `ICOSA` and
  `TEAPOT`.
- **Robustness:** a suite that hangs or crashes is reported as a failure.
- **Mutation checks:** the suites were deliberately checked to catch these bugs:
  - the old position bit-16 bug;
  - a missing odd-triangle swap;
  - a wrong near-point sign;
  - an ignored second face;
  - the 128-vertex loop;
  - C wrappers: swapped triangle coordinates, a wrong stack pop, a missing sign extension in `vex_smul7`.

---

## 7. Notable bugs found (and fixed)

| Bug | Cause and fix |
|---|---|
| **ca65 `.define DCSEL(n)` macro** | Swallowed a following `\| 1` into its argument (`DCSEL(6)\|1` → `$0E`). Replaced with plain constants. |
| **`cl65 -D`** | Defines for the C compiler, not the assembler. Use `--asm-define`. |
| **Unnamed labels in macros** | `bne :+` landed inside an expanded macro. Use named labels around macro calls. |
| **FX line helper, bit 16** | After the polygon filler, the position's bit 16 could be left set (the emulator's slope write keeps it). The first line plotted after a filled triangle was shifted by a pixel, leaving erase trails. `plot_list` now clears the position. |
| **Cache-write clears with the multiplier on** | They write the multiplier result. Both clear routines now disable the multiplier. |
| **Triangle record indexing** | Indexing 1 KB with an 8-bit register. Now a pointer to 16-byte records. |
| **`vex_project_verts`** | A count-down loop with `bmi` silently broke above 128 vertices. Now counts up. |
| **Flags after `cpx #0`** | Not A's: re-test A with `tay`. |
| **Reserved names in ca65** | `z:` (address-size prefix) and `tsx` (an instruction) can't be labels. |
| **Bisection clipping** | Rounding drifted up to 2.5 px. Replaced by the exact multiply-and-divide. |
| **VERA `IEN` bit 6** | The scan line's bit 8 is IEN bit 6; bit 7 is the IRQ-line compare bit. Reading bit 7 made the first scan-line benchmark see only lines 0-255. |
| **FX 4-bit mode and VRAM writes** | A byte with a zero nibble is not written over old contents, so sprite attributes like `$0A` or `$0C` were lost. Turn FX off to write VRAM by hand. |
| **C: `signed char` results** | A wrapper returning a signed char must sign-extend into X (`vex_smul7`): cc65 widens the result to an int without looking. Found by a 300-frame icosa comparison (wrong only once cos(path) went negative), then added to the API test. |
| **C: a leftover IRQ handler** | A C program that returns without `vex_shutdown` leaves the VSYNC handler installed in memory that is then reused; in the testbench it hung. `vex_shutdown` first. |
| **BSS is not cleared** in the asm builds (`cx16-asm.cfg`): counters in BSS need explicit initialisation. |

---

## 8. Known limitations

- **Filled 3D:** target-rectangle clipping is implemented, but filled faces do not
  yet have camera-space near-plane clipping or a filled-mesh renderer.
- **Far plane:** none. Depth must stay below 1,024 (the projection table's
  size); beyond it, projection reads past the table.
- **Mesh size:** at most 248 vertices and 254 faces. The teapot's 3×3
  tessellation (277 vertices) doesn't fit.
- **Hidden lines:** back-face culling only. Non-convex objects (the teapot's
  handle and spout) show some edges a solid render would hide.
- **Line lists:** 255 lines per buffer (then a full-clear fallback).
- **KERNAL interrupt:** about 3,200 cycles per VSYNC; it does keyboard input
  (`GETIN`).
- **Recording speed (fixed 2026-11-22):** the emulator's recorder writes every video frame (at VSYNC) with a 2 cs delay,
  so raw recordings play at 50 fps where the X16 runs at 59.52 Hz (800 x 525 pixel clocks at 25 MHz: 16.8 ms a frame),
  and 30/20 fps demos are stored as runs of 2/3 identical frames. `tools/retime_gif.py` composites the frames (the
  recorder stores only changed pixels), merges identical consecutive frames into one picture lasting that many video
  frames (so 30 fps keeps half the frames, 20 fps a third, and longer frames stay longer: the stutter is reproduced),
  and places picture boundaries at round(n x 1.68) cs: every start within 0.5 cs, total exact. GIF delays under 2 cs
  play as 10 cs in browsers, so at most 50 pictures a second: a single-video-frame picture (60 fps material) is
  stretched to 2 cs if it ends at most 1.2 cs late, else dropped (60 fps -> 50 fps). Every `make gif*` target keeps the
  raw recording as `build/<demo>-raw.gif` and writes the re-timed `build/<demo>.gif`; recordings run windowless.
  `make gif-sphere` (`tools/record_sphere_gif.py`, over MCP): one round trip, 434 video frames, 7.29 s.
- **Real hardware:** all demos run and closely match by visual inspection; no
  pixel-exact or cycle-timing comparison yet. The emulator also differs from the
  VERA docs: scan lines 512-524 read as 0-12, not `$1FF`.
- **C interface:** every wrapper copies its arguments (about 200 cycles per call); arithmetic in C is far slower than in assembly (C icosa ~99k against ~66k a frame). Library settings (`SCREEN_W` etc.) are fixed when `ottervex.lib` is built.
- **Transform:** results must fit 16 bits (no overflow check); the routine patches its own code, so it needs RAM and can't run from an interrupt; rounds down.
- **C coverage not yet wrapped:** `project`, the low-level line routines (`vex_line_core`, `vex_clip_line`), `vex_clear_buffer`, batches of clipped lines.

---

## 9a. Guidance and the small-speedup ledger

- **The library is a generic engine.** Don't tune it to one demo. The teapot (current tessellation, 129 vertices) is a
  benchmark; 30 fps on it (~260k cycles a frame, now ~260k) is a *stretch goal*, not a design target. No lower-poly teapot.
- **Ledger of speedups worth 1-9% of a frame**, kept in case several together exceed 10%. Percentages are of the
  teapot frame (now ~260k; they were written against ~318k) unless noted; "est." = from instruction counts, "meas." = measured.

| Idea | Gain | Status |
|---|---|---|
| Face loop: inline `vex_proj_facing3d`, indices in registers, no call layers | est. 8-12k; **measured -12.7k** (faces 58.8k -> 46.1k) | **done** 2026-11-21 |
| Fuse `transform` and `vex_project_verts` (no write-then-reread of x, y, z through the strip arrays) | est. ~4k; **measured 0.6k** (0.2%) | built, measured, **reverted** 2026-11-21 (see §5) |
| Vertices streamed from VRAM into the cache for `transform` (cache fill) | ~5k, ~1.5% (est.; ports conflict with result readback) | rejected for now |
| `project` (single point; `vex_proj_near_point` only) on the nibble tables | small, scene-dependent | not done |
| Rounding in `transform` | costs ~2k (18 a vertex); accuracy, not speed | optional |
| `vex_line_core` 8-bit (high bytes dead) | -8.6k edge loop, ~3-4% | **done** 2026-11-21 |
| Skip `vex_line_core`'s `curbuf` dispatch (`jmp` through a patched vector) | est. ~2k; **measured -1.4k..-1.9k** (edges phase) | **done** 2026-11-21 |
| Shrink `vex_line_plot_run`/`plot_entry`/`recip` to 256 | memory only | tables done (2026-11-22); `vex_line_plot_run` not done |
| Whole-window `ERASE_FILL` per-row overhead (~40 of 132 cycles a row: row address from tables per buffer instead of `adc draw_base` / `rol` / `ora`) | ~2-3k, <1% | not done |
| Automatic dirty-rectangle tracking | costs ~36 cycles a line (meas.); saves the clear | **done** 2026-11-21 (`ERASE_AUTO`) |
| Cheaper y tracking in `vex_line_core` (branch on the dy sign so each end is compared with one bound) | ~4 cycles a line, ~1k | not done |
| Edge loop in `vex_draw_mesh_wire` itself (88 cycles an edge, 30k): face-index fetches, pointer advance, `mface` lookups | est. 5-8k; **measured -7.8k** (93.4k -> 85.6k) | **done** 2026-11-21 |
| Page-align hot arrays and tables | ~3% on the teapot (270.6k -> 259.9k; the first test was invalid) | **done** (library linker cfg, 2026-11-22) |
| `vex_project_verts` in the sprite demos | measured -0.4% (sphere) | **done** 2026-11-22 |
| Triangle slope by reciprocal multiply (VERA) instead of `tslope`'s 16-step division; bit-exact | est. ~25k; **measured -22.4k sphere (-14.1%), -4.4k cube** | **done** 2026-11-22 |
| Sphere/cube demos adopt `vex_transform` | est. ~15-18k; **measured -20.2k sphere, -4.5k cube** | **done** 2026-11-22 |
| Indexed filled-strip entry reading the projected slots (no double gather) | est. up to ~10k; **measured -8.8k sphere, -1.5k cube** | **done** 2026-11-22 (`vex_draw_strips_indexed`) |
| Filled triangles: `vex_tri_check` + `vex_tri_front` per triangle (each calls `vex_mult_begin`; area again although strips/meshes could share it) | est. a few k on the sphere | not done |

Done so far: `vex_transform` (-23% of the teapot frame at the time), fused `vex_project_verts` (-8%), `vex_line_core` 8-bit (-4%),
`ERASE_RECT` (-8% on a compact object). Face loop and edge loop done (mesh 216k -> 196k; teapot frame 281k -> 261k, ~28 fps: right at the
30 fps line). The `curbuf` dispatch is done (-1.5k); fusing `transform` with `vex_project_verts` was built and
measured at 0.6k, and reverted. Teapot ~260k, ~29 fps.

## 9. Next steps (reviewed 2026-11-22)

**Backlog (2026-12-04).** "Deferred" and "backlog" mean the same thing in this file: work that is wanted but not
scheduled. Everything marked deferred anywhere above is listed here, along with the older open items below
("Requested by the user", "Engineering proposals", "Small tidy-ups", "Other"), which are part of the same backlog.
Deferred from the OBJ/spaceship work:
- **Material textures/transparency:** diffuse MTL colors are now supported in 8bpp;
  texture sampling and transparent-face rendering remain unsupported.
- **Textures and UVs:** the converter parses texture coordinates but does not emit them.
- **Library filled-mesh API:** the filled spaceship's projection, depth sorting and lighting are demo code in
  `demos/asm/spaceship.s`; a reusable `vex_` routine does not exist.
- **Lighting and shading in a higher-level 3D rendering API:** face normals, light direction, shade-to-palette
  mapping and palette setup (demo code in `spaceship.s` / `wire_lighting.inc` today) would live in a layer above the core. Design
  rule: the core triangle renderer (`vex_draw_triangle` and the strip routines) stays purely a renderer, taking
  a color index and knowing nothing about lights, normals or materials.
  Wireframe depth cueing, caller-computed per-face lighting, both optional shade
  consumers, front-face averaging and silhouette/boundary rules are done
  (2026-12-05). A reusable higher-level lighting API remains future work.
- **Filled-mesh near-plane clipping:** the demo relies on camera depth 330 keeping the model in front of the near plane.
- **Better hidden-surface handling:** centroid painter's ordering is wrong for intersecting or depth-overlapping triangles.
- **Hardware validation** of filled-triangle clipping and both spaceship demos (only the earlier demos have run on hardware).

**Done since the 2026-11-21 review:** the commits (pushed through `1a311d8`), one emulator setting (`X16EMU_DIR`, the
stable clone), automatic erase tracking (`ERASE_AUTO`), the sprite demos at 60 fps (exact reciprocal slopes,
`vex_project_verts`, `vex_draw_strips_indexed`), GIFs at the emulated speed. Since then (uncommitted): page
alignment with a library linker config (teapot 24 -> 29.6 fps, see §3 "Page alignment"), the `vex_` internal naming.

**Library split into objects (2026-11-23, items 1 and 2 of the plan; user: try objects before `.include`
selection):** `lib/src/<module>.s` per module (core, vertex, stripdata, math, target, buffer, line, plot, clip, triangle,
triangle_wire, strip, strip3d, project, mesh, transform, shape, video, tables) -> `build/lib/<module>.o` -> ottervex.lib.
Each includes `vex.inc` (vera, config, generated `tables_const.inc`, `vex_defs.inc` shared macros/constants,
`vex_globals.inc`: `.global`/`.globalzp` of every file-scope label; ca65 imports only referenced globals, verified).
Item 1: shared variables moved to `core.inc` (draw_base, buffer flags, target state and row tables, triangle inputs and
count, divide/clip/near-plane scratch, clip edges) and `stripdata.inc` (strip arrays). Item 2: `plot.inc` (`vex_plot_run`,
`vex_plot_end`, `vex_plot_entry_lo/hi`, renamed from `vex_line_*`). `vex_s3d_cut`/`vex_s3d_edge3` alias the scoped
entry points. Tests use `VECTEST.PRG` (main.s + `--force-import` of one symbol per module). Byte savings (program end,
before -> after): MINIMAL 5,844, VECDEMO 6,100, SPRITES 5,844, STRIPS 4,296, ICOSA/CUBE 1,899, SPHERE 1,387, TEAPOT 1,024,
C programs ~0 (the wrapper object references everything). Speed unchanged (teapot 299/601, sphere 113.3k, cube 41.7k).
**2026-11-26 (new session; the previous one was lost):** `make test` passed on the split (19 suites, 528 s); the `vex_` rename and the split were committed. Then items 3-5 (below):
- **Items 3-5 done (2026-11-26), committed as `e543b88`; both commits pushed to origin/main.** `make test`: all 19 suites pass (22 module objects, 347 labels).
  Speed unchanged: teapot 299 frames / 601 VSYNCs (as before), sphere 112.9k mean (was 113.3k), cube 41.7k.
  PRG sizes vs the split commit `d97d8c4`: SPHERE -5,120 (RAM end `$6FDC`), CUBE -4,608, MINIMAL/SPRITES/VECDEMO
  -3,060, STRIPS -3,072, ICOSA/TEAPOT -2,304, C programs -256 or 0. SPHERE and CUBE no longer link line, clip, near,
  strip3d (only buffer, core, math, plot, project, rows, strip, stripdata, target, transform, triangle, vertex, video).
- **Item 3 (tables):** `gen_tables.py` writes `build/tab_<group>.inc` (mul, sine, sin16, proj, line, rows, trecip)
  plus `tables_const.inc` (the Makefile's target for the generator; `tables.inc` and `lib/src/tables.s` are gone).
  Each group is included first in the RODATA of the module that reads it (math, line, triangle, transform, project);
  two new table-only modules: `sine` (`vex_sintab`) and `rows` (`vex_tab_rowlo/hi`). **Rule (in `vex.inc`): RODATA
  holds only page-aligned tables; small constant tables go in CODE** (palette, `vex_line_lc_lo/hi`,
  `vex_line_small_base`, `vex_buf_rect_entry_*`, `vex_clip_edge_hi`, `vex_near_cut_next`): in RODATA, between other
  objects' aligned tables, each cost up to a page of fill (first try: 3D programs +512).
- **Item 5 (hooks):** `core.inc` "Hooks": DATA vectors `vex_hook_lflush`, `vex_hook_lcore`, `vex_hook_lerase`,
  `vex_hook_terase` (each `jmp vex_core_rts` until installed). target calls the first two, `vex_begin_frame` the last
  two (`vex_line_erase`, new in line.inc, picks erase_list0/1). Installed lazily: `vex_line_core` starts as
  `jmp vex_line_install` (the first line installs the three line hooks, runs set_core, continues; keeps X/Y);
  `vex_draw_triangle`'s record path installs the triangle hook when `vex_tri_tn` is 0 (5 cycles a recorded
  triangle). Sound because the counts that would need flushing/erasing only grow through those paths and
  `vex_init_video` zeroes them. **Left:** buffer (~800 bytes) is still linked by sprite-only programs through
  `vex_init_video` (`vex_clear_buffer`) and `vex_clear_target` (`vex_clear_visible`); cube/sphere never call
  `vex_begin_frame`.
- **Item 4:** new module `near` (`near.inc`): `vex_near_facing` (was `vex_proj_facing3d`), `vex_near_point` (was
  `vex_proj_near_point`), `vex_near_onscreen`, `vex_near_cut` and `vex_near_edge3` (were the scoped
  `vex_s3d_cut`/`edge3` in strip3d; aliases gone); BSS `vex_near_*` (core's `vex_s3d_np*` -> `vex_near_np*`).
  `vex_strip_area` moved to `stripdata.inc`. New module `strip_wire` (`vex_draw_strip_wire`, out of strip.inc).
  Makefile `LIB_MODULES` and VECTEST forced imports updated; README module table updated. docs/reference.md
  "Memory" figures not yet revised.
- **`make bench*` never closes the emulator:** an AUTOEXIT build prints its report and returns to BASIC; only the
  GIF recipe watches for the report and sends SIGTERM. Headless bench used this session: run x16emu with
  `-nowindow -echo`, poll the log for `VSYNCS`, then `kill -TERM` (teapot report after ~26 s).

**Next steps, 2026-11-26 (`make test` passed: 19 suites, 23 module objects; committed as ea07297 and pushed):**
- **clear module:** `vex_clear_buffer`, `vex_clear_visible` and their FX helpers (renamed `vex_clear_setup` /
  `vex_clear_finish`, were `vex_buf_clear_*`) moved from buffer.inc to `clear.inc`; `vex_clear_target` and
  `vex_clear_buffer` now call the helpers instead of repeating them; `VIS_WRITES` moved to `vex_defs.inc`. Sprite-only
  programs no longer link buffer: SPHERE/CUBE -525 bytes (SPHERE RAM end `$6DD7`).
- **C wrappers split:** `lib/c/ottervex_c.s` -> `lib/c/c_common.inc` (imports, argument macros, `STRIP_CALL`) and one
  object per group, `lib/c/c_<group>.s` -> `build/c/c_<group>.o`: video, frame, line, triangle, triangle_wire,
  shape, strip, strip_wire, strip3d, vertex, mesh, transform, math, sine, sprite. **The `c_` prefix is required:**
  ar65 names modules by file name, so a C `line.o` would replace the engine's. C programs: CMINIMAL -8,663,
  CSPRITES -8,407, CICOSA -3,840, LINESC -11,991 (20,834 -> 8,843), CAPITEST -256.
- **Docs done:** README (lib/c row, the wrapper paragraph), docs/c-guide.md, docs/reference.md "Memory" (a table
  of module sizes; all modules 27.8 KB with buffers, a lines-only program's engine 15.0 KB).

**Tag `v0.1.0`** (annotated, pushed) = `ea07297`, 2026-11-26: the library split into modules.

**VRAM layout work (started 2026-11-26; user decisions):** the two screen buffers and the multiplier scratch are
chosen **at run time** (set before `vex_init_video`; ~1-2 cycles a line / triangle row for bit 16 accepted); sprite
image addresses (already run-time) are **validated**; a rejected address **returns an error** (asm: carry set, A =
code; C: nonzero result) and changes nothing. Plan: buffers 2 KB aligned (VERA bitmap tile base), 38,400 bytes,
ending at or below `$1F9C0`, not overlapping; scratch 256-byte aligned (code keeps `#<SCRATCH+n` immediates:
SCRATCH becomes the low byte, 0), 4 bytes, clear of the buffers; sprite images 32-byte aligned, size 32/64, inside
`$1F9C0` and clear of buffers and scratch. `curbuf` derived by comparing draw_base/draw_bank with buffer 1 (tests and old docs write `vex_draw_base`).
**Implemented (uncommitted; `make test` passed on the final code: 20 suites):**
- **Speed** (vs `v0.1.0`, measured in a worktree): teapot 299/601 VSYNCs (unchanged); sphere 112.9k -> 113.4k, cube
  41.6k -> 42.0k: the difference is `vex_tgt_check` in each frame's `vex_target_sprite` (~470 cycles; the demos
  alternate two images, so the "same image as last time" skip does not help them). `vex_mult_begin`'s scratch address
  is patched into its immediates by `vex_check_vram` (`vex_math_scr_m0/h0/m1/h1`), so the multiplier costs what it
  did (the first version read it from RAM: +1k on the sphere). `vex_check_vram` sets `vex_tgt_spr_last+3` = 0 so a
  new layout re-checks sprites.
- core.inc DATA `vex_buf0_addr`, `vex_buf1_addr`, `vex_scratch_addr` (`.faraddr`, together in that order),
  `vex_draw_bank` (bit 16 of the draw buffer, next to `vex_draw_base`); region table `vex_vram_s*/e*` (0, 1 buffers,
  2 scratch, 3 sprite) with `vex_vram_set` (range) and `vex_vram_overlap`. `SCRATCH` is now the low byte (0);
  `SCRATCH_BANK` gone; `BUF_SIZE`, `VRAM_LIMIT`, `VEX_ERR_*` (1 align, 2 range, 3 overlap, 4 size).
- `vex_check_vram` (video.inc, public) and `vex_init_video` check first (carry/A, nothing changed); init clears both
  buffers at their addresses, tile base from buffer 0; `vex_flip` computes the tile base with bit 16 and switches to
  the other buffer by comparing with buffer 0. `vex_mult_begin` reads the scratch address.
- Bit 16: line records, triangle ADDR0, rect clear and `vex_clear_visible` use `vex_draw_bank` (`lda bank; adc #0`,
  +2 cycles a line / triangle; the clears precompute `vex_clear_hinc` = bank | INC_4, so their rows cost nothing extra
  (and the 256-wide `vex_clear_visible` loop stays within branch range)).
- `vex_target_sprite` -> `vex_tgt_check` first (32-byte alignment, size 32/64, range, no overlap with regions 0-2);
  returns carry clear on success now.
- C: `vex_set_vram(buf0, buf1, scratch)` (new; checks, restores the old layout on refusal), `vex_init` returns
  unsigned char (checks first), `vex_target_sprite` and `vex_sprite_set` return unsigned char (sprite_set: alignment,
  17 bits, size). `c_common.inc`: `GETFAR` (unsigned long -> 3 bytes, top byte nonzero -> $FF), `RESULT`.
- Tests: new `test_vram` (16 layouts incl. bank-1 and $10000-straddling buffers drawn 24 frames in all erase modes
  against the default, frame hashes equal; 19 sprite cases); `test_sprites` moves buffer 1 to `$16000` (its images
  at `$0F020-$0FFFF` were inside buffer 1) and its 16-aligned case `$14010` became `$14060`; `test_c_api` scenario 19
  (`errs[]`); `common.buffer_base` includes `vex_draw_bank`.
- Docs: reference (draw_base/bank, `vex_check_vram`, new "The VRAM layout" section, sprite rules), concepts,
  c-guide, getting-started, README, `ottervex.h`, `ottervex.inc`.

**External review (2026-11-22, `~/dev/CP-OtterVeX/REVIEW.md`, of `1a311d8`):** all findings fixed the same day,
each with a test that fails on the old code. `caa11c3`: palette written with FX in 4-bit mode (nibble writes: the
installed palette was never the table; demo colours change), `vex_init_video` now sets target/list state before use
(zero page is BASIC's, BSS not cleared; a stale `vex_curbuf` = 2 hung it), shape radius unsigned (>= 128 was signed in
`vex_smul7`: culled visible shapes, drew outside the window), shape paths past 256 bytes (own pointer, `vex_mptr`).
New suite `test_init`. `f9e4b38`: Makefile (C header built with the library, `VEX_DEFINES` passed to the C wrappers as
`VEX_*`, a defines stamp, `.NOTPARALLEL`), `test_interface` builds C from empty folders. Docs: sprite images 32-byte
aligned. The teapot rate it measured (24 fps) was the layout regression fixed by `95a32de`.

**Build bug (found 2026-11-22; fixed with `.NOTPARALLEL`, same day):** `make -j` is unsafe. cl65 writes a source's object next to the
source (`demos/asm/main.o`), and several programs are built from one source with different defines (`BENCH`,
`BENCHREDRAW`, `GIF`, `VECDEMO` from `main.s`; `ICOSA`/`ICOSABENCH`/`ICOSAGIF`; `SPRITES`/`SPRITESGIF`...). In
parallel they overwrite each other's object and some PRGs come out wrong, silently. Fix: assemble each variant to its
own object in `build/` (ca65 `-o`, then ld65), or mark the Makefile `.NOTPARALLEL`. Serial `make` is correct.

**Waiting on the emulator agent:** scoped symbol names from cc65 debug info and `by: "scope"` profiles
(`~/dev/x16-emulator/SCOPED-SYMBOLS.md`); its proposed profiler mode 2 (call tracking; answered in
`EMULATOR-PROFILER-MODE2.md`: useful alongside mode 1 if `JMP` to a scope's start counts as a tail call).

**Functional gaps (largest first)**
3. **Filled-triangle clipping: implemented 2026-12-04.** See the latest update.
4. **Filled 3D meshes** (after 3): flat-shaded faces, painter's order (sort faces by depth), using the facing already
   computed. Back-face culling halves the faces; the sort is the new cost.
5. **Far plane / depth range.** z >= `PROJ_SIZE` (1024) reads past the projection table (found while testing the fused
   projection: the result is whatever follows `vex_tab_proj_hi`). At minimum treat such vertices as not drawable (like the near
   plane: cull, or clip edges at a far plane); cheap in `vex_project_verts` (z's high byte >= 4).
6. **Bigger meshes:** 248 vertices / 254 faces / 255 line records per buffer (the teapot already uses 223 lines). More
   vertex slots or 16-bit face indices; more line records (memory: see 9).
7. **C wrappers still missing:** `project`, `vex_line_core`/`vex_clip_line` batches, `vex_clear_buffer`.
8. **Transform extras:** a roll axis / general Euler helper; optional rounding (+18 cycles a vertex); overflow is not
   checked.

**Requested by the user (2026-11-22)**
- **User-specified VRAM framebuffer addresses.** Not implemented: the two screen buffers are fixed at VRAM `$00000` and
  `$0A000`. `vex_draw_base` (the buffer's address high byte; bit 16 comes from the carry when the row offset is added) is
  the only per-buffer value, but `vex_target_screen` assumes the two values `$00`/`$A0` to pick `curbuf` (0/1), `video.inc`
  hard-codes `BUF0`/`BUF1` (and the layer-0 tile base), `vex_clear_buffer` assumes 38,400 bytes from `draw_base*256`, the
  multiplier scratch sits at `$13600` just past buffer 1, and the docs promise programs `$00000-$136FF`. Design notes:
  take two 17-bit, 2 KB-aligned buffer addresses (VERA's layer tile base is 2 KB granular; 4-byte cache-write
  alignment is implied) plus a scratch address; keep `curbuf` as the buffer index rather than deriving it from the
  address; let 64 KB crossings carry into bit 16 as now; check that each buffer (38,400 bytes) and the scratch stay below
  `$1F9C0`. Bitmap row stride stays 160 (320-pixel rows).
- **C versions of the cube and sphere demos** (`demos/c/cube.c`, `sphere.c`), as for minimal/sprites/icosa, with a
  `test_c_demos` comparison against the assembly versions (identical sprite images at fixed phases). Needs C access to
  `vex_project_verts` and the vertex slots (`vex_vsxl` ..., `vex_vfront`, `vex_von`), which the C header does not have
  yet, and the sphere's tiled background (the generated `background.inc` as a C table, or loaded by a small asm helper).
  Also C wrappers for `vex_draw_strips_indexed` (and its tables).

**Engineering proposals (new)**
9. **Memory budget.** The library now takes ~10.2 KB code, ~7.3 KB tables, ~1.8 KB data, ~8.4 KB buffers, plus page
   padding: a minimal program ends at `$7B6C` (was `$71CD` before page alignment), leaving ~9 KB of main RAM for the program. Features will push this. Candidates to move to
   banked RAM (the library would own a bank; access costs a bank switch per batch): line records (~5 KB), triangle records,
   the projection table (2 KB). Shrinking `vex_line_plot_run` to 256 stores saves 192 bytes. The sphere demo is ~150 bytes from `$9F00`. Worth a
   decision before the next big feature.
10. **Performance regression check.** Given that new features will cost cycles, keep cycle-exact baselines of the key
    paths (transform per vertex, project per vertex, mesh phases at fixed angles, each erase mode, line_core per line,
    the demos' frame work at fixed animation phases) and a `make perf` that compares against them and flags anything
    >2% slower. The MCP harnesses already measure all of these deterministically.
11. **Hardware smoke test.** All demos match visually on real hardware; exact comparison is still outstanding.
    A self-checking PRG (draws known frames, hashes VRAM,
    prints PASS/FAIL against hashes recorded from the emulator) would let the user validate a board quickly, and would
    catch the timing-guide risks (back-to-back VERA accesses in `vex_line_plot_run` and the multiplier readbacks).
12. **Faster test runs.** `make test` takes ~8 min, one suite after another; each suite starts its own emulator, so
    running them in parallel (a few at a time) would cut it to ~1-2 min.

**Performance (ledger, §9a):** remaining small items are the `ERASE_FILL` row overhead (~2-3k for full-clear scenes),
cheaper y tracking (~1k), `project` on the nibble tables (near-plane edges only). Nothing large is known; 30 fps on the
teapot is a stretch goal (~259k average, ~29 fps).

**Small tidy-ups:** remove `tests/profile_trace.py` (superseded by the emulator's profiler); C wrappers for
`vex_project_verts` and `vex_draw_strips_indexed` (needed by the C cube/sphere item).

**Other:** game-facing features (fixed tick, static/HUD layer on layer 1, entities and collision, input, sound driver,
shape asset converter); revisit the ribbon in `strips.s`.

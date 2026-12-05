# OtterVeX

OtterVeX is a vector and triangle drawing library for the Commander X16 / OtterX,
written for ca65 (cc65), with a C interface, and built on the VERA FX line helper, polygon filler and multiplier.
The package holds the library, a C interface for cc65, demo programs in assembly and
C, and the test suite.

## Layout

| Path | Contents |
|---|---|
| `docs/` | **Documentation**: start with `docs/README.md`. |
| `lib/` | **The library.** Everything you need to ship to a user of it. |
| `include/` | **C interface**: `ottervex.h` (see `docs/c-guide.md`). |
| `demos/` | Demo programs and their data (`minimal.s` is the smallest); `demos/c/` has C ports. Not needed by the library. |
| `tests/` | Emulator-driven test suite (`make test`), and the cycle-exact profiler (`tests/profile_transform.py`, `tests/x16mcp.py`, `tests/profile/`). |
| `tools/` | Host utilities, including `obj_to_asm.py` for polygon OBJ mesh conversion (see `docs/obj-converter.md`). |
| `Makefile` | Builds the demos and runs tests, benchmarks and recordings. |
| `build/` | All generated files. `make clean` removes it. |

### `lib/`

| Path | Contents |
|---|---|
| `lib/inc/` | **What a program needs**: `ottervex.inc` (declarations of everything the library exports, and its constants) and `vera.inc` (VERA register equates, optional). |
| `lib/cx16-ottervex-asm.cfg` | The linker configuration for assembly programs: cc65's `cx16-asm.cfg` with `RODATA`, `DATA` and `BSS` page-aligned, so the library's arrays and tables are. |
| `lib/src/` | **The library's source**: one module per `<module>.s`, each assembled to its own object in `build/ottervex.lib` (`build/lib/<module>.o`); `vex.inc`, the header every module includes; and the module bodies below. |
| `lib/c/` | The C interface: `c_<group>.s` (wrappers, a client of the public interface, one object per group; `c_common.inc` their shared header), `cx16-ottervex.cfg` (linker configuration: upper zero page, page-aligned data), `gen_config_h.py`. |

The modules in `lib/src/`:

| File | Provides |
|---|---|
| `vex.inc` | The common header: VERA registers, settings, `vex_defs.inc` (macros and constants shared by modules), `vex_globals.inc` (the `.global` declarations through which modules share labels). |
| `core.inc` | Shared state (render target, buffers, triangle inputs, arithmetic scratch), the hooks through which the target and frame routines reach the line and triangle modules without linking them, and, in `exports.inc`, the build configuration; every program links it. |
| `stripdata.inc` | The strip and mesh vertex arrays (`vex_strip_x` ...) and the strips' facing test. |
| `plot.inc` | The unrolled pixel run shared by lines and filled triangles. |
| `vex_config.inc` | Sizes and settings (`SCREEN_W`, `SCREEN_H`, `ERASE_MODE`, list sizes). |
| `vex_zp.inc` | Zero-page variables. |
| `vertex.inc` | Vertex slots shared by all drawing routines. |
| `target.inc` | Render targets: `vex_target_sprite`, `vex_target_screen`, `vex_clear_target`. |
| `math.inc` | `vex_smul8`, `vex_smul7`, `vex_mult_begin`, `vex_muldiv`, `vex_shr6`, `vex_sext`. |
| `buffer.inc` | `vex_begin_frame`, `vex_end_frame`, `vex_clear_buffer`, `vex_clear_visible`. |
| `line.inc` | Vectors: `vex_draw_line`, `vex_line_core`, `vex_lines_flush`, line lists. |
| `clip.inc` | `vex_clip_line` (2D clipping). |
| `clip_edge.inc` | Rounded intersections shared by line and filled-triangle clipping. |
| `shape.inc` | Lists of vectors: `vex_draw_shape`. |
| `triangle.inc` | Filled triangles: `vex_draw_triangle`. |
| `tri_clip.inc` | Target-rectangle clipping and triangle fans for off-screen filled triangles. |
| `triangle_wire.inc` | Wireframe triangles: `vex_draw_triangle_wire`. |
| `strip.inc` | Filled triangle strips: `vex_draw_strip`, `vex_draw_strips_indexed`. |
| `strip_wire.inc` | Wireframe triangle strips: `vex_draw_strip_wire`. |
| `project.inc` | `vex_project`, `vex_project_verts`. |
| `near.inc` | The near plane for the wireframe 3D routines: facing, cutting and edges of what crosses it. |
| `strip3d.inc` | `vex_draw_strip3d_wire`: perspective strips. |
| `mesh.inc` | `vex_draw_mesh_wire`: perspective indexed meshes. |
| `mesh_shaded.s` | Optional `vex_draw_mesh_wire_shaded`: caller-supplied vertex intensities and color map. |
| `mesh_face_shaded.s` | Optional face intensities: average two front faces; front-only silhouettes and boundary edges. |
| `transform.inc` | `vex_transform`: a 3x3 matrix and translation applied to a vertex list on the VERA multiply-accumulate (~376 cycles a vertex); `vex_xf_rotate`: yaw-then-pitch matrix. |
| `video.inc` | Video setup and restore, the VSYNC interrupt, `vex_wait_vsync` (sleeps with `WAI`), `vex_flip`. |
| `sine.s`, `rows.s` | Modules holding only tables: `vex_sintab`, and the row addresses shared by buffer, line and triangle. |
| `gen_tables.py` | Generates the lookup tables (multiply, sine, row, slope, reciprocal and projection), one `build/tab_<group>.inc` per group, each assembled into the module that reads it, and `build/tables_const.inc`. |

Each module is **its own object** in `build/ottervex.lib`, so the linker takes only the
modules a program uses, and the ones those use: a 2D program leaves out the 3D code and
its arrays and tables, a program that draws no lines the line module and its records (about 8 KB). The modules share
zero-page variables, macros and vertex slots through the common header and the `.global`
declarations, with no runtime cost. Every label in the library starts with `vex_`:
public names, and internal ones (`vex_<area>_<name>`, e.g. `vex_line_core0`,
`vex_tri_slope`; the shared zero page is `vex_<name>`), which the modules export to
each other, so avoid the prefix in your own names. The C wrappers are in the same
`ottervex.lib`, one object per group (`build/c/c_<group>.o`), so a C program links only the
groups it calls; assembly programs link none of them.

## Using it

```
.include "vera.inc"             ; optional
.include "ottervex.inc"

        jsr vex_begin_frame
        ...                     ; set the vex_ variables, jsr the vex_ routines
        jsr vex_end_frame
```

```
make build/ottervex.lib
cl65 -t cx16 -C lib/cx16-ottervex-asm.cfg -u __EXEHDR__ --asm-include-dir lib/inc \
     -o build/GAME.PRG game.s build/ottervex.lib
```

The demos use a ready-made frame loop, `demos/asm/system.inc` (`draw_scene` and `animate`
callbacks, VSYNC, frame report); it is not part of the library. A program with its own
loop calls the library's video routines (`vex_init_video` and the others) or sets up the
display itself and calls `vex_begin_frame` / `vex_end_frame`.

Display: a 4bpp bitmap with 2× scaling, double buffered (by default at VRAM `$00000`
and `$0A000`; the program may choose, see the reference's VRAM layout), with a centred `VEX_SCREEN_W` × `VEX_SCREEN_H` window (default 180 × 240).

### Inputs for each routine

Coordinates are 16-bit signed unless noted. Counter-clockwise on screen is
front-facing, as in OpenGL; back-facing triangles are culled.

| Routine | Inputs |
|---|---|
| `vex_draw_line` | `vex_lx0`, `vex_ly0`, `vex_lx1`, `vex_ly1`, `vex_lcolor`; both ends on screen. |
| `vex_clip_line` | vertex slots Y and X; any position within ±16,383. |
| `vex_draw_shape` | `vex_shp` (shape data), `vex_scx`, `vex_scy`, `vex_sang`, `vex_sscale`, `vex_scolor`. Shape format: `.byte n, radius`, then `.word x, y` pairs, then path ops (`$80|i` move, `i` draw, `$FF` end). |
| `vex_draw_triangle` | `vex_tx/vex_txh`, `vex_ty/vex_tyh` (3 each), `vex_tcolor`; clipped, coordinates within +/-16,383. |
| `vex_draw_triangle_wire` | same inputs; clipped. |
| `vex_draw_strip`, `vex_draw_strip_wire` | `vex_strip_x/xh`, `vex_strip_y/yh`, `vex_strip_n` (≤ 48), `vex_strip_color`. |
| `vex_draw_strip3d_wire` | the above plus `vex_strip_z/zh`, camera space; near plane at `VEX_Z_NEAR`. |
| `vex_transform` | `vex_xf_m` (9 words, 8.8), `vex_xf_t` (3 words), `vex_xf_n`, `vex_xf_src` (six arrays: x/y/z low, high), `vex_xf_dst` (six array addresses; `vex_xf_dst_strip` for the strip arrays). |
| `vex_draw_mesh_wire` | `vex_strip_x/y/z` (≤ 248 vertices), `vex_mesh_nv`, `vex_mesh_nf`, `vex_mesh_faces`, `vex_mesh_ne`, `vex_mesh_edges`, `vex_mesh_color`. |
| `vex_draw_mesh_wire_shaded` | Same mesh inputs, plus `vex_mesh_shade` (vertex shades `0..15`, pointer 0 = off) and `vex_mesh_shade_map` (16 line colors). |
| `vex_draw_mesh_wire_face_shaded` | Same mesh inputs, plus `vex_mesh_face_shade` (face shades `0..15`, pointer 0 = off) and `vex_mesh_face_shade_map` (16 line colors). |

Line drawing is batched: routines that add several lines end with
`vex_lines_flush`. Lines and triangles are recorded per buffer so `vex_begin_frame` can
erase them by replaying (or the visible window can simply be cleared:
`vex_erase_mode`).

See `docs/` for how to use the library. `CHECKPOINT.md` records the design, measurements and known limitations in
detail.

## Using it from C

```
make build/ottervex.lib
cl65 -t cx16 -C lib/c/cx16-ottervex.cfg -O -I include -I build prog.c build/ottervex.lib
```

```c
#include "ottervex.h"
vex_init();
for (;;) { vex_begin_frame(); vex_line(10, 10, 170, 40, 0xDD); vex_end_frame(); vex_wait_vsync(); }
```

See `docs/c-guide.md`. The C demos are in `demos/c/` (`make run-minimal-c`,
`run-sprites-c`, `run-icosa-c`).

## Demos (`demos/`)

Assembly demos and their data are in `demos/asm/`, the C demos in `demos/c/`.

| Demo | Shows |
|---|---|
| `minimal.s` | One of each primitive: the smallest complete program (see `docs/getting-started.md`). |
| `sprites.s` | Drawing into a 64x64 and a 32x32 sprite, double-buffered, moving over the screen. |
| `main.s` | Tunnel, flying shapes, ship, filled and wireframe triangles. |
| `strips.s` | Filled twisting ribbon and wireframe tumbling ring (triangle strips). |
| `icosa.s` | Perspective icosahedron with near-plane clipping. |
| `teapot.s` | Wireframe Utah teapot mesh; optional depth-cued gray (`make run-teapot-shaded`) or face-lit gray (`make run-teapot-lit`); both also have `build-`, `bench-`, `gif-` targets. |
| `spaceship.s` | Optional imported OBJ spaceship: wireframe, depth-cued gray (`make run-spaceship-shaded`), face-lit gray (`make run-spaceship-lit`, import with `--normals`), or material-colored filled 3D (`make run-spaceship`, `make run-spaceship-filled SPACESHIP_OBJ=path/to/model.obj`; filled targets build a separate 8bpp library, see `docs/obj-converter.md`). |
| `spaceship-interactive.s` | Separate interactive 8bpp filled spaceship with brighter materials: held W/S pitch, A/D roll, Q/E yaw about ship-local axes; Escape exits (`make run-spaceship-interactive`). |
| `sputnik.s` | Optional Sputnik satellite OBJ/MTL/PNG, baking UV texture samples into flat shaded colors in a 120-row double-buffered 8bpp bitmap (no sprites or runtime texture mapping): `make run-sputnik SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj`. |
| `sputnik-clip.s` | The same filled satellite translated through all four target edges, completely outside and back in: `make run-sputnik-clip SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj` (also `build-`, `bench-`, `gif-sputnik-clip`). |
| `cube.s` | Filled, tumbling cube drawn into a double-buffered 64x64 sprite over a 320x240 display (`make run-cube`). |
| `sphere.s` | Filled red/white checkerboard sphere (26 vertices, 48 triangles) bouncing in a sprite over a tiled background (`make run-sphere`; the background is made by `gen_background.py`). |

The C ports `demos/c/minimal.c`, `sprites.c` and `icosa.c` draw the same frames as `minimal.s`,
`sprites.s` and `icosa.s` (the tests compare them pixel for pixel).

Demo data (in `demos/asm/`): `shapes.inc` (2D shapes), `gen_demo_tables.py` (the main demo's depth
tables), `gen_teapot.py` with `assets/teapot_bezier` (the teapot's mesh).
`assets/teapot_bezier` is the original Utah teapot patch data (Martin Newell,
Jim Blinn; file by Thomas V Thompson II, 2000); no licence is stated, so check
before redistributing it.

## Building

```
export PATH=~/cc65/bin:$PATH
make                    # bundled demos → build/*.PRG (optional spaceship needs an imported OBJ)
make run-cube | run-sphere | run-minimal | run-sprites | run-minimal-c | run-sprites-c | run-icosa-c | run | run-strips | run-icosa | run-teapot
make bench | bench-strips | bench-ring | bench-icosa | bench-teapot
make profile-xform | profile-mesh | profile-erase   # cycle-exact profiles over the emulator's MCP server
make profile-mesh-shaded                          # shade overhead and demo depth-cue cost
make profile-mesh-lit                             # face shade overhead and demo lighting cost
python3 tests/profile_sprites.py [--save NAME] [--compare NAME]   # cube/sphere frames, per stage
make gif | gif-sprites | gif-strips | gif-icosa | gif-teapot | gif-sphere
make run-spaceship | run-spaceship-filled    # after OBJ import; six-second runs
make run-spaceship-interactive              # held-key flight controls; Escape exits
make gif-spaceship | gif-spaceship-filled    # normal-speed, playback-retimed GIFs
make test               # all suites; make test TESTS=clip for a filter
make clean
```

The emulator is found through one setting, `X16EMU_DIR`: the emulator's repository folder
(`build/x16emu`, `build/rom.bin`, `testbench/`), default `../x16-emu-stable`. Give it on the make
command line (`make test X16EMU_DIR=~/dev/other-emu`) or in the environment; the Python tests and
profilers read the same variable (`tests/emulator.py`).

Options (`--asm-define`): `AUTOEXIT=n` quits after n VSYNCs and prints a report;
`SPIN_WAIT` waits for VSYNC in a counting loop (for `IDLE`) instead of sleeping with `WAI`; `GIFREC` drives the emulator's GIF recorder; `REDRAW` selects erase-by-redraw; `NO_RIBBON` (strips demo) draws the ring only.

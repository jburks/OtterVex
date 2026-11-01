# Reference

Every routine takes its arguments in fixed variables, not registers, and may
clobber A, X, Y and the library's zero-page scratch. All names the library makes visible
start with `vex_` (constants with `VEX_`); the declarations are in `lib/inc/ottervex.inc`. Multi-byte values are
little-endian. "On screen" means inside the current target's window: `0 <= x < SCREEN_W`, `0 <= y < SCREEN_H` for the screen, or the sprite's size when a [sprite is the target](#render-targets-sprites).
Colors are a palette index in both nibbles (`$77` = color 7).

- [Configuration](#configuration)
- [Frame control](#frame-control)
- [Render targets (sprites)](#render-targets-sprites)
- [Vectors (lines)](#vectors-lines)
- [Lists of vectors (shapes)](#lists-of-vectors-shapes)
- [Triangles](#triangles)
- [Triangle strips](#triangle-strips)
- [3D wireframes](#3d-wireframes)
- [Low-level line routines](#low-level-line-routines)
- [Arithmetic helpers](#arithmetic-helpers)
- [Tables](#tables)
- [Memory](#memory)
- [System layer](#system-layer)

## Configuration

Two kinds of setting. **Constants** that your program sees, defined by `ottervex.inc`:

| Name | Default | Meaning |
|---|---|---|
| `VEX_SCREEN_W` | 180 | Screen window width, at most 256. With the demos' frame loop, `(320 - VEX_SCREEN_W)` must also be a multiple of 4. |
| `VEX_SCREEN_H` | 240 | Screen window height, at most 240 (the bitmap has 240 rows). |
| `VEX_ERASE_FILL`, `VEX_ERASE_REDRAW` | 1, 0 | Values of `vex_erase_mode`. |
| `VEX_MAX_SHAPE_VERTS` | 32 | Vertices in a shape. |
| `VEX_MAX_STRIP` | 48 | Vertices in a triangle strip. |
| `VEX_MAX_VERTS` | 248 | Vertices in a mesh (the length of the `vex_strip_*` arrays). |
| `VEX_MAX_FACES` | 254 | Faces in a mesh. |
| `VEX_FOCAL`, `VEX_Z_NEAR`, `VEX_PROJ_SIZE` | 200, 32, 1024 | Perspective focal length, nearest visible z, and the limit on z. |

And the settings the **library is built with** (`make VEX_DEFINES='SCREEN_W=160
SCREEN_H=200 ERASE_MODE=0'`, passed to the assembler as `--asm-define`):

| Name | Default | Meaning |
|---|---|---|
| `SCREEN_W`, `SCREEN_H` | 180, 240 | The window the library clips to and erases. |
| `ERASE_MODE` | `ERASE_FILL` | Initial value of `vex_erase_mode`. |

A library built with other values needs the same `VEX_SCREEN_W` and `VEX_SCREEN_H`
defined (before including `ottervex.inc`) in the program; the sizes of the other
constants are fixed. The library exports the values it was built with, and the link
fails if a program disagrees ("ottervex.lib was built with a different SCREEN_W"). The
internal limits (`MAXREC = 255` line records per buffer, `MAXTRI = 32` triangle records
per buffer, `SPRREC = 64` line records for a sprite target) are in `lib/src/vex_config.inc`.

## Frame control

| Routine | Does |
|---|---|
| `vex_begin_frame` | Chooses the draw buffer from `vex_draw_base`, erases it according to `vex_erase_mode`, and empties its lists. |
| `vex_end_frame` | Records how many lines and triangles were drawn, for the next erase. |

| Variable | Meaning |
|---|---|
| `vex_draw_base` | VRAM high byte of the buffer being drawn: `$00` or `$A0`. Your frame loop toggles it when it flips. |
| `vex_erase_mode` | `VEX_ERASE_REDRAW` (0) or `VEX_ERASE_FILL` (1). May change at any time. |

`vex_clear_buffer` zeroes the whole draw buffer and `vex_clear_visible` only the visible
window; `vex_begin_frame` calls them, and you can too (for example at startup).

## Render targets (sprites)

By default everything is drawn into the screen buffer. These routines draw into a
4bpp **sprite image** instead: 32x32 or 64x64 pixels, anywhere in VRAM (16-byte
aligned; VERA itself wants 32). Every drawing routine above then works as usual,
with coordinates `0..size-1`, clipping to the sprite, and the projection centred on
it.

| In | |
|---|---|
| `vex_spr_addr` (3 bytes) | VRAM address of the image: low, middle, and bit 16 in bit 0 |
| `vex_spr_size` | 32 or 64 |

| Routine | Does |
|---|---|
| `vex_target_sprite` | Make the image at `vex_spr_addr` the target. Plots anything pending in the old target first. May be called again to move to another sprite. |
| `vex_target_screen` | Back to the screen buffer at `vex_draw_base` (`vex_begin_frame` does this too). |
| `vex_clear_target` | Blank the whole sprite (or the screen's window): 128 or 512 cache writes. |

```
        lda #<image
        sta vex_spr_addr
        lda #>image
        sta vex_spr_addr+1
        lda #^image
        sta vex_spr_addr+2
        lda #32
        sta vex_spr_size
        jsr vex_target_sprite
        jsr vex_clear_target
        ...                     ; draw
        jsr vex_target_screen
```

Sprite drawing is plotted at once and **not recorded**: `vex_begin_frame` does not
erase it, so call `vex_clear_target` before redrawing. The screen's own lines and
triangles are untouched, so you can switch to a sprite and back in the middle of a
frame. Pixels of colour 0 are transparent. Drawing into an image VERA is showing
tears; avoiding that (for example drawing into one image while showing another) is
up to the program. A program with its own set-up must call `vex_target_screen` once
before drawing (`demos/asm/system.inc` does, through `vex_init_video`).

## Vectors (lines)

### `vex_draw_line`

Draws one line and flushes.

| In | |
|---|---|
| `vex_lx0` (16-bit), `vex_ly0` (8-bit) | start |
| `vex_lx1` (16-bit), `vex_ly1` (8-bit) | end |
| `vex_lcolor` | color |

Both ends must be on screen. One call costs a batch (two FX mode switches), so
for more than a few lines use a shape, strip or mesh, or the
[low-level routines](#low-level-line-routines).

## Lists of vectors (shapes)

### `vex_draw_shape`

Draws a vertex list with a path, rotated, scaled and clipped, in one batch.

| In | |
|---|---|
| `vex_shp` (pointer) | the shape data |
| `vex_scx`, `vex_scy` (16-bit signed) | centre on screen; may be off screen |
| `vex_sang` | rotation, 256 = a full turn |
| `vex_sscale` | 0..127, where 127 = 1.0 |
| `vex_scolor` | color |

**Shape data:**

```
.byte n, r                          ; vertices (<= 32), bounding radius
.word x0, y0, x1, y1, ...           ; n signed 16-bit pairs, within -127..127
.byte op, op, ...                   ; path
.byte $FF                           ; end
```

A path op is `$80 | i` to *move* to vertex `i` (without drawing) or `i` to *draw*
a line to vertex `i`. Start with a move. Vertex values are in units where 127 =
127 pixels at scale 127. **`r` must be at least the largest distance of any
vertex from the origin**: the routine uses it to skip shapes that are entirely
off screen, and to skip the per-vertex on-screen tests for shapes that are
entirely on screen. A too-small `r` is a bug: the shape can be culled while still partly visible, or treated as entirely on screen and drawn without clipping near the edges.
Write negative values as `-40 & $FFFF` because ca65's `.word` rejects negatives.

## Triangles

Counter-clockwise on screen is front-facing; back-facing and zero-area
triangles draw nothing. Inputs are three vertices in arrays of 3:

| Variable | |
|---|---|
| `vex_tx`, `vex_txh` | x low and high bytes of vertices 0..2 |
| `vex_ty`, `vex_tyh` | y low and high bytes |
| `vex_tcolor` | color |

The high-byte arrays start at 0, so for on-screen points you can leave them
alone. If you write negative or large values you must also write the high bytes.

### `vex_draw_triangle`

Fills the triangle with the VERA FX polygon filler. **All three vertices must be
on screen** (inside the target's window, which is at most 256 pixels each way, so x and y are one byte). Pixels are filled when
their centre is inside the triangle (left edge in, right edge out).

### `vex_draw_triangle_wire`

Draws the outline of a front-facing triangle, clipped to the window. Vertices
within +/-1,023. The three edges are added to the line list and flushed.

## Triangle strips

| Variable | |
|---|---|
| `vex_strip_x`, `vex_strip_xh` | x low and high bytes, one per vertex |
| `vex_strip_y`, `vex_strip_yh` | y low and high bytes |
| `vex_strip_n` | number of vertices, at most 48 (at least 3 to draw anything) |
| `vex_strip_color` | color |

Triangle `i` is vertices `i, i+1, i+2`; odd triangles swap their first two (the
OpenGL rule), so a strip whose first triangle is counter-clockwise on screen is
front-facing throughout. These arrays are shared with 3D strips and meshes, so
write the high bytes whenever a coordinate is negative or above 255.

### `vex_draw_strip`

Fills the strip's triangles. Each drawn triangle must have all vertices on
screen, and the usual back-face rule applies per triangle.

### `vex_draw_strip_wire`

Draws the strip as a wireframe: each edge once, if any triangle containing it
faces front. Clipped; vertices within +/-1,023. One flush for the whole strip.

## 3D wireframes

Vertices are in camera space: `vex_strip_x`, `vex_strip_y` (as above) and
**`vex_strip_z`, `vex_strip_zh`**, 16-bit signed, z = depth ahead of the camera. Limits:
`|x|, |y|, |z| <= 1,023` and `Z_NEAR (32) <= z < PROJ_SIZE (1024)` for anything
visible. Vertices behind the near plane are legal; the library cuts at the plane.

### `vex_draw_strip3d_wire`

A strip (as above, `vex_strip_n` vertices, `vex_strip_color`) as a perspective wireframe.
Triangles wholly in front are culled by their winding on screen; triangles
crossing the near plane are cut, and the part in front decides; triangles wholly
behind are not drawn. Uses vertex slots `0..strip_n-1`, `NV0` and `NV1`.

### `vex_draw_mesh_wire`

A whole indexed mesh in one pass: each vertex is projected once, each face's
facing decided once, each edge drawn once if either adjacent face faces front,
then one flush.

| Variable | |
|---|---|
| `vex_strip_x/xh`, `vex_strip_y/yh`, `vex_strip_z/zh` | the vertices, at most 248 |
| `vex_mesh_nv` | vertex count |
| `vex_mesh_nf` | face count, at most 254 |
| `vex_mesh_faces` (pointer) | faces: 3 bytes each, vertex indices, counter-clockwise seen from outside |
| `vex_mesh_ne` (16-bit) | edge count |
| `vex_mesh_edges` (pointer) | edges: 4 bytes each: `a, b, f0, f1` |
| `vex_mesh_color` | color |

An edge joins vertices `a` and `b`; `f0` and `f1` are the indices of the faces on
its two sides, or `$FF` for none (an open edge). List each edge once; an edge listed twice is drawn twice.
`gen_teapot.py` builds this data from patches; `demos/asm/icosa.s` and `teapot.s`
use it. Pass pointers by storing the low byte then the high byte.

### `vex_project`

Projects one point. In: `vex_px3`, `vex_py3`, `vex_pz3` (16-bit signed camera space). Out:
`vex_prx`, `vex_pry` (16-bit screen position, which may be off screen). Needs `Z_NEAR <=
z < PROJ_SIZE` and `|x|, |y| < 2,048`. **Requires `mult_begin` first.** Accurate
to within 0.68 pixel of the true projection.

## Low-level line routines

For when you generate many lines yourself. The pattern: fill vertex slots, call
`vex_mult_begin` once, add lines, then `vex_lines_flush`.

| Routine | In | Does |
|---|---|---|
| `vex_mult_begin` | | Switch FX to multiplier mode. Required before `vex_line_core`, `vex_clip_line`, `vex_project`, `near_point`, `vex_muldiv`. A flush leaves FX in line mode, so call it again after every flush. |
| `vex_line_core` | Y, X = slots of two **on-screen** vertices; `vex_lcolor` | Adds the line to the current buffer's list. |
| `vex_clip_line` | Y, X = slots; `vex_lcolor` | Clips (+/-16,383), then adds the visible part. Uses `LV0`/`LV1` as scratch. |
| `vex_lines_flush` | | Plots all records added since the last flush. Call once per batch. |

Vertex slot `s` is `vex_vsxl,s` / `vex_vsxh,s` (x), `vex_vsy,s` / `vex_vsyh,s` (y; `vex_line_core`
reads only `vex_vsy`). Use slots below `VSLOTS` (248).

```
        jsr vex_mult_begin
        ; fill slots 0 and 1: vsxl/vsxh/vsy/vsyh
        lda #$DD
        sta vex_lcolor
        ldy #0
        ldx #1
        jsr vex_clip_line
        ...                     ; more lines
        jsr vex_lines_flush
```

The 255-record list limit applies: past it, the batch is flushed early and the
buffer is fully cleared next time.

## Arithmetic helpers

Public, and used by the library; handy in your own transforms.

| Routine | Does |
|---|---|
| `vex_smul8` | Signed `A * Y` -> `vex_phi:vex_plo` (quarter-square tables). Clobbers A, X, Y. |
| `vex_smul7` | `A = (A * Y) >> 7`, signed: scale by a factor where 127 = 1.0. |
| `vex_shr6` | `A:X = vex_phi:vex_plo >> 6`, signed (needs `|vex_phi:vex_plo| < $4000`). |
| `vex_sext` | Sign-extends A into A (low), X (high). |
| `vex_muldiv` | `vex_dd1:vex_dd0 = round(vex_cdv * vex_cn / vex_cdu)` using the FX multiplier. Needs `vex_mult_begin`. |

## Tables

One table is public:

| Name | Contents |
|---|---|
| `vex_sintab` | 256 entries, `round(127 * sin(2*pi*a/256))`, signed bytes; cosine is `vex_sintab[(a + 64) & 255]`. |

The library's other tables (quarter squares for `vex_smul8`, `y * 160` row addresses,
line slopes, reciprocals, and `round(VEX_FOCAL * 4096 / z)` for projection) are generated
by `lib/src/gen_tables.py` and are internal.

## Memory

The library takes about 8 KB of code, 5.7 KB of read-only tables, 1.5 KB of
initialized data (including the 1.5 KB strip input arrays) and 7.6 KB of
uninitialized buffers (line and triangle records, vertex slots) in main RAM, plus 68
bytes of zero page (segment `EXTZP`, `$A9-$EC` with `cx16-asm.cfg`). VRAM
`$00000-$136FF` is the two bitmaps and scratch.

## Video and the frame loop

The library's **video routines** set up the display for a frame loop:

| Routine | Does |
|---|---|
| `vex_save_state` | Remembers the video registers and palette. Call first. |
| `vex_init_video` | Sets up the two 320x240 4bpp buffers at VRAM `$00000` and `$0A000`, a `VEX_SCREEN_W` x `VEX_SCREEN_H` window, the demos' 16-color palette ([Colors](concepts.md#colors)) and the screen as the render target. |
| `vex_install_irq` | Chains a VSYNC handler to the KERNAL's that counts `vex_frames` (zero page). |
| `vex_wait_vsync` | Sleeps the CPU (`WAI`) until the next VSYNC. Needs interrupts enabled. |
| `vex_flip` | Shows the buffer just drawn and toggles `vex_draw_base`. |
| `vex_restore_state` | Puts the video state back and clears the screen. |

The demos' frame loop, `demos/asm/system.inc`, is not part of the library. It defines
`start`, the loop, and `elapsed` (VSYNCs since the previous frame, zero page),
`total`, `drawn` and `idle` (counters for timing and benchmarks; `idle` only counts with
`SPIN_WAIT`), and calls your `draw_scene` and `animate`. Build options
(`--asm-define`): `AUTOEXIT=n` quits after n VSYNCs and prints
`FRAMES DRAWN ... IN ... VSYNCS, IDLE ..., LINES ..., MAX ...`; `SPIN_WAIT` waits in a
counting loop; `GIFREC` starts and stops the emulator's GIF recorder; `REDRAW` selects
erase-by-redrawing. C programs use the video routines through [the C interface](c-guide.md).

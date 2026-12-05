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
- [Transforming vertices](#transforming-vertices)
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
| `VEX_BPP` | 4 | Bitmap depth: 4 or 8. Must match library `BPP`. |
| `VEX_ERASE_FILL`, `VEX_ERASE_REDRAW`, `VEX_ERASE_RECT`, `VEX_ERASE_AUTO` | 1, 0, 2, 3 | Values of `vex_erase_mode`. |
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
| `BPP` | 4 | Set to 8 for byte-per-pixel indexed bitmaps. Default height then becomes 120. |
| `ERASE_MODE` | `ERASE_FILL` | Initial value of `vex_erase_mode`. |

A library built with other values needs the same `VEX_BPP`, `VEX_SCREEN_W` and `VEX_SCREEN_H`
defined (before including `ottervex.inc`) in the program; the sizes of the other
constants are fixed. The library exports the values it was built with, and the link
fails if a program disagrees ("ottervex.lib was built with a different SCREEN_W"). The
internal limits (`MAXREC = 255` line records per buffer, `MAXTRI = 32` triangle records
per buffer, `SPRREC = 64` line records for a sprite target) are in `lib/src/vex_config.inc`.

For a separate indexed build, use
`make BUILD=build/indexed VEX_DEFINES='BPP=8' build/indexed/ottervex.lib`.
The 320-byte row stride supports a 120-row maximum window with the default
double-buffer addresses (`SCREEN_H` must be even, in 2..120). Each 8bpp buffer reserves one additional blank row for
the composer's phase at nonzero `VSTART` (`VEX_BUF_SIZE` = 38,720 at height 120).
The visible window is centered with `VSTART`/`VSTOP`; video shutdown restores
these limits and all 256 palette entries. The default multiplier scratch moves
from `$13600` to `$13800` in 8bpp to stay beyond the guard row.
Pass ordinary 0..255 palette indices
to color inputs, not duplicated nibbles. 4bpp sprite targets are supported only
in the default 4bpp build; `vex_target_sprite` returns `VEX_ERR_SIZE` in 8bpp.

## Frame control

| Routine | Does |
|---|---|
| `vex_begin_frame` | Chooses the draw buffer from `vex_draw_base`, erases it according to `vex_erase_mode`, and empties its lists. |
| `vex_end_frame` | Records how many lines and triangles were drawn, for the next erase. |

| Variable | Meaning |
|---|---|
| `vex_draw_base`, `vex_draw_bank` | The buffer being drawn: its VRAM address bits 15:8 (`$00` or `$A0` by default) and bit 16. `vex_flip` switches them between the two buffers. |
| `vex_erase_mode` | `VEX_ERASE_REDRAW` (0), `VEX_ERASE_FILL` (1), `VEX_ERASE_RECT` (2) or `VEX_ERASE_AUTO` (3). May change at any time (it takes effect at the next `vex_begin_frame`). |
| `vex_dirty_x0`, `vex_dirty_y0`, `vex_dirty_x1`, `vex_dirty_y1` | For `VEX_ERASE_RECT`: the rectangle (inclusive, window pixels) the current frame draws in. The whole window at `vex_begin_frame` (empty with `VEX_ERASE_AUTO`, where it is added to the tracked rectangle); set it during the frame; `vex_end_frame` keeps it for this buffer's next erase. See [Concepts: erasing](concepts.md#erasing). |

`vex_clear_buffer` zeroes the whole draw buffer and `vex_clear_visible` only the visible
window; `vex_begin_frame` calls them, and you can too (for example at startup).

## Render targets (sprites)

By default everything is drawn into the screen buffer. These routines draw into a
4bpp **sprite image** instead: 32x32 or 64x64 pixels, anywhere in VRAM at a 32-byte
aligned address, clear of the screen buffers and the scratch and below `$1F9C0`
(`vex_target_sprite` checks; VERA addresses sprite images in 32-byte units). Every drawing routine above then works as usual,
with coordinates `0..size-1`, clipping to the sprite, and the projection centred on
it.

| In | |
|---|---|
| `vex_spr_addr` (3 bytes) | VRAM address of the image: low, middle, and bit 16 in bit 0 |
| `vex_spr_size` | 32 or 64 |

| Routine | Does |
|---|---|
| `vex_target_sprite` | Make the image at `vex_spr_addr` the target. Plots anything pending in the old target first. May be called again to move to another sprite. Refuses (carry set, A = `VEX_ERR_ALIGN`, `VEX_ERR_SIZE`, `VEX_ERR_RANGE` or `VEX_ERR_OVERLAP`, and the target stays as it was) an image that is not 32-byte aligned, not 32 or 64 pixels, runs past `$1F9C0`, or overlaps a screen buffer or the scratch; carry clear when done. |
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
.byte n, r                          ; vertices (<= 32), bounding radius (0..255)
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
The radius is an unsigned byte: a vertex at `(127, 127)` needs 180. A shape may be
any length (the path is not limited to 256 bytes).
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

Fills the triangle with the VERA FX polygon filler. Coordinates must be within
**+/-16,383**. Entirely on-target triangles use the fast filler directly; off-target
triangles are clipped on the CPU against `[0,width] x [0,height]` and the resulting
polygon (at most seven vertices) is filled as a fan of at most five triangles.
The boundaries are the target's width and height, not its last pixel coordinates,
so the last column and row remain drawable, including a 256-pixel-wide target.

Intersections are rounded to integer coordinates using the same multiply/divide
helper as line clipping. This can move an edge slightly relative to the original
triangle; the fan uses the existing pixel-center, left-in/right-out fill rule.
Clockwise and zero-area inputs draw nothing. The input vertex arrays are preserved.
Each nondegenerate fan triangle consumes an erase record; the normal 32-record
overflow fallback still applies. Automatic erase tracks the clipped bounds.
Sprite targets use the same clipping but keep no erase records.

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

Fills the strip's triangles, clipping each to the target as for `vex_draw_triangle`.
Coordinates must be within +/-16,383; the usual back-face rule applies per triangle.

### `vex_draw_strips_indexed`

Fills many strips whose vertices are **vertex slots**, typically projected once by
[`vex_project_verts`](#vex_project_verts), each strip in its own colour, without copying
each strip into the strip arrays first.

| Variable | |
|---|---|
| `vex_istrip_n` | the number of strips |
| `vex_istrip_sizes` (pointer) | a table of each strip's vertex count (fewer than 3 draws nothing) |
| `vex_istrip_index` (pointer) | the slot numbers of all the strips' vertices, one strip after another; at most 256 entries in all |
| `vex_istrip_colors` (pointer) | a table of each strip's colour |

Triangles, clipping, the odd-triangle swap and back-face culling are those of
`vex_draw_strip`; coordinates must be within +/-16,383. The tables may be in banked RAM (see
[Memory](#memory)); the routine patches their addresses into itself. The cube and sphere
demos draw all their faces with one call.

### `vex_draw_strip_wire`

Draws the strip as a wireframe: each edge once, if any triangle containing it
faces front. Clipped; vertices within +/-1,023. One flush for the whole strip.

## Transforming vertices

### `vex_transform`

Applies a 3x3 matrix and a translation to a list of vertices on VERA's multiply-accumulate
multiplier, and writes the results where the 3D routines read their vertices:

```
out = floor((M * v) / 256) + t        for each vertex v = (x, y, z)
```

| In | |
|---|---|
| `vex_xf_m` (9 words) | the matrix **M**, row-major, 8.8 fixed point (256 = 1.0): `x' = m0 x + m1 y + m2 z`, `y' = m3 x + m4 y + m5 z`, `z' = m6 x + m7 y + m8 z`. Any matrix works (rotation, scale, shear). |
| `vex_xf_t` (3 words) | the translation, added after the matrix. |
| `vex_xf_n` | the number of vertices, 1 to `VEX_MAX_VERTS` (248). |
| `vex_xf_src` (pointer) | the source vertices: **six arrays of `vex_xf_n` bytes one after the other**: x low, x high, y low, y high, z low, z high. 16-bit signed. |
| `vex_xf_dst` (6 words) | the addresses of the six output arrays, same order (each its own array). `vex_xf_dst_strip` sets them to `vex_strip_x`, `vex_strip_xh`, `vex_strip_y`, ... so the result can go straight to `vex_draw_mesh_wire` or `vex_draw_strip3d_wire`. |

Results are 16-bit signed and must fit (no overflow check). The division by 256 rounds down,
which is a constant half-pixel bias on average, not noise. Entries 0..n-1 of the output arrays
are written and nothing else.

The cost is about **376 cycles per vertex** (nine multiply-accumulates, no software
multiplies) plus about 600 per call, against about 1,150 per vertex for the same
yaw-and-pitch done with `vex_smul7` as the older demos did: 2.2x faster for 12
vertices, 2.9x for 129 (see [Performance](performance.md)). Each call patches the matrix,
translation, addresses and count into the routine's own code (it lives in RAM), so
don't call it from an interrupt, and a program in ROM can't use it.

The routine leaves VERA in multiplier mode like `vex_mult_begin`; the 3D drawing routines
set it up themselves.


```
        jsr vex_xf_rotate               ; vex_xf_m = yaw, then pitch
        lda #<CAMZ                      ; translation (0, 0, CAMZ)
        sta vex_xf_t + 4
        lda #>CAMZ
        sta vex_xf_t + 5
        lda #N                          ; N vertices at my_vertices
        sta vex_xf_n
        lda #<my_vertices
        sta vex_xf_src
        lda #>my_vertices
        sta vex_xf_src + 1
        jsr vex_xf_dst_strip
        jsr vex_transform
```

### `vex_xf_rotate`

Sets `vex_xf_m` to a rotation about the vertical axis by `vex_xf_yaw`, then about the
horizontal axis by `vex_xf_pitch` (256 = a full turn):

```
x1 = x cos a + z sin a        z1 = z cos a - x sin a
y2 = y cos b - z1 sin b       z2 = y sin b + z1 cos b
```

It leaves `vex_xf_t` alone and costs about 800 cycles (a 16-bit sine table and four
products on the multiplier, rounded). With vertices of up to 127 in each coordinate the
result is within 2 pixels of exact rotation, usually well under 1.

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
use it. Pass pointers by storing the low byte then the high byte. The face and edge
tables may be in banked RAM (see [Memory](#memory)).

### `vex_draw_mesh_wire_shaded`

Optional module `mesh_shaded`, with the same mesh inputs, clipping, culling and
flush as `vex_draw_mesh_wire`. The original routine is unchanged and does not
link the shaded module.

| Additional input | Contract |
|---|---|
| `vex_mesh_shade` (pointer) | One byte per vertex, each in `0..15`; explicitly set to zero to disable shading |
| `vex_mesh_shade_map` (pointer) | 16 bytes mapping shade indices to line colors; required when shading is enabled |

Each visible edge uses `map[(shade[a] + shade[b]) >> 1]`, rounding down.
The shades belong to the original endpoints even when the line is clipped.
In 4bpp the map must duplicate the palette index in both nibbles (`$77`);
in 8bpp it holds the actual palette index. Both modes are tested. Reserve
palette index 0 for erasing: map every shade that can occur to a nonzero color.
The caller owns palette setup, depth cueing, lighting and hue selection.

Set both pointer bytes before calling, including the zero/off value; BSS is
not automatically initialized. A zero shade pointer delegates to the original
routine (13 extra cycles). Shade and map tables may be in the current RAM bank.
The enabled routine patches its own RAM code once per call, like
`vex_transform`: it is not reentrant and cannot execute from ROM.
There is no C wrapper for this optional entry point yet.

The demo helper in `demos/asm/wire_shading.inc` computes vertex depth shades for
a radius-100 model at camera depth 330 and installs entries 0..15 once after
video initialization, with FX nibble writes disabled during palette programming.
Both video modes save and restore every entry it changes.

### `vex_draw_mesh_wire_face_shaded`

Optional module `mesh_face_shaded`, using the same mesh inputs and color-byte
format as the vertex-shaded routine:

| Additional input | Contract |
|---|---|
| `vex_mesh_face_shade` (pointer) | One shade byte `0..15` per face, indexed like `vex_mesh_faces`; pointer 0 disables shading |
| `vex_mesh_face_shade_map` (pointer) | 16 bytes mapping shades to line colors; required when shading is enabled |

For each edge, after the mesh's normal facing test:

- Both adjacent faces front-facing: use `map[(shade[f0] + shade[f1]) >> 1]`.
- Only one front-facing: use that face's shade, without averaging with the back face.
- Boundary (`$FF` on either side): use the actual front-facing face.
- Neither front-facing: draw nothing.

No shade entry for `$FF` is required or read. The facing decisions include
near-plane cutting; screen/near-clipped lines retain their face-derived color.
The core consumes intensities only and knows nothing about lights, normals or
materials. It does not combine face shading with vertex depth cueing.

Explicitly initialize both pointer bytes. Off delegates to `vex_draw_mesh_wire`
with 13 extra cycles; the original and vertex-shaded entry points are unchanged.
The enabled routine patches RAM code, is not reentrant, and has no C wrapper.
Tables can reside in the current RAM bank. Use nonzero mapped colors for visible
edges in either 4bpp or 8bpp.

`demos/asm/wire_lighting.inc` is demo policy, not library lighting. It uses
generated object-space normals (signed 16-bit x/y/z low/high arrays, scaled to
127) and the frame's rotation matrix. A camera headlight `(0,0,-256)` becomes
the negative third row of `vex_xf_m` in object space, computed once per frame.
One three-term VERA multiply-accumulate per face gives
`I = clamp(floor(dot(normal, light) / 256), 0, 127)` and
`shade = 3 + floor(12 * I / 127)`. Normals are never rotated per edge or face.
The helper supports 1..254 faces and leaves camera vertices and the matrix intact.
Palette setup remains the one-time shared gray/hue ramp.

### `vex_project`

Projects one point. In: `vex_px3`, `vex_py3`, `vex_pz3` (16-bit signed camera space). Out:
`vex_prx`, `vex_pry` (16-bit screen position, which may be off screen). Needs `Z_NEAR <=
z < PROJ_SIZE` and `|x|, |y| < 2,048`. **Requires `vex_mult_begin` first.** Accurate
to within 0.68 pixel of the true projection.

### `vex_project_verts`

Projects a whole array of camera-space vertices at once, the way `vex_draw_mesh_wire` and
`vex_draw_strip3d_wire` do internally: about **262 cycles a vertex**, against about 400 for a
`vex_project` call with its argument and result copying. Use it when you draw filled triangles
or strips from 3D vertices yourself.

| | |
|---|---|
| In | X = the vertex count (0 to `VEX_MAX_VERTS`); the vertices in `vex_strip_x/xh`, `vex_strip_y/yh`, `vex_strip_z/zh` (camera space, as from `vex_transform` with `vex_xf_dst_strip`). |
| Out | For each vertex `i`: `vex_vfront,i` = `$80` if it is in front of the near plane (`VEX_Z_NEAR <= z`), else 0; if in front, its screen position in vertex slot `i` (`vex_vsxl/vex_vsxh` x, `vex_vsy/vex_vsyh` y, 16-bit, possibly off the target) and `vex_von,i` = 1 if it is on the target, else 0. A vertex behind the plane has `vex_vfront` and `vex_von` 0 and its slot is not written. |
| Needs | `vex_mult_begin` first (the multiplier). Projection is centred on the current target (the screen window's centre, or a sprite's). Depth below `VEX_PROJ_SIZE` (1,024) and `|x|, |y| < 2,048`, as for `vex_project`; there is no far plane, and depths of 1,024 or more give garbage. |
| Clobbers | A, X, Y, the library's zero-page scratch, and the vertex arrays are left as they were. |

The slots keep their values until something else uses them: the filled `vex_draw_strip` and
`vex_draw_triangle` do not (they read `vex_strip_x` ... and `vex_tx` ...), so a program can
project its vertex pool once and then gather each face from the slots into the strip arrays
(see `demos/asm/sphere.s`). Line drawing does use slots (`vex_draw_shape`, the strip and mesh
wireframes, `vex_draw_line` and `vex_draw_triangle_wire` use slots `0..n-1` or the reserved
slots), so project again after drawing lines. Filled triangles are clipped to the target,
but not in camera space: check `vex_vfront` and keep depths below `VEX_PROJ_SIZE`
before filling. Near-plane clipping of filled 3D faces is not provided yet.

## Low-level line routines

For when you generate many lines yourself. The pattern: fill vertex slots, call
`vex_mult_begin` once, add lines, then `vex_lines_flush`.

| Routine | In | Does |
|---|---|---|
| `vex_mult_begin` | | Switch FX to multiplier mode. Required before `vex_line_core`, `vex_clip_line`, `vex_project`, `vex_muldiv`, and the near-plane clipping inside the 3D routines. A flush leaves FX in line mode, so call it again after every flush. |
| `vex_line_core` | Y, X = slots of two **on-screen** vertices; `vex_lcolor` | Adds the line to the current buffer's list. |
| `vex_clip_line` | Y, X = slots; `vex_lcolor` | Clips (+/-16,383), then adds the visible part. Uses `LV0`/`LV1` as scratch. |
| `vex_lines_flush` | | Plots all records added since the last flush. Call once per batch. |

Vertex slot `s` is `vex_vsxl,s` / `vex_vsxh,s` (x), `vex_vsy,s` / `vex_vsyh,s` (y). `vex_line_core`
reads only `vex_vsxl` and `vex_vsy`: both ends are on the target, so x and y are single bytes (a
window is at most 256 pixels each way) and the high bytes are not looked at. `vex_clip_line` uses them. Use slots below `VSLOTS` (248).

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
| `vex_muldiv` | `vex_dd1:vex_dd0 = round(vex_cdv * vex_cn / vex_cdu)` using the FX multiplier. Needs `vex_mult_begin`; nonnegative operands below 32768, positive divisor, and a quotient fitting 16 bits. |

## Tables

One table is public:

| Name | Contents |
|---|---|
| `vex_sintab` | 256 entries, `round(127 * sin(2*pi*a/256))`, signed bytes; cosine is `vex_sintab[(a + 64) & 255]`. |

The library's other tables (quarter squares for `vex_smul8`, `y * 160` row addresses,
line slopes, reciprocals, and `round(VEX_FOCAL * 4096 / z)` for projection) are generated
by `lib/src/gen_tables.py` and are internal.

## Memory

The library is linked module by module: a program gets only the modules whose routines
it calls, and the ones those call. Every program links `core`, `video`, `target`, `clear`
and `rows` (about 1.9 KB). The others, with their size in main RAM (code, tables, data and
buffers together):

| Module | Size | Linked by |
|---|---|---|
| `line` | 8.1 KB (5.1 KB of it line records) | `vex_draw_line`, shapes, wireframes, clipping |
| `project` | 2.9 KB (2.5 KB projection tables) | `vex_project`, `vex_project_verts`, all 3D drawing |
| `triangle` | 2.8 KB | filled triangles and strips |
| `tri_clip` | 0.6 KB | filled triangles and strips (off-target polygon clipping) |
| `clip_edge` | 0.2 KB | rounded intersections for line and filled-triangle clipping |
| `clip` | 0.3 KB | clipped lines |
| `transform` | 1.7 KB | `vex_transform`, `vex_xf_rotate` |
| `stripdata` | 1.7 KB (the strip and mesh vertex arrays) | strips, meshes, transform, projection |
| `vertex` | 1.5 KB (vertex slots) | every drawing routine |
| `plot` | 1.4 KB | lines and filled triangles |
| `math` | 1.3 KB (multiply tables) | most drawing routines |
| `mesh` | 0.9 KB | `vex_draw_mesh_wire` |
| `shape`, `near`, `buffer`, `strip` | 0.4-0.6 KB each | shapes; 3D wireframes; `vex_begin_frame`/`vex_end_frame`; filled strips |
| `sine`, `strip_wire`, `strip3d`, `triangle_wire` | 0.1-0.3 KB each | `vex_sintab`; the wireframe strip and triangle routines |

All engine objects together occupy about 28.5 KiB before linker padding; programs
link only the subset they use. For example, after clipping was added the minimal
demo (lines, triangles, a shape) ends at `$5CE8` in main RAM.
C programs link the wrappers in the same way, one group per object. The
library's zero page is 70 bytes (segment `EXTZP`, `$A9-$EE` with
`lib/cx16-ottervex-asm.cfg` or `cx16-asm.cfg`). The hot arrays and tables are
page-aligned when the linker configuration aligns `RODATA`, `DATA` and `BSS` (the
library's configurations do): that keeps indexed reads from crossing pages, at the cost of
some padding between modules. In VRAM the library uses the two bitmaps and the scratch,
by default `$00000-$136FF` ([The VRAM layout](#the-vram-layout)).

**Data in banked RAM.** The library never changes the RAM bank (`$00`). Data it reads
through a pointer - mesh faces and edges (`vex_mesh_faces`, `vex_mesh_edges`), the source
arrays of `vex_transform` (`vex_xf_src`), shapes (`vex_shp`) - may therefore be in banked RAM
(`$A000-$BFFF`), provided that its bank is selected when the routine is called and that no
table crosses `$BFFF` into the next bank. (The test suite keeps its own tables there, in
bank 1.) Arrays the library reads or writes by name (`vex_strip_x` ..., the `vex_xf_dst`
outputs of `vex_transform` if they are in banked RAM) follow the same rule. If your
interrupt handler switches banks, it must put the RAM bank back before returning.

## Video and the frame loop

The library's **video routines** set up the display for a frame loop:

| Routine | Does |
|---|---|
| `vex_save_state` | Remembers the video registers and palette. Call first. |
| `vex_check_vram` | Checks the VRAM layout ([below](#the-vram-layout)): carry clear if usable, else carry set and A = the error. |
| `vex_init_video` | Checks the VRAM layout (refusing it as `vex_check_vram` does, changing nothing), then clears the two configured bitmap buffers, centers a `VEX_SCREEN_W` x `VEX_SCREEN_H` window, installs the demos' first 16 palette entries ([Colors](concepts.md#colors)) and selects the screen as the render target. Establishes the library's state whatever memory held before. Call before any other drawing routine. |
| `vex_install_irq` | Chains a VSYNC handler to the KERNAL's that counts `vex_frames` (zero page). |
| `vex_wait_vsync` | Sleeps the CPU (`WAI`) until the next VSYNC. Needs interrupts enabled. |
| `vex_flip` | Shows the buffer just drawn and switches `vex_draw_base`/`vex_draw_bank` to the other one. |
| `vex_restore_state` | Puts the video state back and clears the screen. |

### The VRAM layout

The two screen buffers and the multiplier scratch go wherever the program puts them,
set before `vex_init_video` as 17-bit addresses, three bytes each (low, middle, bit 16):

| Variable | Default | Requirement |
|---|---|---|
| `vex_buf0_addr` | `$00000` | 2 KB aligned (VERA's bitmap base); `VEX_BUF_SIZE` bytes (38,400 in 4bpp; 38,720 at 120 rows in 8bpp) |
| `vex_buf1_addr` | `$0A000` | the same |
| `vex_scratch_addr` | `$13600` (4bpp), `$13800` (8bpp) | 256-byte aligned; 4 bytes |

All three must end at or below `VEX_VRAM_LIMIT` (`$1F9C0`, where VERA's sound, palette
and sprite attributes start) and must not overlap. `vex_init_video` (and
`vex_check_vram`) refuse a layout that breaks a rule with carry set and A =
`VEX_ERR_ALIGN`, `VEX_ERR_RANGE` or `VEX_ERR_OVERLAP`, and change nothing. Change the
layout only before `vex_init_video`; a buffer may cross `$10000`, and either may sit
in bank 1 (for example `$16000`, which ends at `$1F600`). Sprite images are checked
against this layout by `vex_target_sprite`.

```
        lda #<$16000            ; buffer 1 at $16000: frees $0A000-$135FF for sprites
        sta vex_buf1_addr
        lda #>$16000
        sta vex_buf1_addr+1
        lda #^$16000
        sta vex_buf1_addr+2
        jsr vex_init_video
        bcs bad_layout          ; A = VEX_ERR_...
```

The demos' frame loop, `demos/asm/system.inc`, is not part of the library. It defines
`start`, the loop, and `elapsed` (VSYNCs since the previous frame, zero page),
`total`, `drawn` and `idle` (counters for timing and benchmarks; `idle` only counts with
`SPIN_WAIT`), and calls your `draw_scene` and `animate`. Build options
(`--asm-define`): `AUTOEXIT=n` quits after n VSYNCs and prints
`FRAMES DRAWN ... IN ... VSYNCS, IDLE ..., LINES ..., MAX ...`; `SPIN_WAIT` waits in a
counting loop; `GIFREC` starts and stops the emulator's GIF recorder; `REDRAW` selects
erase-by-redrawing. C programs use the video routines through [the C interface](c-guide.md).

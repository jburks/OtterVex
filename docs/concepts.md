# Concepts

## The display

The library draws into a **320x240, 4 bits-per-pixel bitmap** on VERA layer 0,
shown at 2x scale. Rows are 160 bytes wide. A centred window of `SCREEN_W` x
`SCREEN_H` pixels (default **180 x 240**) is what the monitor shows; the rest is
black. All coordinates are in window pixels: `(0,0)` is the top-left corner of
the visible window, x grows right, y grows **down**.

Two bitmap buffers live in VRAM at `$00000` and `$0A000`. One is on screen while
you draw into the other; `vex_flip` swaps them on VSYNC. A few bytes of scratch at
VRAM `$13600`, just past the second buffer, receive multiplier results. Keep your
own VRAM use out of `$00000-$136FF` (the buffers and the scratch) and away from
the palette and VERA's own areas at the top.

Drawing uses VERA FX: lines through the line helper, filled triangles through
the polygon filler, and arithmetic through the multiplier. The library therefore
owns VERA's FX registers and ADDR0/ADDR1 while it runs; don't leave them in a
state you depend on across a call. It also changes `DCSEL`; the system layer
leaves it at 2.

## Render targets

Drawing goes to the current **target**: the screen buffer, or a 32x32 or 64x64
**sprite image** (`vex_target_sprite`, then `vex_target_screen` to return). A sprite image is
an ordinary 4bpp bitmap in VRAM whose rows are 16 or 32 bytes long, so the same line
and polygon hardware draws into it. In a sprite target the window is the sprite:
coordinates run `0..size-1`, clipping is to the sprite, and projection is centred on
it. Windows are at most 256 pixels each way.

Sprite drawing is plotted immediately and not recorded, so `vex_begin_frame` does not
erase it; clear the image yourself (`vex_clear_target`) before redrawing. The screen's
lists are kept separately, so you can draw a sprite in the middle of a frame.

## Frames

A frame is:

1. `vex_begin_frame`: choose the draw buffer, erase what was in it, reset the lists.
2. Your drawing calls.
3. `vex_end_frame`: remember what was drawn into this buffer.
4. Wait for VSYNC and `vex_flip`.

The drawing routines do not touch the screen directly. Lines are first turned
into compact **records**, and a batch of records is then plotted in one go
(`vex_lines_flush`). That is why drawing is fast, and it explains the erase and
overflow rules below. Routines that draw several lines (shapes, strips, meshes,
wireframe triangles) flush for you. A bare `vex_line_core` or `vex_clip_line` does not:
call `vex_lines_flush` afterwards.

## Erasing

`vex_begin_frame` erases the draw buffer one of two ways, selected by the byte
`vex_erase_mode`, which you may change at any time:

| Mode | How | Cost |
|---|---|---|
| `ERASE_FILL` (default) | Clear the visible window with 32-bit cache writes. | About 30,000 cycles per frame, whatever was drawn. |
| `ERASE_REDRAW` | Replay the lines and triangles drawn into this buffer two frames ago, in color 0. | Proportional to what was drawn. |

`ERASE_FILL` is best for busy scenes; `ERASE_REDRAW` for sparse ones. Both read
the same lists, so switching never leaves debris.

Each buffer's lists hold at most **255 line records** and **32 filled-triangle
records**. If a frame exceeds either, the excess still draws, but that buffer is
fully cleared next time instead of being replayed. Nothing is lost, but the
`ERASE_REDRAW` saving is.

The library erases only what it drew. Anything you write into the bitmap
yourself is not erased by `ERASE_REDRAW` (it is by `ERASE_FILL`).

## Colors

A color is one byte holding the **palette index in both nibbles**: color 7 is
`$77`, color 13 is `$DD`. Every routine takes colors this way (`vex_lcolor`,
`vex_tcolor`, `vex_scolor`, `vex_strip_color`, `vex_mesh_color`). Color 0 is the background;
drawing in color 0 erases.

`vex_init_video` loads a 16-entry palette, the demos':

| Index | Color | Index | Color |
|---|---|---|---|
| 0 | black | 8 | yellow |
| 1-7 | blue-to-white gradient | 9 | red |
| 10 | green | 11 | magenta |
| 12 | orange | 13 | white |
| 14 | grey | 15 | dark grey |

To use other colors, write your own palette (VRAM `$1FA00`, two bytes per entry) after
`vex_init_video`, or edit the `palette` table in `lib/src/video.inc` and rebuild the library.

## Coordinates and clipping

Positions are 16-bit signed. A point is **on screen** if
`0 <= x < SCREEN_W` and `0 <= y < SCREEN_H` (for a sprite target, its size).

| Primitive | Off-screen handling |
|---|---|
| `vex_draw_line` | Both ends must be on screen. |
| `vex_clip_line` and everything built on it | Clipped exactly to the window (Cohen-Sutherland with exact crossing points). Coordinates within +/-16,383. |
| `vex_draw_shape` | Clipped; shapes entirely off screen are skipped quickly. |
| `vex_draw_triangle`, `vex_draw_strip` (filled) | **All vertices must be on screen.** There is no filled-triangle clipping. |
| `vex_draw_triangle_wire`, `vex_draw_strip_wire` | Clipped. Vertices within +/-1,023. |
| 3D routines | Clipped at the near plane, then to the window. |

## Facing and culling

Triangles follow the OpenGL convention: **counter-clockwise on screen is the
front face**. A clockwise (or zero-area) triangle is back-facing and is **not
drawn**. Remember y grows downward: a triangle listed top, bottom-left,
bottom-right is counter-clockwise on screen.

To show both sides of an object, draw it twice with the vertex order reversed
(swap two vertices): exactly one of the two copies faces front. The ribbon and
ring in `demos/asm/strips.s` do this.

Filled triangles are rasterized with the OpenGL fill rule (pixel centers inside
the triangle, left edge in, right edge out), so triangles sharing an edge neither
overlap nor leave gaps.

## Triangle strips

A strip of `n` vertices forms triangles `(i, i+1, i+2)` for `i = 0..n-3`. As in
OpenGL, **odd triangles swap their first two vertices** (`(i+1, i, i+2)`) so
every triangle keeps the winding of the first. Author the strip so that its first
triangle is counter-clockwise on screen.

In wireframe, each edge of the strip is drawn **once**, if any triangle that
contains it faces front.

## 3D

The library does not own a camera or a matrix stack. You transform your object
into **camera space** (x right, y down, z = depth ahead of the camera, 16-bit
signed) and the library does the rest:

- **Projection:** `screen = centre + coordinate * FOCAL / z`, with `FOCAL = 200`
  and the centre at the middle of the window. It uses a reciprocal table and one
  multiply.
- **Near plane:** `z = Z_NEAR` (32). Edges and triangles crossing it are cut in
  3D before projection, so objects can pass through the camera without artifacts.
- **Depth range:** `Z_NEAR <= z < PROJ_SIZE` (32 to 1,023). There is no far
  plane; anything deeper is out of range, so keep objects nearer.
- **Size limits:** `|x|, |y|, |z| <= 1,023` for strips and meshes.
- **Hidden lines:** back-face culling only. Convex objects look right; concave
  ones show edges that a solid render would hide.

A **mesh** is indexed: vertices once, then faces (three vertex indices,
counter-clockwise seen from outside) and edges (two vertex indices plus the two
faces that share the edge). An edge is drawn if either of its faces faces front.
`gen_teapot.py` in `demos/` shows how to produce this data from a model.

## Vertex slots

Internally every drawing routine works on **vertex slots**: arrays `vex_vsxl/vex_vsxh`
(x), `vex_vsy/vex_vsyh` (y), `von` (on-screen flag) and `vfront` (3D). Slots `0..247`
(`VEX_MAX_VERTS-1`) are for shapes, strips and meshes, which use as many as they have
vertices. Slots `248` and up are reserved: `LV0/LV1` for `vex_draw_line`, `TV0-TV2`
for `vex_draw_triangle_wire`, `NV0/NV1` for near-plane crossing points. If you call
`vex_line_core` or `vex_clip_line` yourself, you fill two slots and pass their numbers in
Y and X (see the [Reference](reference.md#low-level-line-routines)).

## Zero page and name clashes

The library uses 68 bytes of zero page (segment `EXTZP`, mapped to `$A9-$EC` by
`cx16-asm.cfg`), so the low zero page is yours. Name clashes cannot happen: the
library is a linked object that exports only names starting with `vex_` (and `VEX_`
for the constants in `ottervex.inc`), and its own variables and labels (`t`, `cur`,
`ln`, `strip_n`...) are invisible to your program. All library routines are free to
clobber A, X and Y unless the reference says otherwise.

# Using the library from C

The library can be called from C programs built with cc65 (`cl65 -t cx16`). The C
interface is a thin layer over the assembly routines, so the drawing runs at the same
speed; only the calls and any per-frame arithmetic you write in C cost extra (see
[Performance](#performance)).

- [What you need](#what-you-need)
- [A first program](#a-first-program)
- [Building](#building)
- [The frame](#the-frame)
- [Drawing](#drawing)
- [Data: shapes, strips and meshes](#data-shapes-strips-and-meshes)
- [Transforming vertices](#transforming-vertices)
- [Drawing into sprites](#drawing-into-sprites)
- [Rules](#rules)
- [Configuration](#configuration)
- [Performance](#performance)

## What you need

| File | What it is |
|---|---|
| `include/ottervex.h` | The declarations. Include this. |
| `build/ottervex_config.h` | Generated constants (`VEX_SCREEN_W` ...). Needs `-I build`. |
| `build/ottervex.lib` | The library (`make build/ottervex.lib`): the engine, shared with assembly programs, and the C wrappers, which only C programs link. |
| `lib/c/cx16-ottervex.cfg` | The linker configuration to use instead of cc65's `cx16.cfg` (upper zero page for the library; page-aligned data, see [Getting started](getting-started.md)). |

The library keeps its zero-page variables (70 bytes) in the upper zero page,
`$A9`-`$EE`, which BASIC would use and a C program does not; cc65's own `cx16.cfg`
gives the C runtime and your program the rest of the zero page, which is why the
configuration differs. Nothing else is different: the program starts, runs and
returns to BASIC as usual.

## A first program

`demos/c/minimal.c` is the same scene as `demos/asm/minimal.s`:

```c
#include <cbm.h>
#include "ottervex.h"

static const VEX_SHAPE(4, 8) box = {
    4, 60,                                      /* vertices, bounding radius */
    { -40, -40,  40, -40,  40, 40,  -40, 40 },
    { VEX_MOVE(0), 1, 2, 3, 0, VEX_MOVE(2), 0, VEX_END }
};

int main(void)
{
    unsigned char angle = 0, elapsed;

    vex_init();
    do {
        vex_begin_frame();
        vex_line(10, 10, 170, 40, 0xDD);                    /* white */
        vex_triangle(90, 60, 50, 110, 130, 110, 0x99);      /* red, filled */
        vex_triangle_wire(90, 120, 50, 170, 130, 170, 0xAA);/* green, outline */
        vex_shape(&box, 90, 190, angle, 127, 0xCC);         /* orange */
        vex_end_frame();
        elapsed = vex_wait_vsync();
        angle += 2 * elapsed;
    } while (!cbm_k_getin());
    vex_shutdown();
    return 0;
}
```

## Building

```
export PATH=~/cc65/bin:$PATH
make build/ottervex.lib
cl65 -t cx16 -C lib/c/cx16-ottervex.cfg -O -I include -I build \
     -o build/MYPROG.PRG myprog.c build/ottervex.lib
x16emu -prg build/MYPROG.PRG -run
```

`make` also builds the C demos (`build/CMINIMAL.PRG`, `CSPRITES.PRG`, `CICOSA.PRG`);
`make run-minimal-c`, `run-sprites-c` and `run-icosa-c` run them.

## The frame

Every frame is `vex_begin_frame`, your drawing, `vex_end_frame`, then
`vex_wait_vsync`:

| Function | Does |
|---|---|
| `vex_set_vram(buf0, buf1, scratch)` | Optional, before `vex_init`: the VRAM addresses of the two screen buffers (2 KB aligned, `VEX_BUF_SIZE` bytes each; defaults `0x00000`, `0x0A000`) and the multiplier scratch (256-byte aligned, 4 bytes; default `0x13600`), ending at or below `VEX_VRAM_LIMIT` and not overlapping. Returns 0, or `VEX_ERR_ALIGN`, `VEX_ERR_RANGE` or `VEX_ERR_OVERLAP` (the layout is then unchanged). |
| `vex_init()` | Sets up the display (two 320x240 4bpp buffers, the palette) and the VSYNC counter. Call first. Returns 0 (or a `VEX_ERR_*` code, doing nothing, if the layout is unusable). |
| `vex_shutdown()` | Restores the display. Call before returning from `main`. |
| `vex_begin_frame()` | Erases what was last drawn into this buffer. |
| `vex_end_frame()` | Finishes the frame's drawing. |
| `vex_wait_vsync()` | Sleeps the CPU until VSYNC, shows the frame, and returns the VSYNCs since the last call (1 at 60 fps, 2 at 30 fps...): use it to keep animation speed constant. |
| `vex_flip()` | Shows the frame without waiting, for your own pacing. |
| `vex_set_erase_mode(m)` | `VEX_ERASE_FILL` (the default), `VEX_ERASE_REDRAW`, `VEX_ERASE_RECT` or `VEX_ERASE_AUTO` (the library tracks what is drawn and clears only that; `demos/c/icosa.c` uses it): see [Concepts](concepts.md#erasing). |
| `vex_set_dirty_rect(x0, y0, x1, y1)` | With `VEX_ERASE_RECT`: the rectangle (inclusive, window pixels) this frame draws in, which is all that is cleared when this buffer is next erased. Call any time before `vex_end_frame`; a frame that does not is cleared completely. |

## Drawing

Colours are palette indices in both nibbles: `0xDD` is colour 13. The screen is
`VEX_SCREEN_W` x `VEX_SCREEN_H` (180 x 240), origin top left, and counter-clockwise on
screen is front-facing. The exact limits are the same as the assembly routines'; see
the [Reference](reference.md).

| Function | Draws | Limits |
|---|---|---|
| `vex_line(x0, y0, x1, y1, c)` | A line. | Both ends on screen. |
| `vex_triangle(x0, y0, x1, y1, x2, y2, c)` | A filled triangle. | Clipped; signed `int` coordinates within +/-16,383. |
| `vex_triangle_wire(x0, y0, x1, y1, x2, y2, c)` | An outline, if front-facing. | Clipped; within +/-1023. |
| `vex_shape(&shape, x, y, angle, scale, c)` | A vertex list, rotated (256 = a turn), scaled (127 = 1.0) and clipped. | Centre may be off screen. |
| `vex_strip(n, c)` | A filled triangle strip. | Clipped; coordinates within +/-16,383. |
| `vex_strip_wire(n, c)` | A strip as a wireframe, each edge once. | Clipped. |
| `vex_strip3d_wire(n, c)` | A strip in camera space, with perspective. | `VEX_Z_NEAR <= z < VEX_PROJ_SIZE`, cut at the near plane. |
| `vex_mesh_wire(&mesh, c)` | A whole indexed mesh in one pass. | See below. |

## Data: shapes, strips and meshes

`vex_triangle` now takes signed `int` coordinates rather than unsigned bytes.
Existing source calls still work, but rebuild callers against the updated header
and library: the C calling convention has changed. Entirely on-target triangles
retain the fast path; clipped triangles can produce up to five erase records.

**Shapes** are declared with `VEX_SHAPE(vertices, path length)`; the box above has
4 vertices and an 8-op path. The path starts with a move: `VEX_MOVE(i)` moves to
vertex `i`, a plain `i` draws a line to it, `VEX_END` ends it. The radius must be at
least the largest distance of a vertex from the origin; too small a radius makes a
partly visible shape disappear.

**Strips and meshes** take their vertices from arrays, one entry per vertex. Fill
them with `vex_vertex2(i, x, y)` (2D) or `vex_vertex3(i, x, y, z)` (3D, camera
space), then draw:

```c
for (i = 0; i < 6; ++i) {
    vex_vertex3(i, x[i], y[i], z[i]);
}
vex_strip3d_wire(6, 0x77);
```

(The arrays themselves, `vex_strip_x`, `vex_strip_xh` and so on, are also public
if you would rather fill them directly; negative or large values need the high
bytes.) A mesh is a `struct vex_mesh` pointing at the faces (3 vertex indices
each, counter-clockwise seen from outside) and the edges (4 bytes each: two vertex
indices, then the faces on either side, `0xFF` for none):

```c
static const unsigned char faces[] = { 0, 3, 2,  0, 1, 3, ... };
static const unsigned char edges[] = { 0, 1, 1, 5,  0, 2, 0, 9, ... };
static const struct vex_mesh cube = { 8, 12, 12, faces, edges };  /* nv, nf, ne */

... vex_vertex3 for each of the 8 vertices ...
vex_mesh_wire(&cube, 0xDD);
```

`demos/c/icosa.c` draws a rotating icosahedron this way. For your own transforms
the library offers `vex_smul7(a, b)`, `(a * b) >> 7` on signed bytes (so that 127
is 1.0), and `vex_sintab[256]`, `127 * sin(2 pi a / 256)`; the cosine is
`vex_sintab[(a + 64) & 255]`.

## Transforming vertices

Rotating vertices in C with `vex_smul7` costs about 3,500 cycles a vertex. Let VERA do it:
`vex_transform` applies a matrix and a translation to a whole list at about 380 cycles a
vertex (see [Reference](reference.md#transforming-vertices)).

```c
static unsigned char src[6 * NVERT];    /* x low, x high, y low, y high, z low, z high */
...
vex_rotate(yaw, pitch);                 /* vex_xf_m = yaw, then pitch (256 = a turn) */
vex_translate(0, 0, 330);               /* then 330 ahead of the camera */
vex_transform(src, NVERT);              /* -> vex_strip_x ... vex_strip_zh */
vex_mesh_wire(&mesh, 0x77);
```

The source is six arrays of `n` bytes one after the other (16-bit values split into low and
high bytes), so a table of `signed char`s needs its high bytes (0 or 0xFF) filled in once at
start-up, as `demos/c/icosa.c` does. `vex_transform_to(src, n, dst)` writes six arrays you
name instead (`unsigned char *const dst[6]`: x low, x high, y low, ...), for when the
strip arrays are needed for something else. The matrix is `int vex_xf_m[9]`, 8.8 fixed
point and row-major (256 = 1.0), so you can write your own (scale, shear, a roll) instead of
calling `vex_rotate`.

## Drawing into sprites

`vex_target_sprite(addr, size)` makes a 4bpp sprite image of 32x32 or 64x64 pixels
at VRAM address `addr` (32-byte aligned: VERA shows sprite images only from 32-byte
boundaries; clear of the screen buffers and the scratch, below `VEX_VRAM_LIMIT`) the target
of every drawing function, and returns 0; otherwise it returns `VEX_ERR_ALIGN`,
`VEX_ERR_SIZE`, `VEX_ERR_RANGE` or `VEX_ERR_OVERLAP` and the target stays as it was
(`vex_sprite_set` checks the image's alignment and size the same way):
coordinates are `0..size-1` and everything clips to the sprite. Colour 0 is
transparent. `vex_target_screen()` goes back. `vex_clear_target()` blanks the
target. Sprite drawing is plotted at once and is not erased by `vex_begin_frame`, so
clear the image before redrawing it. See [Concepts](concepts.md#render-targets).

To show a sprite, `vex_sprite_set(n, addr, size, x, y)` points sprite `n` (1-127;
sprite 0 is the KERNAL's mouse pointer) at the image and places it. To avoid tearing,
keep two images per sprite, draw into the one that is not shown, and switch with
`vex_sprite_set` just after `vex_wait_vsync`. `demos/c/sprites.c` does this:

```c
vex_target_sprite(image[shown ^ 1], 64);   /* the image not shown */
vex_clear_target();
...                                         /* draw */
vex_target_screen();
...
elapsed = vex_wait_vsync();
shown ^= 1;
vex_sprite_set(1, image[shown], 64, x, y);  /* now show it */
```

`vex_sprite_hide(n)` stops showing a sprite.

## Rules

- **No KERNAL screen output during a frame.** Do not call `printf`, `cprintf` or
  conio between `vex_begin_frame` and `vex_end_frame`: they use VERA's address
  registers, and the library leaves VERA's FX mode on. Print before `vex_init` or
  after `vex_shutdown`, as the demos do.
- **Write VRAM yourself only with FX off.** In FX's 4-bit mode a byte with a zero
  nibble is not written over the old contents. `vex_sprite_set` handles this.
- **Do not leave `main` without `vex_shutdown`** if you called `vex_init`: the
  VSYNC interrupt handler lives in your program.
- **Zero page.** The library uses only `$A9`-`$EE` and, in the wrappers, cc65's
  scratch `ptr1` and `tmp1`. Your program's own zero page is untouched.
- **Argument types matter.** `x` and `y` of shapes, wireframes and vertices are
  `int`, including filled-triangle coordinates; a line's `y` is `unsigned char`. A line's
  `x` is an `int` because the screen may be wider than 255 if configured, but it
  must still be on screen.
- **Memory.** The linker takes only the parts of the library a program calls: about
  15 KB for lines alone (8 KB of it the line module), about 27 KB for everything, buffers included (see the
  [Reference](reference.md#memory)). A C program has the rest of `$0801-$9EFF`, less the
  2 KB C stack.

## Configuration

`SCREEN_W`, `SCREEN_H` and `ERASE_MODE` are fixed when the library is built:

```
make clean
make VEX_DEFINES='SCREEN_W=160 SCREEN_H=200' build/ottervex.lib
```

The header `build/ottervex_config.h` is generated from the same settings, so
`VEX_SCREEN_W` and the rest always match the library. Rebuild your program after
changing them. (`(320 - SCREEN_W)` must be a multiple of 4: `vex_init` centres the window.)

## Performance

The drawing itself runs at assembly speed: the wrappers only copy their arguments
into the library's variables and jump to the same routine. What differs is the call
(about 200 CPU cycles each, for pushing the arguments and copying them) and any
arithmetic you do in C. Work per frame, measured from VERA's scan line in both
versions of the same scene (cycles per frame, 134,400 per VSYNC at 60 fps):

| Demo | Assembly | C | Difference |
|---|---|---|---|
| `minimal` (4 draw calls) | 63,518 | 64,430 | +912 (+1.4%) |
| `sprites` (11 draw calls, 2 sprite updates, path maths) | 77,673 | 82,328 | +4,655 (+6%) |
| `icosa` (12 vertices transformed by `vex_transform`, 5 strips, `VEX_ERASE_AUTO`) | 65,568 | 98,672 | +33,104 (+50%) |

`minimal` and `sprites` keep 60 fps. `icosa` runs at about 56 fps (564 frames in 600
VSYNCs; both versions erase with `VEX_ERASE_AUTO`). Before `vex_transform` it fell to 46 fps because its rotation arithmetic, 8 calls
of `vex_smul7` per vertex plus the loop around them, cost about 3,500 cycles per vertex in
C against under 800 in assembly. What is left is per-call cost: the 30 `vex_vertex3` calls
that copy each strip's vertices into the engine, and the loops around them. So: draw calls
are cheap; per-vertex maths in C is where the time goes, and `vex_transform` takes the
biggest piece of it away. For heavy scenes, transform in bulk, precompute what you can,
and keep the work that is per vertex in assembly or in data. Measure with `make bench-minimal-c`,
`bench-sprites-c` and `bench-icosa-c`, which print the frames drawn and the work per
frame in cycles (the same scan-line method as the assembly demos; see
[Performance](performance.md#measuring-your-own-program)).

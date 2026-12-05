# Getting started

## What you need

- cc65 (`ca65`, `ld65`, `cl65`) with the `cx16` target.
- Python 3, which generates the lookup tables at build time.
- `x16emu` (tested with R49) to run programs; `make` for the supplied Makefile.

## Add the library to a program

The library is `build/ottervex.lib`, made by `make`. Include `ottervex.inc` in your
source, call the `vex_` routines, and link the library:

```
.include "vera.inc"             ; optional: VERA register equates
.include "ottervex.inc"

.segment "CODE"
        jsr vex_begin_frame
        ...
```

Everything the library makes visible starts with `vex_` (constants `VEX_`), so its
names cannot collide with yours; its internals are not visible at all. Assuming your
source is `game.s`:

```
make build/ottervex.lib
cl65 -t cx16 -C lib/cx16-ottervex-asm.cfg -u __EXEHDR__ --asm-include-dir lib/inc \
     -o build/GAME.PRG game.s build/ottervex.lib
```

`lib/cx16-ottervex-asm.cfg` is cc65's `cx16-asm.cfg` with one change: the `RODATA`, `DATA`
and `BSS` segments start on a page (`align = $100`). The library's vertex arrays, line
records and lookup tables are each a page and marked `.align 256`; aligned, a read indexed
by X never crosses a page (which costs a cycle), so the library's speed does not depend on
where your program happens to put them. Plain `cx16-asm.cfg` works too: ld65 then warns
"Segment 'RODATA' isn't aligned properly; the resulting executable might not be functional"
(and the same for `DATA` and `BSS`). For OtterVeX that warning is harmless: nothing depends
on the alignment for correctness, only for speed, which then varies by a few percent with
the layout of your program (on the teapot demo, between 24 and 29 fps). The alignment costs up to 255 bytes of
padding before each of the three segments and a few hundred inside them.

The library keeps its zero-page variables (70 bytes) in the `EXTZP` segment, which
both configurations map to `$A9-$FF`. If you use your own linker configuration, give it an
`EXTZP` segment in the zero page, and `align = $100` on `RODATA`, `DATA` and `BSS`. `make` generates the lookup tables the library needs
and builds them in; you do not handle them.

The library is built with a screen window of `VEX_SCREEN_W` x `VEX_SCREEN_H` (180 x 240
by default) and an initial erase mode. To change them, build the library with
`make VEX_DEFINES='SCREEN_W=160'` and define the same `VEX_SCREEN_W` for your program
before including `ottervex.inc`; the link fails if the two disagree (see
[Reference: configuration](reference.md#configuration)).

## The frame loop

The demos share a ready-made frame loop, `demos/asm/system.inc`. It is not part of the
library (it defines names such as `start`, `elapsed` and `report`): include it after
`ottervex.inc` as the demos do, or copy it and change it. It uses the library's video
routines to save the machine's video state, set up the double-buffered bitmap and a
16-color palette, and install a VSYNC interrupt, and then loops:

```
vex_begin_frame -> draw_scene -> vex_end_frame -> wait for VSYNC -> vex_flip -> animate
```

The program provides two routines, and the label `start` is supplied by `system.inc`:

| You provide | Called |
|---|---|
| `draw_scene` | Every frame, between `vex_begin_frame` and `vex_end_frame`. Draw everything here. |
| `animate` | Every frame after the flip. `elapsed` holds the VSYNCs since the previous frame (1 at 60 fps, 2 at 30 fps...), so animation keeps its speed when frames take longer. |

Any key press ends the program and restores the screen.

To write your own loop, call the library's video routines in the same order:
`vex_save_state`, `vex_init_video` (the 320x240 4bpp bitmap on layer 0, by default at VRAM
`$00000` and `$0A000`, and the palette), `vex_install_irq`; then per frame `vex_begin_frame`, your
drawing, `vex_end_frame`, `vex_wait_vsync` (sleeps until the next VSYNC) and `vex_flip`;
and `vex_restore_state` when done. Read `demos/asm/system.inc`; it is short. The palette is
the demos' palette (see [Colors](concepts.md#colors)); replace it to change colors.

## A first program

`demos/asm/minimal.s` draws a line, a filled triangle, a wireframe triangle and a
spinning shape. The parts that matter:

```
draw_scene:
        lda #10                 ; a line from (10,10) to (170,40) in white ($DD)
        sta vex_lx0
        sta vex_ly0
        stz vex_lx0+1
        lda #170
        sta vex_lx1
        stz vex_lx1+1
        lda #40
        sta vex_ly1
        lda #$DD
        sta vex_lcolor
        jsr vex_draw_line
```

Drawing routines take their arguments in fixed variables, not registers: set the
variables, then `jsr` the routine. A filled triangle:

```
        ldx #2                  ; counter-clockwise on screen
:       lda tri_x,x             ; (the high bytes txh/tyh start at 0)
        sta vex_tx,x
        lda tri_y,x
        sta vex_ty,x
        dex
        bpl :-
        lda #$99                ; red
        sta vex_tcolor
        jsr vex_draw_triangle
```

A 2D shape (a list of vectors) is described by data and drawn with a transform:

```
shape_box:
        .byte 4, 60             ; vertices, bounding radius
        .word -40 & $FFFF, -40 & $FFFF      ; vertices, signed 16-bit
        .word  40 & $FFFF, -40 & $FFFF
        .word  40 & $FFFF,  40 & $FFFF
        .word -40 & $FFFF,  40 & $FFFF
        .byte $80, 1, 2, 3, 0   ; move to vertex 0, draw to 1, 2, 3, 0
        .byte $FF               ; end

        lda #<shape_box
        sta vex_shp
        lda #>shape_box
        sta vex_shp+1
        ...                     ; scx, scy, sang, sscale, scolor
        jsr vex_draw_shape
```

(`& $FFFF` is needed because ca65's `.word` rejects negative numbers.)

Build and run it with the supplied Makefile (it links `build/ottervex.lib`):

```
export PATH=~/cc65/bin:$PATH
make run-minimal
```

## Drawing into sprites

The same routines can draw into a 32x32 or 64x64 4bpp sprite image instead of the
screen, so a vector picture becomes a hardware sprite that VERA moves, layers and
clips for you. `demos/asm/sprites.s` shows two of them over the screen's own drawing.

Point the library at the image, draw, and switch back:

```
        lda #<image             ; VRAM address of the image (32-byte aligned)
        sta vex_spr_addr
        lda #>image
        sta vex_spr_addr+1
        lda #^image             ; bit 16
        sta vex_spr_addr+2
        lda #64                 ; 32 or 64 pixels square
        sta vex_spr_size
        jsr vex_target_sprite
        jsr vex_clear_target        ; sprites are not erased for you
        ...                     ; draw: coordinates are 0..63 in the sprite
        jsr vex_target_screen       ; back to the screen
```

While a sprite is the target, clipping, on-screen tests and the projection centre
all use the sprite's size, so a shape that is too big is clipped at the sprite's
edge. Colour 0 is transparent. Sprite drawing is plotted at once and not
recorded, so call `vex_clear_target` before redrawing, and you can do it at any point
of the frame: the screen's own drawing is not disturbed.

The library only draws the image; showing it is up to you. Write the sprite's
attributes (VRAM `$1FC00 + 8 * n`: image address, position, size, z-depth) and
turn sprites on with bit 6 of `VERA_DC_VIDEO`. The demo's `put_sprite` does this.
Two cautions, both visible in the demo:

- **Tearing.** Drawing into an image while VERA shows it shows half-drawn
  pictures. The demo keeps two images per sprite, draws into the one not shown,
  and points the sprite at it in `animate`, just after VSYNC.
- **FX mode.** The library leaves VERA's 4-bit FX mode on, in which a byte with a
  zero nibble is not written over the old VRAM contents. Turn it off (`stz
  FX_CTRL` with `DCSEL2` selected) before writing sprite attributes or other
  VRAM data yourself; the library turns it on again each frame.

Keep sprite images clear of the screen buffers and of the library's scratch bytes
(by default at VRAM `$13600`; `vex_target_sprite` refuses an image that overlaps them):
the demo uses `$14000` upward. Sprite 0 belongs to the KERNAL's
mouse pointer, so the demo uses sprites 1 and 2.

Build and run it with `make run-sprites`. See
[Reference: render targets](reference.md#render-targets-sprites) for the details.

## Where to go next

- Writing in C? See the [C guide](c-guide.md): the same library, called from cc65.
- A point is on screen if `0 <= x < SCREEN_W` and `0 <= y < SCREEN_H`. Filled
  triangles are clipped to the target (coordinates within +/-16,383); shapes and wireframes are
  clipped. See [Concepts](concepts.md).
- Several lines at once are cheaper than one at a time: routines that draw many
  lines batch them for you. See [Performance](performance.md).
- For 3D, you transform your object into camera space and the library projects,
  culls and clips it: see [Reference: 3D](reference.md#3d-wireframes) and
  `demos/asm/icosa.s`.

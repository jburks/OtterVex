; Sprite demo: drawing into sprite images with the vector library.
; A rotating box on the screen, and two hardware sprites drawn with the same
; routines: a 64x64 one (border, spinning box, clipped to the sprite) and a 32x32
; one (a filled triangle and a smaller spinning box). The sprites drift across the
; screen in front of it. Each sprite has two images, so one is drawn while the other
; is shown, and the sprite is switched to the new image just after VSYNC: no tearing.
; Press any key to exit.

.include "vera.inc"
.include "ottervex.inc"

.segment "CODE"
        jmp start               ; (system.inc: the frame loop)

.include "system.inc"

; Sprite images in VRAM, just past the library's scratch area ($13600). Two per
; sprite: 64x64 at 4bpp is $800 bytes, 32x32 is $200. Sprites 1 and 2 are used
; (sprite 0 belongs to the KERNAL's mouse pointer).
IMG_A0   = $14000
IMG_A1   = $14800
IMG_B0   = $15000
IMG_B1   = $15200
SPR_ATTR = $FC00                ; sprite attributes, VRAM $1FC00 + 8 * sprite

.segment "ZEROPAGE"
angle:      .res 1              ; rotation, 256 = a full turn
ta:         .res 1              ; sprite path phases
tb:         .res 1
sbuf:       .res 1              ; which image of each sprite is shown, 0 or 1
sx:         .res 1              ; sprite position being written
sy:         .res 1
sbits:      .res 1              ; sprite attribute byte 7: size and palette offset
bm:         .res 1              ; draw_border: the last coordinate

.segment "CODE"

; Called between begin_frame and end_frame: queue this frame's drawing.
draw_scene:
        jsr draw_screen
        jsr draw_sprite_a
        jsr draw_sprite_b
        jmp vex_target_screen       ; back to the screen (end_frame also does this)

; Something on the screen for the sprites to pass over.
draw_screen:
        lda #<shape_box
        sta vex_shp
        lda #>shape_box
        sta vex_shp+1
        lda #VEX_SCREEN_W / 2
        sta vex_scx
        stz vex_scx+1
        lda #VEX_SCREEN_H / 2
        sta vex_scy
        stz vex_scy+1
        lda angle
        sta vex_sang
        lda #127
        sta vex_sscale
        lda #$CC                ; orange
        sta vex_scolor
        jmp vex_draw_shape

; The 64x64 sprite: a grey border, and a box that rotates and is clipped at the
; sprite's edges. Coordinates are in the sprite, 0..63.
draw_sprite_a:
        lda sbuf                ; draw into the image that is not shown
        eor #1
        tax
        lda #64
        jsr use_image
        jsr vex_clear_target        ; sprites are not erased by begin_frame

        lda #$EE                ; grey border
        sta vex_lcolor
        lda #63
        jsr draw_border

        lda #<shape_box
        sta vex_shp
        lda #>shape_box
        sta vex_shp+1
        lda #32                 ; centre of the sprite
        sta vex_scx
        sta vex_scy
        stz vex_scx+1
        stz vex_scy+1
        lda angle
        sta vex_sang
        lda #70                 ; 0.55: the corners just reach the border
        sta vex_sscale
        lda #$CC                ; orange
        sta vex_scolor
        jmp vex_draw_shape

; The 32x32 sprite: a filled triangle with a small box spinning the other way.
draw_sprite_b:
        lda sbuf
        eor #1
        ora #2                  ; the second sprite's images
        tax
        lda #32
        jsr use_image
        jsr vex_clear_target

        ldx #2
:       lda tri_x,x
        sta vex_tx,x
        lda tri_y,x
        sta vex_ty,x
        dex
        bpl :-
        lda #$99                ; red
        sta vex_tcolor
        jsr vex_draw_triangle

        lda #<shape_box
        sta vex_shp
        lda #>shape_box
        sta vex_shp+1
        lda #16
        sta vex_scx
        sta vex_scy
        stz vex_scx+1
        stz vex_scy+1
        lda #0
        sec
        sbc angle
        sta vex_sang
        lda #40
        sta vex_sscale
        lda #$88                ; yellow
        sta vex_scolor
        jmp vex_draw_shape

; use_image: draw into image X (0-1 sprite 1, 2-3 sprite 2); A = its size, 32 or 64.
use_image:
        sta vex_spr_size
        lda img_vl,x
        sta vex_spr_addr
        lda img_vm,x
        sta vex_spr_addr+1
        lda #1                  ; all images are in VRAM $10000-$1FFFF
        sta vex_spr_addr+2
        jmp vex_target_sprite

; draw_border: outline the sprite's window in lcolor; A = its size - 1. The line
; routines may change their inputs, so each line is set up in full.
draw_border:
        sta bm
        stz vex_lx0+1
        stz vex_lx1+1
        stz vex_lx0                 ; top: (0,0) -> (m,0)
        stz vex_ly0
        stz vex_ly1
        lda bm
        sta vex_lx1
        jsr vex_draw_line
        lda bm                  ; right: (m,0) -> (m,m)
        sta vex_lx0
        sta vex_lx1
        stz vex_ly0
        sta vex_ly1
        jsr vex_draw_line
        lda bm                  ; bottom: (m,m) -> (0,m)
        sta vex_lx0
        sta vex_ly0
        sta vex_ly1
        stz vex_lx1
        jsr vex_draw_line
        stz vex_lx0                 ; left: (0,m) -> (0,0)
        stz vex_lx1
        stz vex_ly1
        lda bm
        sta vex_ly0
        jmp vex_draw_line

; Called once per frame after the flip; `elapsed` is the VSYNCs since the last frame.
animate:
        lda elapsed
        asl a
        tax                     ; X = 2 * elapsed
        clc
        adc angle
        sta angle
        txa
        clc
        adc ta
        sta ta
        txa
        clc
        adc elapsed
        clc
        adc tb
        sta tb

        lda sbuf                ; the image drawn this frame is shown from now on
        eor #1
        sta sbuf

        lda #DCSEL2             ; FX off: in 4-bit mode a byte with a zero nibble
        sta VERA_CTRL           ; would not overwrite VRAM (the library turns it on
        stz FX_CTRL             ; again for each frame)
        stz VERA_CTRL
        lda VERA_DC_VIDEO       ; sprites on, in front of layer 0

        ora #$40
        sta VERA_DC_VIDEO

        ldx ta                  ; sprite 1: x = 58 + sin(ta) / 4, y = 88 + sin(tb) / 2
        lda vex_sintab,x
        cmp #$80                ; arithmetic shift right: carry = sign
        ror a
        cmp #$80
        ror a
        clc
        adc #58
        sta sx
        ldx tb
        lda vex_sintab,x
        cmp #$80
        ror a
        clc
        adc #88
        sta sy
        lda #$F0                ; 64 x 64, palette offset 0
        sta sbits
        ldx #8                  ; attribute address low byte: sprite 1
        lda sbuf                ; image index
        jsr put_sprite

        lda tb                  ; sprite 2: x = 74 + cos(tb) / 2, y = 104 + sin(ta) / 2
        clc
        adc #64
        tax
        lda vex_sintab,x
        cmp #$80
        ror a
        clc
        adc #74
        sta sx
        ldx ta
        lda vex_sintab,x
        cmp #$80
        ror a
        clc
        adc #104
        sta sy
        lda #$A0                ; 32 x 32
        sta sbits
        ldx #16
        lda sbuf
        ora #2
        jsr put_sprite

        lda #DCSEL2             ; leave VERA as the frame loop expects
        sta VERA_CTRL
        rts

; put_sprite: write a sprite's attributes. X = attribute address low byte, A = its
; image (an index into img_al), sx, sy = position, sbits = attribute byte 7.
put_sprite:
        tay
        stz VERA_CTRL
        stx VERA_ADDR_L
        lda #>SPR_ATTR
        sta VERA_ADDR_M
        lda #$11                ; bank 1, increment 1
        sta VERA_ADDR_H
        lda img_al,y            ; image address bits 12:5, 4bpp, address bits 16:13
        sta VERA_DATA0
        lda img_ah,y
        sta VERA_DATA0
        lda sx                  ; position (single bytes: always on the screen)
        sta VERA_DATA0
        stz VERA_DATA0
        lda sy
        sta VERA_DATA0
        stz VERA_DATA0
        lda #$0C                ; z-depth 3 (in front of the layers), no flip
        sta VERA_DATA0
        lda sbits
        sta VERA_DATA0
        rts

.segment "RODATA"

; Per image: its VRAM address for the library (low, middle; bit 16 is always 1),
; and for the sprite attributes (bits 12:5, bits 16:13).
img_vl: .byte <IMG_A0, <IMG_A1, <IMG_B0, <IMG_B1
img_vm: .byte >IMG_A0, >IMG_A1, >IMG_B0, >IMG_B1
img_al: .byte <(IMG_A0 >> 5), <(IMG_A1 >> 5), <(IMG_B0 >> 5), <(IMG_B1 >> 5)
img_ah: .byte (IMG_A0 >> 13) & $0F, (IMG_A1 >> 13) & $0F
        .byte (IMG_B0 >> 13) & $0F, (IMG_B1 >> 13) & $0F

tri_x:  .byte 16, 3, 28         ; top, bottom left, bottom right
tri_y:  .byte 3, 28, 28

shape_box:
        .byte 4, 60             ; vertices, bounding radius (>= 40 * sqrt 2)
        .word -40 & $FFFF, -40 & $FFFF
        .word  40 & $FFFF, -40 & $FFFF
        .word  40 & $FFFF,  40 & $FFFF
        .word -40 & $FFFF,  40 & $FFFF
        .byte $80, 1, 2, 3, 0   ; move to vertex 0, draw to 1, 2, 3, 0
        .byte $82, 0            ; the diagonal: move to vertex 2, draw to 0
        .byte $FF

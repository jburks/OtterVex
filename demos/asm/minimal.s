; Minimal program using the vector library: one of each basic primitive.
; A line, a filled triangle, a wireframe triangle, and a spinning 2D shape.
; This is the program walked through in docs/getting-started.md.
; Press any key to exit.

.include "vera.inc"
.include "ottervex.inc"

.segment "CODE"
        jmp start               ; (system.inc: the frame loop)

.include "system.inc"

.segment "ZEROPAGE"
angle:      .res 1              ; the shape's rotation, 256 = a full turn

.segment "CODE"

; Called between begin_frame and end_frame: queue this frame's drawing.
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

        ldx #2                  ; a filled triangle, counter-clockwise on screen
:       lda tri_x,x             ; (the high bytes txh/tyh start at 0)
        sta vex_tx,x
        lda tri_y,x
        sta vex_ty,x
        dex
        bpl :-
        lda #$99                ; red
        sta vex_tcolor
        jsr vex_draw_triangle

        ldx #2                  ; the same triangle, 60 pixels lower, as an outline
:       lda tri_x,x
        sta vex_tx,x
        lda tri_y,x
        clc
        adc #60
        sta vex_ty,x
        dex
        bpl :-
        lda #$AA                ; green
        sta vex_tcolor
        jsr vex_draw_triangle_wire

        lda #<shape_box         ; a square with its diagonal, rotated and scaled
        sta vex_shp
        lda #>shape_box
        sta vex_shp+1
        lda #90                 ; centre (90,190)
        sta vex_scx
        stz vex_scx+1
        lda #190
        sta vex_scy
        stz vex_scy+1
        lda angle
        sta vex_sang
        lda #127                ; scale 127 = 1.0
        sta vex_sscale
        lda #$CC                ; orange
        sta vex_scolor
        jmp vex_draw_shape

; Called once per frame; `elapsed` is the number of VSYNCs since the last frame.
animate:
        lda elapsed
        asl a
        clc
        adc angle
        sta angle
        rts

.segment "RODATA"
tri_x:  .byte 90, 50, 130       ; top, bottom left, bottom right
tri_y:  .byte 60, 110, 110

shape_box:
        .byte 4, 60             ; vertices, bounding radius (>= 40 * sqrt 2)
        .word -40 & $FFFF, -40 & $FFFF
        .word  40 & $FFFF, -40 & $FFFF
        .word  40 & $FFFF,  40 & $FFFF
        .word -40 & $FFFF,  40 & $FFFF
        .byte $80, 1, 2, 3, 0   ; move to vertex 0, draw to 1, 2, 3, 0
        .byte $82, 0            ; the diagonal: move to vertex 2, draw to 0
        .byte $FF

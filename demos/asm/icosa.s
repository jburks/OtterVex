; Wireframe icosahedron demo for Commander X16 / OtterX.
;
; A regular icosahedron (12 vertices, 20 faces) tumbling in 3D. Each frame the
; vertices are rotated about the vertical axis (yaw) and then the horizontal one
; (pitch), and the solid is placed in front of the camera on a path that swoops
; in close beside it: from about 430 deep, centred, to about 94 deep and 60 to
; the side, where its near part (reaching about 15 deep) crosses the near plane. The faces are drawn as
; five camera-space triangle strips (draw_strip3d_wire: perspective, back-face
; culling, near-plane and screen clipping); for a convex solid, culling hides
; exactly the far side.
;
; The strips: picture a top vertex, an upper ring of five, a lower ring of five
; (turned 36 degrees) and a bottom vertex. Column i, from top to bottom, is the
; strip  top, upper[i], upper[i+1], lower[i], lower[i+1], bottom  - its top cap,
; upper belt, lower belt and bottom cap faces. With the rings going round as in
; the table below, every face is counter-clockwise as seen from outside, so it is
; front-facing exactly when it faces the viewer (who looks along +z, into the
; screen; y grows downwards).
;
; Uses the same system layer as the other demos (system.inc); press any key to exit.

.include "vera.inc"
.include "ottervex.inc"

.segment "CODE"
        jmp start               ; (system.inc: the frame loop)

.include "system.inc"

CX      = VEX_SCREEN_W / 2
CY      = VEX_SCREEN_H / 2
NVERT   = 12
NSTRIP  = 5
STRIPLEN = 6

A_YAW   = 0                     ; phase accumulators
A_PITCH = 1
A_PATH  = 2                     ; position along the swooping path
NACC    = 3

.segment "ZEROPAGE"
k:          .res 1              ; loop index
ca:         .res 1              ; cos and sin of yaw and pitch
sa:         .res 1
cb:         .res 1
sb:         .res 1
x1:         .res 1              ; vertex after the yaw rotation
z1:         .res 1
y2:         .res 1              ; ... and after the pitch rotation
t1:         .res 1
cp:         .res 1              ; cos(path phase)

.segment "BSS"
camx:       .res NVERT          ; vertices in camera space (16-bit)
camxh:      .res NVERT
camy:       .res NVERT
camyh:      .res NVERT
camz:       .res NVERT
camzh:      .res NVERT
dist:       .res 2              ; the centre's depth ahead of the camera,
xoff:       .res 2              ; and its sideways offset

.segment "CODE"

; Advance the phase accumulators by "elapsed" VSYNCs.
.proc animate
        ldy elapsed
step:   ldx #NACC - 1
:       clc
        lda acc_lo,x
        adc rate_lo,x
        sta acc_lo,x
        lda acc_hi,x
        adc rate_hi,x
        sta acc_hi,x
        dex
        bpl :-
        dey
        bne step
        rts
.endproc

.proc draw_scene
        lda acc_hi+A_YAW        ; the rotation's sines and cosines
        tax
        lda vex_sintab,x
        sta sa
        txa
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta ca
        lda acc_hi+A_PITCH
        tax
        lda vex_sintab,x
        sta sb
        txa
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta cb

        ; The path: dist = 262 + 168 cos p, xoff = 30 - 30 cos p, so the solid
        ; is centred when far and passes 60 to the side when closest.
        lda acc_hi+A_PATH
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta cp
        ldy #84
        jsr vex_smul7
        jsr vex_sext
        sta t1                  ; (x2 below)
        asl t1
        txa
        rol a
        tax
        clc
        lda t1
        adc #<262
        sta dist
        txa
        adc #>262
        sta dist+1
        lda cp
        ldy #30
        jsr vex_smul7
        eor #$FF                ; xoff = 30 - that
        sec
        adc #30
        jsr vex_sext
        sta xoff
        stx xoff+1

        ; Rotate each vertex and place it in camera space:
        ;   yaw:   x1 = x cos a + z sin a,    z1 = z cos a - x sin a
        ;   pitch: y2 = y cos b - z1 sin b,   z2 = y sin b + z1 cos b
        ;   camera = (x1 + xoff, y2, z2 + dist)
        stz k
vertex: ldx k
        lda vx,x
        ldy ca
        jsr vex_smul7
        sta t1
        ldx k
        lda vz,x
        ldy sa
        jsr vex_smul7
        clc
        adc t1
        sta x1
        ldx k
        lda vz,x
        ldy ca
        jsr vex_smul7
        sta t1
        ldx k
        lda vx,x
        ldy sa
        jsr vex_smul7
        eor #$FF                ; z1 = t1 - x sin a
        sec
        adc t1
        sta z1
        ldx k
        lda vy,x
        ldy cb
        jsr vex_smul7
        sta t1
        lda z1
        ldy sb
        jsr vex_smul7
        eor #$FF                ; y2 = t1 - z1 sin b
        sec
        adc t1
        sta y2
        ldx k
        lda vy,x
        ldy sb
        jsr vex_smul7
        sta t1
        lda z1
        ldy cb
        jsr vex_smul7
        clc                     ; z2 = t1 + z1 cos b
        adc t1
        jsr vex_sext
        clc
        adc dist
        ldy k
        sta camz,y
        txa
        adc dist+1
        sta camzh,y
        lda x1
        jsr vex_sext
        clc
        adc xoff
        ldy k
        sta camx,y
        txa
        adc xoff+1
        sta camxh,y
        lda y2
        jsr vex_sext
        ldy k
        sta camy,y
        txa
        sta camyh,y
        inc k
        lda k
        cmp #NVERT
        beq :+
        jmp vertex
:
        ; Draw the five strips.
        lda #STRIPLEN
        sta vex_strip_n
        lda #$77
        sta vex_strip_color
        stz k                   ; k = offset of the strip in strips[]
strip:  ldy #0
:       ldx k
        lda strips,x            ; strip vertex Y = camera-space vertex strips[k]
        tax
        lda camx,x
        sta vex_strip_x,y
        lda camxh,x
        sta vex_strip_xh,y
        lda camy,x
        sta vex_strip_y,y
        lda camyh,x
        sta vex_strip_yh,y
        lda camz,x
        sta vex_strip_z,y
        lda camzh,x
        sta vex_strip_zh,y
        inc k
        iny
        cpy #STRIPLEN
        bne :-
        jsr vex_draw_strip3d_wire
        lda k
        cmp #NSTRIP * STRIPLEN
        bne strip
        rts
.endproc

.segment "DATA"
acc_lo:     .res NACC           ; phase accumulators (start at 0)
acc_hi:     .res NACC

.segment "RODATA"
; Accumulator rates per VSYNC: yaw, pitch, path
rate_lo:    .lobytes $0123, $00B7, $0071
rate_hi:    .hibytes $0123, $00B7, $0071

; The icosahedron, circumradius 80: vertex 0 = top, 1-5 = upper ring (angles
; 0, 72, 144...), 6-10 = lower ring (36, 108, 180...), 11 = bottom. x right, y
; down, z into the screen.
vx:         .lobytes    0,   72,   22,  -58,  -58,   22,   58,  -22,  -72,  -22,   58,    0
vy:         .lobytes  -80,  -36,  -36,  -36,  -36,  -36,   36,   36,   36,   36,   36,   80
vz:         .lobytes    0,    0,   68,   42,  -42,  -68,   42,   68,    0,  -68,  -42,    0

; The five strips (column i: top, upper i, upper i+1, lower i, lower i+1, bottom)
strips:
.repeat NSTRIP, i
        .byte 0, 1 + i, 1 + (i + 1) .mod 5, 6 + i, 6 + (i + 1) .mod 5, 11
.endrepeat


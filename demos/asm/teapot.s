; Wireframe teapot demo for Commander X16 / OtterX.
;
; The Utah teapot (Martin Newell's 1975 Bezier patches; see gen_teapot.py), as a
; low-poly wireframe: each of its 28 patches tessellated into an N x N grid, as
; one mesh of vertices, faces and edges (build/teapot.inc). Each frame the
; vertices are turned about the vertical axis (yaw) and tipped by a slowly
; nodding pitch, placed CAMZ in front of the camera, and drawn with
; draw_mesh_wire: each vertex projected once, each face's facing decided once
; (back-face culling), and each edge drawn once, clipped at the near plane and
; the screen.
;
; The teapot is not convex, so back-face culling does not hide everything a
; solid teapot would: the handle and spout can show edges that the body would
; cover. It also has no bottom, as in the original data.
;
; Uses the same system layer as the other demos (system.inc); press any key to exit.

.include "vera.inc"
.include "ottervex.inc"

.segment "CODE"
        jmp start               ; (system.inc: the frame loop)

.include "system.inc"

.segment "RODATA"
.include "teapot.inc"           ; the vertices and strips (gen_teapot.py)
.segment "CODE"

CAMZ    = 330                   ; distance from the camera to the centre
PITCH0  = 14                    ; pitch: tipped towards the viewer, nodding
NOD     = 18                    ;   by +/- this (256 = a full turn)

A_YAW   = 0                     ; phase accumulators
A_NOD   = 1
NACC    = 2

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
        lda acc_hi+A_YAW        ; yaw: sine and cosine
        tax
        lda vex_sintab,x
        sta sa
        txa
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta ca
        ldx acc_hi+A_NOD        ; pitch = PITCH0 + NOD * sin(nod phase)
        lda vex_sintab,x
        ldy #NOD
        jsr vex_smul7
        clc
        adc #PITCH0
        tax
        lda vex_sintab,x
        sta sb
        txa
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta cb

        ; Rotate each vertex and place it in camera space:
        ;   yaw:   x1 = x cos a + z sin a,    z1 = z cos a - x sin a
        ;   pitch: y2 = y cos b - z1 sin b,   z2 = y sin b + z1 cos b
        ;   camera = (x1, y2, z2 + CAMZ), into the engine's vertex inputs
        stz k
vertex: ldx k
        lda tp_x,x
        ldy ca
        jsr vex_smul7
        sta t1
        ldx k
        lda tp_z,x
        ldy sa
        jsr vex_smul7
        clc
        adc t1
        sta x1
        ldx k
        lda tp_z,x
        ldy ca
        jsr vex_smul7
        sta t1
        ldx k
        lda tp_x,x
        ldy sa
        jsr vex_smul7
        eor #$FF                ; z1 = t1 - x sin a
        sec
        adc t1
        sta z1
        ldx k
        lda tp_y,x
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
        lda tp_y,x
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
        adc #<CAMZ
        ldy k
        sta vex_strip_z,y
        txa
        adc #>CAMZ
        sta vex_strip_zh,y
        lda x1
        jsr vex_sext
        ldy k
        sta vex_strip_x,y
        txa
        sta vex_strip_xh,y
        lda y2
        jsr vex_sext
        ldy k
        sta vex_strip_y,y
        txa
        sta vex_strip_yh,y
        inc k
        lda k
        cmp #<TP_NVERT          ; (TP_NVERT <= 256: 256 wraps to 0)
        beq :+
        jmp vertex
:
        ; Draw the mesh.
        lda #TP_NVERT
        sta vex_mesh_nv
        lda #TP_NFACE
        sta vex_mesh_nf
        lda #<tp_faces
        sta vex_mesh_faces
        lda #>tp_faces
        sta vex_mesh_faces+1
        lda #<TP_NEDGE
        sta vex_mesh_ne
        lda #>TP_NEDGE
        sta vex_mesh_ne+1
        lda #<tp_edges
        sta vex_mesh_edges
        lda #>tp_edges
        sta vex_mesh_edges+1
        lda #$77
        sta vex_mesh_color
        jmp vex_draw_mesh_wire
.endproc

.segment "DATA"
acc_lo:     .res NACC           ; phase accumulators (start at 0)
acc_hi:     .res NACC

.segment "RODATA"
; Accumulator rates per VSYNC: yaw, nod
rate_lo:    .lobytes $00C3, $0057
rate_hi:    .hibytes $00C3, $0057


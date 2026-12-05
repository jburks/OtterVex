; Wireframe teapot demo for Commander X16 / OtterX.
;
; The Utah teapot (Martin Newell's 1975 Bezier patches; see gen_teapot.py), as a
; low-poly wireframe: each of its 28 patches tessellated into an N x N grid, as
; one mesh of vertices, faces and edges (build/teapot.inc). Each frame the
; vertices are turned about the vertical axis (yaw) and tipped by a slowly
; nodding pitch, placed CAMZ in front of the camera (vex_transform: one matrix, applied
; by the VERA multiplier), and drawn with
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
.ifdef WIRE_LIT
WIRE_SHADED = 1
.endif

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
.ifdef WIRE_LIT
WIRE_NFACE = TP_NFACE
WIRE_NORMALS = tp_normals
.endif
.ifdef WIRE_SHADED
.include "wire_shading.inc"
.endif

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

.segment "ZEROPAGE"
bx0:        .res 1              ; the rectangle the frame drew in
by0:        .res 1
bx1:        .res 1
by1:        .res 1
.segment "CODE"

.proc draw_scene
        lda #VEX_ERASE_RECT     ; clear only the rectangle drawn in, not the whole window
        sta vex_erase_mode
        ; The matrix: yaw about the vertical axis, then a pitch of PITCH0 + NOD * sin(nod phase)
        lda acc_hi+A_YAW
        sta vex_xf_yaw
        ldx acc_hi+A_NOD
        lda vex_sintab,x
        ldy #NOD
        jsr vex_smul7
        clc
        adc #PITCH0
        sta vex_xf_pitch
        jsr vex_xf_rotate

        ; Rotate every vertex and place it CAMZ in front of the camera, into the engine's
        ; vertex inputs (vex_strip_x ...): the VERA multiplier does the multiply-accumulates.
        stz vex_xf_t
        stz vex_xf_t+1
        stz vex_xf_t+2
        stz vex_xf_t+3
        lda #<CAMZ
        sta vex_xf_t+4
        lda #>CAMZ
        sta vex_xf_t+5
        lda #TP_NVERT
        sta vex_xf_n
        lda #<tp_src
        sta vex_xf_src
        lda #>tp_src
        sta vex_xf_src+1
        jsr vex_xf_dst_strip
        jsr vex_transform
.ifdef WIRE_LIT
        jsr light_wire_faces
.elseif .defined(WIRE_SHADED)
        ldx #TP_NVERT
        jsr depth_wire_shades
.endif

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
.ifdef WIRE_LIT
        jsr vex_draw_mesh_wire_face_shaded
.elseif .defined(WIRE_SHADED)
        jsr vex_draw_mesh_wire_shaded
.else
        jsr vex_draw_mesh_wire
.endif

        ; The rectangle this frame drew in, for the erase next time round the buffers: every
        ; line runs between projected vertices, which are on screen here (the teapot stays
        ; well inside the window), so the bounds of the vertices' screen positions are the
        ; bounds of the picture. (A program whose drawing can leave the window, or whose
        ; vertices can be behind the camera, has to clamp, or just say the whole window.)
        lda #$FF
        sta bx0
        sta by0
        stz bx1
        stz by1
        ldx #TP_NVERT - 1
bounds: lda vex_vsxl,x
        cmp bx0
        bcs :+
        sta bx0
:       cmp bx1
        bcc :+
        sta bx1
:       lda vex_vsy,x
        cmp by0
        bcs :+
        sta by0
:       cmp by1
        bcc :+
        sta by1
:       dex
        bpl bounds
        lda bx0
        sta vex_dirty_x0
        lda by0
        sta vex_dirty_y0
        lda bx1
        sta vex_dirty_x1
        lda by1
        sta vex_dirty_y1
        rts
.endproc

.segment "DATA"
acc_lo:     .res NACC           ; phase accumulators (start at 0)
acc_hi:     .res NACC

.segment "RODATA"
; Accumulator rates per VSYNC: yaw, nod
rate_lo:    .lobytes $00C3, $0057
rate_hi:    .hibytes $00C3, $0057


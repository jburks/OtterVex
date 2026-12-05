; Profiling harness for draw_mesh_wire on the teapot: the transformed vertices are set up
; once (vex_transform), then the mesh is drawn between breakpoints that tests/profile_mesh.py
; places inside the routine to time its phases. Entry points: run_prep (video, yaw/pitch
; from h_yaw/h_pitch, transform), run_mesh (begin_frame, then the labelled call).

.include "vera.inc"
.include "ottervex.inc"
.ifdef WIRE_LIT
WIRE_SHADED = 1
.endif

CAMZ = 330

.segment "CODE"
        jmp run_prep

.segment "RODATA"
.include "teapot.inc"
.segment "CODE"
.ifdef WIRE_LIT
WIRE_NFACE = TP_NFACE
WIRE_NORMALS = tp_normals
.endif
.ifdef WIRE_SHADED
.include "wire_shading.inc"
.endif

.segment "BSS"
h_yaw:      .res 1
h_pitch:    .res 1

.segment "CODE"
.proc run_prep
        sei
        jsr vex_save_state
        jsr vex_init_video
.ifdef WIRE_SHADED
        jsr init_wire_shading
.endif
        lda h_yaw
        sta vex_xf_yaw
        lda h_pitch
        sta vex_xf_pitch
        jsr vex_xf_rotate
        stz vex_xf_t
        stz vex_xf_t + 1
        stz vex_xf_t + 2
        stz vex_xf_t + 3
        lda #<CAMZ
        sta vex_xf_t + 4
        lda #>CAMZ
        sta vex_xf_t + 5
        lda #TP_NVERT
        sta vex_xf_n
        lda #<tp_src
        sta vex_xf_src
        lda #>tp_src
        sta vex_xf_src + 1
        jsr vex_xf_dst_strip
xf_start:
        jsr vex_transform
xf_end:
.ifdef WIRE_LIT
lighting_start:
        jsr light_wire_faces
lighting_end:
.elseif .defined(WIRE_SHADED)
depth_start:
        ldx #TP_NVERT
        jsr depth_wire_shades
depth_end:
.endif
        lda #TP_NVERT
        sta vex_mesh_nv
        lda #TP_NFACE
        sta vex_mesh_nf
        lda #<tp_faces
        sta vex_mesh_faces
        lda #>tp_faces
        sta vex_mesh_faces + 1
        lda #<TP_NEDGE
        sta vex_mesh_ne
        lda #>TP_NEDGE
        sta vex_mesh_ne + 1
        lda #<tp_edges
        sta vex_mesh_edges
        lda #>tp_edges
        sta vex_mesh_edges + 1
        lda #$77
        sta vex_mesh_color
prep_end:
        bra prep_end
.endproc

.proc run_mesh
        sei
        jsr vex_begin_frame
mesh_start:
.ifdef WIRE_LIT
        jsr vex_draw_mesh_wire_face_shaded
.elseif .defined(WIRE_SHADED)
        jsr vex_draw_mesh_wire_shaded
.else
        jsr vex_draw_mesh_wire
.endif
mesh_end:
        bra mesh_end
.endproc

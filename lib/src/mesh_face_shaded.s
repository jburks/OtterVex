; Optional face intensity consumer, using only front-facing adjacent faces.
.include "vex.inc"

.segment "BSS"
vex_mesh_face_shade: .res 2
vex_mesh_face_shade_map: .res 2

MESH_SHADED = 1
MESH_FACE_SHADED = 1
.include "mesh.inc"

.segment "CODE"
.proc vex_draw_mesh_wire_face_shaded
        lda vex_mesh_face_shade
        ora vex_mesh_face_shade+1
        bne shaded
        jmp vex_draw_mesh_wire
shaded:
        lda vex_mesh_face_shade
        sta vex_mesh_face_shaded_core::shade_a+1
        sta vex_mesh_face_shaded_core::shade_b+1
        sta vex_mesh_face_shaded_core::shade_only0+1
        sta vex_mesh_face_shaded_core::shade_only1+1
        lda vex_mesh_face_shade+1
        sta vex_mesh_face_shaded_core::shade_a+2
        sta vex_mesh_face_shaded_core::shade_b+2
        sta vex_mesh_face_shaded_core::shade_only0+2
        sta vex_mesh_face_shaded_core::shade_only1+2
        lda vex_mesh_face_shade_map
        sta vex_mesh_face_shaded_core::shade_map+1
        lda vex_mesh_face_shade_map+1
        sta vex_mesh_face_shaded_core::shade_map+2
        jmp vex_mesh_face_shaded_core
.endproc

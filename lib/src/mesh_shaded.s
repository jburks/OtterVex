; Optional shade consumer; lighting/depth policy belongs to the caller.
.include "vex.inc"

.segment "BSS"
vex_mesh_shade: .res 2
vex_mesh_shade_map: .res 2

MESH_SHADED = 1
.include "mesh.inc"

.segment "CODE"
.proc vex_draw_mesh_wire_shaded
        lda vex_mesh_shade
        ora vex_mesh_shade+1
        bne shaded
        jmp vex_draw_mesh_wire
shaded:
        lda vex_mesh_shade
        sta vex_mesh_shaded_core::shade_a+1
        sta vex_mesh_shaded_core::shade_b+1
        lda vex_mesh_shade+1
        sta vex_mesh_shaded_core::shade_a+2
        sta vex_mesh_shaded_core::shade_b+2
        lda vex_mesh_shade_map
        sta vex_mesh_shaded_core::shade_map+1
        lda vex_mesh_shade_map+1
        sta vex_mesh_shaded_core::shade_map+2
        jmp vex_mesh_shaded_core
.endproc

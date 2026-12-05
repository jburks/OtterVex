.include "vera.inc"
.ifndef VEX_BPP
VEX_BPP = 8
.endif
.include "ottervex.inc"
.segment "CODE"
        jmp *
        .addr vex_draw_line, vex_lines_flush, vex_draw_triangle
        .addr vex_begin_frame, vex_end_frame, vex_flip, vex_clear_visible
        .addr vex_save_state, vex_init_video, vex_install_irq, vex_restore_state
        .addr vex_target_sprite
        .addr vex_draw_mesh_wire_shaded
        .addr vex_draw_mesh_wire_face_shaded

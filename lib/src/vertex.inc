; Vertex slots: the transformed vertices that shapes, strips, meshes and single
; lines are built from. Slots 0..VSLOTS-1 are general; the slots above are
; reserved for particular routines.

.segment "BSS"
; Each array is one page, page-aligned (when the linker configuration aligns BSS, as
; lib/cx16-ottervex-asm.cfg and lib/c/cx16-ottervex.cfg do), so an indexed read never
; crosses a page: that would cost a cycle, and make speed depend on where the arrays land.
.align 256
vex_vsxl:       .res 256         ; transformed shape, strip or mesh vertices, plus
vex_vsxh:       .res 256         ; vex_draw_line's two ends, vex_draw_triangle_wire's
vex_vsy:        .res 256         ; three, and two near-plane crossing points
vex_vsyh:       .res 256    
vex_von:        .res 256         ; 1 if on screen
vex_vfront:     .res 256         ; 3D: $80 if in front of the near plane

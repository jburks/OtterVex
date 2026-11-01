; Vertex slots: the transformed vertices that shapes, strips, meshes and single
; lines are built from. Slots 0..VSLOTS-1 are general; the slots above are
; reserved for particular routines.

.segment "BSS"
vsxl:       .res VSLOTS + 7     ; transformed shape, strip or mesh vertices, plus
vsxh:       .res VSLOTS + 7     ; draw_line's two ends, draw_triangle_wire's
vsy:        .res VSLOTS + 7     ; three, and two near-plane crossing points
vsyh:       .res VSLOTS + 7
von:        .res VSLOTS + 7     ; 1 if on screen
vfront:     .res VSLOTS + 7     ; 3D: $80 if in front of the near plane
LV0 = VSLOTS                    ; draw_line's vertex slots
LV1 = VSLOTS + 1
TV0 = VSLOTS + 2                ; draw_triangle_wire's vertex slots
NV0 = VSLOTS + 5                ; draw_strip3d_wire's near-plane crossing points
NV1 = VSLOTS + 6
.assert NV1 < 256, error, "vertex slots must fit a byte"

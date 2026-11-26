; Strip and mesh vertex inputs (camera space for 3D) and strip scratch, shared by the
; strip, 3D strip, mesh, transform and projection modules.

.segment "DATA"
; Triangle strip inputs: vex_strip_n vertices (16-bit signed, high bytes start at 0)
; and the colour. The vertex arrays also hold the vertices of a mesh
; (vex_draw_mesh_wire), up to VSLOTS of them.
; (One page each, page-aligned: see vertex.inc.)
.align 256
vex_strip_x:    .res 256, 0  
vex_strip_xh:   .res 256, 0  
vex_strip_y:    .res 256, 0  
vex_strip_yh:   .res 256, 0  
vex_strip_z:    .res 256, 0        ; (3D strips and meshes: camera-space z)
vex_strip_zh:   .res 256, 0  
vex_strip_n:    .byte 0
vex_strip_color: .byte 0
.segment "BSS"
vex_strip_i:    .res 1              ; vex_draw_strip: the triangle being drawn,
vex_strip_left: .res 1              ; how many remain,
vex_strip_front: .res MAXSTRIP      ; vex_draw_strip_wire: bit 7 set if triangle i faces front
vex_strip_sva:        .res 1              ; vex_strip_area: the triangle's vertices
vex_strip_svb:        .res 1
vex_strip_svc:        .res 1
.segment "CODE"

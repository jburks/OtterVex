; C adapter, "mesh": Wireframe meshes. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_mesh_wire

.segment "CODE"

; struct vex_mesh { unsigned char nv, nf; unsigned int ne;
;                   const unsigned char *faces, *edges; };
; void vex_mesh_wire(const struct vex_mesh *m, unsigned char color): the mesh's
; vertices are in vex_strip_x/y/z (see vex_vertex3).
_vex_mesh_wire:
        sta vex_mesh_color
        GETW 0, ptr1
        ldy #0
        lda (ptr1),y
        sta vex_mesh_nv
        iny
        lda (ptr1),y
        sta vex_mesh_nf
        iny
        lda (ptr1),y
        sta vex_mesh_ne
        iny
        lda (ptr1),y
        sta vex_mesh_ne+1
        iny
        lda (ptr1),y
        sta vex_mesh_faces
        iny
        lda (ptr1),y
        sta vex_mesh_faces+1
        iny
        lda (ptr1),y
        sta vex_mesh_edges
        iny
        lda (ptr1),y
        sta vex_mesh_edges+1
        POP 2
        jmp vex_draw_mesh_wire

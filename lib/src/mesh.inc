; draw_mesh_wire: perspective wireframe of a whole indexed triangle mesh.

.segment "BSS"
; Mesh inputs (draw_mesh_wire): vertices in strip_x/y/z, and
mesh_nv:    .res 1              ; the number of vertices,
mesh_nf:    .res 1              ; faces (< 255): 3 vertex indices each,
mesh_faces: .res 2              ;   counter-clockwise seen from outside,
mesh_ne:    .res 2              ; and edges: vertex indices a, b and the faces
mesh_edges: .res 2              ;   on either side, f0, f1 ($FF: none)
mesh_color: .res 1
mesh_i:     .res 1              ; draw_mesh_wire: the face being done,
mesh_left:  .res 2              ; edges left
mface:      .res 256            ; bit 7 set if face i faces front ($FF: never)
.segment "CODE"

; draw_mesh_wire: draw a triangle mesh given in camera space as a perspective
; wireframe: mesh_nv vertices in strip_x, strip_y, strip_z (as for
; draw_strip3d_wire, at most VSLOTS), mesh_nf faces at mesh_faces, mesh_ne edges
; at mesh_edges, in mesh_color. Each vertex is projected once, each face's
; facing decided once (back-face culling, with near-plane cutting), and each
; edge drawn once, if a face on either side faces front, clipped at the near
; plane and the screen; then one flush.
.proc draw_mesh_wire
        jsr mult_begin
        ldx mesh_nv
        jsr project_verts

        lda mesh_faces          ; faces
        sta mptr
        lda mesh_faces+1
        sta mptr+1
        stz mesh_i
face:   lda mesh_i
        cmp mesh_nf
        beq edges
        ldy #0
        lda (mptr),y
        sta sva
        iny
        lda (mptr),y
        sta svb
        iny
        lda (mptr),y
        sta svc
        jsr facing3d
        ldx mesh_i
        sta mface,x
        clc
        lda mptr
        adc #3
        sta mptr
        bcc :+
        inc mptr+1
:       inc mesh_i
        bra face

edges:  stz mface+$FF           ; "no face" never faces front
        lda mesh_edges
        sta mptr
        lda mesh_edges+1
        sta mptr+1
        lda mesh_ne
        sta mesh_left
        lda mesh_ne+1
        sta mesh_left+1
        lda mesh_color
        sta lcolor
edge:   lda mesh_left
        ora mesh_left+1
        beq done
        ldy #2                  ; a face on either side in front?
        lda (mptr),y
        tax
        lda mface,x
        sta t
        iny
        lda (mptr),y
        tax
        lda mface,x
        ora t
        bpl next
        ldy #1                  ; edge a-b
        lda (mptr),y
        tax
        lda (mptr)
        tay
        jsr draw_strip3d_wire::edge3
next:   clc
        lda mptr
        adc #4
        sta mptr
        bcc :+
        inc mptr+1
:       lda mesh_left
        bne :+
        dec mesh_left+1
:       dec mesh_left
        jmp edge
done:   jmp lines_flush
.endproc

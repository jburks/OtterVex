; vex_draw_mesh_wire: perspective wireframe of a whole indexed triangle mesh.

.ifndef MESH_SHADED
.segment "BSS"
; Mesh inputs (vex_draw_mesh_wire): vertices in vex_strip_x/y/z, and
vex_mesh_nv:    .res 1              ; the number of vertices,
vex_mesh_nf:    .res 1              ; faces (< 255): 3 vertex indices each,
vex_mesh_faces: .res 2              ;   counter-clockwise seen from outside,
vex_mesh_ne:    .res 2              ; and edges: vertex indices a, b and the faces
vex_mesh_edges: .res 2              ;   on either side, f0, f1 ($FF: none)
vex_mesh_color: .res 1
vex_mesh_i:     .res 1              ; vex_draw_mesh_wire: the face being done,
vex_mesh_eol:   .res 2              ; the end of the edge list
.align 256
vex_mesh_mface:      .res 256            ; bit 7 set if face i faces front ($FF: never)
.endif
.segment "CODE"

; vex_draw_mesh_wire: draw a triangle mesh given in camera space as a perspective
; wireframe: vex_mesh_nv vertices in vex_strip_x, vex_strip_y, vex_strip_z (as for
; vex_draw_strip3d_wire, at most VSLOTS), vex_mesh_nf faces at vex_mesh_faces, vex_mesh_ne edges
; at vex_mesh_edges, in vex_mesh_color. Each vertex is projected once, each face's
; facing decided once (back-face culling, with near-plane cutting), and each
; edge drawn once, if a face on either side faces front, clipped at the near
; plane and the screen; then one flush.
.ifdef MESH_FACE_SHADED
.proc vex_mesh_face_shaded_core
.elseif .defined(MESH_SHADED)
.proc vex_mesh_shaded_core
.else
.proc vex_draw_mesh_wire
.endif
        jsr vex_mult_begin
        ldx vex_mesh_nv
        jsr vex_project_verts

        lda vex_mesh_faces          ; faces
        sta vex_mptr
        lda vex_mesh_faces+1
        sta vex_mptr+1
        stz vex_mesh_i
        lda vex_mesh_nf
        bne :+
        jmp edges
:       lda vex_proj_pv_behind           ; every vertex in front of the near plane (the usual case)?
        beq face
        jmp slowface

        ; Fast path: all vertices are in front, so each face's facing is just the sign of its
        ; area, computed here with the vertices in registers.
face:   ldy #1
        lda (vex_mptr),y            ; b
        tax
        stx vex_strip_svb
        iny
        lda (vex_mptr),y            ; c
        sta vex_strip_svc
        lda (vex_mptr)              ; a
        tay
        STRIP_AREA_CORE
        ldx vex_mesh_i
        sta vex_mesh_mface,x
        clc
        lda vex_mptr
        adc #3
        sta vex_mptr
        bcc :+
        inc vex_mptr+1
:       inx
        stx vex_mesh_i
        cpx vex_mesh_nf
        beq :+
        jmp face
:       bra edges

        ; Some vertex is behind the near plane: faces may need cutting (vex_near_facing).
slowface:
        ldy #0
        lda (vex_mptr),y
        sta vex_strip_sva
        iny
        lda (vex_mptr),y
        sta vex_strip_svb
        iny
        lda (vex_mptr),y
        sta vex_strip_svc
        jsr vex_near_facing
        ldx vex_mesh_i
        sta vex_mesh_mface,x
        clc
        lda vex_mptr
        adc #3
        sta vex_mptr
        bcc :+
        inc vex_mptr+1
:       inx
        stx vex_mesh_i
        cpx vex_mesh_nf
        bne slowface

edges:  stz vex_mesh_mface+$FF           ; "no face" never faces front
        lda vex_mesh_edges
        sta vex_mptr
        lda vex_mesh_edges+1
        sta vex_mptr+1
        lda vex_mesh_color
        sta vex_lcolor
        lda vex_mesh_ne             ; the end of the edge list: vex_mesh_edges + 4 * vex_mesh_ne
        ldx vex_mesh_ne+1
        stx vex_mesh_eol+1
        asl a
        rol vex_mesh_eol+1
        asl a
        rol vex_mesh_eol+1
        sta vex_mesh_eol
        lda vex_mesh_ne
        ora vex_mesh_ne+1
        beq done
        clc
        lda vex_mesh_eol
        adc vex_mesh_edges
        sta vex_mesh_eol
        lda vex_mesh_eol+1
        adc vex_mesh_edges+1
        sta vex_mesh_eol+1

edge:   ldy #2                  ; a face on either side in front?
        lda (vex_mptr),y
        tax
        iny
        lda (vex_mptr),y
        tay
        lda vex_mesh_mface,x
        ora vex_mesh_mface,y
        bpl next
.ifdef MESH_FACE_SHADED
        lda vex_mesh_mface,x
        bpl only1
        lda vex_mesh_mface,y
        bpl only0
shade_a:
        lda $FFFF,x
        clc
shade_b:
        adc $FFFF,y
        lsr a
        bra color
only0:
shade_only0:
        lda $FFFF,x
        bra color
only1:
shade_only1:
        lda $FFFF,y
color:  tax
shade_map:
        lda $FFFF,x
        sta vex_lcolor
.endif
        ldy #1                  ; edge a-b
        lda (vex_mptr),y
        tax
        lda (vex_mptr)
        tay
.ifdef MESH_SHADED
.ifndef MESH_FACE_SHADED
        phy
shade_a:
        lda $FFFF,y
        clc
shade_b:
        adc $FFFF,x
        lsr a
        tay
shade_map:
        lda $FFFF,y
        sta vex_lcolor
        ply
.endif
.endif
        lda vex_vfront,y            ; both ends in front and on screen: straight to the line
        and vex_vfront,x
        bpl general
        lda vex_von,y
        and vex_von,x
        beq general
        jsr vex_line_core
        bra next
general:
        jsr vex_near_edge3
next:   clc
        lda vex_mptr
        adc #4
        sta vex_mptr
        bcc :+
        inc vex_mptr+1
:       cmp vex_mesh_eol            ; (A = the low byte)
        lda vex_mptr+1
        sbc vex_mesh_eol+1
        bcc edge
done:   jmp vex_lines_flush
.endproc

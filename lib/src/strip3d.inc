; vex_draw_strip3d_wire: perspective wireframe triangle strips in camera space.

.segment "BSS"
vex_s3d_tri3:       .res 3              ; vex_draw_strip3d_wire: a triangle being cut,
vex_s3d_poly:       .res 4              ; the vertices of its part in front,
vex_s3d_npoly:      .res 1
vex_s3d_nvnext:     .res 1              ; the next slot for a crossing point,
vex_s3d_cutk:       .res 1              ; the corner being walked,
vex_s3d_cv:         .res 1              ; and that corner and the next
vex_s3d_cw:         .res 1
vex_s3d_e3i:        .res 1              ; an edge's ends
vex_s3d_e3j:        .res 1
.segment "RODATA"
vex_s3d_cut_next:   .byte 1, 2, 0       ; vex_draw_strip3d_wire: the next corner of a triangle
.segment "CODE"

; vex_draw_strip3d_wire: draw a triangle strip given in camera space - vex_strip_x,
; vex_strip_y, vex_strip_z (16-bit signed: x right, y down, z = depth ahead of the
; camera; |x|, |y|, |z| <= 1023 and z < PROJ_SIZE), vex_strip_n vertices - as a
; perspective wireframe in vex_strip_color, clipped at the near plane z = Z_NEAR.
; Triangles, the odd-triangle swap and the edge rule are those of
; vex_draw_strip_wire. Facing: a triangle wholly in front of the near plane faces
; front if it is counter-clockwise on screen; one crossing the plane is first
; cut at it (which keeps its orientation) and the winding of the part in front
; decides; one wholly behind is not drawn. An edge with one end behind the plane
; is drawn from the other end to where it crosses the plane; edges are then
; clipped to the screen as needed. Uses vertex slots 0..strip_n-1, NV0 and NV1.
.proc vex_draw_strip3d_wire
        lda vex_strip_n
        cmp #3
        bcs :+
        rts                     ; fewer than 3 vertices: no triangles
:       sbc #2                  ; (carry set)
        sta vex_strip_left
        jsr vex_mult_begin

        ldx vex_strip_n             ; project the vertices in front of the near plane
        jsr vex_project_verts

        ; Facing of each triangle (even t: vertices t, t+1, t+2; odd t swaps the
        ; first two). Bit 7 of vex_strip_front set = front-facing.
        ldx #0
face:   stx vex_strip_i
        txa
        lsr a
        bcs :+
        stx vex_strip_sva                 ; even
        inx
        stx vex_strip_svb
        bra :++
:       stx vex_strip_svb                 ; odd
        inx
        stx vex_strip_sva
:       inx
        stx vex_strip_svc
        jsr vex_proj_facing3d
        ldx vex_strip_i
        sta vex_strip_front,x
        inx
        cpx vex_strip_left
        bne face

        ; Edges, as in vex_draw_strip_wire.
        lda vex_strip_color
        sta vex_lcolor
        ldx #0
edges:  stx vex_strip_i
        lda vex_strip_front,x
        cpx #0
        beq :+
        ora vex_strip_front-1,x
:       tay                     ; (flags from A, not from cpx)
        bpl :+
        txa                     ; edge t-(t+1)
        tay
        inx
        jsr edge3
:       ldx vex_strip_i
        lda vex_strip_front,x
        bpl :+
        txa                     ; edge t-(t+2)
        tay
        inx
        inx
        jsr edge3
:       ldx vex_strip_i
        inx
        cpx vex_strip_left
        bne edges
        dex                     ; the last triangle, n-3
        lda vex_strip_front,x
        bpl :+
        inx                     ; edge (n-2)-(n-1)
        txa
        tay
        inx
        jsr edge3
:       jmp vex_lines_flush

; edge3: the edge from strip vertex Y to strip vertex X
edge3:  sty vex_s3d_e3i
        stx vex_s3d_e3j
        lda vex_vfront,y
        and vex_vfront,x
        bpl :+
        lda vex_von,y               ; both in front: projected already
        and vex_von,x
        beq clip
        jmp vex_line_core
clip:   jmp vex_clip_line
:       lda vex_vfront,y
        ora vex_vfront,x
        bmi :+
        rts                     ; both behind the near plane
:       lda vex_vfront,y
        bpl :+
        ldy vex_s3d_e3j                 ; Y in front, X behind: Y to X's crossing point
        ldx vex_s3d_e3i
        lda #NV0
        jsr vex_proj_near_point
        ldy vex_s3d_e3i
        ldx #NV0
        jmp vex_clip_line
:       ldy vex_s3d_e3i                 ; X in front, Y behind: Y's crossing point to X
        ldx vex_s3d_e3j
        lda #NV0
        jsr vex_proj_near_point
        ldy #NV0
        ldx vex_s3d_e3j
        jmp vex_clip_line

; cut: replace sva, svb, svc - a triangle crossing the near plane - with the
; first three vertices of its part in front of the plane, in the same order
; (walking its corners: a corner in front is kept, and where the next edge
; crosses the plane its crossing point is added, in slots NV0 and NV1).
cut:    lda vex_strip_sva
        sta vex_s3d_tri3
        lda vex_strip_svb
        sta vex_s3d_tri3+1
        lda vex_strip_svc
        sta vex_s3d_tri3+2
        stz vex_s3d_npoly
        lda #NV0
        sta vex_s3d_nvnext
        ldy #0
walk:   sty vex_s3d_cutk
        lda vex_s3d_tri3,y              ; cv = this corner, cw = the next
        sta vex_s3d_cv
        lda vex_s3d_cut_next,y
        tay
        lda vex_s3d_tri3,y
        sta vex_s3d_cw
        ldx vex_s3d_cv
        lda vex_vfront,x
        bpl :+
        ldy vex_s3d_npoly               ; in front: keep it
        txa
        sta vex_s3d_poly,y
        inc vex_s3d_npoly
:       ldx vex_s3d_cv                  ; does the edge to the next corner cross?
        lda vex_vfront,x
        ldx vex_s3d_cw
        eor vex_vfront,x
        bpl nocross
        ldx vex_s3d_cv
        lda vex_vfront,x
        bmi :+
        ldy vex_s3d_cv                  ; this corner behind, the next in front
        ldx vex_s3d_cw
        bra :++
:       ldy vex_s3d_cw                  ; this corner in front, the next behind
        ldx vex_s3d_cv
:       lda vex_s3d_nvnext
        jsr vex_proj_near_point
        ldy vex_s3d_npoly
        lda vex_s3d_nvnext
        sta vex_s3d_poly,y
        inc vex_s3d_npoly
        inc vex_s3d_nvnext
nocross:
        ldy vex_s3d_cutk
        iny
        cpy #3
        bne walk
        lda vex_s3d_poly
        sta vex_strip_sva
        lda vex_s3d_poly+1
        sta vex_strip_svb
        lda vex_s3d_poly+2
        sta vex_strip_svc
        rts
.endproc

; Entry points inside vex_draw_strip3d_wire used by other modules (scoped labels cannot
; be imported): cut, the near-plane cut of one triangle (vex_proj_* uses it), and edge3,
; one 3D edge (vex_draw_mesh_wire).
vex_s3d_cut   = vex_draw_strip3d_wire::cut
vex_s3d_edge3 = vex_draw_strip3d_wire::edge3

; vex_draw_strip3d_wire: perspective wireframe triangle strips in camera space (the near
; plane: near.inc).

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
        jsr vex_near_facing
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
        jsr vex_near_edge3
:       ldx vex_strip_i
        lda vex_strip_front,x
        bpl :+
        txa                     ; edge t-(t+2)
        tay
        inx
        inx
        jsr vex_near_edge3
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
        jsr vex_near_edge3
:       jmp vex_lines_flush
.endproc

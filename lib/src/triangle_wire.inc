; Wireframe triangles: vex_draw_triangle_wire.

; vex_draw_triangle_wire: draw the edges of the triangle tx/ty+0, +1, +2 (16-bit,
; within +/-1023) in tcolor, if it is front-facing (counter-clockwise on screen),
; the same rule as vex_draw_triangle. Edges are clipped to the screen as needed. The
; edges are added to the line list together and erased with it.
.proc vex_draw_triangle_wire
        jsr vex_tri_front
        bcc done
        ldx #2                  ; the vertices, and whether each is on screen
:       lda vex_tx,x
        sta vex_vsxl+TV0,x
        lda vex_txh,x
        sta vex_vsxh+TV0,x
        lda vex_ty,x
        sta vex_vsy+TV0,x
        lda vex_tyh,x
        sta vex_vsyh+TV0,x
        stz vex_von+TV0,x
        lda vex_tyh,x
        bne :+
        lda vex_tgt_maxy
        cmp vex_ty,x
        bcc :+
        lda vex_txh,x
        bne :+
        lda vex_tgt_maxx
        cmp vex_tx,x
        bcc :+
        inc vex_von+TV0,x
:       dex
        bpl :--
        lda vex_tcolor
        sta vex_lcolor
        ldy #TV0                ; edges 0-1, 1-2, 2-0
        ldx #TV0 + 1
        jsr edge
        ldy #TV0 + 1
        ldx #TV0 + 2
        jsr edge
        ldy #TV0 + 2
        ldx #TV0
        jsr edge
        jmp vex_lines_flush
done:   rts

edge:   lda vex_von,y               ; both ends on screen: no clipping needed
        and vex_von,x
        beq :+
        jmp vex_line_core
:       jmp vex_clip_line
.endproc

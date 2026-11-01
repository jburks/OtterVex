; Wireframe triangles: draw_triangle_wire.

; draw_triangle_wire: draw the edges of the triangle tx/ty+0, +1, +2 (16-bit,
; within +/-1023) in tcolor, if it is front-facing (counter-clockwise on screen),
; the same rule as draw_triangle. Edges are clipped to the screen as needed. The
; edges are added to the line list together and erased with it.
.proc draw_triangle_wire
        jsr tri_front
        bcc done
        ldx #2                  ; the vertices, and whether each is on screen
:       lda tx,x
        sta vsxl+TV0,x
        lda txh,x
        sta vsxh+TV0,x
        lda ty,x
        sta vsy+TV0,x
        lda tyh,x
        sta vsyh+TV0,x
        stz von+TV0,x
        lda tyh,x
        bne :+
        lda tgt_maxy
        cmp ty,x
        bcc :+
        lda txh,x
        bne :+
        lda tgt_maxx
        cmp tx,x
        bcc :+
        inc von+TV0,x
:       dex
        bpl :--
        lda tcolor
        sta lcolor
        ldy #TV0                ; edges 0-1, 1-2, 2-0
        ldx #TV0 + 1
        jsr edge
        ldy #TV0 + 1
        ldx #TV0 + 2
        jsr edge
        ldy #TV0 + 2
        ldx #TV0
        jsr edge
        jmp lines_flush
done:   rts

edge:   lda von,y               ; both ends on screen: no clipping needed
        and von,x
        beq :+
        jmp line_core
:       jmp clip_line
.endproc

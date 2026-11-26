; Wireframe triangle strips: vex_draw_strip_wire (each edge once). The filled strips are
; strip.inc; the facing test, vex_strip_area, is in stripdata.inc.

.segment "CODE"

; vex_draw_strip_wire: draw the same strip (16-bit vertices, within +/-1023) as
; wireframe, with the same triangles, odd-triangle swap and back-face culling as
; vex_draw_strip, but each edge once: edge k-(k+1) belongs to triangles k-1 and k,
; edge k-(k+2) to triangle k alone, and an edge is drawn if any triangle that has
; it faces front. Edges are clipped as needed and added to the line list
; together, with one flush. Uses vertex slots 0..strip_n-1.
.proc vex_draw_strip_wire
        lda vex_strip_n
        cmp #3
        bcs :+
        rts                     ; fewer than 3 vertices: no triangles
:       sbc #2                  ; (carry set)
        sta vex_strip_left          ; triangles
        ldx vex_strip_n             ; the vertices, and whether each is on screen
        dex
copy:   lda vex_strip_x,x
        sta vex_vsxl,x
        lda vex_strip_xh,x
        sta vex_vsxh,x
        lda vex_strip_y,x
        sta vex_vsy,x
        lda vex_strip_yh,x
        sta vex_vsyh,x
        stz vex_von,x
        lda vex_strip_yh,x
        bne :+
        lda vex_tgt_maxy
        cmp vex_strip_y,x
        bcc :+
        lda vex_strip_xh,x
        bne :+
        lda vex_tgt_maxx
        cmp vex_strip_x,x
        bcc :+
        inc vex_von,x
:       dex
        bpl copy

        ; Facing of each triangle: even t uses vertices t, t+1, t+2; odd t swaps
        ; the first two. Bit 7 of the area's top byte set = front-facing.
        jsr vex_mult_begin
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
        jsr vex_strip_area
        ldx vex_strip_i
        sta vex_strip_front,x
        inx
        cpx vex_strip_left
        bne face

        ; Edges, in triangle order: for triangle t, the edge t-(t+1) (if t or
        ; t-1 faces front) and the edge t-(t+2) (if t does); then the last edge,
        ; (n-2)-(n-1), which only the last triangle has.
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
        jsr edge
:       ldx vex_strip_i
        lda vex_strip_front,x
        bpl :+
        txa                     ; edge t-(t+2)
        tay
        inx
        inx
        jsr edge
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
        jsr edge
:       jmp vex_lines_flush

edge:   lda vex_von,y               ; from vertex Y to vertex X
        and vex_von,x
        beq :+
        jmp vex_line_core
:       jmp vex_clip_line
.endproc

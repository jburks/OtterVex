; Filled triangle strips: vex_draw_strip and vex_draw_strips_indexed. (The wireframe
; strip is strip_wire.inc.)

.segment "CODE"

; vex_draw_strip: draw the triangle strip vex_strip_x/vex_strip_y (vex_strip_n vertices) filled
; in vex_strip_color. Triangle i is made of vertices i, i+1, i+2; as in OpenGL, on
; odd triangles the first two are swapped (i+1, i, i+2), so every triangle has
; the winding of the first one and back-face culling applies normally: author
; the strip with its first triangle counter-clockwise on screen. Each triangle
; follows the rules of vex_draw_triangle (so must be on screen).
.proc vex_draw_strip
        lda vex_strip_color
        sta vex_tcolor
        lda vex_strip_n
        sec
        sbc #2
        bcc done                ; fewer than 3 vertices: no triangles
        beq done
        sta vex_strip_left
        stz vex_strip_i
tri:    lda vex_strip_i             ; even triangle: vertices i, i+1, i+2
        tay                     ; odd triangle:  vertices i+1, i, i+2
        and #1
        beq :+
        iny
:       ldx #0
        jsr vertex
        lda vex_strip_i
        tay
        and #1
        bne :+
        iny
:       ldx #1
        jsr vertex
        ldy vex_strip_i
        iny
        iny
        ldx #2
        jsr vertex
        jsr vex_draw_triangle
        inc vex_strip_i
        dec vex_strip_left
        bne tri
done:   rts

vertex: lda vex_strip_x,y           ; triangle vertex X = strip vertex Y
        sta vex_tx,x
        lda vex_strip_xh,y
        sta vex_txh,x
        lda vex_strip_y,y
        sta vex_ty,x
        lda vex_strip_yh,y
        sta vex_tyh,x
        rts
.endproc

; vex_draw_strips_indexed: filled triangle strips whose vertices are vertex slots (for example
; projected once by vex_project_verts), each strip with its own colour, without gathering each
; strip into the strip arrays first. Inputs: vex_istrip_n strips; vex_istrip_sizes, a table of each
; strip's vertex count (fewer than 3 draws nothing); vex_istrip_index, the slot numbers of all the
; strips' vertices, one strip after another (at most 256 entries in all); vex_istrip_colors, each
; strip's colour. Triangles, the odd-triangle swap and culling are those of vex_draw_strip, and
; each triangle must be on the target (as for vex_draw_triangle: one with a vertex off the target
; is not drawn). The three tables' addresses are patched into the loop (the code is in RAM).
.segment "BSS"
vex_istrip_n:      .res 1
vex_istrip_sizes:  .res 2
vex_istrip_index:  .res 2
vex_istrip_colors: .res 2
vex_strip_is_k:       .res 1              ; the strip being drawn,
vex_strip_is_o:       .res 1              ; the index of its first vertex,
vex_strip_is_i:       .res 1              ; of the current triangle's first vertex,
vex_strip_is_t:       .res 1              ; triangles left in the strip,
vex_strip_is_odd:     .res 1              ; and 1 on odd triangles
.segment "CODE"

; Triangle vertex j from the slot in A
.macro IS_PUT j
        tax
        lda vex_vsxl,x
        sta vex_tx + j
        lda vex_vsxh,x
        sta vex_txh + j
        lda vex_vsy,x
        sta vex_ty + j
        lda vex_vsyh,x
        sta vex_tyh + j
.endmacro

.proc vex_draw_strips_indexed
        lda vex_istrip_n
        bne :+
        rts
:       lda vex_istrip_sizes        ; patch the tables into the loop
        sta szl + 1
        sta szl2 + 1
        lda vex_istrip_sizes + 1
        sta szl + 2
        sta szl2 + 2
        lda vex_istrip_colors
        sta col + 1
        lda vex_istrip_colors + 1
        sta col + 2
        lda vex_istrip_index        ; e0, o1: index[i]; e1, o0: index[i + 1]; e2: index[i + 2]
        sta e0 + 1
        sta o1 + 1
        ldx vex_istrip_index + 1
        stx e0 + 2
        stx o1 + 2
        clc
        adc #1
        sta e1 + 1
        sta o0 + 1
        txa
        adc #0
        sta e1 + 2
        sta o0 + 2
        lda vex_istrip_index
        clc
        adc #2
        sta e2 + 1
        txa
        adc #0
        sta e2 + 2
        stz vex_strip_is_k
        stz vex_strip_is_o

strip:  ldy vex_strip_is_k
szl:    lda $FFFF,y
        sec
        sbc #2
        beq :+                  ; fewer than 3 vertices
        bcs ok
:       jmp nexts
ok:     sta vex_strip_is_t
col:    lda $FFFF,y
        sta vex_tcolor
        lda vex_strip_is_o
        sta vex_strip_is_i
        stz vex_strip_is_odd

tri:    ldy vex_strip_is_i
        lda vex_strip_is_odd
        bne odd
e0:     lda $FFFF,y             ; even: vertices i, i+1, i+2
        IS_PUT 0
e1:     lda $FFFF,y
        IS_PUT 1
        bra v2
odd:                            ; odd: i+1, i, i+2
o0:     lda $FFFF,y
        IS_PUT 0
o1:     lda $FFFF,y
        IS_PUT 1
v2:
e2:     lda $FFFF,y
        IS_PUT 2
        jsr vex_draw_triangle
        inc vex_strip_is_i
        lda vex_strip_is_odd
        eor #1
        sta vex_strip_is_odd
        dec vex_strip_is_t
        beq nexts
        jmp tri

nexts:  ldy vex_strip_is_k                ; the next strip starts after this one's vertices
szl2:   lda $FFFF,y
        clc
        adc vex_strip_is_o
        sta vex_strip_is_o
        iny
        sty vex_strip_is_k
        cpy vex_istrip_n
        beq :+
        jmp strip
:       rts
.endproc

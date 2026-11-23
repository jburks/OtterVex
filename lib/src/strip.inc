; Triangle strips: vex_draw_strip (filled) and vex_draw_strip_wire (wireframe, each edge
; once), and the signed-area facing test they share with the 3D code.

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
ovx_strip_i:    .res 1              ; vex_draw_strip: the triangle being drawn,
ovx_strip_left: .res 1              ; how many remain,
ovx_strip_front: .res MAXSTRIP      ; vex_draw_strip_wire: bit 7 set if triangle i faces front
ovx_strip_sva:        .res 1              ; ovx_strip_area: the triangle's vertices
ovx_strip_svb:        .res 1
ovx_strip_svc:        .res 1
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
        sta ovx_strip_left
        stz ovx_strip_i
tri:    lda ovx_strip_i             ; even triangle: vertices i, i+1, i+2
        tay                     ; odd triangle:  vertices i+1, i, i+2
        and #1
        beq :+
        iny
:       ldx #0
        jsr vertex
        lda ovx_strip_i
        tay
        and #1
        bne :+
        iny
:       ldx #1
        jsr vertex
        ldy ovx_strip_i
        iny
        iny
        ldx #2
        jsr vertex
        jsr vex_draw_triangle
        inc ovx_strip_i
        dec ovx_strip_left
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
        sta ovx_strip_left          ; triangles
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
        lda ovx_tgt_maxy
        cmp vex_strip_y,x
        bcc :+
        lda vex_strip_xh,x
        bne :+
        lda ovx_tgt_maxx
        cmp vex_strip_x,x
        bcc :+
        inc vex_von,x
:       dex
        bpl copy

        ; Facing of each triangle: even t uses vertices t, t+1, t+2; odd t swaps
        ; the first two. Bit 7 of the area's top byte set = front-facing.
        jsr vex_mult_begin
        ldx #0
face:   stx ovx_strip_i
        txa
        lsr a
        bcs :+
        stx ovx_strip_sva                 ; even
        inx
        stx ovx_strip_svb
        bra :++
:       stx ovx_strip_svb                 ; odd
        inx
        stx ovx_strip_sva
:       inx
        stx ovx_strip_svc
        jsr ovx_strip_area
        ldx ovx_strip_i
        sta ovx_strip_front,x
        inx
        cpx ovx_strip_left
        bne face

        ; Edges, in triangle order: for triangle t, the edge t-(t+1) (if t or
        ; t-1 faces front) and the edge t-(t+2) (if t does); then the last edge,
        ; (n-2)-(n-1), which only the last triangle has.
        lda vex_strip_color
        sta vex_lcolor
        ldx #0
edges:  stx ovx_strip_i
        lda ovx_strip_front,x
        cpx #0
        beq :+
        ora ovx_strip_front-1,x
:       tay                     ; (flags from A, not from cpx)
        bpl :+
        txa                     ; edge t-(t+1)
        tay
        inx
        jsr edge
:       ldx ovx_strip_i
        lda ovx_strip_front,x
        bpl :+
        txa                     ; edge t-(t+2)
        tay
        inx
        inx
        jsr edge
:       ldx ovx_strip_i
        inx
        cpx ovx_strip_left
        bne edges
        dex                     ; the last triangle, n-3
        lda ovx_strip_front,x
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
ovx_strip_is_k:       .res 1              ; the strip being drawn,
ovx_strip_is_o:       .res 1              ; the index of its first vertex,
ovx_strip_is_i:       .res 1              ; of the current triangle's first vertex,
ovx_strip_is_t:       .res 1              ; triangles left in the strip,
ovx_strip_is_odd:     .res 1              ; and 1 on odd triangles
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
        stz ovx_strip_is_k
        stz ovx_strip_is_o

strip:  ldy ovx_strip_is_k
szl:    lda $FFFF,y
        sec
        sbc #2
        beq :+                  ; fewer than 3 vertices
        bcs ok
:       jmp nexts
ok:     sta ovx_strip_is_t
col:    lda $FFFF,y
        sta vex_tcolor
        lda ovx_strip_is_o
        sta ovx_strip_is_i
        stz ovx_strip_is_odd

tri:    ldy ovx_strip_is_i
        lda ovx_strip_is_odd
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
        inc ovx_strip_is_i
        lda ovx_strip_is_odd
        eor #1
        sta ovx_strip_is_odd
        dec ovx_strip_is_t
        beq nexts
        jmp tri

nexts:  ldy ovx_strip_is_k                ; the next strip starts after this one's vertices
szl2:   lda $FFFF,y
        clc
        adc ovx_strip_is_o
        sta ovx_strip_is_o
        iny
        sty ovx_strip_is_k
        cpy vex_istrip_n
        beq :+
        jmp strip
:       rts
.endproc

; ovx_strip_area: A = the top byte of the signed area of strip vertices sva, svb,
; svc (in the vertex arrays): bit 7 set when it is negative, which is a
; counter-clockwise (front-facing) triangle on screen. Requires vex_mult_begin.
;   area = (xb - xa)(yc - ya) + (xc - xa)(ya - yb)
; STRIP_AREA_CORE: the area, with Y = vertex sva and X = vertex svb already loaded (the mesh loop
; has them in registers); leaves the top byte in A. Needs svb and svc in memory.
.macro STRIP_AREA_CORE
        bit FX_ACCUM_RESET
        sec                     ; [xb - xa, yc - ya]
        lda vex_vsxl,x
        sbc vex_vsxl,y
        sta FX_CACHE_L
        lda vex_vsxh,x
        sbc vex_vsxh,y
        sta FX_CACHE_M
        ldx ovx_strip_svc
        sec
        lda vex_vsy,x
        sbc vex_vsy,y
        sta FX_CACHE_H
        lda vex_vsyh,x
        sbc vex_vsyh,y
        sta FX_CACHE_U
        bit FX_ACCUM
        sec                     ; [xc - xa, ya - yb]
        lda vex_vsxl,x
        sbc vex_vsxl,y
        sta FX_CACHE_L
        lda vex_vsxh,x
        sbc vex_vsxh,y
        sta FX_CACHE_M
        ldx ovx_strip_svb
        sec
        lda vex_vsy,y
        sbc vex_vsy,x
        sta FX_CACHE_H
        lda vex_vsyh,y
        sbc vex_vsyh,x
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = area (32-bit)
        lda #<SCRATCH + 3
        sta VERA_ADDR_L
        lda VERA_DATA1          ; its top byte
.endmacro

.proc ovx_strip_area
        ldy ovx_strip_sva
        ldx ovx_strip_svb
        STRIP_AREA_CORE
        rts
.endproc

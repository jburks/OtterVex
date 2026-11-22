; Triangle strips: draw_strip (filled) and draw_strip_wire (wireframe, each edge
; once), and the signed-area facing test they share with the 3D code.

.segment "DATA"
; Triangle strip inputs: strip_n vertices (16-bit signed, high bytes start at 0)
; and the colour. The vertex arrays also hold the vertices of a mesh
; (draw_mesh_wire), up to VSLOTS of them.
strip_x:    .res VSLOTS, 0
strip_xh:   .res VSLOTS, 0
strip_y:    .res VSLOTS, 0
strip_yh:   .res VSLOTS, 0
strip_z:    .res VSLOTS, 0      ; (3D strips and meshes: camera-space z)
strip_zh:   .res VSLOTS, 0
strip_n:    .byte 0
strip_color: .byte 0
.segment "BSS"
strip_i:    .res 1              ; draw_strip: the triangle being drawn,
strip_left: .res 1              ; how many remain,
strip_front: .res MAXSTRIP      ; draw_strip_wire: bit 7 set if triangle i faces front
sva:        .res 1              ; strip_area: the triangle's vertices
svb:        .res 1
svc:        .res 1
.segment "CODE"

; draw_strip: draw the triangle strip strip_x/strip_y (strip_n vertices) filled
; in strip_color. Triangle i is made of vertices i, i+1, i+2; as in OpenGL, on
; odd triangles the first two are swapped (i+1, i, i+2), so every triangle has
; the winding of the first one and back-face culling applies normally: author
; the strip with its first triangle counter-clockwise on screen. Each triangle
; follows the rules of draw_triangle (so must be on screen).
.proc draw_strip
        lda strip_color
        sta tcolor
        lda strip_n
        sec
        sbc #2
        bcc done                ; fewer than 3 vertices: no triangles
        beq done
        sta strip_left
        stz strip_i
tri:    lda strip_i             ; even triangle: vertices i, i+1, i+2
        tay                     ; odd triangle:  vertices i+1, i, i+2
        and #1
        beq :+
        iny
:       ldx #0
        jsr vertex
        lda strip_i
        tay
        and #1
        bne :+
        iny
:       ldx #1
        jsr vertex
        ldy strip_i
        iny
        iny
        ldx #2
        jsr vertex
        jsr draw_triangle
        inc strip_i
        dec strip_left
        bne tri
done:   rts

vertex: lda strip_x,y           ; triangle vertex X = strip vertex Y
        sta tx,x
        lda strip_xh,y
        sta txh,x
        lda strip_y,y
        sta ty,x
        lda strip_yh,y
        sta tyh,x
        rts
.endproc

; draw_strip_wire: draw the same strip (16-bit vertices, within +/-1023) as
; wireframe, with the same triangles, odd-triangle swap and back-face culling as
; draw_strip, but each edge once: edge k-(k+1) belongs to triangles k-1 and k,
; edge k-(k+2) to triangle k alone, and an edge is drawn if any triangle that has
; it faces front. Edges are clipped as needed and added to the line list
; together, with one flush. Uses vertex slots 0..strip_n-1.
.proc draw_strip_wire
        lda strip_n
        cmp #3
        bcs :+
        rts                     ; fewer than 3 vertices: no triangles
:       sbc #2                  ; (carry set)
        sta strip_left          ; triangles
        ldx strip_n             ; the vertices, and whether each is on screen
        dex
copy:   lda strip_x,x
        sta vsxl,x
        lda strip_xh,x
        sta vsxh,x
        lda strip_y,x
        sta vsy,x
        lda strip_yh,x
        sta vsyh,x
        stz von,x
        lda strip_yh,x
        bne :+
        lda tgt_maxy
        cmp strip_y,x
        bcc :+
        lda strip_xh,x
        bne :+
        lda tgt_maxx
        cmp strip_x,x
        bcc :+
        inc von,x
:       dex
        bpl copy

        ; Facing of each triangle: even t uses vertices t, t+1, t+2; odd t swaps
        ; the first two. Bit 7 of the area's top byte set = front-facing.
        jsr mult_begin
        ldx #0
face:   stx strip_i
        txa
        lsr a
        bcs :+
        stx sva                 ; even
        inx
        stx svb
        bra :++
:       stx svb                 ; odd
        inx
        stx sva
:       inx
        stx svc
        jsr strip_area
        ldx strip_i
        sta strip_front,x
        inx
        cpx strip_left
        bne face

        ; Edges, in triangle order: for triangle t, the edge t-(t+1) (if t or
        ; t-1 faces front) and the edge t-(t+2) (if t does); then the last edge,
        ; (n-2)-(n-1), which only the last triangle has.
        lda strip_color
        sta lcolor
        ldx #0
edges:  stx strip_i
        lda strip_front,x
        cpx #0
        beq :+
        ora strip_front-1,x
:       tay                     ; (flags from A, not from cpx)
        bpl :+
        txa                     ; edge t-(t+1)
        tay
        inx
        jsr edge
:       ldx strip_i
        lda strip_front,x
        bpl :+
        txa                     ; edge t-(t+2)
        tay
        inx
        inx
        jsr edge
:       ldx strip_i
        inx
        cpx strip_left
        bne edges
        dex                     ; the last triangle, n-3
        lda strip_front,x
        bpl :+
        inx                     ; edge (n-2)-(n-1)
        txa
        tay
        inx
        jsr edge
:       jmp lines_flush

edge:   lda von,y               ; from vertex Y to vertex X
        and von,x
        beq :+
        jmp line_core
:       jmp clip_line
.endproc

; draw_strips_indexed: filled triangle strips whose vertices are vertex slots (for example
; projected once by project_verts), each strip with its own colour, without gathering each
; strip into the strip arrays first. Inputs: istrip_n strips; istrip_sizes, a table of each
; strip's vertex count (fewer than 3 draws nothing); istrip_index, the slot numbers of all the
; strips' vertices, one strip after another (at most 256 entries in all); istrip_colors, each
; strip's colour. Triangles, the odd-triangle swap and culling are those of draw_strip, and
; each triangle must be on the target (as for draw_triangle: one with a vertex off the target
; is not drawn). The three tables' addresses are patched into the loop (the code is in RAM).
.segment "BSS"
istrip_n:      .res 1
istrip_sizes:  .res 2
istrip_index:  .res 2
istrip_colors: .res 2
is_k:       .res 1              ; the strip being drawn,
is_o:       .res 1              ; the index of its first vertex,
is_i:       .res 1              ; of the current triangle's first vertex,
is_t:       .res 1              ; triangles left in the strip,
is_odd:     .res 1              ; and 1 on odd triangles
.segment "CODE"

; Triangle vertex j from the slot in A
.macro IS_PUT j
        tax
        lda vsxl,x
        sta tx + j
        lda vsxh,x
        sta txh + j
        lda vsy,x
        sta ty + j
        lda vsyh,x
        sta tyh + j
.endmacro

.proc draw_strips_indexed
        lda istrip_n
        bne :+
        rts
:       lda istrip_sizes        ; patch the tables into the loop
        sta szl + 1
        sta szl2 + 1
        lda istrip_sizes + 1
        sta szl + 2
        sta szl2 + 2
        lda istrip_colors
        sta col + 1
        lda istrip_colors + 1
        sta col + 2
        lda istrip_index        ; e0, o1: index[i]; e1, o0: index[i + 1]; e2: index[i + 2]
        sta e0 + 1
        sta o1 + 1
        ldx istrip_index + 1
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
        lda istrip_index
        clc
        adc #2
        sta e2 + 1
        txa
        adc #0
        sta e2 + 2
        stz is_k
        stz is_o

strip:  ldy is_k
szl:    lda $FFFF,y
        sec
        sbc #2
        beq :+                  ; fewer than 3 vertices
        bcs ok
:       jmp nexts
ok:     sta is_t
col:    lda $FFFF,y
        sta tcolor
        lda is_o
        sta is_i
        stz is_odd

tri:    ldy is_i
        lda is_odd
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
        jsr draw_triangle
        inc is_i
        lda is_odd
        eor #1
        sta is_odd
        dec is_t
        beq nexts
        jmp tri

nexts:  ldy is_k                ; the next strip starts after this one's vertices
szl2:   lda $FFFF,y
        clc
        adc is_o
        sta is_o
        iny
        sty is_k
        cpy istrip_n
        beq :+
        jmp strip
:       rts
.endproc

; strip_area: A = the top byte of the signed area of strip vertices sva, svb,
; svc (in the vertex arrays): bit 7 set when it is negative, which is a
; counter-clockwise (front-facing) triangle on screen. Requires mult_begin.
;   area = (xb - xa)(yc - ya) + (xc - xa)(ya - yb)
; STRIP_AREA_CORE: the area, with Y = vertex sva and X = vertex svb already loaded (the mesh loop
; has them in registers); leaves the top byte in A. Needs svb and svc in memory.
.macro STRIP_AREA_CORE
        bit FX_ACCUM_RESET
        sec                     ; [xb - xa, yc - ya]
        lda vsxl,x
        sbc vsxl,y
        sta FX_CACHE_L
        lda vsxh,x
        sbc vsxh,y
        sta FX_CACHE_M
        ldx svc
        sec
        lda vsy,x
        sbc vsy,y
        sta FX_CACHE_H
        lda vsyh,x
        sbc vsyh,y
        sta FX_CACHE_U
        bit FX_ACCUM
        sec                     ; [xc - xa, ya - yb]
        lda vsxl,x
        sbc vsxl,y
        sta FX_CACHE_L
        lda vsxh,x
        sbc vsxh,y
        sta FX_CACHE_M
        ldx svb
        sec
        lda vsy,y
        sbc vsy,x
        sta FX_CACHE_H
        lda vsyh,y
        sbc vsyh,x
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = area (32-bit)
        lda #<SCRATCH + 3
        sta VERA_ADDR_L
        lda VERA_DATA1          ; its top byte
.endmacro

.proc strip_area
        ldy sva
        ldx svb
        STRIP_AREA_CORE
        rts
.endproc

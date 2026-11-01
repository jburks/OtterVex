; draw_strip3d_wire: perspective wireframe triangle strips in camera space.

.segment "BSS"
tri3:       .res 3              ; draw_strip3d_wire: a triangle being cut,
poly:       .res 4              ; the vertices of its part in front,
npoly:      .res 1
nvnext:     .res 1              ; the next slot for a crossing point,
cutk:       .res 1              ; the corner being walked,
cv:         .res 1              ; and that corner and the next
cw:         .res 1
e3i:        .res 1              ; an edge's ends
e3j:        .res 1
npd:        .res 1              ; near_point: destination slot, behind and
npb:        .res 1              ; front vertices
npf:        .res 1
.segment "RODATA"
cut_next:   .byte 1, 2, 0       ; draw_strip3d_wire: the next corner of a triangle
.segment "CODE"

; draw_strip3d_wire: draw a triangle strip given in camera space - strip_x,
; strip_y, strip_z (16-bit signed: x right, y down, z = depth ahead of the
; camera; |x|, |y|, |z| <= 1023 and z < PROJ_SIZE), strip_n vertices - as a
; perspective wireframe in strip_color, clipped at the near plane z = Z_NEAR.
; Triangles, the odd-triangle swap and the edge rule are those of
; draw_strip_wire. Facing: a triangle wholly in front of the near plane faces
; front if it is counter-clockwise on screen; one crossing the plane is first
; cut at it (which keeps its orientation) and the winding of the part in front
; decides; one wholly behind is not drawn. An edge with one end behind the plane
; is drawn from the other end to where it crosses the plane; edges are then
; clipped to the screen as needed. Uses vertex slots 0..strip_n-1, NV0 and NV1.
.proc draw_strip3d_wire
        lda strip_n
        cmp #3
        bcs :+
        rts                     ; fewer than 3 vertices: no triangles
:       sbc #2                  ; (carry set)
        sta strip_left
        jsr mult_begin

        ldx strip_n             ; project the vertices in front of the near plane
        jsr project_verts

        ; Facing of each triangle (even t: vertices t, t+1, t+2; odd t swaps the
        ; first two). Bit 7 of strip_front set = front-facing.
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
        jsr facing3d
        ldx strip_i
        sta strip_front,x
        inx
        cpx strip_left
        bne face

        ; Edges, as in draw_strip_wire.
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
        jsr edge3
:       ldx strip_i
        lda strip_front,x
        bpl :+
        txa                     ; edge t-(t+2)
        tay
        inx
        inx
        jsr edge3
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
        jsr edge3
:       jmp lines_flush

; edge3: the edge from strip vertex Y to strip vertex X
edge3:  sty e3i
        stx e3j
        lda vfront,y
        and vfront,x
        bpl :+
        lda von,y               ; both in front: projected already
        and von,x
        beq clip
        jmp line_core
clip:   jmp clip_line
:       lda vfront,y
        ora vfront,x
        bmi :+
        rts                     ; both behind the near plane
:       lda vfront,y
        bpl :+
        ldy e3j                 ; Y in front, X behind: Y to X's crossing point
        ldx e3i
        lda #NV0
        jsr near_point
        ldy e3i
        ldx #NV0
        jmp clip_line
:       ldy e3i                 ; X in front, Y behind: Y's crossing point to X
        ldx e3j
        lda #NV0
        jsr near_point
        ldy #NV0
        ldx e3j
        jmp clip_line

; cut: replace sva, svb, svc - a triangle crossing the near plane - with the
; first three vertices of its part in front of the plane, in the same order
; (walking its corners: a corner in front is kept, and where the next edge
; crosses the plane its crossing point is added, in slots NV0 and NV1).
cut:    lda sva
        sta tri3
        lda svb
        sta tri3+1
        lda svc
        sta tri3+2
        stz npoly
        lda #NV0
        sta nvnext
        ldy #0
walk:   sty cutk
        lda tri3,y              ; cv = this corner, cw = the next
        sta cv
        lda cut_next,y
        tay
        lda tri3,y
        sta cw
        ldx cv
        lda vfront,x
        bpl :+
        ldy npoly               ; in front: keep it
        txa
        sta poly,y
        inc npoly
:       ldx cv                  ; does the edge to the next corner cross?
        lda vfront,x
        ldx cw
        eor vfront,x
        bpl nocross
        ldx cv
        lda vfront,x
        bmi :+
        ldy cv                  ; this corner behind, the next in front
        ldx cw
        bra :++
:       ldy cw                  ; this corner in front, the next behind
        ldx cv
:       lda nvnext
        jsr near_point
        ldy npoly
        lda nvnext
        sta poly,y
        inc npoly
        inc nvnext
nocross:
        ldy cutk
        iny
        cpy #3
        bne walk
        lda poly
        sta sva
        lda poly+1
        sta svb
        lda poly+2
        sta svc
        rts
.endproc

; Filled triangles: draw_triangle (VERA FX polygon filler), the triangle record
; lists that let begin_frame erase them, and the facing tests.

.segment "DATA"
; Triangle inputs: three vertices (16-bit signed; the high bytes start at 0, so
; callers using on-screen points can leave them alone) and the color (index in
; both nibbles)
tx:         .res 3, 0
txh:        .res 3, 0
ty:         .res 3, 0
tyh:        .res 3, 0
tcolor:     .byte 0
.segment "BSS"

; The triangle being drawn or erased: its FX polygon-fill setup
tr_a0l:     .res 1              ; ADDR0: the top row (x = 0), stepping one row
tr_a0m:     .res 1
tr_a0h:     .res 1
tr_ls1l:    .res 1              ; upper part: left and right edge increments
tr_ls1h:    .res 1              ; (half the x step per row, FX format)
tr_rs1l:    .res 1
tr_rs1h:    .res 1
tr_lx:      .res 1              ; ... and their starting x
tr_rx:      .res 1
tr_n1:      .res 1              ; ... and number of rows
tr_side:    .res 1              ; lower part: the edge that restarts ($80 = right)
tr_s2l:     .res 1              ; ... its increment, starting x, and rows
tr_s2h:     .res 1
tr_x2:      .res 1
tr_n2:      .res 1
tr_col:     .res 1
TRSIZE = 16                     ; the fields above, in this order

; Triangle records, TRSIZE bytes each in the tr_* order: buffer 0's are records
; 0..MAXTRI-1, buffer 1's MAXTRI..2*MAXTRI-1
tl_fields:  .res TRSIZE * 2 * MAXTRI
tn:         .res 1              ; triangles in the current buffer's list

; draw_triangle working storage
tvx:        .res 3              ; vertices, rotated so the top vertex is first
tvy:        .res 3
tdq:        .res 2              ; slope division: dividend / quotient
tdy:        .res 1              ;                 divisor
tdneg:      .res 1
tq:         .res 2              ; tslope: the estimated quotient
tr_cnt:     .res 1              ; tri_fill: rows left, scratch
tr_t:       .res 1
.segment "CODE"

; tri_check: carry set if the triangle tx/ty+0, +1, +2 is on screen and front-
; facing (counter-clockwise as seen on screen). Leaves the FX multiplier on.
.proc tri_check
        ldx #2                  ; all vertices on screen?
:       lda txh,x
        ora tyh,x
        bne reject
        lda tgt_maxx
        cmp tx,x
        bcc reject
        lda tgt_maxy
        cmp ty,x
        bcc reject
        dex
        bpl :-
        jmp tri_front
reject: clc
        rts
.endproc

; tri_front: carry set if the triangle tx/ty+0, +1, +2 (16-bit, within +/-1023)
; is front-facing: area = (x1-x0)(y2-y0) - (x2-x0)(y1-y0), computed with the FX
; multiplier, is negative for a counter-clockwise triangle on screen (y grows
; downwards). Leaves the FX multiplier on.
.proc tri_front
        jsr mult_begin
        bit FX_ACCUM_RESET
        sec                     ; [x1-x0, y2-y0]
        lda tx+1
        sbc tx
        sta FX_CACHE_L
        lda txh+1
        sbc txh
        sta FX_CACHE_M
        sec
        lda ty+2
        sbc ty
        sta FX_CACHE_H
        lda tyh+2
        sbc tyh
        sta FX_CACHE_U
        bit FX_ACCUM            ; accumulator = (x1-x0)(y2-y0)
        sec                     ; [x2-x0, y0-y1]
        lda tx+2
        sbc tx
        sta FX_CACHE_L
        lda txh+2
        sbc txh
        sta FX_CACHE_M
        sec
        lda ty
        sbc ty+1
        sta FX_CACHE_H
        lda tyh
        sbc tyh+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = area (32-bit)
        lda #<SCRATCH + 3
        sta VERA_ADDR_L
        lda VERA_DATA1          ; the top byte: its sign
        bmi :+
        clc
        rts
:       sec
        rts
.endproc

; draw_triangle: fill the triangle tx/ty+0, +1, +2 in tcolor. The vertices must
; be on screen (SCREEN_W < 256, so x is one byte). As in OpenGL, the front face
; is counter-clockwise (as seen on screen): a clockwise or zero-area triangle is
; back-facing and is not drawn. Pixels are filled when their centre is inside
; the triangle, from the left edge up to (not including) the right edge, so
; triangles sharing an edge neither overlap nor leave a gap.
.proc draw_triangle
        jsr tri_check
        bcs front
        rts

        ; Rotate the vertices (which keeps the winding) so a top vertex comes first
        ; and, if two share the top row, the one whose successor is below it.
front:  lda ty
        cmp ty+1
        bcc :+
        lda ty+1
:       cmp ty+2
        bcc :+
        lda ty+2
:       sta tr_t                ; the top row
        ldx #0
pick:   lda ty,x
        cmp tr_t
        bne :+
        ldy next3,x
        lda ty,y
        cmp tr_t
        bne picked
:       inx
        bra pick
picked: ldy #0
:       lda tx,x
        sta tvx,y
        lda ty,x
        sta tvy,y
        lda next3,x
        tax
        iny
        cpy #3
        bne :-

        ; Counter-clockwise from the top vertex 0, vertex 1 ends the left edge and
        ; vertex 2 the right one. Upper part: both edges start at vertex 0 (unless
        ; vertex 2 shares the top row) and run until the higher of 1 and 2.
        ldx tvy                 ; ADDR0 = the top row, stepping one row
        lda curbuf
        cmp #2
        bcs sprite
        lda rowlo,x
        sta tr_a0l
        lda rowhi,x
        clc
        adc draw_base
        sta tr_a0m
        lda #0
        rol a
        bra a0h
sprite: lda srow_l,x
        sta tr_a0l
        lda srow_m,x
        sta tr_a0m
        lda srow_b,x
a0h:    ora tgt_incp
        sta tr_a0h
        lda tvx
        sta tr_lx
        sta tr_rx
        ldx #0                  ; left edge: vertex 0 -> 1
        ldy #1
        jsr tslope
        sta tr_ls1l
        stx tr_ls1h
        stz tr_rs1l
        stz tr_rs1h
        lda tvy+2
        cmp tvy
        beq :+                  ; flat top: no right edge from vertex 0
        ldx #0                  ; right edge: vertex 0 -> 2
        ldy #2
        jsr tslope
        sta tr_rs1l
        stx tr_rs1h
:       lda tvy+1               ; upper part: down to the higher of 1 and 2
        cmp tvy+2
        bcc :+
        lda tvy+2
:       sec
        sbc tvy
        sta tr_n1

        ; Lower part: the edge that ended restarts towards the remaining vertex.
        lda tvy+1
        cmp tvy+2
        beq flatbot
        bcs rightends
        ldx #1                  ; left edge ends first: it restarts 1 -> 2
        ldy #2
        jsr tslope
        sta tr_s2l
        stx tr_s2h
        lda tvx+1
        sta tr_x2
        stz tr_side
        lda tvy+2
        sec
        sbc tvy+1
        sta tr_n2
        bra record
rightends:
        ldx #2                  ; right edge ends first: it restarts 2 -> 1
        ldy #1
        jsr tslope
        sta tr_s2l
        stx tr_s2h
        lda tvx+2
        sta tr_x2
        lda #$80
        sta tr_side
        lda tvy+1
        sec
        sbc tvy+2
        sta tr_n2
        bra record
flatbot:
        stz tr_n2

record: lda tcolor
        sta tr_col
        lda curbuf              ; a sprite's triangles are not kept for erasing
        cmp #2
        bcs fill
        bit trk_on              ; ERASE_AUTO: widen the frame's rectangle to the triangle
        bpl :+
        jsr track_tri
:
        lda tn                  ; keep the setup for erasing; if the list is
        cmp #MAXTRI             ; full, flag the buffer for a full clear
        bcc :+
        ldx curbuf
        lda #1
        sta needclear,x
        bra fill
:       ldx curbuf
        beq :+
        clc
        adc #MAXTRI
:       jsr trec_ptr
        ldy #TRSIZE - 1
:       lda tr_a0l,y
        sta (trp),y
        dey
        bpl :-
        inc tn
fill:   jmp tri_fill

next3:  .byte 1, 2, 0
.endproc

; tslope: A (low), X (high) = the FX polygon increment for the edge from vertex
; X to vertex Y (tvx/tvy, Y below X): half the x step per row, in 1/512 pixels,
; = round(256 * dx / dy). Steps of 32 pixels or more use the increment's x32 mode.
; The quotient q = floor(N / dy), N = |dx| * 256 + dy / 2, is exact, by the VERA multiplier
; rather than a division: q0 = floor(N * R / 65536) with R = ceil(65536 / dy) (trecip, dy >= 3)
; is q or q + 1, and one multiply back (q0 * dy > N) corrects it. N does not fit a signed
; operand, so N * R is accumulated as 2 * (N / 2) * R + (N & 1) * R. Checked exhaustively
; (every |dx| 0..255, dy 1..239) against the division. dy 1 and 2 are exact shifts. Needs the
; multiplier (mult_begin), which tri_check leaves on.
.proc tslope
        lda tvy,y
        sec
        sbc tvy,x
        sta tdy                 ; dy > 0
        stz tdneg
        lda tvx,y
        sec
        sbc tvx,x               ; dx, as a 9-bit signed value
        bcs :+
        dec tdneg
        eor #$FF
        inc a
:       sta tdq+1               ; dividend = |dx| * 256 + dy / 2
        lda tdy
        lsr a
        sta tdq

        ldx tdy                 ; tdq = N / dy
        cpx #3
        bcs mul
        cpx #2                  ; dy = 1: q = N; dy = 2: q = N / 2 (|dx| * 128)
        bne :+
        lsr tdq+1
        ror tdq
:       jmp quot
mul:    bit FX_ACCUM_RESET
        lda tdq+1               ; cache: N / 2, and R
        lsr a
        sta FX_CACHE_M
        lda tdq
        ror a
        sta FX_CACHE_L
        lda trecip_lo,x
        sta FX_CACHE_H
        lda trecip_hi,x
        sta FX_CACHE_U
        lda FX_ACCUM            ; accumulator = 2 * (N / 2) * R
        lda FX_ACCUM
        lda tdq
        and #1
        sta FX_CACHE_L          ; + (N & 1) * R, written out
        stz FX_CACHE_M
        stz VERA_DATA0
        lda #<(SCRATCH + 2)
        sta VERA_ADDR_L
        lda VERA_DATA1          ; q0 = bytes 2 and 3
        sta tq
        lda VERA_DATA1
        sta tq+1
        bit FX_ACCUM_RESET      ; q0 * dy > N? then q = q0 - 1
        lda tq
        sta FX_CACHE_L
        lda tq+1
        sta FX_CACHE_M
        stx FX_CACHE_H
        stz FX_CACHE_U
        stz VERA_DATA0
        lda #<SCRATCH
        sta VERA_ADDR_L
        lda tdq
        cmp VERA_DATA1          ; N - q0 * dy, borrow if negative (product < 2^17)
        lda tdq+1
        sbc VERA_DATA1
        lda #0
        sbc VERA_DATA1
        lda tq
        sbc #0                  ; (the borrow, if any, comes off q0)
        sta tdq
        lda tq+1
        sbc #0
        sta tdq+1
quot:
        ldx #0                  ; x32 mode for increments of 32 pixels or more
        lda tdq+1
        cmp #$40
        bcc sign                ; below $4000: fits as is
        lda tdq                 ; q = (q + 16) / 32
        clc
        adc #16
        sta tdq
        bcc :+
        inc tdq+1
:       ldy #5
:       lsr tdq+1
        ror tdq
        dey
        bne :-
        ldx #$80
sign:   stx tr_t
        bit tdneg               ; apply the sign
        bpl :+
        sec
        lda #0
        sbc tdq
        sta tdq
        lda #0
        sbc tdq+1
        sta tdq+1
:       lda tdq+1
        and #$7F
        ora tr_t
        tax
        lda tdq
        rts
.endproc

; tri_fill: fill the triangle set up in tr_* with tr_col (0 erases), using the
; VERA FX polygon filler. Each row: reading DATA1 steps both edges by half a row
; and points ADDR1 at the row's left pixel; the fill length is read back and that
; many pixels are written (through plot_run); reading DATA0 steps the edges again
; and moves ADDR0 to the next row.
.proc tri_fill
        lda #<next              ; plot_run returns here
        sta plot_ret
        lda #>next
        sta plot_ret+1
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_MULT
        lda #FX_4BIT | FX_POLY
        sta FX_CTRL
        stz VERA_CTRL           ; ADDR0: the top row
        lda tr_a0l
        sta VERA_ADDR_L
        lda tr_a0m
        sta VERA_ADDR_M
        lda tr_a0h
        sta VERA_ADDR_H
        lda #ADDRSEL1           ; ADDR1 steps one pixel (half a byte)
        sta VERA_CTRL
        lda #INC_PLUS_HALF
        sta VERA_ADDR_H
        lda #DCSEL3             ; edge increments (writing their high bytes resets
        sta VERA_CTRL           ; the positions' fractions to half a pixel) ...
        lda tr_ls1l
        sta FX_X_INCR_L
        lda tr_ls1h
        sta FX_X_INCR_H
        lda tr_rs1l
        sta FX_Y_INCR_L
        lda tr_rs1h
        sta FX_Y_INCR_H
        lda #DCSEL4             ; ... then their starting x
        sta VERA_CTRL
        lda tr_lx
        sta FX_X_POS_L
        stz FX_X_POS_H
        lda tr_rx
        sta FX_Y_POS_L
        stz FX_Y_POS_H
        lda tr_n1
        jsr rows

        lda tr_n2               ; lower part: restart one edge
        beq done
        lda #DCSEL3
        sta VERA_CTRL
        bit tr_side
        bmi right
        lda tr_s2l
        sta FX_X_INCR_L
        lda tr_s2h
        sta FX_X_INCR_H
        lda #DCSEL4
        sta VERA_CTRL
        lda tr_x2
        sta FX_X_POS_L
        stz FX_X_POS_H
        bra :+
right:  lda tr_s2l
        sta FX_Y_INCR_L
        lda tr_s2h
        sta FX_Y_INCR_H
        lda #DCSEL4
        sta VERA_CTRL
        lda tr_x2
        sta FX_Y_POS_L
        stz FX_Y_POS_H
:       lda tr_n2
        jsr rows
done:   rts

rows:   sta tr_cnt              ; fill A rows
        beq ret
        lda #DCSEL5             ; fill length registers
        sta VERA_CTRL
row:    lda VERA_DATA1          ; step half a row; ADDR1 = the row's left pixel
        lda FX_POLY_FILL_L
        bpl short               ; length < 8: bits 3-1
        ldx FX_POLY_FILL_H      ; else bits 9-3 are in FX_POLY_FILL_H, bits 7-1
        cpx #$C0
        bcs next                ; bits 9 and 8 set: negative, nothing to fill
        and #$0E
        lsr a
        sta tr_t
        txa
        asl a
        asl a
        ora tr_t
        bra have
short:  and #$0E
        lsr a
have:   beq next
        tax                     ; enter plot_run for that many pixels
        dex
        lda plot_entry_lo,x
        sta pent
        lda plot_entry_hi,x
        sta pent+1
        lda tr_col
        jmp (pent)
next:   lda VERA_DATA0          ; step the other half; ADDR0 = the next row
        dec tr_cnt
        bne row
ret:    rts
.endproc

; track_tri: widen trk_x0..y1 to cover the vertices tx/ty+0, +1, +2 (on screen, single bytes)
.proc track_tri
        ldx #2
vert:   lda tx,x
        cmp trk_x0
        bcs :+
        sta trk_x0
:       cmp trk_x1
        bcc :+
        sta trk_x1
:       lda ty,x
        cmp trk_y0
        bcs :+
        sta trk_y0
:       cmp trk_y1
        bcc :+
        sta trk_y1
:       dex
        bpl vert
        rts
.endproc

; trec_ptr: trp = the address of triangle record A
.proc trec_ptr
        stz trp+1
        asl a
        rol trp+1
        asl a
        rol trp+1
        asl a
        rol trp+1
        asl a
        rol trp+1
        clc
        adc #<tl_fields
        sta trp
        lda trp+1
        adc #>tl_fields
        sta trp+1
        rts
.endproc

; erase_triangles: refill the current buffer's recorded triangles in color 0.
.proc erase_triangles
        ldx curbuf
        lda tend,x
        sta tr_cnt
        beq done
        lda #0
        cpx #0
        beq :+
        lda #MAXTRI
:       sta tr_t
tri:    lda tr_t                ; copy record tr_t into tr_*
        jsr trec_ptr
        ldy #TRSIZE - 1
:       lda (trp),y
        sta tr_a0l,y
        dey
        bpl :-
        stz tr_col
        lda tr_cnt              ; (tri_fill uses tr_cnt)
        pha
        lda tr_t
        pha
        jsr tri_fill
        pla
        sta tr_t
        pla
        sta tr_cnt
        inc tr_t
        dec tr_cnt
        bne tri
done:   rts
.endproc

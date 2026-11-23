; Filled triangles: vex_draw_triangle (VERA FX polygon filler), the triangle record
; lists that let vex_begin_frame erase them, and the facing tests.

.segment "DATA"
; Triangle inputs: three vertices (16-bit signed; the high bytes start at 0, so
; callers using on-screen points can leave them alone) and the color (index in
; both nibbles)
vex_tx:         .res 3, 0
vex_txh:        .res 3, 0
vex_ty:         .res 3, 0
vex_tyh:        .res 3, 0
vex_tcolor:     .byte 0
.segment "BSS"

; The triangle being drawn or erased: its FX polygon-fill setup
ovx_tri_a0l:     .res 1              ; ADDR0: the top row (x = 0), stepping one row
ovx_tri_a0m:     .res 1
ovx_tri_a0h:     .res 1
ovx_tri_ls1l:    .res 1              ; upper part: left and right edge increments
ovx_tri_ls1h:    .res 1              ; (half the x step per row, FX format)
ovx_tri_rs1l:    .res 1
ovx_tri_rs1h:    .res 1
ovx_tri_lx:      .res 1              ; ... and their starting x
ovx_tri_rx:      .res 1
ovx_tri_n1:      .res 1              ; ... and number of rows
ovx_tri_side:    .res 1              ; lower part: the edge that restarts ($80 = right)
ovx_tri_s2l:     .res 1              ; ... its increment, starting x, and rows
ovx_tri_s2h:     .res 1
ovx_tri_x2:      .res 1
ovx_tri_n2:      .res 1
ovx_tri_col:     .res 1
TRSIZE = 16                     ; the fields above, in this order

; Triangle records, TRSIZE bytes each in the tr_* order: buffer 0's are records
; 0..MAXTRI-1, buffer 1's MAXTRI..2*MAXTRI-1
ovx_tri_tl_fields:  .res TRSIZE * 2 * MAXTRI
ovx_tri_tn:         .res 1              ; triangles in the current buffer's list

; vex_draw_triangle working storage
ovx_tri_tvx:        .res 3              ; vertices, rotated so the top vertex is first
ovx_tri_tvy:        .res 3
ovx_tri_tdq:        .res 2              ; slope division: dividend / quotient
ovx_tri_tdy:        .res 1              ;                 divisor
ovx_tri_tdneg:      .res 1
ovx_tri_tq:         .res 2              ; tslope: the estimated quotient
ovx_tri_cnt:     .res 1              ; ovx_tri_fill: rows left, scratch
ovx_tri_t:       .res 1
.segment "CODE"

; ovx_tri_check: carry set if the triangle tx/ty+0, +1, +2 is on screen and front-
; facing (counter-clockwise as seen on screen). Leaves the FX multiplier on.
.proc ovx_tri_check
        ldx #2                  ; all vertices on screen?
:       lda vex_txh,x
        ora vex_tyh,x
        bne reject
        lda ovx_tgt_maxx
        cmp vex_tx,x
        bcc reject
        lda ovx_tgt_maxy
        cmp vex_ty,x
        bcc reject
        dex
        bpl :-
        jmp ovx_tri_front
reject: clc
        rts
.endproc

; ovx_tri_front: carry set if the triangle tx/ty+0, +1, +2 (16-bit, within +/-1023)
; is front-facing: area = (x1-x0)(y2-y0) - (x2-x0)(y1-y0), computed with the FX
; multiplier, is negative for a counter-clockwise triangle on screen (y grows
; downwards). Leaves the FX multiplier on.
.proc ovx_tri_front
        jsr vex_mult_begin
        bit FX_ACCUM_RESET
        sec                     ; [x1-x0, y2-y0]
        lda vex_tx+1
        sbc vex_tx
        sta FX_CACHE_L
        lda vex_txh+1
        sbc vex_txh
        sta FX_CACHE_M
        sec
        lda vex_ty+2
        sbc vex_ty
        sta FX_CACHE_H
        lda vex_tyh+2
        sbc vex_tyh
        sta FX_CACHE_U
        bit FX_ACCUM            ; accumulator = (x1-x0)(y2-y0)
        sec                     ; [x2-x0, y0-y1]
        lda vex_tx+2
        sbc vex_tx
        sta FX_CACHE_L
        lda vex_txh+2
        sbc vex_txh
        sta FX_CACHE_M
        sec
        lda vex_ty
        sbc vex_ty+1
        sta FX_CACHE_H
        lda vex_tyh
        sbc vex_tyh+1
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

; vex_draw_triangle: fill the triangle tx/ty+0, +1, +2 in tcolor. The vertices must
; be on screen (SCREEN_W < 256, so x is one byte). As in OpenGL, the front face
; is counter-clockwise (as seen on screen): a clockwise or zero-area triangle is
; back-facing and is not drawn. Pixels are filled when their centre is inside
; the triangle, from the left edge up to (not including) the right edge, so
; triangles sharing an edge neither overlap nor leave a gap.
.proc vex_draw_triangle
        jsr ovx_tri_check
        bcs front
        rts

        ; Rotate the vertices (which keeps the winding) so a top vertex comes first
        ; and, if two share the top row, the one whose successor is below it.
front:  lda vex_ty
        cmp vex_ty+1
        bcc :+
        lda vex_ty+1
:       cmp vex_ty+2
        bcc :+
        lda vex_ty+2
:       sta ovx_tri_t                ; the top row
        ldx #0
pick:   lda vex_ty,x
        cmp ovx_tri_t
        bne :+
        ldy next3,x
        lda vex_ty,y
        cmp ovx_tri_t
        bne picked
:       inx
        bra pick
picked: ldy #0
:       lda vex_tx,x
        sta ovx_tri_tvx,y
        lda vex_ty,x
        sta ovx_tri_tvy,y
        lda next3,x
        tax
        iny
        cpy #3
        bne :-

        ; Counter-clockwise from the top vertex 0, vertex 1 ends the left edge and
        ; vertex 2 the right one. Upper part: both edges start at vertex 0 (unless
        ; vertex 2 shares the top row) and run until the higher of 1 and 2.
        ldx ovx_tri_tvy                 ; ADDR0 = the top row, stepping one row
        lda ovx_curbuf
        cmp #2
        bcs sprite
        lda ovx_tab_rowlo,x
        sta ovx_tri_a0l
        lda ovx_tab_rowhi,x
        clc
        adc vex_draw_base
        sta ovx_tri_a0m
        lda #0
        rol a
        bra a0h
sprite: lda ovx_tgt_srow_l,x
        sta ovx_tri_a0l
        lda ovx_tgt_srow_m,x
        sta ovx_tri_a0m
        lda ovx_tgt_srow_b,x
a0h:    ora ovx_tgt_incp
        sta ovx_tri_a0h
        lda ovx_tri_tvx
        sta ovx_tri_lx
        sta ovx_tri_rx
        ldx #0                  ; left edge: vertex 0 -> 1
        ldy #1
        jsr ovx_tri_slope
        sta ovx_tri_ls1l
        stx ovx_tri_ls1h
        stz ovx_tri_rs1l
        stz ovx_tri_rs1h
        lda ovx_tri_tvy+2
        cmp ovx_tri_tvy
        beq :+                  ; flat top: no right edge from vertex 0
        ldx #0                  ; right edge: vertex 0 -> 2
        ldy #2
        jsr ovx_tri_slope
        sta ovx_tri_rs1l
        stx ovx_tri_rs1h
:       lda ovx_tri_tvy+1               ; upper part: down to the higher of 1 and 2
        cmp ovx_tri_tvy+2
        bcc :+
        lda ovx_tri_tvy+2
:       sec
        sbc ovx_tri_tvy
        sta ovx_tri_n1

        ; Lower part: the edge that ended restarts towards the remaining vertex.
        lda ovx_tri_tvy+1
        cmp ovx_tri_tvy+2
        beq flatbot
        bcs rightends
        ldx #1                  ; left edge ends first: it restarts 1 -> 2
        ldy #2
        jsr ovx_tri_slope
        sta ovx_tri_s2l
        stx ovx_tri_s2h
        lda ovx_tri_tvx+1
        sta ovx_tri_x2
        stz ovx_tri_side
        lda ovx_tri_tvy+2
        sec
        sbc ovx_tri_tvy+1
        sta ovx_tri_n2
        bra record
rightends:
        ldx #2                  ; right edge ends first: it restarts 2 -> 1
        ldy #1
        jsr ovx_tri_slope
        sta ovx_tri_s2l
        stx ovx_tri_s2h
        lda ovx_tri_tvx+2
        sta ovx_tri_x2
        lda #$80
        sta ovx_tri_side
        lda ovx_tri_tvy+1
        sec
        sbc ovx_tri_tvy+2
        sta ovx_tri_n2
        bra record
flatbot:
        stz ovx_tri_n2

record: lda vex_tcolor
        sta ovx_tri_col
        lda ovx_curbuf              ; a sprite's triangles are not kept for erasing
        cmp #2
        bcs fill
        bit ovx_buf_trk_on              ; ERASE_AUTO: widen the frame's rectangle to the triangle
        bpl :+
        jsr ovx_tri_track
:
        lda ovx_tri_tn                  ; keep the setup for erasing; if the list is
        cmp #MAXTRI             ; full, flag the buffer for a full clear
        bcc :+
        ldx ovx_curbuf
        lda #1
        sta ovx_buf_needclear,x
        bra fill
:       ldx ovx_curbuf
        beq :+
        clc
        adc #MAXTRI
:       jsr ovx_tri_trec_ptr
        ldy #TRSIZE - 1
:       lda ovx_tri_a0l,y
        sta (ovx_trp),y
        dey
        bpl :-
        inc ovx_tri_tn
fill:   jmp ovx_tri_fill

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
; multiplier (vex_mult_begin), which ovx_tri_check leaves on.
.proc ovx_tri_slope
        lda ovx_tri_tvy,y
        sec
        sbc ovx_tri_tvy,x
        sta ovx_tri_tdy                 ; dy > 0
        stz ovx_tri_tdneg
        lda ovx_tri_tvx,y
        sec
        sbc ovx_tri_tvx,x               ; dx, as a 9-bit signed value
        bcs :+
        dec ovx_tri_tdneg
        eor #$FF
        inc a
:       sta ovx_tri_tdq+1               ; dividend = |dx| * 256 + dy / 2
        lda ovx_tri_tdy
        lsr a
        sta ovx_tri_tdq

        ldx ovx_tri_tdy                 ; tdq = N / dy
        cpx #3
        bcs mul
        cpx #2                  ; dy = 1: q = N; dy = 2: q = N / 2 (|dx| * 128)
        bne :+
        lsr ovx_tri_tdq+1
        ror ovx_tri_tdq
:       jmp quot
mul:    bit FX_ACCUM_RESET
        lda ovx_tri_tdq+1               ; cache: N / 2, and R
        lsr a
        sta FX_CACHE_M
        lda ovx_tri_tdq
        ror a
        sta FX_CACHE_L
        lda ovx_tab_trecip_lo,x
        sta FX_CACHE_H
        lda ovx_tab_trecip_hi,x
        sta FX_CACHE_U
        lda FX_ACCUM            ; accumulator = 2 * (N / 2) * R
        lda FX_ACCUM
        lda ovx_tri_tdq
        and #1
        sta FX_CACHE_L          ; + (N & 1) * R, written out
        stz FX_CACHE_M
        stz VERA_DATA0
        lda #<(SCRATCH + 2)
        sta VERA_ADDR_L
        lda VERA_DATA1          ; q0 = bytes 2 and 3
        sta ovx_tri_tq
        lda VERA_DATA1
        sta ovx_tri_tq+1
        bit FX_ACCUM_RESET      ; q0 * dy > N? then q = q0 - 1
        lda ovx_tri_tq
        sta FX_CACHE_L
        lda ovx_tri_tq+1
        sta FX_CACHE_M
        stx FX_CACHE_H
        stz FX_CACHE_U
        stz VERA_DATA0
        lda #<SCRATCH
        sta VERA_ADDR_L
        lda ovx_tri_tdq
        cmp VERA_DATA1          ; N - q0 * dy, borrow if negative (product < 2^17)
        lda ovx_tri_tdq+1
        sbc VERA_DATA1
        lda #0
        sbc VERA_DATA1
        lda ovx_tri_tq
        sbc #0                  ; (the borrow, if any, comes off q0)
        sta ovx_tri_tdq
        lda ovx_tri_tq+1
        sbc #0
        sta ovx_tri_tdq+1
quot:
        ldx #0                  ; x32 mode for increments of 32 pixels or more
        lda ovx_tri_tdq+1
        cmp #$40
        bcc sign                ; below $4000: fits as is
        lda ovx_tri_tdq                 ; q = (q + 16) / 32
        clc
        adc #16
        sta ovx_tri_tdq
        bcc :+
        inc ovx_tri_tdq+1
:       ldy #5
:       lsr ovx_tri_tdq+1
        ror ovx_tri_tdq
        dey
        bne :-
        ldx #$80
sign:   stx ovx_tri_t
        bit ovx_tri_tdneg               ; apply the sign
        bpl :+
        sec
        lda #0
        sbc ovx_tri_tdq
        sta ovx_tri_tdq
        lda #0
        sbc ovx_tri_tdq+1
        sta ovx_tri_tdq+1
:       lda ovx_tri_tdq+1
        and #$7F
        ora ovx_tri_t
        tax
        lda ovx_tri_tdq
        rts
.endproc

; ovx_tri_fill: fill the triangle set up in tr_* with ovx_tri_col (0 erases), using the
; VERA FX polygon filler. Each row: reading DATA1 steps both edges by half a row
; and points ADDR1 at the row's left pixel; the fill length is read back and that
; many pixels are written (through ovx_line_plot_run); reading DATA0 steps the edges again
; and moves ADDR0 to the next row.
.proc ovx_tri_fill
        lda #<next              ; ovx_line_plot_run returns here
        sta ovx_plot_ret
        lda #>next
        sta ovx_plot_ret+1
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_MULT
        lda #FX_4BIT | FX_POLY
        sta FX_CTRL
        stz VERA_CTRL           ; ADDR0: the top row
        lda ovx_tri_a0l
        sta VERA_ADDR_L
        lda ovx_tri_a0m
        sta VERA_ADDR_M
        lda ovx_tri_a0h
        sta VERA_ADDR_H
        lda #ADDRSEL1           ; ADDR1 steps one pixel (half a byte)
        sta VERA_CTRL
        lda #INC_PLUS_HALF
        sta VERA_ADDR_H
        lda #DCSEL3             ; edge increments (writing their high bytes resets
        sta VERA_CTRL           ; the positions' fractions to half a pixel) ...
        lda ovx_tri_ls1l
        sta FX_X_INCR_L
        lda ovx_tri_ls1h
        sta FX_X_INCR_H
        lda ovx_tri_rs1l
        sta FX_Y_INCR_L
        lda ovx_tri_rs1h
        sta FX_Y_INCR_H
        lda #DCSEL4             ; ... then their starting x
        sta VERA_CTRL
        lda ovx_tri_lx
        sta FX_X_POS_L
        stz FX_X_POS_H
        lda ovx_tri_rx
        sta FX_Y_POS_L
        stz FX_Y_POS_H
        lda ovx_tri_n1
        jsr rows

        lda ovx_tri_n2               ; lower part: restart one edge
        beq done
        lda #DCSEL3
        sta VERA_CTRL
        bit ovx_tri_side
        bmi right
        lda ovx_tri_s2l
        sta FX_X_INCR_L
        lda ovx_tri_s2h
        sta FX_X_INCR_H
        lda #DCSEL4
        sta VERA_CTRL
        lda ovx_tri_x2
        sta FX_X_POS_L
        stz FX_X_POS_H
        bra :+
right:  lda ovx_tri_s2l
        sta FX_Y_INCR_L
        lda ovx_tri_s2h
        sta FX_Y_INCR_H
        lda #DCSEL4
        sta VERA_CTRL
        lda ovx_tri_x2
        sta FX_Y_POS_L
        stz FX_Y_POS_H
:       lda ovx_tri_n2
        jsr rows
done:   rts

rows:   sta ovx_tri_cnt              ; fill A rows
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
        sta ovx_tri_t
        txa
        asl a
        asl a
        ora ovx_tri_t
        bra have
short:  and #$0E
        lsr a
have:   beq next
        tax                     ; enter ovx_line_plot_run for that many pixels
        dex
        lda ovx_line_plot_entry_lo,x
        sta ovx_pent
        lda ovx_line_plot_entry_hi,x
        sta ovx_pent+1
        lda ovx_tri_col
        jmp (ovx_pent)
next:   lda VERA_DATA0          ; step the other half; ADDR0 = the next row
        dec ovx_tri_cnt
        bne row
ret:    rts
.endproc

; ovx_tri_track: widen ovx_trk_x0..y1 to cover the vertices tx/ty+0, +1, +2 (on screen, single bytes)
.proc ovx_tri_track
        ldx #2
vert:   lda vex_tx,x
        cmp ovx_trk_x0
        bcs :+
        sta ovx_trk_x0
:       cmp ovx_trk_x1
        bcc :+
        sta ovx_trk_x1
:       lda vex_ty,x
        cmp ovx_trk_y0
        bcs :+
        sta ovx_trk_y0
:       cmp ovx_trk_y1
        bcc :+
        sta ovx_trk_y1
:       dex
        bpl vert
        rts
.endproc

; ovx_tri_trec_ptr: trp = the address of triangle record A
.proc ovx_tri_trec_ptr
        stz ovx_trp+1
        asl a
        rol ovx_trp+1
        asl a
        rol ovx_trp+1
        asl a
        rol ovx_trp+1
        asl a
        rol ovx_trp+1
        clc
        adc #<ovx_tri_tl_fields
        sta ovx_trp
        lda ovx_trp+1
        adc #>ovx_tri_tl_fields
        sta ovx_trp+1
        rts
.endproc

; ovx_tri_erase: refill the current buffer's recorded triangles in color 0.
.proc ovx_tri_erase
        ldx ovx_curbuf
        lda ovx_buf_tend,x
        sta ovx_tri_cnt
        beq done
        lda #0
        cpx #0
        beq :+
        lda #MAXTRI
:       sta ovx_tri_t
tri:    lda ovx_tri_t                ; copy record ovx_tri_t into tr_*
        jsr ovx_tri_trec_ptr
        ldy #TRSIZE - 1
:       lda (ovx_trp),y
        sta ovx_tri_a0l,y
        dey
        bpl :-
        stz ovx_tri_col
        lda ovx_tri_cnt              ; (ovx_tri_fill uses ovx_tri_cnt)
        pha
        lda ovx_tri_t
        pha
        jsr ovx_tri_fill
        pla
        sta ovx_tri_t
        pla
        sta ovx_tri_cnt
        inc ovx_tri_t
        dec ovx_tri_cnt
        bne tri
done:   rts
.endproc

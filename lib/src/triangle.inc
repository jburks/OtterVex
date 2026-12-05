; Filled triangles: vex_draw_triangle (VERA FX polygon filler), the triangle record
; lists that let vex_begin_frame erase them, and the facing tests.

.segment "BSS"

; The triangle being drawn or erased: its FX polygon-fill setup
vex_tri_a0l:     .res 1              ; ADDR0: the top row (x = 0), stepping one row
vex_tri_a0m:     .res 1
vex_tri_a0h:     .res 1
vex_tri_ls1l:    .res 1              ; upper part: left and right edge increments
vex_tri_ls1h:    .res 1              ; (half the x step per row, FX format)
vex_tri_rs1l:    .res 1
vex_tri_rs1h:    .res 1
vex_tri_lx:      .res 1              ; ... and their starting x
vex_tri_rx:      .res 1
vex_tri_n1:      .res 1              ; ... and number of rows
vex_tri_side:    .res 1              ; lower part: the edge that restarts ($80 = right)
vex_tri_s2l:     .res 1              ; ... its increment, starting x, and rows
vex_tri_s2h:     .res 1
vex_tri_x2:      .res 1
vex_tri_n2:      .res 1
vex_tri_col:     .res 1
TRSIZE = 16                     ; the fields above, in this order

; Triangle records, TRSIZE bytes each in the tr_* order: buffer 0's are records
; 0..MAXTRI-1, buffer 1's MAXTRI..2*MAXTRI-1
vex_tri_tl_fields:  .res TRSIZE * 2 * MAXTRI

; vex_draw_triangle working storage
vex_tri_tvx:        .res 3              ; vertices, rotated so the top vertex is first
vex_tri_tvxh:       .res 3              ; bit 8, for a clipped vertex at x = 256
vex_tri_tvy:        .res 3
vex_tri_x2h:        .res 1
vex_tri_tdq:        .res 2              ; slope division: dividend / quotient
vex_tri_tdy:        .res 1              ;                 divisor
vex_tri_tdneg:      .res 1
vex_tri_tq:         .res 2              ; tslope: the estimated quotient
vex_tri_cnt:     .res 1              ; vex_tri_fill: rows left, scratch
vex_tri_t:       .res 1
.segment "CODE"

; vex_tri_check: carry set if every input vertex is on the target.
.proc vex_tri_check
        ldx #2                  ; all vertices on screen?
:       lda vex_txh,x
        ora vex_tyh,x
        bne reject
        lda vex_tgt_maxx
        cmp vex_tx,x
        bcc reject
        lda vex_tgt_maxy
        cmp vex_ty,x
        bcc reject
        dex
        bpl :-
        sec
        rts
reject: clc
        rts
.endproc

; vex_tri_front: carry set if the triangle tx/ty+0, +1, +2 (16-bit, within +/-16383)
; is front-facing: area = (x1-x0)(y2-y0) - (x2-x0)(y1-y0), computed with the FX
; multiplier, is negative for a counter-clockwise triangle on screen (y grows
; downwards). Leaves the FX multiplier on.
.proc vex_tri_front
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

; vex_draw_triangle: fill the triangle tx/ty+0, +1, +2 in tcolor, clipping signed
; coordinates within +/-16383 to the target. As in OpenGL, the front face
; is counter-clockwise (as seen on screen): a clockwise or zero-area triangle is
; back-facing and is not drawn. Pixels are filled when their centre is inside
; the triangle, from the left edge up to (not including) the right edge, so
; triangles sharing an edge neither overlap nor leave a gap.
.proc vex_draw_triangle
        jsr vex_tri_check
        bcs front
        jmp vex_tri_clip
front:  jsr vex_tri_front
        bcs :+
        rts
:       stz vex_tri_x2h
        stz vex_tri_side
        ; Rotate the vertices (which keeps the winding) so a top vertex comes first
        ; and, if two share the top row, the one whose successor is below it.
        lda vex_ty
        cmp vex_ty+1
        bcc :+
        lda vex_ty+1
:       cmp vex_ty+2
        bcc :+
        lda vex_ty+2
:       sta vex_tri_t                ; the top row
        ldx #0
pick:   lda vex_ty,x
        cmp vex_tri_t
        bne :+
        ldy next3,x
        lda vex_ty,y
        cmp vex_tri_t
        bne picked
:       inx
        bra pick
picked: ldy #0
:       lda vex_tx,x
        sta vex_tri_tvx,y
        lda vex_txh,x
        sta vex_tri_tvxh,y
        lda vex_ty,x
        sta vex_tri_tvy,y
        lda next3,x
        tax
        iny
        cpy #3
        bne :-

        ; Counter-clockwise from the top vertex 0, vertex 1 ends the left edge and
        ; vertex 2 the right one. Upper part: both edges start at vertex 0 (unless
        ; vertex 2 shares the top row) and run until the higher of 1 and 2.
        ldx vex_tri_tvy                 ; ADDR0 = the top row, stepping one row
        lda vex_curbuf
        cmp #2
        bcs sprite
        lda vex_tab_rowlo,x
        sta vex_tri_a0l
        lda vex_tab_rowhi,x
        clc
        adc vex_draw_base
        sta vex_tri_a0m
        lda vex_draw_bank           ; bit 16
        adc #0
        bra a0h
sprite: lda vex_tgt_srow_l,x
        sta vex_tri_a0l
        lda vex_tgt_srow_m,x
        sta vex_tri_a0m
        lda vex_tgt_srow_b,x
a0h:    ora vex_tgt_incp
        sta vex_tri_a0h
        lda vex_tri_tvx
        sta vex_tri_lx
        sta vex_tri_rx
        ldx #0                  ; left edge: vertex 0 -> 1
        ldy #1
        jsr vex_tri_slope
        sta vex_tri_ls1l
        stx vex_tri_ls1h
        stz vex_tri_rs1l
        stz vex_tri_rs1h
        lda vex_tri_tvy+2
        cmp vex_tri_tvy
        beq :+                  ; flat top: no right edge from vertex 0
        ldx #0                  ; right edge: vertex 0 -> 2
        ldy #2
        jsr vex_tri_slope
        sta vex_tri_rs1l
        stx vex_tri_rs1h
:       lda vex_tri_tvy+1               ; upper part: down to the higher of 1 and 2
        cmp vex_tri_tvy+2
        bcc :+
        lda vex_tri_tvy+2
:       sec
        sbc vex_tri_tvy
        sta vex_tri_n1

        ; Lower part: the edge that ended restarts towards the remaining vertex.
        lda vex_tri_tvy+1
        cmp vex_tri_tvy+2
        beq flatbot
        bcs rightends
        ldx #1                  ; left edge ends first: it restarts 1 -> 2
        ldy #2
        jsr vex_tri_slope
        sta vex_tri_s2l
        stx vex_tri_s2h
        lda vex_tri_tvx+1
        sta vex_tri_x2
        lda vex_tri_tvxh+1
        sta vex_tri_x2h
        stz vex_tri_side
        lda vex_tri_tvy+2
        sec
        sbc vex_tri_tvy+1
        sta vex_tri_n2
        bra record
rightends:
        ldx #2                  ; right edge ends first: it restarts 2 -> 1
        ldy #1
        jsr vex_tri_slope
        sta vex_tri_s2l
        stx vex_tri_s2h
        lda vex_tri_tvx+2
        sta vex_tri_x2
        lda vex_tri_tvxh+2
        sta vex_tri_x2h
        lda #$80
        sta vex_tri_side
        lda vex_tri_tvy+1
        sec
        sbc vex_tri_tvy+2
        sta vex_tri_n2
        bra record
flatbot:
        stz vex_tri_n2

record: lda vex_tri_x2h          ; side bit 0: top x high; bit 1: restarted x high
        asl a
        ora vex_tri_tvxh
        ora vex_tri_side
        sta vex_tri_side
        lda vex_tcolor
        sta vex_tri_col
        lda vex_curbuf              ; a sprite's triangles are not kept for erasing
        cmp #2
        bcs fill
        bit vex_buf_trk_on              ; ERASE_AUTO: widen the frame's rectangle to the triangle
        bpl :+
        jsr vex_tri_track
:
        lda vex_tri_tn                  ; keep the setup for erasing; if the list is
        cmp #MAXTRI             ; full, flag the buffer for a full clear
        bcc :+
        ldx vex_curbuf
        lda #1
        sta vex_buf_needclear,x
        bra fill
:       tax                     ; the first triangle recorded (since vex_init_video or
        bne :+                  ; vex_begin_frame) installs the erase hook (core.inc, "Hooks")
        lda #<vex_tri_erase
        sta vex_hook_terase + 1
        lda #>vex_tri_erase
        sta vex_hook_terase + 2
        lda #0
:       ldx vex_curbuf
        beq :+
        clc
        adc #MAXTRI
:       jsr vex_tri_trec_ptr
        ldy #TRSIZE - 1
:       lda vex_tri_a0l,y
        sta (vex_trp),y
        dey
        bpl :-
        inc vex_tri_tn
fill:   jmp vex_tri_fill

next3:  .byte 1, 2, 0
.endproc
vex_tri_draw_inside = vex_draw_triangle::front

; tslope: A (low), X (high) = the FX polygon increment for the edge from vertex
; X to vertex Y (tvx/tvy, Y below X): half the x step per row, in 1/512 pixels,
; = round(256 * dx / dy). Steps of 32 pixels or more use the increment's x32 mode.
; The quotient q = floor(N / dy), N = |dx| * 256 + dy / 2, is exact, by the VERA multiplier
; rather than a division: q0 = floor(N * R / 65536) with R = ceil(65536 / dy) (trecip, dy >= 3)
; is q or q + 1, and one multiply back (q0 * dy > N) corrects it. N does not fit a signed
; operand, so N * R is accumulated as 2 * (N / 2) * R + (N & 1) * R. Checked exhaustively
; (every |dx| 0..255, dy 1..240) against the division. dy 1 and 2 are exact shifts.
; Requires the multiplier; edges touching x=256 use the shared multiply/divide helper.
.proc vex_tri_slope
        lda vex_tri_tvxh,x
        ora vex_tri_tvxh,y
        beq :+
        jmp wide
:       lda vex_tri_tvy,y
        sec
        sbc vex_tri_tvy,x
        sta vex_tri_tdy                 ; dy > 0
        stz vex_tri_tdneg
        lda vex_tri_tvx,y
        sec
        sbc vex_tri_tvx,x               ; dx, as a 9-bit signed value
        bcs :+
        dec vex_tri_tdneg
        eor #$FF
        inc a
:       sta vex_tri_tdq+1               ; dividend = |dx| * 256 + dy / 2
        lda vex_tri_tdy
        lsr a
        sta vex_tri_tdq

        ldx vex_tri_tdy                 ; tdq = N / dy
        cpx #3
        bcs mul
        cpx #2                  ; dy = 1: q = N; dy = 2: q = N / 2 (|dx| * 128)
        bne :+
        lsr vex_tri_tdq+1
        ror vex_tri_tdq
:       jmp quot
mul:    bit FX_ACCUM_RESET
        lda vex_tri_tdq+1               ; cache: N / 2, and R
        lsr a
        sta FX_CACHE_M
        lda vex_tri_tdq
        ror a
        sta FX_CACHE_L
        lda vex_tab_trecip_lo,x
        sta FX_CACHE_H
        lda vex_tab_trecip_hi,x
        sta FX_CACHE_U
        lda FX_ACCUM            ; accumulator = 2 * (N / 2) * R
        lda FX_ACCUM
        lda vex_tri_tdq
        and #1
        sta FX_CACHE_L          ; + (N & 1) * R, written out
        stz FX_CACHE_M
        stz VERA_DATA0
        lda #<(SCRATCH + 2)
        sta VERA_ADDR_L
        lda VERA_DATA1          ; q0 = bytes 2 and 3
        sta vex_tri_tq
        lda VERA_DATA1
        sta vex_tri_tq+1
        bit FX_ACCUM_RESET      ; q0 * dy > N? then q = q0 - 1
        lda vex_tri_tq
        sta FX_CACHE_L
        lda vex_tri_tq+1
        sta FX_CACHE_M
        stx FX_CACHE_H
        stz FX_CACHE_U
        stz VERA_DATA0
        lda #<SCRATCH
        sta VERA_ADDR_L
        lda vex_tri_tdq
        cmp VERA_DATA1          ; N - q0 * dy, borrow if negative (product < 2^17)
        lda vex_tri_tdq+1
        sbc VERA_DATA1
        lda #0
        sbc VERA_DATA1
        lda vex_tri_tq
        sbc #0                  ; (the borrow, if any, comes off q0)
        sta vex_tri_tdq
        lda vex_tri_tq+1
        sbc #0
        sta vex_tri_tdq+1
quot:
        ldx #0                  ; x32 mode for increments of 32 pixels or more
        lda vex_tri_tdq+1
        cmp #$40
        bcc sign                ; below $4000: fits as is
        lda vex_tri_tdq                 ; q = (q + 16) / 32
        clc
        adc #16
        sta vex_tri_tdq
        bcc :+
        inc vex_tri_tdq+1
:       ldy #5
:       lsr vex_tri_tdq+1
        ror vex_tri_tdq
        dey
        bne :-
        ldx #$80
sign:   stx vex_tri_t
        bit vex_tri_tdneg               ; apply the sign
        bpl :+
        sec
        lda #0
        sbc vex_tri_tdq
        sta vex_tri_tdq
        lda #0
        sbc vex_tri_tdq+1
        sta vex_tri_tdq+1
:       lda vex_tri_tdq+1
        and #$7F
        ora vex_tri_t
        tax
        lda vex_tri_tdq
        rts

wide:   lda vex_tri_tvy,y
        sec
        sbc vex_tri_tvy,x
        sta vex_cdu
        stz vex_cdu+1
        stz vex_tri_tdneg
        sec
        lda vex_tri_tvx,y
        sbc vex_tri_tvx,x
        sta vex_cdv
        lda vex_tri_tvxh,y
        sbc vex_tri_tvxh,x
        sta vex_cdv+1
        bpl :+
        dec vex_tri_tdneg
        sec
        lda #0
        sbc vex_cdv
        sta vex_cdv
        lda #0
        sbc vex_cdv+1
        sta vex_cdv+1
:       stz vex_cn
        lda #1
        sta vex_cn+1
        cmp vex_cdv+1
        bne divide
        cmp vex_cdu
        bne divide
        stz vex_tri_tdq         ; the only 17-bit quotient is 65536 (dx=256,dy=1)
        lda #8
        sta vex_tri_tdq+1
        ldx #$80
        jmp sign
divide: jsr vex_muldiv          ; product's high word < dy; quotient fits 16 bits
        lda vex_dd0
        sta vex_tri_tdq
        lda vex_dd1
        sta vex_tri_tdq+1
        jmp quot
.endproc

; vex_tri_fill: fill the triangle set up in tr_* with vex_tri_col (0 erases), using the
; VERA FX polygon filler. Each row: reading DATA1 steps both edges by half a row
; and points ADDR1 at the row's left pixel; the fill length is read back and that
; many pixels are written (through vex_plot_run); reading DATA0 steps the edges again
; and moves ADDR0 to the next row.
.proc vex_tri_fill
        lda #<next              ; vex_plot_run returns here
        sta vex_plot_ret
        lda #>next
        sta vex_plot_ret+1
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_MULT
        lda #PIXEL_FX | FX_POLY
        sta FX_CTRL
        stz VERA_CTRL           ; ADDR0: the top row
        lda vex_tri_a0l
        sta VERA_ADDR_L
        lda vex_tri_a0m
        sta VERA_ADDR_M
        lda vex_tri_a0h
        sta VERA_ADDR_H
        lda #ADDRSEL1           ; ADDR1 steps one pixel (half a byte)
        sta VERA_CTRL
        lda #PIXEL_INC
        sta VERA_ADDR_H
        lda #DCSEL3             ; edge increments (writing their high bytes resets
        sta VERA_CTRL           ; the positions' fractions to half a pixel) ...
        lda vex_tri_ls1l
        sta FX_X_INCR_L
        lda vex_tri_ls1h
        sta FX_X_INCR_H
        lda vex_tri_rs1l
        sta FX_Y_INCR_L
        lda vex_tri_rs1h
        sta FX_Y_INCR_H
        lda #DCSEL4             ; ... then their starting x
        sta VERA_CTRL
        lda vex_tri_lx
        sta FX_X_POS_L
        lda vex_tri_side
        and #1
        sta FX_X_POS_H
        lda vex_tri_rx
        sta FX_Y_POS_L
        lda vex_tri_side
        and #1
        sta FX_Y_POS_H
        lda vex_tri_n1
        jsr rows

        lda vex_tri_n2               ; lower part: restart one edge
        beq done
        lda #DCSEL3
        sta VERA_CTRL
        bit vex_tri_side
        bmi right
        lda vex_tri_s2l
        sta FX_X_INCR_L
        lda vex_tri_s2h
        sta FX_X_INCR_H
        lda #DCSEL4
        sta VERA_CTRL
        lda vex_tri_x2
        sta FX_X_POS_L
        lda vex_tri_side
        lsr a
        and #1
        sta FX_X_POS_H
        bra :+
right:  lda vex_tri_s2l
        sta FX_Y_INCR_L
        lda vex_tri_s2h
        sta FX_Y_INCR_H
        lda #DCSEL4
        sta VERA_CTRL
        lda vex_tri_x2
        sta FX_Y_POS_L
        lda vex_tri_side
        lsr a
        and #1
        sta FX_Y_POS_H
:       lda vex_tri_n2
        jsr rows
done:   rts

rows:   sta vex_tri_cnt              ; fill A rows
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
        sta vex_tri_t
        txa
        asl a
        asl a
        ora vex_tri_t
        bne have
        ; A span of 256 pixels cannot index the run as a byte length.
        ldx #255
        bra enter
short:
.if ::BPP = 8
        and #$1E               ; byte mode reports four low length bits, not three
.else
        and #$0E
.endif
        lsr a
have:   beq next
        tax                     ; enter vex_plot_run for that many pixels
        dex
enter:
        lda vex_plot_entry_lo,x
        sta vex_pent
        lda vex_plot_entry_hi,x
        sta vex_pent+1
        lda vex_tri_col
        jmp (vex_pent)
next:   lda VERA_DATA0          ; step the other half; ADDR0 = the next row
        dec vex_tri_cnt
        bne row
ret:    rts
.endproc

; vex_tri_track: widen vex_trk_x0..y1 to cover the vertices tx/ty+0, +1, +2 (on screen, single bytes)
.proc vex_tri_track
        ldx #2
vert:   lda vex_tx,x
        ldy vex_txh,x
        beq :+
        lda vex_tgt_maxx
:       cmp vex_tgt_maxx
        bcc :+
        lda vex_tgt_maxx
:
        cmp vex_trk_x0
        bcs :+
        sta vex_trk_x0
:       cmp vex_trk_x1
        bcc :+
        sta vex_trk_x1
:       lda vex_ty,x
        cmp vex_tgt_maxy
        bcc :+
        lda vex_tgt_maxy
:
        cmp vex_trk_y0
        bcs :+
        sta vex_trk_y0
:       cmp vex_trk_y1
        bcc :+
        sta vex_trk_y1
:       dex
        bpl vert
        rts
.endproc

; vex_tri_trec_ptr: trp = the address of triangle record A
.proc vex_tri_trec_ptr
        stz vex_trp+1
        asl a
        rol vex_trp+1
        asl a
        rol vex_trp+1
        asl a
        rol vex_trp+1
        asl a
        rol vex_trp+1
        clc
        adc #<vex_tri_tl_fields
        sta vex_trp
        lda vex_trp+1
        adc #>vex_tri_tl_fields
        sta vex_trp+1
        rts
.endproc

; vex_tri_erase: refill the current buffer's recorded triangles in color 0.
.proc vex_tri_erase
        ldx vex_curbuf
        lda vex_buf_tend,x
        sta vex_tri_cnt
        beq done
        lda #0
        cpx #0
        beq :+
        lda #MAXTRI
:       sta vex_tri_t
tri:    lda vex_tri_t                ; copy record vex_tri_t into tr_*
        jsr vex_tri_trec_ptr
        ldy #TRSIZE - 1
:       lda (vex_trp),y
        sta vex_tri_a0l,y
        dey
        bpl :-
        stz vex_tri_col
        lda vex_tri_cnt              ; (vex_tri_fill uses vex_tri_cnt)
        pha
        lda vex_tri_t
        pha
        jsr vex_tri_fill
        pla
        sta vex_tri_t
        pla
        sta vex_tri_cnt
        inc vex_tri_t
        dec vex_tri_cnt
        bne tri
done:   rts
.endproc

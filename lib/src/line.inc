; Lines: line records and the per-buffer line lists, line_core (a line becomes a
; complete VERA setup record), plot_list (plots a batch of records through the FX
; line helper) and draw_line.
;
; Lines are drawn in batches. With the FX multiplier active (mult_begin), line_core
; works out each line's complete VERA setup - start address, increments, slope and
; plot entry - as a record in the current buffer's line list. lines_flush then
; switches FX to 4-bit line mode once and plots the records added since the last
; flush. This keeps FX mode switches to two per batch.
;
; The list doubles as an erase list: begin_frame (buffer.inc) replays a buffer's
; records from the last time it was drawn in color 0, rather than clearing the
; whole buffer. If a frame overflows the list, that buffer gets a full clear next
; time instead.

.segment "BSS"
; Line records, one array per field. Buffer 0's records are at index 0..254,
; buffer 1's at MAXREC + 0..254, and the sprite target's (which are plotted at once
; and not kept) at 2 * MAXREC + 0..SPRREC-1; each has its own copy of the code.
lr_inc0:    .res 2 * MAXREC + SPRREC     ; ADDR0_H increment
lr_al:      .res 2 * MAXREC + SPRREC     ; ADDR1 L, M, H (H includes increment, nibble, bank)
lr_am:      .res 2 * MAXREC + SPRREC
lr_ah:      .res 2 * MAXREC + SPRREC
lr_sl:      .res 2 * MAXREC + SPRREC     ; slope (FX_X_INCR L, H)
lr_sh:      .res 2 * MAXREC + SPRREC
lr_el:      .res 2 * MAXREC + SPRREC     ; entry into plot_run
lr_eh:      .res 2 * MAXREC + SPRREC
lr_col:     .res 2 * MAXREC + SPRREC

; LINE_CORE name, o, max, spr: add the line from vertex Y to vertex X (both in
; the target) to the line list whose record arrays start at index o and hold max
; records. spr = 0 for a screen buffer, 1 for the sprite target (whose row
; addresses come from the srow_ tables and whose row step is tgt_incp/tgt_incm).
; Each record field is stored as soon as it is known. Requires mult_begin.
.macro LINE_CORE name, o, max, spr, trk
.proc name
        lda ln                  ; list full? (rare: flush and flag a full clear)
        cmp #max
        bne room
        phx
        phy
        jsr line_overflow
        ply
        plx
room:   lda vsxl,x              ; make Y the left end so x always steps +0.5 byte
        cmp vsxl,y              ; (both ends are on the target, so x and y are single bytes
        bcs ordered             ; and the high bytes of x are not looked at)
        stx t
        tya
        tax
        ldy t
ordered:
.if trk                         ; (trk: widen the frame's tracked rectangle to cover the line)
        lda vsxl,x              ; dx = x1 - x0
        cmp trk_x1
        bcc :+
        sta trk_x1
:       sec
        sbc vsxl,y
.else
        sec                     ; dx = x1 - x0
        lda vsxl,x
        sbc vsxl,y
.endif
        sta dxl
        lda vsxl,y              ; x0 / 2, and the nibble bit (x0 & 1) << 1
.if trk
        cmp trk_x0
        bcs :+
        sta trk_x0
:
.endif
        lsr a
        sta xhalf
        lda #0
        rol a
        asl a
        sta nib
        lda vsy,x               ; |dy| and the row step
.if trk
        cmp trk_y0
        bcs :+
        sta trk_y0
:       cmp trk_y1
        bcc :+
        sta trk_y1
:
.endif
        sec
        sbc vsy,y
        bcs down
        eor #$FF                ; carry is clear: negate
        adc #1
        sta ady
.if spr
        lda tgt_incm
.else
        lda #INC_MINUS160
.endif
        bra :+
down:   sta ady
.if spr
        lda tgt_incp
.else
        lda #INC_PLUS160
.endif
:       sta ystep
        ldx vsy,y               ; X = y0; Y = record index from here on
.if trk
        cpx trk_y0
        bcs :+
        stx trk_y0
:       cpx trk_y1
        bcc :+
        stx trk_y1
:
.endif
        ldy ln

.if spr
        lda xhalf               ; ADDR1 = the sprite's row y0 + x0/2
        clc
        adc srow_l,x
        sta lr_al+o,y
        lda srow_m,x
        adc #0
        sta lr_am+o,y
        lda srow_b,x
        adc #0                  ; bank bit 16
        ora nib
        sta nib
.else
        lda xhalf               ; ADDR1 = draw_base*256 + y0*160 + x0/2
        clc
        adc rowlo,x
        sta lr_al+o,y
        lda rowhi,x
        adc draw_base
        sta lr_am+o,y
        lda #0
        rol a                   ; bank bit 16
        ora nib
        sta nib
.endif

        lda dxl
        cmp ady
        bcs xmajor
        lda ystep               ; y-major: always step a row, sometimes half a byte
        ora nib
        sta lr_ah+o,y
        lda #INC_PLUS_HALF
        sta lr_inc0+o,y
        ldx ady
        lda dxl
        bra slope
xmajor: lda #INC_PLUS_HALF      ; x-major: always step half a byte, sometimes a row
        ora nib
        sta lr_ah+o,y
        lda ystep
        sta lr_inc0+o,y
        ldx dxl
        lda ady

        ; Slope = round(minor * 512 / major) as the FX increment (1.0 = 512),
        ; with X = major (at most 255).
slope:  sta minor
        cpx minor
        beq diag                ; 45 degrees (or a single pixel)
        cpx #17
        bcs long
        stx t                   ; short: slope_small[(major - 1) * 16 + minor]
        lda minor
        ora small_base,x
        tax
        lda slope_small_lo,x
        sta lr_sl+o,y
        lda slope_small_hi,x
        sta lr_sh+o,y
        ldx t
        bra entry
diag:   lda #0
        sta lr_sl+o,y
        lda #2
        sta lr_sh+o,y
        bra entry

        ; long: ((minor << 6) * recip[major] + $8000) >> 16, via the multiplier
long:   bit FX_ACCUM_RESET
        lda minor
        lsr a
        lsr a
        sta FX_CACHE_M
        lda minor
        asl a
        asl a
        asl a
        asl a
        asl a
        asl a
        sta FX_CACHE_L
        lda recip_lo,x
        sta FX_CACHE_H
        lda recip_hi,x
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = product
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L         ; re-latch ADDR1 after the write
        lda VERA_DATA1          ; bit 15 rounds
        asl a
        lda VERA_DATA1
        adc #0
        sta lr_sl+o,y
        lda VERA_DATA1
        adc #0
        sta lr_sh+o,y

entry:  lda plot_entry_lo,x      ; enter plot_run for major+1 pixels
        sta lr_el+o,y
        lda plot_entry_hi,x
        sta lr_eh+o,y
        lda lcolor
        sta lr_col+o,y
        inc ln
        rts
.endproc
.endmacro

; PLOT_LIST name, o, erase: plotter for the buffer whose arrays start at index
; o. It plots records rs..re-1 in their own colors, or in color 0 if erase is
; nonzero. Y holds the record index across plot_run, which only uses A.
.macro PLOT_LIST name, o, erase
.proc name
        lda #<next
        sta plot_ret
        lda #>next
        sta plot_ret+1
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_MULT
        lda #FX_4BIT | FX_LINE
        sta FX_CTRL
        lda #DCSEL4             ; clear the position: the line helper counts a
        sta VERA_CTRL           ; "sometimes" step when bit 16 carries, and the
        stz FX_X_POS_L          ; polygon filler can leave that bit set. (Setting
        stz FX_X_POS_H          ; the slope resets only the fraction, at least
        ldy rs                  ; in the emulator.) Each line then ends with it clear.
next:   cpy re
        beq done
        stz VERA_CTRL           ; ADDRSEL 0: only its increment matters
        lda lr_inc0+o,y
        sta VERA_ADDR_H
        lda #DCSEL3 | ADDRSEL1  ; slope registers, plotting address
        sta VERA_CTRL
        lda lr_al+o,y
        sta VERA_ADDR_L
        lda lr_am+o,y
        sta VERA_ADDR_M
        lda lr_ah+o,y
        sta VERA_ADDR_H
        lda lr_sl+o,y
        sta FX_X_INCR_L
        lda lr_sh+o,y
        sta FX_X_INCR_H         ; also resets the subpixel position to 0.5
        lda lr_el+o,y
        sta pent
        lda lr_eh+o,y
        sta pent+1
.if erase
        lda #0
.else
        lda lr_col+o,y
.endif
        iny
        jmp (pent)              ; plot_run returns to next via plot_ret
done:   rts
.endproc
.endmacro
.segment "CODE"

; draw_line: draw one line lx0,ly0 -> lx1,ly1 in lcolor (both ends on screen).
.proc draw_line
        lda lx0
        sta vsxl+LV0
        lda lx0+1
        sta vsxh+LV0
        lda ly0
        sta vsy+LV0
        lda lx1
        sta vsxl+LV1
        lda lx1+1
        sta vsxh+LV1
        lda ly1
        sta vsy+LV1
        jsr mult_begin
        ldy #LV0
        ldx #LV1
        jsr line_core
        jmp lines_flush
.endproc

; line_core: add the line from vertex Y to vertex X (both in the target) to the
; current target's line list. Requires mult_begin.
; It is one jump to the routine for the current target (line_core0/1: screen buffer 0/1,
; line_core2: sprite), whose address target_screen and target_sprite patch in (set_line_core)
; whenever curbuf changes, so no dispatch is spent on every line.
.proc line_core
        jmp line_core0
.endproc

; set_line_core: point line_core at the routine for target X (curbuf: 0, 1 or 2), the
; rectangle-tracking one for a screen buffer while trk_on is set (ERASE_AUTO). Clobbers A, X.
.proc set_line_core
        cpx #2
        bcs :+
        bit trk_on
        bpl :+
        inx
        inx
        inx
:       lda lc_lo,x
        sta line_core + 1
        lda lc_hi,x
        sta line_core + 2
        rts
.endproc

.segment "RODATA"
lc_lo:  .byte <line_core0, <line_core1, <line_core2, <line_core0t, <line_core1t
lc_hi:  .byte >line_core0, >line_core1, >line_core2, >line_core0t, >line_core1t
.segment "CODE"

LINE_CORE line_core0, 0, MAXREC, 0, 0
LINE_CORE line_core1, MAXREC, MAXREC, 0, 0
LINE_CORE line_core2, 2 * MAXREC, SPRREC, 1, 0
LINE_CORE line_core0t, 0, MAXREC, 0, 1           ; (ERASE_AUTO: the same, tracking the rectangle)
LINE_CORE line_core1t, MAXREC, MAXREC, 0, 1

; line_overflow: the line list is full. Plot what is pending, flag this buffer
; for a full clear next time, and reuse the last record slot from now on. (For
; the sprite target the flag is unused, so this is just an early flush.)
.proc line_overflow
        jsr lines_flush
        ldx curbuf
        lda #1
        sta needclear,x
        lda list_last,x
        sta ln
        sta fl
        jmp mult_begin
.endproc

list_last:  .byte MAXREC - 1, MAXREC - 1, SPRREC - 1

; lines_flush: plot the records added since the last flush.
.proc lines_flush
        lda fl
        sta rs
        lda ln
        sta re
        sta fl
        lda curbuf
        bne :+
        jmp plot_list0
:       cmp #1
        bne :+
        jmp plot_list1
:       jmp plot_list2
.endproc

; plot_list0/1/2, erase_list0/1: switch FX to 4-bit line mode and plot (or erase)
; buffer 0's/1's/the sprite's records rs..re-1.
PLOT_LIST plot_list0, 0, 0
PLOT_LIST plot_list1, MAXREC, 0
PLOT_LIST plot_list2, 2 * MAXREC, 0
PLOT_LIST erase_list0, 0, 1
PLOT_LIST erase_list1, MAXREC, 1

plot_run:
.repeat 320
        sta VERA_DATA1
.endrepeat
plot_end:
        jmp (plot_ret)

.segment "RODATA"

; small_base[major] = (major - 1) * 16, the row of slope_small for major 1..16
small_base:
        .byte 0
.repeat 16, i
        .byte i * 16
.endrepeat

; plot_entry[major] = where to enter plot_run for major+1 pixels
plot_entry_lo:
.repeat 320, i
        .byte <(plot_end - 3 * (i + 1))
.endrepeat
plot_entry_hi:
.repeat 320, i
        .byte >(plot_end - 3 * (i + 1))
.endrepeat
.segment "CODE"

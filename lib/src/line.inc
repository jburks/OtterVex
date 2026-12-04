; Lines: line records and the per-buffer line lists, vex_line_core (a line becomes a
; complete VERA setup record), plot_list (plots a batch of records through the FX
; line helper) and vex_draw_line.
;
; Lines are drawn in batches. With the FX multiplier active (vex_mult_begin), vex_line_core
; works out each line's complete VERA setup - start address, increments, slope and
; plot entry - as a record in the current buffer's line list. vex_lines_flush then
; switches FX to 4-bit line mode once and plots the records added since the last
; flush. This keeps FX mode switches to two per batch.
;
; The list doubles as an erase list: vex_begin_frame (buffer.inc) replays a buffer's
; records from the last time it was drawn in color 0, rather than clearing the
; whole buffer. If a frame overflows the list, that buffer gets a full clear next
; time instead.

.segment "BSS"
; Line records, one set of arrays per buffer, one array per field: buffer 0's
; records are lr0_*, buffer 1's lr1_* (MAXREC each), and the sprite target's (which
; are plotted at once and not kept) lr2_* (SPRREC). Each buffer has its own copy of
; the code. The screen buffers' arrays are a page each, page-aligned (when the linker
; configuration aligns BSS: see vertex.inc), so reading a record never crosses a page;
; the sprite's are smaller than a quarter page and follow, so they cannot cross either.
.assert MAXREC <= 256, error, "a buffer's line records must fit a page"
.assert SPRREC <= 64, error, "the sprite's line records must fit a quarter page"
.align 256
.repeat 2, b
.ident(.sprintf("vex_line_lr%d_inc0", b)): .res 256  ; ADDR0_H increment
.ident(.sprintf("vex_line_lr%d_al", b)):   .res 256  ; ADDR1 L, M, H (H includes increment, nibble, bank)
.ident(.sprintf("vex_line_lr%d_am", b)):   .res 256
.ident(.sprintf("vex_line_lr%d_ah", b)):   .res 256
.ident(.sprintf("vex_line_lr%d_sl", b)):   .res 256  ; slope (FX_X_INCR L, H)
.ident(.sprintf("vex_line_lr%d_sh", b)):   .res 256
.ident(.sprintf("vex_line_lr%d_el", b)):   .res 256  ; entry into vex_plot_run
.ident(.sprintf("vex_line_lr%d_eh", b)):   .res 256
.ident(.sprintf("vex_line_lr%d_col", b)):  .res 256
.endrepeat
vex_line_lr2_inc0:   .res 64
vex_line_lr2_al:     .res 64
vex_line_lr2_am:     .res 64
vex_line_lr2_ah:     .res 64
vex_line_lr2_sl:     .res 64
vex_line_lr2_sh:     .res 64
vex_line_lr2_el:     .res 64
vex_line_lr2_eh:     .res 64
vex_line_lr2_col:    .res 64

; LINE_CORE name, o, max, spr: add the line from vertex Y to vertex X (both in
; the target) to the line list of buffer o (record arrays lr<o>_*), which holds max
; records. spr = 0 for a screen buffer, 1 for the sprite target (whose row
; addresses come from the srow_ tables and whose row step is vex_tgt_incp/vex_tgt_incm).
; Each record field is stored as soon as it is known. Requires vex_mult_begin.
.macro LINE_CORE name, o, max, spr, trk
.proc name
        lda vex_ln                  ; list full? (rare: flush and flag a full clear)
        cmp #max
        bne room
        phx
        phy
        jsr vex_line_overflow
        ply
        plx
room:   lda vex_vsxl,x              ; make Y the left end so x always steps +0.5 byte
        cmp vex_vsxl,y              ; (both ends are on the target, so x and y are single bytes
        bcs ordered             ; and the high bytes of x are not looked at)
        stx vex_t
        tya
        tax
        ldy vex_t
ordered:
.if trk                         ; (trk: widen the frame's tracked rectangle to cover the line)
        lda vex_vsxl,x              ; dx = x1 - x0
        cmp vex_trk_x1
        bcc :+
        sta vex_trk_x1
:       sec
        sbc vex_vsxl,y
.else
        sec                     ; dx = x1 - x0
        lda vex_vsxl,x
        sbc vex_vsxl,y
.endif
        sta vex_dxl
        lda vex_vsxl,y              ; x0 / 2, and the nibble bit (x0 & 1) << 1
.if trk
        cmp vex_trk_x0
        bcs :+
        sta vex_trk_x0
:
.endif
        lsr a
        sta vex_xhalf
        lda #0
        rol a
        asl a
        sta vex_nib
        lda vex_vsy,x               ; |dy| and the row step
.if trk
        cmp vex_trk_y0
        bcs :+
        sta vex_trk_y0
:       cmp vex_trk_y1
        bcc :+
        sta vex_trk_y1
:
.endif
        sec
        sbc vex_vsy,y
        bcs down
        eor #$FF                ; carry is clear: negate
        adc #1
        sta vex_ady
.if spr
        lda vex_tgt_incm
.else
        lda #INC_MINUS160
.endif
        bra :+
down:   sta vex_ady
.if spr
        lda vex_tgt_incp
.else
        lda #INC_PLUS160
.endif
:       sta vex_ystep
        ldx vex_vsy,y               ; X = y0; Y = record index from here on
.if trk
        cpx vex_trk_y0
        bcs :+
        stx vex_trk_y0
:       cpx vex_trk_y1
        bcc :+
        stx vex_trk_y1
:
.endif
        ldy vex_ln

.if spr
        lda vex_xhalf               ; ADDR1 = the sprite's row y0 + x0/2
        clc
        adc vex_tgt_srow_l,x
        sta .ident(.sprintf("vex_line_lr%d_al", o)),y
        lda vex_tgt_srow_m,x
        adc #0
        sta .ident(.sprintf("vex_line_lr%d_am", o)),y
        lda vex_tgt_srow_b,x
        adc #0                  ; bank bit 16
        ora vex_nib
        sta vex_nib
.else
        lda vex_xhalf               ; ADDR1 = vex_draw_base*256 + y0*160 + x0/2
        clc
        adc vex_tab_rowlo,x
        sta .ident(.sprintf("vex_line_lr%d_al", o)),y
        lda vex_tab_rowhi,x
        adc vex_draw_base
        sta .ident(.sprintf("vex_line_lr%d_am", o)),y
        lda vex_draw_bank           ; bank bit 16 (+ the carry: the buffer ends below VRAM_LIMIT)
        adc #0
        ora vex_nib
        sta vex_nib
.endif

        lda vex_dxl
        cmp vex_ady
        bcs xmajor
        lda vex_ystep               ; y-major: always step a row, sometimes half a byte
        ora vex_nib
        sta .ident(.sprintf("vex_line_lr%d_ah", o)),y
        lda #INC_PLUS_HALF
        sta .ident(.sprintf("vex_line_lr%d_inc0", o)),y
        ldx vex_ady
        lda vex_dxl
        bra slope
xmajor: lda #INC_PLUS_HALF      ; x-major: always step half a byte, sometimes a row
        ora vex_nib
        sta .ident(.sprintf("vex_line_lr%d_ah", o)),y
        lda vex_ystep
        sta .ident(.sprintf("vex_line_lr%d_inc0", o)),y
        ldx vex_dxl
        lda vex_ady

        ; Slope = round(minor * 512 / major) as the FX increment (1.0 = 512),
        ; with X = major (at most 255).
slope:  sta vex_minor
        cpx vex_minor
        beq diag                ; 45 degrees (or a single pixel)
        cpx #17
        bcs long
        stx vex_t                   ; short: slope_small[(major - 1) * 16 + minor]
        lda vex_minor
        ora vex_line_small_base,x
        tax
        lda vex_tab_slope_small_lo,x
        sta .ident(.sprintf("vex_line_lr%d_sl", o)),y
        lda vex_tab_slope_small_hi,x
        sta .ident(.sprintf("vex_line_lr%d_sh", o)),y
        ldx vex_t
        bra entry
diag:   lda #0
        sta .ident(.sprintf("vex_line_lr%d_sl", o)),y
        lda #2
        sta .ident(.sprintf("vex_line_lr%d_sh", o)),y
        bra entry

        ; long: ((minor << 6) * recip[major] + $8000) >> 16, via the multiplier
long:   bit FX_ACCUM_RESET
        lda vex_minor
        lsr a
        lsr a
        sta FX_CACHE_M
        lda vex_minor
        asl a
        asl a
        asl a
        asl a
        asl a
        asl a
        sta FX_CACHE_L
        lda vex_tab_recip_lo,x
        sta FX_CACHE_H
        lda vex_tab_recip_hi,x
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = product
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L         ; re-latch ADDR1 after the write
        lda VERA_DATA1          ; bit 15 rounds
        asl a
        lda VERA_DATA1
        adc #0
        sta .ident(.sprintf("vex_line_lr%d_sl", o)),y
        lda VERA_DATA1
        adc #0
        sta .ident(.sprintf("vex_line_lr%d_sh", o)),y

entry:  lda vex_plot_entry_lo,x      ; enter vex_plot_run for major+1 pixels
        sta .ident(.sprintf("vex_line_lr%d_el", o)),y
        lda vex_plot_entry_hi,x
        sta .ident(.sprintf("vex_line_lr%d_eh", o)),y
        lda vex_lcolor
        sta .ident(.sprintf("vex_line_lr%d_col", o)),y
        inc vex_ln
        rts
.endproc
.endmacro

; PLOT_LIST name, o, erase: plotter for buffer o (record arrays lr<o>_*). It plots records rs..re-1 in their own colors, or in color 0 if erase is
; nonzero. Y holds the record index across vex_plot_run, which only uses A.
.macro PLOT_LIST name, o, erase
.proc name
        lda #<next
        sta vex_plot_ret
        lda #>next
        sta vex_plot_ret+1
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_MULT
        lda #FX_4BIT | FX_LINE
        sta FX_CTRL
        lda #DCSEL4             ; clear the position: the line helper counts a
        sta VERA_CTRL           ; "sometimes" step when bit 16 carries, and the
        stz FX_X_POS_L          ; polygon filler can leave that bit set. (Setting
        stz FX_X_POS_H          ; the slope resets only the fraction, at least
        ldy vex_rs                  ; in the emulator.) Each line then ends with it clear.
next:   cpy vex_re
        beq done
        stz VERA_CTRL           ; ADDRSEL 0: only its increment matters
        lda .ident(.sprintf("vex_line_lr%d_inc0", o)),y
        sta VERA_ADDR_H
        lda #DCSEL3 | ADDRSEL1  ; slope registers, plotting address
        sta VERA_CTRL
        lda .ident(.sprintf("vex_line_lr%d_al", o)),y
        sta VERA_ADDR_L
        lda .ident(.sprintf("vex_line_lr%d_am", o)),y
        sta VERA_ADDR_M
        lda .ident(.sprintf("vex_line_lr%d_ah", o)),y
        sta VERA_ADDR_H
        lda .ident(.sprintf("vex_line_lr%d_sl", o)),y
        sta FX_X_INCR_L
        lda .ident(.sprintf("vex_line_lr%d_sh", o)),y
        sta FX_X_INCR_H         ; also resets the subpixel position to 0.5
        lda .ident(.sprintf("vex_line_lr%d_el", o)),y
        sta vex_pent
        lda .ident(.sprintf("vex_line_lr%d_eh", o)),y
        sta vex_pent+1
.if erase
        lda #0
.else
        lda .ident(.sprintf("vex_line_lr%d_col", o)),y
.endif
        iny
        jmp (vex_pent)              ; vex_plot_run returns to next via vex_plot_ret
done:   rts
.endproc
.endmacro
.segment "CODE"

; vex_draw_line: draw one line vex_lx0,vex_ly0 -> vex_lx1,vex_ly1 in lcolor (both ends on screen).
.proc vex_draw_line
        lda vex_lx0
        sta vex_vsxl+LV0
        lda vex_lx0+1
        sta vex_vsxh+LV0
        lda vex_ly0
        sta vex_vsy+LV0
        lda vex_lx1
        sta vex_vsxl+LV1
        lda vex_lx1+1
        sta vex_vsxh+LV1
        lda vex_ly1
        sta vex_vsy+LV1
        jsr vex_mult_begin
        ldy #LV0
        ldx #LV1
        jsr vex_line_core
        jmp vex_lines_flush
.endproc

; vex_line_core: add the line from vertex Y to vertex X (both in the target) to the
; current target's line list. Requires vex_mult_begin.
; It is one jump to the routine for the current target (vex_line_core0/1: screen buffer 0/1,
; vex_line_core2: sprite), whose address vex_target_screen and vex_target_sprite patch in (vex_line_set_core,
; through vex_hook_lcore) whenever curbuf changes, so no dispatch is spent on every line.
; Until the first line it jumps to vex_line_install.
.proc vex_line_core
        jmp vex_line_install
.endproc

; vex_line_install: vex_line_core's first destination. The program's first line installs
; this module's hooks (core.inc, "Hooks"), through which the target and frame routines
; reach it from then on, points vex_line_core at the current target's routine, and goes
; on there. Keeps X and Y (the line's vertices).
.proc vex_line_install
        phx
        phy
        lda #<vex_lines_flush
        sta vex_hook_lflush + 1
        lda #>vex_lines_flush
        sta vex_hook_lflush + 2
        lda #<vex_line_set_core
        sta vex_hook_lcore + 1
        lda #>vex_line_set_core
        sta vex_hook_lcore + 2
        lda #<vex_line_erase
        sta vex_hook_lerase + 1
        lda #>vex_line_erase
        sta vex_hook_lerase + 2
        ldx vex_curbuf
        jsr vex_line_set_core
        ply
        plx
        jmp vex_line_core
.endproc

; vex_line_erase: erase the current buffer's records vex_rs..vex_re-1 (vex_begin_frame,
; through vex_hook_lerase).
.proc vex_line_erase
        lda vex_curbuf
        bne :+
        jmp vex_line_erase_list0
:       jmp vex_line_erase_list1
.endproc

; vex_line_set_core: point vex_line_core at the routine for target X (curbuf: 0, 1 or 2), the
; rectangle-tracking one for a screen buffer while vex_buf_trk_on is set (ERASE_AUTO). Clobbers A, X.
.proc vex_line_set_core
        cpx #2
        bcs :+
        bit vex_buf_trk_on
        bpl :+
        inx
        inx
        inx
:       lda vex_line_lc_lo,x
        sta vex_line_core + 1
        lda vex_line_lc_hi,x
        sta vex_line_core + 2
        rts
.endproc

.segment "CODE"                        ; (small constant tables live in CODE: lib/src/vex.inc)
vex_line_lc_lo:  .byte <vex_line_core0, <vex_line_core1, <vex_line_core2, <vex_line_core0t, <vex_line_core1t
vex_line_lc_hi:  .byte >vex_line_core0, >vex_line_core1, >vex_line_core2, >vex_line_core0t, >vex_line_core1t

LINE_CORE vex_line_core0, 0, MAXREC, 0, 0
LINE_CORE vex_line_core1, 1, MAXREC, 0, 0
LINE_CORE vex_line_core2, 2, SPRREC, 1, 0
LINE_CORE vex_line_core0t, 0, MAXREC, 0, 1           ; (ERASE_AUTO: the same, tracking the rectangle)
LINE_CORE vex_line_core1t, 1, MAXREC, 0, 1

; vex_line_overflow: the line list is full. Plot what is pending, flag this buffer
; for a full clear next time, and reuse the last record slot from now on. (For
; the sprite target the flag is unused, so this is just an early flush.)
.proc vex_line_overflow
        jsr vex_lines_flush
        ldx vex_curbuf
        lda #1
        sta vex_buf_needclear,x
        lda vex_line_list_last,x
        sta vex_ln
        sta vex_fl
        jmp vex_mult_begin
.endproc

vex_line_list_last:  .byte MAXREC - 1, MAXREC - 1, SPRREC - 1

; vex_lines_flush: plot the records added since the last flush.
.proc vex_lines_flush
        lda vex_fl
        sta vex_rs
        lda vex_ln
        sta vex_re
        sta vex_fl
        lda vex_curbuf
        bne :+
        jmp vex_line_plot_list0
:       cmp #1
        bne :+
        jmp vex_line_plot_list1
:       jmp vex_line_plot_list2
.endproc

; vex_line_plot_list0/1/2, vex_line_erase_list0/1: switch FX to 4-bit line mode and plot (or erase)
; buffer 0's/1's/the sprite's records rs..re-1.
PLOT_LIST vex_line_plot_list0, 0, 0
PLOT_LIST vex_line_plot_list1, 1, 0
PLOT_LIST vex_line_plot_list2, 2, 0
PLOT_LIST vex_line_erase_list0, 0, 1
PLOT_LIST vex_line_erase_list1, 1, 1


.segment "CODE"                        ; (small constant tables live in CODE: lib/src/vex.inc)

; vex_line_small_base[major] = (major - 1) * 16, the row of slope_small for major 1..16
vex_line_small_base:
        .byte 0
.repeat 16, i
        .byte i * 16
.endrepeat

.segment "CODE"

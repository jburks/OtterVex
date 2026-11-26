; Double-buffer drawing state and the per-frame erase: vex_begin_frame prepares the
; draw buffer (clearing it, or erasing by replaying what was drawn there last
; time) and vex_end_frame remembers what was drawn.

.segment "DATA"
vex_erase_mode: .byte ERASE_MODE    ; ERASE_REDRAW, ERASE_FILL, ERASE_RECT or ERASE_AUTO; any time
; ERASE_RECT: the rectangle (inclusive, window pixels) that was drawn into each buffer;
; the whole window until a frame says otherwise
vex_buf_rc_x0:      .byte 0, 0
vex_buf_rc_y0:      .byte 0, 0
vex_buf_rc_x1:      .byte SCREEN_W - 1, SCREEN_W - 1
vex_buf_rc_y1:      .byte SCREEN_H - 1, SCREEN_H - 1
vex_dirty_x0:   .byte 0             ; the rectangle the current frame draws within (set by
vex_dirty_y0:   .byte 0             ; the program; the whole window at vex_begin_frame)
vex_dirty_x1:   .byte SCREEN_W - 1
vex_dirty_y1:   .byte SCREEN_H - 1
.segment "BSS"
vex_buf_rc_off:     .res 1              ; vex_buf_clear_rect: byte offset of the first cache write in a row,
vex_buf_rc_ent:     .res 2              ; where to enter the run of writes,
vex_buf_rc_yend:    .res 1              ; and the row after the last
vex_buf_rc_g0:      .res 1
.segment "CODE"

; vex_clear_buffer: zero the draw buffer with 32-bit FX cache writes.
.proc vex_clear_buffer
        lda #DCSEL6
        sta VERA_CTRL
        stz FX_CACHE_L
        stz FX_CACHE_M
        stz FX_CACHE_H
        stz FX_CACHE_U
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_MULT             ; multiplier off, or cache writes store its result
        lda #FX_CACHE_WRITE
        sta FX_CTRL
        stz VERA_CTRL
        stz VERA_ADDR_L
        lda vex_draw_base
        sta VERA_ADDR_M
        lda #INC_4
        sta VERA_ADDR_H
        ldy #2                  ; 2 * 150 * 32 writes * 4 bytes = 38400
        lda #0                  ; mask 0: write all four cached bytes
outer:  ldx #150
inner:
.repeat 32
        sta VERA_DATA0
.endrepeat
        dex
        bne inner
        dey
        bne outer

        lda #DCSEL2             ; switch FX to 4-bit line drawing
        sta VERA_CTRL
        lda #FX_4BIT | FX_LINE
        sta FX_CTRL
        rts
.endproc

; vex_clear_visible: zero the visible SCREEN_W x SCREEN_H window of the draw
; buffer with 32-bit FX cache writes, one row at a time (rows start 4-byte
; aligned; the last write may clear up to 3 bytes beyond the window).
VIS_WRITES = (SCREEN_W / 2 + 3) / 4     ; cache writes per row

.proc vex_clear_visible
        jsr vex_buf_clear_setup
        ldx #0
row:    lda vex_tab_rowlo,x             ; ADDR0 = the row's start, stepping 4 bytes
        sta VERA_ADDR_L
        lda vex_tab_rowhi,x
        clc
        adc vex_draw_base
        sta VERA_ADDR_M
        lda #0
        rol a
        ora #INC_4
        sta VERA_ADDR_H
        lda #0                  ; mask 0: write all four cached bytes
.repeat ::VIS_WRITES
        sta VERA_DATA0
.endrepeat
        inx
        cpx #SCREEN_H
        bne row
        jmp vex_buf_clear_finish
.endproc

; vex_buf_clear_setup: FX cache of zeros, cache writes on (stores the cache, not a product)
.proc vex_buf_clear_setup
        lda #DCSEL6
        sta VERA_CTRL
        stz FX_CACHE_L
        stz FX_CACHE_M
        stz FX_CACHE_H
        stz FX_CACHE_U
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_MULT             ; multiplier off, or cache writes store its result
        lda #FX_CACHE_WRITE
        sta FX_CTRL
        stz VERA_CTRL
        rts
.endproc

; vex_buf_clear_finish: switch FX back to 4-bit line drawing
.proc vex_buf_clear_finish
        lda #DCSEL2
        sta VERA_CTRL
        lda #FX_4BIT | FX_LINE
        sta FX_CTRL
        rts
.endproc

; vex_buf_clear_rect: zero the rectangle that was drawn into this buffer last time (rc_*), from
; the cache-write group (8 pixels) holding its left edge to the one holding its right
; edge, in each of its rows. Each row enters a run of unrolled writes at the right place
; (the run is VIS_WRITES long, which is enough for any rectangle in the window).
.proc vex_buf_clear_rect
        ldx vex_curbuf
        lda vex_buf_rc_x1,x
        cmp vex_buf_rc_x0,x
        bcc nothing             ; empty
        lda vex_buf_rc_y1,x
        cmp vex_buf_rc_y0,x
        bcc nothing
        inc a
        sta vex_buf_rc_yend
        lda vex_buf_rc_x0,x
        lsr a
        lsr a
        lsr a
        sta vex_buf_rc_g0               ; first group
        asl a
        asl a
        sta vex_buf_rc_off              ; ... as a byte offset into the row
        lda vex_buf_rc_x1,x
        lsr a
        lsr a
        lsr a
        sec
        sbc vex_buf_rc_g0               ; groups - 1
        tay
        lda vex_buf_rect_entry_lo,y
        sta vex_buf_rc_ent
        lda vex_buf_rect_entry_hi,y
        sta vex_buf_rc_ent+1
        lda vex_buf_rc_y0,x
        pha
        jsr vex_buf_clear_setup
        plx                     ; X = the first row
row:    lda vex_tab_rowlo,x             ; ADDR0 = the row's start + vex_buf_rc_off, stepping 4 bytes
        clc
        adc vex_buf_rc_off
        sta VERA_ADDR_L
        lda vex_tab_rowhi,x
        adc vex_draw_base
        sta VERA_ADDR_M
        lda #0
        rol a
        ora #INC_4
        sta VERA_ADDR_H
        lda #0                  ; mask 0: write all four cached bytes
        jmp (vex_buf_rc_ent)
next:   inx
        cpx vex_buf_rc_yend
        bne row
        jmp vex_buf_clear_finish
nothing:
        rts

run:
.repeat ::VIS_WRITES
        sta VERA_DATA0
.endrepeat
        jmp next
run_end = *
.endproc

.segment "CODE"                        ; (small constant tables live in CODE: lib/src/vex.inc)
; rect_entry[n - 1]: where to enter vex_buf_clear_rect's run for n writes
vex_buf_rect_entry_lo:
.repeat VIS_WRITES, i
        .byte <(vex_buf_clear_rect::run_end - 3 * (i + 1) - 3)
.endrepeat
vex_buf_rect_entry_hi:
.repeat VIS_WRITES, i
        .byte >(vex_buf_clear_rect::run_end - 3 * (i + 1) - 3)
.endrepeat
.segment "CODE"

; vex_begin_frame: prepare the draw buffer and start its line and triangle lists
; afresh. Depending on vex_erase_mode, either clear the visible window (ERASE_FILL), or
; just the rectangle drawn there last time (ERASE_RECT: the program says what it is
; with vex_dirty_x0..y1 during a frame), or erase
; what was drawn there last time by redrawing it in color 0 (clearing the whole
; buffer instead if its lists overflowed). The lists are kept in both modes, so
; vex_erase_mode can change at any time.
.proc vex_begin_frame
        stz vex_buf_trk_on              ; ERASE_AUTO: this frame tracks what it draws (vex_target_screen
        lda vex_erase_mode          ; then picks the tracking vex_line_core)
        cmp #ERASE_AUTO
        bne :+
        lda #$80
        sta vex_buf_trk_on
:       jsr vex_target_screen       ; the screen buffer at vex_draw_base
        lda vex_erase_mode
        beq redraw
        cmp #ERASE_FILL
        bne rect
        jsr vex_clear_visible       ; ERASE_FILL
        ldx vex_curbuf
        stz vex_buf_needclear,x
        bra reset
rect:   jsr vex_buf_clear_rect          ; ERASE_RECT
        ldx vex_curbuf
        stz vex_buf_needclear,x
        bra reset
redraw: ldx vex_curbuf
        lda vex_buf_needclear,x         ; ERASE_REDRAW (or a full clear after an overflow)
        beq replay
        stz vex_buf_needclear,x
        jsr vex_clear_buffer
        bra reset
replay: jsr vex_hook_terase             ; (vex_tri_erase: core.inc, "Hooks")
        ldx vex_curbuf
        stz vex_rs
        lda vex_buf_lend,x
        sta vex_re
        jsr vex_hook_lerase             ; (vex_line_erase)
reset:  stz vex_ln
        stz vex_fl
        stz vex_tri_tn
        bit vex_buf_trk_on
        bmi auto
        stz vex_dirty_x0            ; the frame's rectangle: all of the window, until the
        stz vex_dirty_y0            ; program says otherwise
        lda #SCREEN_W - 1
        sta vex_dirty_x1
        lda #SCREEN_H - 1
        sta vex_dirty_y1
        rts
auto:   lda #$FF                ; ERASE_AUTO: nothing drawn yet, and nothing declared
        sta vex_trk_x0              ; (empty: x0 > x1)
        sta vex_trk_y0
        sta vex_dirty_x0
        sta vex_dirty_y0
        stz vex_trk_x1
        stz vex_trk_y1
        stz vex_dirty_x1
        stz vex_dirty_y1
        rts
.endproc

; vex_end_frame: remember what was drawn into this buffer, for vex_begin_frame.
.proc vex_end_frame
        jsr vex_target_screen       ; (if a sprite is the target, finish with it)
        ldx vex_curbuf
        lda vex_ln
        sta vex_buf_lend,x
        lda vex_tri_tn
        sta vex_buf_tend,x
        bit vex_buf_trk_on              ; ERASE_AUTO: the rectangle is what was tracked, widened to
        bpl manual              ; anything the program declared as well
        lda vex_trk_x0
        cmp vex_dirty_x0
        bcs :+
        sta vex_dirty_x0
:       lda vex_trk_y0
        cmp vex_dirty_y0
        bcs :+
        sta vex_dirty_y0
:       lda vex_trk_x1
        cmp vex_dirty_x1
        bcc :+
        sta vex_dirty_x1
:       lda vex_trk_y1
        cmp vex_dirty_y1
        bcc manual
        sta vex_dirty_y1
manual: lda vex_dirty_x0            ; the rectangle drawn, for ERASE_RECT/AUTO (clamped to the window)
        sta vex_buf_rc_x0,x
        lda vex_dirty_y0
        sta vex_buf_rc_y0,x
.if ::SCREEN_W < 256
        lda vex_dirty_x1
        cmp #SCREEN_W
        bcc :+
        lda #SCREEN_W - 1
:       sta vex_buf_rc_x1,x
.else
        lda vex_dirty_x1
        sta vex_buf_rc_x1,x
.endif
        lda vex_dirty_y1
        cmp #SCREEN_H
        bcc :+
        lda #SCREEN_H - 1
:       sta vex_buf_rc_y1,x
        rts
.endproc

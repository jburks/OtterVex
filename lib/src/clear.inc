; Whole-window clears: vex_clear_buffer (the whole draw buffer) and vex_clear_visible (its
; visible window), with the FX cache-write setup they share with vex_buf_clear_rect and
; vex_clear_target. Its own module so that a program which never calls vex_begin_frame (one
; that draws only into sprites) does not link buffer.inc.

.segment "BSS"
vex_clear_hinc: .res 1              ; vex_clear_visible, vex_buf_clear_rect: bit 16 of the buffer | INC_4
.segment "CODE"

; vex_clear_buffer: zero the draw buffer with 32-bit FX cache writes.
.proc vex_clear_buffer
        jsr vex_clear_setup
        stz VERA_ADDR_L
        lda vex_draw_base
        sta VERA_ADDR_M
        lda vex_draw_bank
        ora #INC_4
        sta VERA_ADDR_H
.if ::BPP = 4
        ldy #2
        lda #0
outer:  ldx #150
inner:
.repeat 32
        sta VERA_DATA0
.endrepeat
        dex
        bne inner
        dey
        bne outer
.else
        ldy #BUF_SIZE / ROW_BYTES
        lda #0                  ; mask 0: write all four cached bytes
outer:
.repeat ::ROW_BYTES / 4
        sta VERA_DATA0
.endrepeat
        dey
        beq :+
        jmp outer
:
.endif

        jmp vex_clear_finish
.endproc

; vex_clear_visible: zero the visible SCREEN_W x SCREEN_H window of the draw
; buffer with 32-bit FX cache writes, one row at a time (rows start 4-byte
; aligned; the last write may clear up to 3 bytes beyond the window).
.proc vex_clear_visible
        jsr vex_clear_setup
        lda vex_draw_bank
        ora #INC_4
        sta vex_clear_hinc
        ldx #0
row:    lda vex_tab_rowlo,x             ; ADDR0 = the row's start, stepping 4 bytes
        sta VERA_ADDR_L
        lda vex_tab_rowhi,x
        clc
        adc vex_draw_base
        sta VERA_ADDR_M
        lda vex_clear_hinc          ; bit 16 (+ the carry), stepping 4 bytes
        adc #0
        sta VERA_ADDR_H
        lda #0                  ; mask 0: write all four cached bytes
.repeat ::VIS_WRITES
        sta VERA_DATA0
.endrepeat
        inx
        cpx #SCREEN_H
.if ::BPP = 4
        bne row
.else
        beq :+
        jmp row
:
.endif
        jmp vex_clear_finish
.endproc

; vex_clear_setup: FX cache of zeros, cache writes on (stores the cache, not a product)
.proc vex_clear_setup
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

; vex_clear_finish: switch FX back to 4-bit line drawing
.proc vex_clear_finish
        lda #DCSEL2
        sta VERA_CTRL
        lda #PIXEL_FX | FX_LINE
        sta FX_CTRL
        rts
.endproc

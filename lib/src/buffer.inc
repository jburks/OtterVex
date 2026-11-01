; Double-buffer drawing state and the per-frame erase: begin_frame prepares the
; draw buffer (clearing it, or erasing by replaying what was drawn there last
; time) and end_frame remembers what was drawn.

.segment "DATA"
draw_base:  .byte $A0           ; VRAM high byte of the buffer being drawn
erase_mode: .byte ERASE_MODE    ; ERASE_REDRAW or ERASE_FILL; may change at any time
lend:       .byte 0, 0          ; record count drawn into each buffer
tend:       .byte 0, 0          ; triangle count drawn into each buffer
needclear:  .byte 0, 0, 0       ; 1 if that buffer's list overflowed (the third: sprite)
.segment "CODE"

; clear_buffer: zero the draw buffer with 32-bit FX cache writes.
.proc clear_buffer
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
        lda draw_base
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

; clear_visible: zero the visible SCREEN_W x SCREEN_H window of the draw
; buffer with 32-bit FX cache writes, one row at a time (rows start 4-byte
; aligned; the last write may clear up to 3 bytes beyond the window).
VIS_WRITES = (SCREEN_W / 2 + 3) / 4     ; cache writes per row

.proc clear_visible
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
        ldx #0
row:    lda rowlo,x             ; ADDR0 = the row's start, stepping 4 bytes
        sta VERA_ADDR_L
        lda rowhi,x
        clc
        adc draw_base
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

        lda #DCSEL2             ; switch FX to 4-bit line drawing
        sta VERA_CTRL
        lda #FX_4BIT | FX_LINE
        sta FX_CTRL
        rts
.endproc

; begin_frame: prepare the draw buffer and start its line and triangle lists
; afresh. Depending on erase_mode, either clear the visible window, or erase
; what was drawn there last time by redrawing it in color 0 (clearing the whole
; buffer instead if its lists overflowed). The lists are kept in both modes, so
; erase_mode can change at any time.
.proc begin_frame
        jsr target_screen       ; the screen buffer at draw_base
        lda erase_mode
        beq redraw
        jsr clear_visible       ; ERASE_FILL
        ldx curbuf
        stz needclear,x
        bra reset
redraw: ldx curbuf
        lda needclear,x         ; ERASE_REDRAW (or a full clear after an overflow)
        beq replay
        stz needclear,x
        jsr clear_buffer
        bra reset
replay: jsr erase_triangles
        ldx curbuf
        stz rs
        lda lend,x
        sta re
        lda curbuf
        bne :+
        jsr erase_list0
        bra reset
:       jsr erase_list1
reset:  stz ln
        stz fl
        stz tn
        rts
.endproc

; end_frame: remember what was drawn into this buffer, for begin_frame.
.proc end_frame
        jsr target_screen       ; (if a sprite is the target, finish with it)
        ldx curbuf
        lda ln
        sta lend,x
        lda tn
        sta tend,x
        rts
.endproc

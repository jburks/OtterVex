; Double-buffer drawing state and the per-frame erase: begin_frame prepares the
; draw buffer (clearing it, or erasing by replaying what was drawn there last
; time) and end_frame remembers what was drawn.

.segment "DATA"
draw_base:  .byte $A0           ; VRAM high byte of the buffer being drawn
erase_mode: .byte ERASE_MODE    ; ERASE_REDRAW, ERASE_FILL, ERASE_RECT or ERASE_AUTO; any time
trk_on:     .byte 0             ; $80 while the frame being drawn tracks its rectangle (ERASE_AUTO)
lend:       .byte 0, 0          ; record count drawn into each buffer
tend:       .byte 0, 0          ; triangle count drawn into each buffer
needclear:  .byte 0, 0, 0       ; 1 if that buffer's list overflowed (the third: sprite)
; ERASE_RECT: the rectangle (inclusive, window pixels) that was drawn into each buffer;
; the whole window until a frame says otherwise
rc_x0:      .byte 0, 0
rc_y0:      .byte 0, 0
rc_x1:      .byte SCREEN_W - 1, SCREEN_W - 1
rc_y1:      .byte SCREEN_H - 1, SCREEN_H - 1
dirty_x0:   .byte 0             ; the rectangle the current frame draws within (set by
dirty_y0:   .byte 0             ; the program; the whole window at begin_frame)
dirty_x1:   .byte SCREEN_W - 1
dirty_y1:   .byte SCREEN_H - 1
.segment "BSS"
rc_off:     .res 1              ; clear_rect: byte offset of the first cache write in a row,
rc_ent:     .res 2              ; where to enter the run of writes,
rc_yend:    .res 1              ; and the row after the last
rc_g0:      .res 1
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
        jsr clear_setup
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
        jmp clear_finish
.endproc

; clear_setup: FX cache of zeros, cache writes on (stores the cache, not a product)
.proc clear_setup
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

; clear_finish: switch FX back to 4-bit line drawing
.proc clear_finish
        lda #DCSEL2
        sta VERA_CTRL
        lda #FX_4BIT | FX_LINE
        sta FX_CTRL
        rts
.endproc

; clear_rect: zero the rectangle that was drawn into this buffer last time (rc_*), from
; the cache-write group (8 pixels) holding its left edge to the one holding its right
; edge, in each of its rows. Each row enters a run of unrolled writes at the right place
; (the run is VIS_WRITES long, which is enough for any rectangle in the window).
.proc clear_rect
        ldx curbuf
        lda rc_x1,x
        cmp rc_x0,x
        bcc nothing             ; empty
        lda rc_y1,x
        cmp rc_y0,x
        bcc nothing
        inc a
        sta rc_yend
        lda rc_x0,x
        lsr a
        lsr a
        lsr a
        sta rc_g0               ; first group
        asl a
        asl a
        sta rc_off              ; ... as a byte offset into the row
        lda rc_x1,x
        lsr a
        lsr a
        lsr a
        sec
        sbc rc_g0               ; groups - 1
        tay
        lda rect_entry_lo,y
        sta rc_ent
        lda rect_entry_hi,y
        sta rc_ent+1
        lda rc_y0,x
        pha
        jsr clear_setup
        plx                     ; X = the first row
row:    lda rowlo,x             ; ADDR0 = the row's start + rc_off, stepping 4 bytes
        clc
        adc rc_off
        sta VERA_ADDR_L
        lda rowhi,x
        adc draw_base
        sta VERA_ADDR_M
        lda #0
        rol a
        ora #INC_4
        sta VERA_ADDR_H
        lda #0                  ; mask 0: write all four cached bytes
        jmp (rc_ent)
next:   inx
        cpx rc_yend
        bne row
        jmp clear_finish
nothing:
        rts

run:
.repeat ::VIS_WRITES
        sta VERA_DATA0
.endrepeat
        jmp next
run_end = *
.endproc

.segment "RODATA"
; rect_entry[n - 1]: where to enter clear_rect's run for n writes
rect_entry_lo:
.repeat VIS_WRITES, i
        .byte <(clear_rect::run_end - 3 * (i + 1) - 3)
.endrepeat
rect_entry_hi:
.repeat VIS_WRITES, i
        .byte >(clear_rect::run_end - 3 * (i + 1) - 3)
.endrepeat
.segment "CODE"

; begin_frame: prepare the draw buffer and start its line and triangle lists
; afresh. Depending on erase_mode, either clear the visible window (ERASE_FILL), or
; just the rectangle drawn there last time (ERASE_RECT: the program says what it is
; with dirty_x0..y1 during a frame), or erase
; what was drawn there last time by redrawing it in color 0 (clearing the whole
; buffer instead if its lists overflowed). The lists are kept in both modes, so
; erase_mode can change at any time.
.proc begin_frame
        stz trk_on              ; ERASE_AUTO: this frame tracks what it draws (target_screen
        lda erase_mode          ; then picks the tracking line_core)
        cmp #ERASE_AUTO
        bne :+
        lda #$80
        sta trk_on
:       jsr target_screen       ; the screen buffer at draw_base
        lda erase_mode
        beq redraw
        cmp #ERASE_FILL
        bne rect
        jsr clear_visible       ; ERASE_FILL
        ldx curbuf
        stz needclear,x
        bra reset
rect:   jsr clear_rect          ; ERASE_RECT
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
        bit trk_on
        bmi auto
        stz dirty_x0            ; the frame's rectangle: all of the window, until the
        stz dirty_y0            ; program says otherwise
        lda #SCREEN_W - 1
        sta dirty_x1
        lda #SCREEN_H - 1
        sta dirty_y1
        rts
auto:   lda #$FF                ; ERASE_AUTO: nothing drawn yet, and nothing declared
        sta trk_x0              ; (empty: x0 > x1)
        sta trk_y0
        sta dirty_x0
        sta dirty_y0
        stz trk_x1
        stz trk_y1
        stz dirty_x1
        stz dirty_y1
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
        bit trk_on              ; ERASE_AUTO: the rectangle is what was tracked, widened to
        bpl manual              ; anything the program declared as well
        lda trk_x0
        cmp dirty_x0
        bcs :+
        sta dirty_x0
:       lda trk_y0
        cmp dirty_y0
        bcs :+
        sta dirty_y0
:       lda trk_x1
        cmp dirty_x1
        bcc :+
        sta dirty_x1
:       lda trk_y1
        cmp dirty_y1
        bcc manual
        sta dirty_y1
manual: lda dirty_x0            ; the rectangle drawn, for ERASE_RECT/AUTO (clamped to the window)
        sta rc_x0,x
        lda dirty_y0
        sta rc_y0,x
.if ::SCREEN_W < 256
        lda dirty_x1
        cmp #SCREEN_W
        bcc :+
        lda #SCREEN_W - 1
:       sta rc_x1,x
.else
        lda dirty_x1
        sta rc_x1,x
.endif
        lda dirty_y1
        cmp #SCREEN_H
        bcc :+
        lda #SCREEN_H - 1
:       sta rc_y1,x
        rts
.endproc

; Render targets: where the drawing routines draw.
;
; The default target is the screen: the double-buffered bitmap at vex_draw_base, whose
; visible window is SCREEN_W x SCREEN_H (vex_begin_frame selects it). The other target
; is a sprite image: a 32x32 or 64x64 pixel, 4 bits per pixel sprite, which VERA
; stores as a plain bitmap with 16 or 32 bytes per row, anywhere in VRAM.
;
;       lda #<image             ; VRAM address of the sprite image
;       sta vex_spr_addr
;       lda #>image
;       sta vex_spr_addr+1
;       lda #^image             ; bit 16
;       sta vex_spr_addr+2
;       lda #32                 ; 32 or 64 pixels square
;       sta vex_spr_size
;       jsr vex_target_sprite
;       jsr vex_clear_target        ; (optional) blank the sprite first
;       ...                     ; draw: coordinates are in the sprite, 0..size-1
;       jsr vex_target_screen       ; back to the screen
;
; While a sprite is the target the window (clipping, on-screen tests, the
; projection centre) is the sprite. Drawing is plotted at once: a sprite's lines and
; triangles are not recorded, so nothing is erased by vex_begin_frame (use vex_clear_target),
; and the screen's own lists are untouched, so sprites can be drawn at any point of
; a frame. Colour 0 is transparent in a sprite. The image must be 32-byte aligned
; (drawing needs only 16, but VERA shows sprite images only from 32-byte boundaries)
; and not shown while it is drawn into, or it will tear.

.segment "BSS"
vex_spr_addr:   .res 3              ; sprite target inputs: the image's VRAM address
vex_spr_size:   .res 1              ; (low, middle, bit 16) and its width and height
ovx_tgt_spr_last:   .res 4              ; the address and size the row tables were built for
ovx_tgt_scr_ln:     .res 1              ; the screen's line list position, while in a sprite
ovx_tgt_cx:     .res 1              ; the target's centre (for projection)
ovx_tgt_cy:     .res 1
ovx_tgt_incp:   .res 1              ; ADDR increment for one row down: +stride
ovx_tgt_incm:   .res 1              ;   and up: -stride
ovx_tgt_clr:    .res 1              ; vex_clear_target: blocks of 32 cache writes
SPRMAX = 64                     ; rows in a sprite
ovx_tgt_srow_l:     .res SPRMAX         ; the address of each row (low, middle, bit 16)
ovx_tgt_srow_m:     .res SPRMAX
ovx_tgt_srow_b:     .res SPRMAX

.segment "CODE"

; vex_target_sprite: draw into the sprite image at vex_spr_addr, vex_spr_size pixels square
; (32 or 64) from now on. Plots whatever is pending in the current target first.
.proc vex_target_sprite
        lda ovx_fl                  ; plot pending lines in the old target
        cmp ovx_ln
        beq flushed
        jsr vex_lines_flush
flushed:
        lda ovx_curbuf
        cmp #2
        beq insprite
        lda ovx_ln                  ; leaving the screen: keep its list position
        sta ovx_tgt_scr_ln
        lda #2
        sta ovx_curbuf
        tax
        jsr ovx_line_set_core
insprite:
        stz ovx_ln
        stz ovx_fl

        lda vex_spr_size            ; the window
        dec a
        sta ovx_tgt_maxx
        sta ovx_tgt_maxy
        sta ovx_clip_edge_lo+2
        sta ovx_clip_edge_lo+8
        lda vex_spr_size
        lsr a                   ; centre, and bytes per row
        sta ovx_tgt_cx
        sta ovx_tgt_cy
        ldx #$50                ; 32 wide: 16 bytes per row (VERA increment 16),
        ldy #4                  ;   vex_clear_target: 4 blocks of 32 cache writes
        cmp #16
        beq :+
        ldx #$60                ; 64 wide: 32 bytes per row (increment 32),
        ldy #16                 ;   16 blocks
:       stx ovx_tgt_incp
        txa
        ora #$08                ; DECR
        sta ovx_tgt_incm
        sty ovx_tgt_clr

        ldx #3                  ; row tables already built for this image?
:       lda vex_spr_addr,x
        cmp ovx_tgt_spr_last,x
        bne build
        dex
        bpl :-
        rts

build:  ldx #3
:       lda vex_spr_addr,x
        sta ovx_tgt_spr_last,x
        dex
        bpl :-
        lda vex_spr_addr
        sta ovx_tgt_srow_l
        lda vex_spr_addr+1
        sta ovx_tgt_srow_m
        lda vex_spr_addr+2
        and #1
        sta ovx_tgt_srow_b
        ldx #0                  ; row n+1 = row n + bytes per row
rows:   lda ovx_tgt_srow_l,x
        clc
        adc ovx_tgt_cx
        sta ovx_tgt_srow_l+1,x
        lda ovx_tgt_srow_m,x
        adc #0
        sta ovx_tgt_srow_m+1,x
        lda ovx_tgt_srow_b,x
        adc #0
        sta ovx_tgt_srow_b+1,x
        inx
        cpx ovx_tgt_maxy
        bne rows
        rts
.endproc

; vex_target_screen: draw into the screen buffer at vex_draw_base from now on (the
; default). Plots whatever is pending in a sprite first.
.proc vex_target_screen
        lda ovx_curbuf
        cmp #2
        bne set
        lda ovx_fl
        cmp ovx_ln
        beq flushed
        jsr vex_lines_flush
flushed:
        lda ovx_tgt_scr_ln              ; back to the screen's list
        sta ovx_ln
        sta ovx_fl
set:    ldx #0
        lda vex_draw_base
        beq :+
        inx
:       stx ovx_curbuf
        jsr ovx_line_set_core
        lda #SCREEN_W - 1
        sta ovx_tgt_maxx
        sta ovx_clip_edge_lo+2
        lda #SCREEN_H - 1
        sta ovx_tgt_maxy
        sta ovx_clip_edge_lo+8
        lda #SCREEN_W / 2
        sta ovx_tgt_cx
        lda #SCREEN_H / 2
        sta ovx_tgt_cy
        lda #INC_PLUS160
        sta ovx_tgt_incp
        rts
.endproc

; vex_clear_target: blank the current target: the whole sprite, or the screen's
; visible window.
.proc vex_clear_target
        lda ovx_curbuf
        cmp #2
        bcs sprite
        jmp vex_clear_visible
sprite: lda #DCSEL6             ; as vex_clear_visible: the cache holds zeros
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
        lda vex_spr_addr
        sta VERA_ADDR_L
        lda vex_spr_addr+1
        sta VERA_ADDR_M
        lda vex_spr_addr+2
        and #1
        ora #INC_4
        sta VERA_ADDR_H
        ldx ovx_tgt_clr
        lda #0                  ; mask 0: write all four cached bytes
block:
.repeat 32
        sta VERA_DATA0
.endrepeat
        dex
        bne block
        lda #DCSEL2             ; switch FX to 4-bit line drawing
        sta VERA_CTRL
        lda #FX_4BIT | FX_LINE
        sta FX_CTRL
        rts
.endproc

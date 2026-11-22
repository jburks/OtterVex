; Render targets: where the drawing routines draw.
;
; The default target is the screen: the double-buffered bitmap at draw_base, whose
; visible window is SCREEN_W x SCREEN_H (begin_frame selects it). The other target
; is a sprite image: a 32x32 or 64x64 pixel, 4 bits per pixel sprite, which VERA
; stores as a plain bitmap with 16 or 32 bytes per row, anywhere in VRAM.
;
;       lda #<image             ; VRAM address of the sprite image
;       sta spr_addr
;       lda #>image
;       sta spr_addr+1
;       lda #^image             ; bit 16
;       sta spr_addr+2
;       lda #32                 ; 32 or 64 pixels square
;       sta spr_size
;       jsr target_sprite
;       jsr clear_target        ; (optional) blank the sprite first
;       ...                     ; draw: coordinates are in the sprite, 0..size-1
;       jsr target_screen       ; back to the screen
;
; While a sprite is the target the window (clipping, on-screen tests, the
; projection centre) is the sprite. Drawing is plotted at once: a sprite's lines and
; triangles are not recorded, so nothing is erased by begin_frame (use clear_target),
; and the screen's own lists are untouched, so sprites can be drawn at any point of
; a frame. Colour 0 is transparent in a sprite. The image must be 16-byte aligned
; (VERA wants sprite images 32-byte aligned) and not shown while it is drawn into,
; or it will tear.

.segment "BSS"
spr_addr:   .res 3              ; sprite target inputs: the image's VRAM address
spr_size:   .res 1              ; (low, middle, bit 16) and its width and height
spr_last:   .res 4              ; the address and size the row tables were built for
scr_ln:     .res 1              ; the screen's line list position, while in a sprite
tgt_cx:     .res 1              ; the target's centre (for projection)
tgt_cy:     .res 1
tgt_incp:   .res 1              ; ADDR increment for one row down: +stride
tgt_incm:   .res 1              ;   and up: -stride
tgt_clr:    .res 1              ; clear_target: blocks of 32 cache writes
SPRMAX = 64                     ; rows in a sprite
srow_l:     .res SPRMAX         ; the address of each row (low, middle, bit 16)
srow_m:     .res SPRMAX
srow_b:     .res SPRMAX

.segment "CODE"

; target_sprite: draw into the sprite image at spr_addr, spr_size pixels square
; (32 or 64) from now on. Plots whatever is pending in the current target first.
.proc target_sprite
        lda fl                  ; plot pending lines in the old target
        cmp ln
        beq flushed
        jsr lines_flush
flushed:
        lda curbuf
        cmp #2
        beq insprite
        lda ln                  ; leaving the screen: keep its list position
        sta scr_ln
        lda #2
        sta curbuf
        tax
        jsr set_line_core
insprite:
        stz ln
        stz fl

        lda spr_size            ; the window
        dec a
        sta tgt_maxx
        sta tgt_maxy
        sta edge_lo+2
        sta edge_lo+8
        lda spr_size
        lsr a                   ; centre, and bytes per row
        sta tgt_cx
        sta tgt_cy
        ldx #$50                ; 32 wide: 16 bytes per row (VERA increment 16),
        ldy #4                  ;   clear_target: 4 blocks of 32 cache writes
        cmp #16
        beq :+
        ldx #$60                ; 64 wide: 32 bytes per row (increment 32),
        ldy #16                 ;   16 blocks
:       stx tgt_incp
        txa
        ora #$08                ; DECR
        sta tgt_incm
        sty tgt_clr

        ldx #3                  ; row tables already built for this image?
:       lda spr_addr,x
        cmp spr_last,x
        bne build
        dex
        bpl :-
        rts

build:  ldx #3
:       lda spr_addr,x
        sta spr_last,x
        dex
        bpl :-
        lda spr_addr
        sta srow_l
        lda spr_addr+1
        sta srow_m
        lda spr_addr+2
        and #1
        sta srow_b
        ldx #0                  ; row n+1 = row n + bytes per row
rows:   lda srow_l,x
        clc
        adc tgt_cx
        sta srow_l+1,x
        lda srow_m,x
        adc #0
        sta srow_m+1,x
        lda srow_b,x
        adc #0
        sta srow_b+1,x
        inx
        cpx tgt_maxy
        bne rows
        rts
.endproc

; target_screen: draw into the screen buffer at draw_base from now on (the
; default). Plots whatever is pending in a sprite first.
.proc target_screen
        lda curbuf
        cmp #2
        bne set
        lda fl
        cmp ln
        beq flushed
        jsr lines_flush
flushed:
        lda scr_ln              ; back to the screen's list
        sta ln
        sta fl
set:    ldx #0
        lda draw_base
        beq :+
        inx
:       stx curbuf
        jsr set_line_core
        lda #SCREEN_W - 1
        sta tgt_maxx
        sta edge_lo+2
        lda #SCREEN_H - 1
        sta tgt_maxy
        sta edge_lo+8
        lda #SCREEN_W / 2
        sta tgt_cx
        lda #SCREEN_H / 2
        sta tgt_cy
        lda #INC_PLUS160
        sta tgt_incp
        rts
.endproc

; clear_target: blank the current target: the whole sprite, or the screen's
; visible window.
.proc clear_target
        lda curbuf
        cmp #2
        bcs sprite
        jmp clear_visible
sprite: lda #DCSEL6             ; as clear_visible: the cache holds zeros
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
        lda spr_addr
        sta VERA_ADDR_L
        lda spr_addr+1
        sta VERA_ADDR_M
        lda spr_addr+2
        and #1
        ora #INC_4
        sta VERA_ADDR_H
        ldx tgt_clr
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

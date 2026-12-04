; C adapter, "sprite": Showing sprites (VERA sprite attributes; no library routine). One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_sprite_set, _vex_sprite_hide

.segment "CODE"

; Point VERA's data port 0 at byte `off` of sprite A's attributes (VRAM $1FC00 + 8 * A),
; increment 1, with FX off (in 4-bit FX mode a byte with a zero nibble would not
; overwrite VRAM) and sprites enabled. Leaves DCSEL 2, as the frame loop expects.
.proc sprite_attr
        pha
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_CTRL
        stz VERA_CTRL
        lda VERA_DC_VIDEO       ; sprites on
        ora #$40
        sta VERA_DC_VIDEO
        pla
        pha
        asl a
        asl a
        asl a
        sta VERA_ADDR_L         ; 8 * A, low byte
        pla
        lsr a
        lsr a
        lsr a
        lsr a
        lsr a                   ; A >> 5
        clc
        adc #>$FC00
        sta VERA_ADDR_M
        lda #$11                ; bank 1, increment 1
        sta VERA_ADDR_H
        rts
.endproc

; void vex_sprite_set(unsigned char n, unsigned long image, unsigned char size,
;                     int x, int y): show sprite n (1-127; sprite 0 is the KERNAL's
; mouse pointer) with its 4bpp image at VRAM address `image` (as passed to
; vex_target_sprite; 32-byte aligned), size 32 or 64 pixels square, top left at x, y, in
; front of both layers, palette offset 0. Call it after vex_wait_vsync, so the sprite
; changes between frames. Turns sprites on. Returns 0, or (showing nothing) VEX_ERR_ALIGN,
; VEX_ERR_RANGE (beyond 17 bits) or VEX_ERR_SIZE.
_vex_sprite_set:
        sta ptr1                ; y
        stx ptr1+1
        ldy #3                  ; the image: 32-byte aligned, within 17 bits; size 32 or 64
        lda (sp),y
        and #$1F
        beq :+
        lda #VEX_ERR_ALIGN
        bra fail
:       ldy #6
        lda (sp),y
        bne range
        dey
        lda (sp),y
        cmp #2
        bcs range
        ldy #2
        lda (sp),y
        cmp #32
        beq ok
        cmp #64
        beq ok
        lda #VEX_ERR_SIZE
        bra fail
range:  lda #VEX_ERR_RANGE
fail:   pha
        POP 8
        pla
        ldx #0
        rts
ok:
        ldy #7
        lda (sp),y              ; n
        jsr sprite_attr
        ldy #4                  ; image address bits 12:5 = b0 >> 5 | b1 << 3
        lda (sp),y
        asl a
        asl a
        asl a
        sta tmp1
        dey
        lda (sp),y
        lsr a
        lsr a
        lsr a
        lsr a
        lsr a
        ora tmp1
        sta VERA_DATA0
        ldy #4                  ; bits 16:13 = b1 >> 5 | (b2 & 1) << 3; 4bpp is mode 0
        lda (sp),y
        lsr a
        lsr a
        lsr a
        lsr a
        lsr a
        sta tmp1
        iny
        lda (sp),y
        and #1
        asl a
        asl a
        asl a
        ora tmp1
        sta VERA_DATA0
        ldy #0
        lda (sp),y              ; x
        sta VERA_DATA0
        iny
        lda (sp),y
        sta VERA_DATA0
        lda ptr1                ; y
        sta VERA_DATA0
        lda ptr1+1
        sta VERA_DATA0
        lda #$0C                ; z-depth 3 (in front of the layers), no flip
        sta VERA_DATA0
        ldy #2
        lda (sp),y              ; size
        cmp #64
        beq :+
        lda #$A0                ; 32 x 32, palette offset 0
        bra :++
:       lda #$F0                ; 64 x 64
:       sta VERA_DATA0
        POP 8
        lda #DCSEL2
        sta VERA_CTRL
        lda #0
        ldx #0
        rts

; void vex_sprite_hide(unsigned char n): stop showing sprite n.
_vex_sprite_hide:
        jsr sprite_attr
        lda #6                  ; z-depth is in attribute byte 6
        clc
        adc VERA_ADDR_L
        sta VERA_ADDR_L
        stz VERA_DATA0          ; z-depth 0: disabled
        lda #DCSEL2
        sta VERA_CTRL
        rts

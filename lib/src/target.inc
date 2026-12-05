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


.segment "CODE"

; vex_target_sprite: draw into the sprite image at vex_spr_addr, vex_spr_size pixels square
; (32 or 64) from now on. Plots whatever is pending in the current target first. The image
; must be 32-byte aligned, end at or below VRAM_LIMIT and not overlap the screen buffers or
; the scratch: otherwise carry set, A = VEX_ERR_ALIGN, VEX_ERR_SIZE, VEX_ERR_RANGE or
; VEX_ERR_OVERLAP, and nothing changes. Carry clear when done.
.proc vex_target_sprite
.if ::BPP = 8
        lda #VEX_ERR_SIZE
        sec
        rts
.endif
        ldx #3                  ; the image the row tables were built for was checked already
:       lda vex_spr_addr,x      ; (vex_check_vram forgets it)
        cmp vex_tgt_spr_last,x
        bne check
        dex
        bpl :-
        bra checked
check:  jsr vex_tgt_check
        bcc checked
        rts
checked:
        lda vex_fl                  ; plot pending lines in the old target
        cmp vex_ln
        beq flushed
        jsr vex_hook_lflush             ; (vex_lines_flush: core.inc, "Hooks")
flushed:
        lda vex_curbuf
        cmp #2
        beq insprite
        lda vex_ln                  ; leaving the screen: keep its list position
        sta vex_tgt_scr_ln
        lda #2
        sta vex_curbuf
        tax
        jsr vex_hook_lcore              ; (vex_line_set_core)
insprite:
        stz vex_ln
        stz vex_fl

        lda vex_spr_size            ; the window
        dec a
        sta vex_tgt_maxx
        sta vex_tgt_maxy
        sta vex_clip_edge_lo+2
        sta vex_clip_edge_lo+8
        lda vex_spr_size
        lsr a                   ; centre, and bytes per row
        sta vex_tgt_cx
        sta vex_tgt_cy
        ldx #$50                ; 32 wide: 16 bytes per row (VERA increment 16),
        ldy #4                  ;   vex_clear_target: 4 blocks of 32 cache writes
        cmp #16
        beq :+
        ldx #$60                ; 64 wide: 32 bytes per row (increment 32),
        ldy #16                 ;   16 blocks
:       stx vex_tgt_incp
        txa
        ora #$08                ; DECR
        sta vex_tgt_incm
        sty vex_tgt_clr

        ldx #3                  ; row tables already built for this image?
:       lda vex_spr_addr,x
        cmp vex_tgt_spr_last,x
        bne build
        dex
        bpl :-
        clc
        rts

build:  ldx #3
:       lda vex_spr_addr,x
        sta vex_tgt_spr_last,x
        dex
        bpl :-
        lda vex_spr_addr
        sta vex_tgt_srow_l
        lda vex_spr_addr+1
        sta vex_tgt_srow_m
        lda vex_spr_addr+2
        and #1
        sta vex_tgt_srow_b
        ldx #0                  ; row n+1 = row n + bytes per row
rows:   lda vex_tgt_srow_l,x
        clc
        adc vex_tgt_cx
        sta vex_tgt_srow_l+1,x
        lda vex_tgt_srow_m,x
        adc #0
        sta vex_tgt_srow_m+1,x
        lda vex_tgt_srow_b,x
        adc #0
        sta vex_tgt_srow_b+1,x
        inx
        cpx vex_tgt_maxy
        bne rows
        clc
        rts
.endproc

; vex_tgt_check: carry clear if the sprite image at vex_spr_addr, vex_spr_size pixels square,
; can be drawn into (see vex_target_sprite); else carry set and A = the error. Region 3.
.proc vex_tgt_check
        lda vex_spr_addr
        and #$1F
        bne align
        ldy #>(32 * 32 / 2)     ; the image's bytes (a multiple of 256)
        lda vex_spr_size
        cmp #32
        beq :+
        ldy #>(64 * 64 / 2)
        cmp #64
        bne size
:       sty vex_vram_n+1
        stz vex_vram_n
        ldx #2
:       lda vex_spr_addr,x
        sta vex_vram_t,x
        dex
        bpl :-
        ldx #3
        jsr vex_vram_set
        bcs range
        ldy #3
        ldx #0                  ; against the buffers and the scratch
:       jsr vex_vram_overlap
        bcs overlap
        inx
        cpx #3
        bne :-
        clc
        rts
align:  lda #VEX_ERR_ALIGN
        sec
        rts
size:   lda #VEX_ERR_SIZE
        sec
        rts
range:  lda #VEX_ERR_RANGE
        rts                     ; (carry set)
overlap:
        lda #VEX_ERR_OVERLAP
        rts                     ; (carry set)
.endproc

; vex_target_screen: draw into the screen buffer at vex_draw_base from now on (the
; default). Plots whatever is pending in a sprite first.
.proc vex_target_screen
        lda vex_curbuf
        cmp #2
        bne set
        lda vex_fl
        cmp vex_ln
        beq flushed
        jsr vex_hook_lflush             ; (vex_lines_flush: core.inc, "Hooks")
flushed:
        lda vex_tgt_scr_ln              ; back to the screen's list
        sta vex_ln
        sta vex_fl
set:    ldx #0                  ; curbuf: 1 if drawing into buffer 1, else 0
        lda vex_draw_base
        cmp vex_buf1_addr+1
        bne :+
        lda vex_draw_bank
        cmp vex_buf1_addr+2
        bne :+
        inx
:       stx vex_curbuf
        jsr vex_hook_lcore              ; (vex_line_set_core)
        lda #SCREEN_W - 1
        sta vex_tgt_maxx
        sta vex_clip_edge_lo+2
        lda #SCREEN_H - 1
        sta vex_tgt_maxy
        sta vex_clip_edge_lo+8
        lda #SCREEN_W / 2
        sta vex_tgt_cx
        lda #SCREEN_H / 2
        sta vex_tgt_cy
        lda #ROW_INCP
        sta vex_tgt_incp
        rts
.endproc

; vex_clear_target: blank the current target: the whole sprite, or the screen's
; visible window.
.proc vex_clear_target
        lda vex_curbuf
        cmp #2
        bcs sprite
        jmp vex_clear_visible
sprite: jsr vex_clear_setup         ; as vex_clear_visible: the cache holds zeros
        lda vex_spr_addr
        sta VERA_ADDR_L
        lda vex_spr_addr+1
        sta VERA_ADDR_M
        lda vex_spr_addr+2
        and #1
        ora #INC_4
        sta VERA_ADDR_H
        ldx vex_tgt_clr
        lda #0                  ; mask 0: write all four cached bytes
block:
.repeat 32
        sta VERA_DATA0
.endrepeat
        dex
        bne block
        jmp vex_clear_finish
.endproc

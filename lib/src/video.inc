; Video and interrupt services: saving and restoring the machine's video state,
; the double-buffered 4bpp or reduced-height 8bpp bitmap and palette, the VSYNC
; interrupt, and the buffer flip. Public as vex_save_state and so on (exports.inc); the
; demos' frame loop (demos/asm/system.inc) and the C adapter (lib/c/c_video.s) use them.
;
;   vex_save_state     remember the video registers and palette (call first)
;   vex_init_video     set up the bitmap, palette and render target
;   vex_install_irq    count VSYNCs in `frames` (chained to the KERNAL's handler)
;   vex_wait_vsync     sleep (WAI) until the next VSYNC
;   flip           show the buffer just drawn, draw into the other
;   vex_restore_state  put everything back (call after the IRQ was installed)

CHROUT  = $FFD2
CINV    = $0314                 ; KERNAL IRQ vector


VEX_ZP_SEGMENT
vex_frames:     .res 1              ; incremented by the VSYNC IRQ
vex_video_last:       .res 1

.segment "BSS"
vex_video_oldirq:     .res 2
vex_video_save_video: .res 1
vex_video_save_hscale: .res 1
vex_video_save_vscale: .res 1
vex_video_save_l0cfg: .res 1
vex_video_save_l0tile: .res 1
vex_video_save_l0hs:  .res 1
vex_video_save_hstart: .res 1
vex_video_save_hstop: .res 1
vex_video_save_vstart: .res 1
vex_video_save_vstop: .res 1
.if ::BPP = 8
vex_video_save_pal:   .res 512
.else
vex_video_save_pal:   .res 32
.endif


.segment "CODE"
; --- setup / teardown -------------------------------------------------------

.proc vex_save_state
        stz VERA_CTRL
        lda VERA_DC_VIDEO
        sta vex_video_save_video
        lda VERA_DC_HSCALE
        sta vex_video_save_hscale
        lda VERA_DC_VSCALE
        sta vex_video_save_vscale
        lda VERA_L0_CONFIG
        sta vex_video_save_l0cfg
        lda VERA_L0_TILEBASE
        sta vex_video_save_l0tile
        lda VERA_L0_HSCROLL_H
        sta vex_video_save_l0hs
        lda #DCSEL1
        sta VERA_CTRL
        lda VERA_DC_HSTART
        sta vex_video_save_hstart
        lda VERA_DC_HSTOP
        sta vex_video_save_hstop
        lda VERA_DC_VSTART
        sta vex_video_save_vstart
        lda VERA_DC_VSTOP
        sta vex_video_save_vstop
        stz VERA_CTRL
        jsr vex_video_palette_addr
        ldx #0
:       lda VERA_DATA0
        sta vex_video_save_pal,x
        inx
        cpx #32
        bne :-
.if ::BPP = 8
        ldx #32
:       lda VERA_DATA0
        sta vex_video_save_pal,x
        inx
        bne :-
:       lda VERA_DATA0
        sta vex_video_save_pal+256,x
        inx
        bne :-
.endif
        rts
.endproc

; vex_check_vram: check the VRAM layout (vex_buf0_addr, vex_buf1_addr, vex_scratch_addr:
; core.inc) and note its regions for vex_target_sprite. Carry clear if it is usable; else
; carry set and A = VEX_ERR_ALIGN (a buffer not 2 KB aligned, the scratch not 256-byte
; aligned), VEX_ERR_RANGE or VEX_ERR_OVERLAP. vex_init_video calls it first.
.proc vex_check_vram
        lda vex_buf0_addr               ; alignment
        ora vex_buf1_addr
        ora vex_scratch_addr
        bne align
        lda vex_buf0_addr+1
        ora vex_buf1_addr+1
        and #$07
        bne align
        ldx #0                          ; regions 0-2, from the three addresses
        ldy #0
region: lda vex_buf0_addr,y
        sta vex_vram_t
        lda vex_buf0_addr+1,y
        sta vex_vram_t+1
        lda vex_buf0_addr+2,y
        sta vex_vram_t+2
        lda #<BUF_SIZE
        sta vex_vram_n
        lda #>BUF_SIZE
        sta vex_vram_n+1
        cpx #2
        bne :+
        lda #4                          ; the scratch: 4 bytes
        sta vex_vram_n
        stz vex_vram_n+1
:       jsr vex_vram_set
        bcs range
        iny
        iny
        iny
        inx
        cpx #3
        bne region
        ldx #0                          ; no two overlap
        ldy #1
        jsr vex_vram_overlap
        bcs overlap
        iny
        jsr vex_vram_overlap
        bcs overlap
        inx
        jsr vex_vram_overlap
        bcs overlap
        lda vex_scratch_addr+1          ; usable: the multiplier writes to the scratch
        sta vex_math_scr_m0             ; (vex_mult_begin's operands, so it costs no more
        sta vex_math_scr_m1             ; than a fixed address)
        lda vex_scratch_addr+2
        sta vex_math_scr_h0
        ora #$10
        sta vex_math_scr_h1
        stz vex_tgt_spr_last+3          ; forget the sprite image last checked (size 0: none)
        clc
        rts
align:  lda #VEX_ERR_ALIGN
        sec
        rts
range:  lda #VEX_ERR_RANGE
        rts                             ; (carry set)
overlap:
        lda #VEX_ERR_OVERLAP
        rts                             ; (carry set)
.endproc

; vex_init_video: check the VRAM layout (vex_check_vram: carry set and A = the error if it
; is not usable, and nothing is changed), then set up the display and the library's state.
; Carry clear when done.
.proc vex_init_video
        jsr vex_check_vram
        bcc :+
        rts
:
        ; The library's state starts out as whatever was in memory: its zero page is BASIC's
        ; ($A9-$EE), and BSS is not cleared. Establish it before anything reads it: the
        ; screen as target (not a sprite, whose pending lines vex_target_screen would plot
        ; from records never written), empty line and triangle lists, nothing to erase.
        stz vex_curbuf
        stz vex_ln
        stz vex_fl
        stz vex_tgt_scr_ln
        stz vex_tri_tn
        stz vex_buf_trk_on
        ldx #2
:       stz vex_buf_needclear,x
        dex
        bpl :-
        stz vex_buf_lend
        stz vex_buf_lend+1
        stz vex_buf_tend
        stz vex_buf_tend+1
        lda vex_buf0_addr+1         ; clear both buffers, then draw into buffer 1
        sta vex_draw_base           ; while buffer 0 is shown
        lda vex_buf0_addr+2
        sta vex_draw_bank
        jsr vex_clear_buffer
        lda vex_buf1_addr+1
        sta vex_draw_base
        lda vex_buf1_addr+2
        sta vex_draw_bank
        jsr vex_clear_buffer

        stz VERA_CTRL
        lda #64                 ; 2x scale: 320x240
        sta VERA_DC_HSCALE
        sta VERA_DC_VSCALE
        lda #$04 | (BPP / 4 + 1)
        sta VERA_L0_CONFIG
        lda vex_buf0_addr+1     ; tile base = buffer 0's address bits 16:11, width 320
        lsr a
        ldx vex_buf0_addr+2
        beq :+
        ora #$80
:       sta VERA_L0_TILEBASE
        stz VERA_L0_HSCROLL_H   ; palette offset 0
        lda #DCSEL1             ; window: SCREEN_W bitmap pixels (2x scaled),
        sta VERA_CTRL           ; centred in the 640-pixel line
        lda #(320 - SCREEN_W) / 4
        sta VERA_DC_HSTART
        lda #(320 + SCREEN_W) / 4
        sta VERA_DC_HSTOP
        lda #(240 - SCREEN_H) / 2
        sta VERA_DC_VSTART
        lda #(240 + SCREEN_H) / 2
        sta VERA_DC_VSTOP
        stz VERA_CTRL
        lda vex_video_save_video
        and #$0F                ; keep output mode, show only layer 0
        ora #$10
        sta VERA_DC_VIDEO

        lda #DCSEL2             ; vex_clear_buffer left FX in 4-bit line mode, where a
        sta VERA_CTRL           ; write through DATA0 is a nibble write: turn FX off
        stz FX_CTRL             ; so the palette bytes are written whole
        jsr vex_video_palette_addr
        ldx #0
:       lda vex_video_palette,x
        sta VERA_DATA0
        inx
        cpx #32
        bne :-

        lda #DCSEL2             ; FX back to 4-bit line mode, for drawing
        sta VERA_CTRL
        lda #PIXEL_FX | FX_LINE
        sta FX_CTRL
        jsr vex_target_screen       ; draw into the screen (vex_begin_frame does this too)
        clc
        rts
.endproc

.proc vex_install_irq
        sei
        lda CINV
        sta vex_video_oldirq
        lda CINV+1
        sta vex_video_oldirq+1
        lda #<vex_video_irq
        sta CINV
        lda #>vex_video_irq
        sta CINV+1
        cli
        rts
.endproc

; The KERNAL handler we chain to acknowledges VSYNC. While a program runs it
; leaves VERA's address and FX registers alone (cursor off, mouse off).
.proc vex_video_irq
        lda VERA_ISR
        and #1
        beq :+
        inc vex_frames
:       jmp (vex_video_oldirq)
.endproc

.proc vex_restore_state
        sei
        lda vex_video_oldirq
        sta CINV
        lda vex_video_oldirq+1
        sta CINV+1
        cli
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_CTRL
        stz VERA_CTRL
        lda vex_video_save_video
        sta VERA_DC_VIDEO
        lda vex_video_save_hscale
        sta VERA_DC_HSCALE
        lda vex_video_save_vscale
        sta VERA_DC_VSCALE
        lda vex_video_save_l0cfg
        sta VERA_L0_CONFIG
        lda vex_video_save_l0tile
        sta VERA_L0_TILEBASE
        lda vex_video_save_l0hs
        sta VERA_L0_HSCROLL_H
        lda #DCSEL1
        sta VERA_CTRL
        lda vex_video_save_hstart
        sta VERA_DC_HSTART
        lda vex_video_save_hstop
        sta VERA_DC_HSTOP
        lda vex_video_save_vstart
        sta VERA_DC_VSTART
        lda vex_video_save_vstop
        sta VERA_DC_VSTOP
        stz VERA_CTRL
        jsr vex_video_palette_addr
        ldx #0
:       lda vex_video_save_pal,x
        sta VERA_DATA0
        inx
        cpx #32
        bne :-
.if ::BPP = 8
        ldx #32
:       lda vex_video_save_pal,x
        sta VERA_DATA0
        inx
        bne :-
:       lda vex_video_save_pal+256,x
        sta VERA_DATA0
        inx
        bne :-
.endif
        lda #$93                ; clear screen
        jmp CHROUT
.endproc

.proc vex_video_palette_addr
        stz VERA_CTRL
        lda #<PALETTE
        sta VERA_ADDR_L
        lda #>PALETTE
        sta VERA_ADDR_M
        lda #$11                ; increment 1, bank 1
        sta VERA_ADDR_H
        rts
.endproc

; Sleep until the next VSYNC. The CPU stops at WAI until an interrupt arrives. With
; interrupts masked WAI still wakes, but without running the handler, so the check
; and the WAI are done masked (a VSYNC between them cannot be missed), and CLI then
; lets the handler run and count the frame. Any other interrupt just goes round the
; loop again. Needs interrupts enabled on entry (they are on return).
.proc vex_wait_vsync
        lda vex_frames
:       sei
        cmp vex_frames
        bne done
        wai
        cli
        bra :-
done:   cli
        rts
.endproc

; Show the buffer just drawn and draw into the other one.
.proc vex_flip
        stz VERA_CTRL
        lda vex_draw_base
        lsr a                   ; tile base bits 7:2 = VRAM address bits 16:11
        ldx vex_draw_bank
        beq :+
        ora #$80
:       sta VERA_L0_TILEBASE
        ldx #3                  ; draw into the other buffer: 1 if this was buffer 0
        lda vex_draw_base
        cmp vex_buf0_addr+1
        bne :+
        lda vex_draw_bank
        cmp vex_buf0_addr+2
        beq other
:       ldx #0
other:  lda vex_buf0_addr+1,x
        sta vex_draw_base
        lda vex_buf0_addr+2,x
        sta vex_draw_bank
        lda #DCSEL2
        sta VERA_CTRL
        rts
.endproc

.segment "CODE"                        ; (small constant tables live in CODE: lib/src/vex.inc)

; Palette entries 0-15: $GB, $0R
vex_video_palette:
        .byte $00,$0              ; 0 black
        .byte $04,$0              ; 1-7 tunnel depth gradient, far to near
        .byte $16,$0
        .byte $38,$0
        .byte $5A,$0
        .byte $8C,$1
        .byte $BE,$4
        .byte $FF,$8
        .byte $F0,$F              ; 8 yellow
        .byte $33,$F              ; 9 red
        .byte $F5,$3              ; 10 green
        .byte $4F,$F              ; 11 magenta
        .byte $80,$F              ; 12 orange
        .byte $FF,$F              ; 13 white
        .byte $88,$8              ; 14 grey
        .byte $44,$4              ; 15 dark grey

.segment "CODE"

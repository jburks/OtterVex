; Video and interrupt services: saving and restoring the machine's video state,
; the double-buffered 320x240 4bpp bitmap and 16-colour palette, the VSYNC
; interrupt, and the buffer flip. Public as vex_save_state and so on (exports.inc); the
; demos' frame loop (demos/asm/system.inc) and the C adapter (c/ottervex_c.s) use them.
;
;   save_state     remember the video registers and palette (call first)
;   init_video     set up the bitmap, palette and render target
;   install_irq    count VSYNCs in `frames` (chained to the KERNAL's handler)
;   wait_vsync     sleep (WAI) until the next VSYNC
;   flip           show the buffer just drawn, draw into the other
;   restore_state  put everything back (call after the IRQ was installed)

CHROUT  = $FFD2
CINV    = $0314                 ; KERNAL IRQ vector

BUF0    = $00                   ; VRAM high bytes of the two buffers
BUF1    = $A0

VEX_ZP_SEGMENT
frames:     .res 1              ; incremented by the VSYNC IRQ
last:       .res 1

.segment "BSS"
oldirq:     .res 2
save_video: .res 1
save_hscale: .res 1
save_vscale: .res 1
save_l0cfg: .res 1
save_l0tile: .res 1
save_l0hs:  .res 1
save_hstart: .res 1
save_hstop: .res 1
save_pal:   .res 32


.segment "CODE"
; --- setup / teardown -------------------------------------------------------

.proc save_state
        stz VERA_CTRL
        lda VERA_DC_VIDEO
        sta save_video
        lda VERA_DC_HSCALE
        sta save_hscale
        lda VERA_DC_VSCALE
        sta save_vscale
        lda VERA_L0_CONFIG
        sta save_l0cfg
        lda VERA_L0_TILEBASE
        sta save_l0tile
        lda VERA_L0_HSCROLL_H
        sta save_l0hs
        lda #DCSEL1
        sta VERA_CTRL
        lda VERA_DC_HSTART
        sta save_hstart
        lda VERA_DC_HSTOP
        sta save_hstop
        stz VERA_CTRL
        jsr palette_addr
        ldx #0
:       lda VERA_DATA0
        sta save_pal,x
        inx
        cpx #32
        bne :-
        rts
.endproc

.proc init_video
        lda #BUF1
        sta draw_base           ; draw into BUF1 while BUF0 is shown
        jsr clear_buffer
        lda #BUF0
        sta draw_base
        jsr clear_buffer
        lda #BUF1
        sta draw_base

        stz VERA_CTRL
        lda #64                 ; 2x scale: 320x240
        sta VERA_DC_HSCALE
        sta VERA_DC_VSCALE
        lda #$06                ; bitmap, 4bpp
        sta VERA_L0_CONFIG
        lda #(BUF0 << 8) >> 9   ; tile base = buffer address, width 320
        sta VERA_L0_TILEBASE
        stz VERA_L0_HSCROLL_H   ; palette offset 0
        lda #DCSEL1             ; window: SCREEN_W bitmap pixels (2x scaled),
        sta VERA_CTRL           ; centred in the 640-pixel line
        lda #(320 - SCREEN_W) / 4
        sta VERA_DC_HSTART
        lda #(320 + SCREEN_W) / 4
        sta VERA_DC_HSTOP
        stz VERA_CTRL
        lda save_video
        and #$0F                ; keep output mode, show only layer 0
        ora #$10
        sta VERA_DC_VIDEO

        jsr palette_addr
        ldx #0
:       lda palette,x
        sta VERA_DATA0
        inx
        cpx #32
        bne :-

        lda #DCSEL2           ; clear_buffer left FX in line mode
        sta VERA_CTRL
        jmp target_screen       ; draw into the screen (begin_frame does this too)
.endproc

.proc install_irq
        sei
        lda CINV
        sta oldirq
        lda CINV+1
        sta oldirq+1
        lda #<irq
        sta CINV
        lda #>irq
        sta CINV+1
        cli
        rts
.endproc

; The KERNAL handler we chain to acknowledges VSYNC. While a program runs it
; leaves VERA's address and FX registers alone (cursor off, mouse off).
.proc irq
        lda VERA_ISR
        and #1
        beq :+
        inc frames
:       jmp (oldirq)
.endproc

.proc restore_state
        sei
        lda oldirq
        sta CINV
        lda oldirq+1
        sta CINV+1
        cli
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_CTRL
        stz VERA_CTRL
        lda save_video
        sta VERA_DC_VIDEO
        lda save_hscale
        sta VERA_DC_HSCALE
        lda save_vscale
        sta VERA_DC_VSCALE
        lda save_l0cfg
        sta VERA_L0_CONFIG
        lda save_l0tile
        sta VERA_L0_TILEBASE
        lda save_l0hs
        sta VERA_L0_HSCROLL_H
        lda #DCSEL1
        sta VERA_CTRL
        lda save_hstart
        sta VERA_DC_HSTART
        lda save_hstop
        sta VERA_DC_HSTOP
        stz VERA_CTRL
        jsr palette_addr
        ldx #0
:       lda save_pal,x
        sta VERA_DATA0
        inx
        cpx #32
        bne :-
        lda #$93                ; clear screen
        jmp CHROUT
.endproc

.proc palette_addr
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
.proc wait_vsync
        lda frames
:       sei
        cmp frames
        bne done
        wai
        cli
        bra :-
done:   cli
        rts
.endproc

; Show the buffer just drawn and draw into the other one.
.proc flip
        stz VERA_CTRL
        lda draw_base
        lsr a                   ; tile base bits 7:2 = VRAM address bits 16:11
        sta VERA_L0_TILEBASE
        lda draw_base
        eor #BUF0 ^ BUF1
        sta draw_base
        lda #DCSEL2
        sta VERA_CTRL
        rts
.endproc

.segment "RODATA"

; Palette entries 0-15: $GB, $0R
palette:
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

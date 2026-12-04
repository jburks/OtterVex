; C adapter, "video": The display, VSYNC and render targets. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_init, _vex_set_vram, _vex_shutdown, _vex_wait_vsync, _vex_flip, _vex_frames, _vex_target_screen, _vex_target_sprite, _vex_clear_target

.segment "BSS"
last:       .res 1              ; vex_frames at the previous vex_wait_vsync
saved:      .res 9              ; vex_set_vram: the layout before

.segment "CODE"

; unsigned char vex_init(void): set up the video (two 320x240 4bpp buffers, the palette,
; the VSYNC counter) and draw into the screen. Call once, first (after vex_set_vram, if
; used). Returns 0, or a VEX_ERR_* code if the VRAM layout is not usable (nothing is done).
_vex_init:
        jsr vex_check_vram
        bcs :+
        jsr vex_save_state
        jsr vex_init_video
        jsr vex_install_irq
        lda vex_frames
        sta last
        clc
:       RESULT

; unsigned char vex_set_vram(unsigned long buf0, unsigned long buf1, unsigned long scratch):
; the VRAM addresses of the two screen buffers (2 KB aligned, VEX_BUF_SIZE bytes each) and
; the multiplier scratch (256-byte aligned, 4 bytes), for vex_init. Returns 0, or a
; VEX_ERR_* code (and the layout stays as it was) if they are not usable.
_vex_set_vram:
        pha
        ldy #8
:       lda vex_buf0_addr,y     ; keep the old layout (the three addresses are together)
        sta saved,y
        dey
        bpl :-
        pla
        sta vex_scratch_addr
        stx vex_scratch_addr+1
        lda sreg
        ldy sreg+1
        beq :+
        lda #$FF
:       sta vex_scratch_addr+2
        GETFAR 4, vex_buf0_addr
        GETFAR 0, vex_buf1_addr
        POP 8
        jsr vex_check_vram
        bcc ok
        pha                     ; refused: put the old layout back (and its regions)
        ldy #8
:       lda saved,y
        sta vex_buf0_addr,y
        dey
        bpl :-
        jsr vex_check_vram
        pla
        sec
ok:     RESULT

; void vex_shutdown(void): restore the video state. Call before exiting.
_vex_shutdown = vex_restore_state

; void vex_flip(void): show the buffer just drawn and draw into the other, at once.
_vex_flip = vex_flip

; unsigned char vex_wait_vsync(void): wait for the next VSYNC, show the buffer just
; drawn and draw into the other. Returns the VSYNCs since the previous call.
_vex_wait_vsync:
        jsr vex_wait_vsync          ; the CPU sleeps (WAI) until then
        jsr vex_flip
        lda vex_frames
        sec
        sbc last
        ldx vex_frames
        stx last
        ldx #0
        rts

; void vex_target_screen(void): draw into the screen (the default).
_vex_target_screen = vex_target_screen

; unsigned char vex_target_sprite(unsigned long addr, unsigned char size): draw into the
; 4bpp sprite image at VRAM address addr (32-byte aligned, as VERA shows sprite images
; only from 32-byte boundaries); size is 32 or 64. Returns 0, or a VEX_ERR_* code (and
; the target is unchanged) if the image is misaligned, another size, runs past
; VEX_VRAM_LIMIT or overlaps the screen buffers or the scratch.
_vex_target_sprite:
        sta vex_spr_size
        GETFAR 0, vex_spr_addr
        POP 4
        jsr vex_target_sprite
        RESULT

; void vex_clear_target(void): blank the sprite, or the screen's window.
_vex_clear_target = vex_clear_target

_vex_frames = vex_frames           ; the VSYNC counter (wraps at 256)

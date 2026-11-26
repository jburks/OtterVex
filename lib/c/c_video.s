; C adapter, "video": The display, VSYNC and render targets. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_init, _vex_shutdown, _vex_wait_vsync, _vex_flip, _vex_frames, _vex_target_screen, _vex_target_sprite, _vex_clear_target

.segment "BSS"
last:       .res 1              ; vex_frames at the previous vex_wait_vsync

.segment "CODE"

; void vex_init(void): set up the video (two 320x240 4bpp buffers, the palette, the
; VSYNC counter) and draw into the screen. Call once, first.
_vex_init:
        jsr vex_save_state
        jsr vex_init_video
        jsr vex_install_irq
        lda vex_frames
        sta last
        rts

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

; void vex_target_sprite(unsigned long addr, unsigned char size): draw into the
; 4bpp sprite image at VRAM address addr (32-byte aligned, as VERA shows sprite images
; only from 32-byte boundaries); size is 32 or 64.
_vex_target_sprite:
        sta vex_spr_size
        GETB 0, vex_spr_addr
        GETB 1, vex_spr_addr+1
        GETB 2, vex_spr_addr+2
        lda vex_spr_addr+2
        and #1
        sta vex_spr_addr+2
        POP 4
        jmp vex_target_sprite

; void vex_clear_target(void): blank the sprite, or the screen's window.
_vex_clear_target = vex_clear_target

_vex_frames = vex_frames           ; the VSYNC counter (wraps at 256)

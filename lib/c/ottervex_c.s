; C adapter for the OtterVeX library (cc65): the routines C calls, as wrappers around the
; library's public assembly interface (inc/ottervex.inc), which this is a client of like
; any assembly program. The C names are the public names with a leading underscore;
; declarations are in include/ottervex.h. Built into ottervex.lib as its own object, so
; assembly programs do not link it. The library's zero page is in EXTZP (see
; cx16-ottervex.cfg).
;
; Calling convention (cc65 __fastcall__): the last argument is in A (and X, sreg for
; wider types), the others are on the C stack with the first deepest, a byte as one
; byte and an int as two (low first). The callee removes them. Results: A (X = 0).

.include "vera.inc"
.include "ottervex.inc"

.importzp sp, ptr1, tmp1
.import incsp1, incsp2, incsp6, addysp

.export _vex_init, _vex_shutdown, _vex_wait_vsync, _vex_flip
.export _vex_begin_frame, _vex_end_frame, _vex_set_erase_mode, _vex_set_dirty_rect
.export _vex_target_screen, _vex_target_sprite, _vex_clear_target
.export _vex_line, _vex_triangle, _vex_triangle_wire, _vex_shape
.export _vex_strip, _vex_strip_wire, _vex_strip3d_wire, _vex_mesh_wire
.export _vex_vertex2, _vex_vertex3, _vex_smul7
.export _vex_rotate, _vex_translate, _vex_transform, _vex_transform_to, _vex_xf_m
.export _vex_sprite_set, _vex_sprite_hide
.export _vex_strip_x, _vex_strip_xh, _vex_strip_y, _vex_strip_yh
.export _vex_strip_z, _vex_strip_zh, _vex_sintab, _vex_frames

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

; void vex_begin_frame(void): erase the last frame drawn in this buffer.
_vex_begin_frame = vex_begin_frame

; void vex_end_frame(void): finish the frame's drawing.
_vex_end_frame = vex_end_frame

; void vex_line(int x0, unsigned char y0, int x1, unsigned char y1,
;               unsigned char color): both ends must be on the screen.
_vex_line:
        sta vex_lcolor
        ldy #0
        lda (sp),y
        sta vex_ly1
        iny
        lda (sp),y
        sta vex_lx1
        iny
        lda (sp),y
        sta vex_lx1+1
        iny
        lda (sp),y
        sta vex_ly0
        iny
        lda (sp),y
        sta vex_lx0
        iny
        lda (sp),y
        sta vex_lx0+1
        jsr incsp6
        jmp vex_draw_line

; --- argument helpers ---------------------------------------------------------

; GETB off, dest: the byte at (sp)+off to dest
.macro GETB off, dest
        ldy #off
        lda (sp),y
        sta dest
.endmacro

; GETW off, dest: the 16-bit value at (sp)+off to dest, dest+1
.macro GETW off, dest
        ldy #off
        lda (sp),y
        sta dest
        iny
        lda (sp),y
        sta dest+1
.endmacro

; GETW2 off, lo, hi: the 16-bit value at (sp)+off, low byte to lo, high byte to hi
.macro GETW2 off, lo, hi
        ldy #off
        lda (sp),y
        sta lo
        iny
        lda (sp),y
        sta hi
.endmacro

; POP n: remove n bytes of arguments from the C stack
.macro POP n
.if n = 1
        jsr incsp1
.elseif n = 2
        jsr incsp2
.elseif n = 6
        jsr incsp6
.else
        ldy #n
        jsr addysp
.endif
.endmacro

; --- frame and targets --------------------------------------------------------

; void vex_set_erase_mode(unsigned char mode): VEX_ERASE_FILL or VEX_ERASE_REDRAW.
_vex_set_erase_mode:
        sta vex_erase_mode
        rts

; void vex_set_dirty_rect(unsigned char x0, y0, x1, y1): the rectangle (inclusive) this frame
; draws in, for VEX_ERASE_RECT.
_vex_set_dirty_rect:
        sta vex_dirty_y1
        ldy #0
        lda (sp),y
        sta vex_dirty_x1
        iny
        lda (sp),y
        sta vex_dirty_y0
        iny
        lda (sp),y
        sta vex_dirty_x0
        POP 3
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

; --- triangles ------------------------------------------------------------------

; void vex_triangle(unsigned char x0, y0, x1, y1, x2, y2, unsigned char color):
; filled; counter-clockwise on screen is front-facing; all vertices on screen.
_vex_triangle:
        sta vex_tcolor
        GETB 5, vex_tx
        GETB 4, vex_ty
        GETB 3, vex_tx+1
        GETB 2, vex_ty+1
        GETB 1, vex_tx+2
        GETB 0, vex_ty+2
        lda #0                  ; the high bytes (draw_triangle_wire may have set them)
        sta vex_txh
        sta vex_txh+1
        sta vex_txh+2
        sta vex_tyh
        sta vex_tyh+1
        sta vex_tyh+2
        POP 6
        jmp vex_draw_triangle

; void vex_triangle_wire(int x0, int y0, int x1, int y1, int x2, int y2,
;                        unsigned char color): outline, clipped (within +/-1023).
_vex_triangle_wire:
        sta vex_tcolor
        GETW2 10, vex_tx, vex_txh
        GETW2 8, vex_ty, vex_tyh
        GETW2 6, vex_tx+1, vex_txh+1
        GETW2 4, vex_ty+1, vex_tyh+1
        GETW2 2, vex_tx+2, vex_txh+2
        GETW2 0, vex_ty+2, vex_tyh+2
        POP 12
        jmp vex_draw_triangle_wire

; --- shapes -----------------------------------------------------------------------

; void vex_shape(const void *shape, int x, int y, unsigned char angle,
;                unsigned char scale, unsigned char color): a vertex list drawn
; rotated (angle: 256 = a turn), scaled (127 = 1.0) and clipped, centred at x, y.
_vex_shape:
        sta vex_scolor
        GETB 0, vex_sscale
        GETB 1, vex_sang
        GETW 2, vex_scy
        GETW 4, vex_scx
        GETW 6, vex_shp
        POP 8
        jmp vex_draw_shape

; --- triangle strips --------------------------------------------------------------

; void vex_strip(unsigned char n, unsigned char color): the strip in vex_strip_x/y,
; filled. vex_strip_wire: as a clipped wireframe. vex_strip3d_wire: perspective
; wireframe of the vertices in vex_strip_x/y/z.
.macro STRIP_CALL target
        sta vex_strip_color
        GETB 0, vex_strip_n
        POP 1
        jmp target
.endmacro

_vex_strip:
        STRIP_CALL vex_draw_strip
_vex_strip_wire:
        STRIP_CALL vex_draw_strip_wire
_vex_strip3d_wire:
        STRIP_CALL vex_draw_strip3d_wire

; void vex_vertex2(unsigned char i, int x, int y): set strip vertex i (2D).
_vex_vertex2:
        sta ptr1                ; y
        stx ptr1+1
        ldy #2
        lda (sp),y
        tax                     ; X = i
        ldy #0
        lda (sp),y
        sta vex_strip_x,x
        iny
        lda (sp),y
        sta vex_strip_xh,x
        lda ptr1
        sta vex_strip_y,x
        lda ptr1+1
        sta vex_strip_yh,x
        POP 3
        rts

; void vex_vertex3(unsigned char i, int x, int y, int z): set vertex i (3D: strips
; and meshes, in camera space).
_vex_vertex3:
        sta ptr1                ; z
        stx ptr1+1
        ldy #4
        lda (sp),y
        tax                     ; X = i
        lda ptr1
        sta vex_strip_z,x
        lda ptr1+1
        sta vex_strip_zh,x
        ldy #0
        lda (sp),y
        sta vex_strip_y,x
        iny
        lda (sp),y
        sta vex_strip_yh,x
        iny
        lda (sp),y
        sta vex_strip_x,x
        iny
        lda (sp),y
        sta vex_strip_xh,x
        POP 5
        rts

; --- meshes -----------------------------------------------------------------------

; struct vex_mesh { unsigned char nv, nf; unsigned int ne;
;                   const unsigned char *faces, *edges; };
; void vex_mesh_wire(const struct vex_mesh *m, unsigned char color): the mesh's
; vertices are in vex_strip_x/y/z (see vex_vertex3).
_vex_mesh_wire:
        sta vex_mesh_color
        GETW 0, ptr1
        ldy #0
        lda (ptr1),y
        sta vex_mesh_nv
        iny
        lda (ptr1),y
        sta vex_mesh_nf
        iny
        lda (ptr1),y
        sta vex_mesh_ne
        iny
        lda (ptr1),y
        sta vex_mesh_ne+1
        iny
        lda (ptr1),y
        sta vex_mesh_faces
        iny
        lda (ptr1),y
        sta vex_mesh_faces+1
        iny
        lda (ptr1),y
        sta vex_mesh_edges
        iny
        lda (ptr1),y
        sta vex_mesh_edges+1
        POP 2
        jmp vex_draw_mesh_wire

; --- transforming vertices ---------------------------------------------------------

; void vex_rotate(unsigned char yaw, unsigned char pitch): vex_xf_m = yaw about the
; vertical axis, then pitch (256 = a full turn).
_vex_rotate:
        sta vex_xf_pitch
        ldy #0
        lda (sp),y
        sta vex_xf_yaw
        POP 1
        jmp vex_xf_rotate

; void vex_translate(int x, int y, int z): the translation added to transformed vertices.
_vex_translate:
        sta vex_xf_t+4          ; z
        stx vex_xf_t+5
        ldy #0
        lda (sp),y              ; y
        sta vex_xf_t+2
        iny
        lda (sp),y
        sta vex_xf_t+3
        iny
        lda (sp),y              ; x
        sta vex_xf_t
        iny
        lda (sp),y
        sta vex_xf_t+1
        POP 4
        rts

; void vex_transform(const unsigned char *src, unsigned char n): n vertices from src
; (six arrays of n bytes: x low, x high, y low, ...) through the matrix and translation,
; into vex_strip_x ... vex_strip_zh.
_vex_transform:
        sta vex_xf_n
        GETW 0, vex_xf_src
        POP 2
        jsr vex_xf_dst_strip
        jmp vex_transform

; void vex_transform_to(const unsigned char *src, unsigned char n,
;                       unsigned char *const dst[6]): as vex_transform, into six arrays
; whose addresses are in dst (x low, x high, y low, y high, z low, z high).
_vex_transform_to:
        sta ptr1
        stx ptr1+1
        ldy #11
:       lda (ptr1),y
        sta vex_xf_dst,y
        dey
        bpl :-
        ldy #0
        lda (sp),y
        sta vex_xf_n
        GETW 1, vex_xf_src
        POP 3
        jmp vex_transform

; --- arithmetic and data ----------------------------------------------------------

; signed char vex_smul7(signed char a, signed char b): (a * b) >> 7, so that a
; factor of 127 is 1.0.
_vex_smul7:
        sta tmp1
        ldy #0
        lda (sp),y
        ldy tmp1
        jsr vex_smul7
        sta tmp1
        POP 1
        lda tmp1
        ldx #0                  ; sign-extend: the caller may widen the result to an int
        cmp #$80
        bcc :+
        dex
:       rts

; The strip, 3D strip and mesh vertex arrays (one entry per vertex, at most
; VEX_MAX_VERTS), and the sine table (127 * sin(2 pi a / 256), a = 0..255).
_vex_strip_x = vex_strip_x
_vex_xf_m = vex_xf_m
_vex_strip_xh = vex_strip_xh
_vex_strip_y = vex_strip_y
_vex_strip_yh = vex_strip_yh
_vex_strip_z = vex_strip_z
_vex_strip_zh = vex_strip_zh
_vex_sintab = vex_sintab
_vex_frames = vex_frames           ; the VSYNC counter (wraps at 256)

; --- showing sprites ----------------------------------------------------------------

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
; vex_target_sprite; 32-byte aligned: the low five bits are dropped), size 32 or 64 pixels square, top left at x, y, in front of
; both layers, palette offset 0. Call it after vex_wait_vsync, so the sprite changes
; between frames. Turns sprites on.
_vex_sprite_set:
        sta ptr1                ; y
        stx ptr1+1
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

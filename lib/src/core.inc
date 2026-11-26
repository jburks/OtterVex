; The library's shared state: variables that several modules read or write, kept here
; so that using one of them does not pull another module's code into a program. (The
; zero page is in vex_zp.inc, the vertex slots in vertex.inc, the strip and mesh vertex
; arrays in stripdata.inc.)

; Render target and double buffers
.segment "DATA"
vex_draw_base:  .byte $A0           ; VRAM high byte of the buffer being drawn
vex_buf_trk_on:     .byte 0             ; $80 while the frame being drawn tracks its rectangle (ERASE_AUTO)
vex_buf_lend:       .byte 0, 0          ; record count drawn into each buffer
vex_buf_tend:       .byte 0, 0          ; triangle count drawn into each buffer
vex_buf_needclear:  .byte 0, 0, 0       ; 1 if that buffer's list overflowed (the third: sprite)

; Triangle inputs (vex_draw_triangle, and the strip and wireframe routines that call it)
.segment "DATA"
; Triangle inputs: three vertices (16-bit signed; the high bytes start at 0, so
; callers using on-screen points can leave them alone) and the color (index in
; both nibbles)
vex_tx:         .res 3, 0
vex_txh:        .res 3, 0
vex_ty:         .res 3, 0
vex_tyh:        .res 3, 0
vex_tcolor:     .byte 0
.segment "BSS"
vex_tri_tn:         .res 1              ; triangles in the current buffer's list

; The render target (target.inc)
.segment "BSS"
vex_spr_addr:   .res 3              ; sprite target inputs: the image's VRAM address
vex_spr_size:   .res 1              ; (low, middle, bit 16) and its width and height
vex_tgt_spr_last:   .res 4              ; the address and size the row tables were built for
vex_tgt_scr_ln:     .res 1              ; the screen's line list position, while in a sprite
vex_tgt_cx:     .res 1              ; the target's centre (for projection)
vex_tgt_cy:     .res 1
vex_tgt_incp:   .res 1              ; ADDR increment for one row down: +stride
vex_tgt_incm:   .res 1              ;   and up: -stride
vex_tgt_clr:    .res 1              ; vex_clear_target: blocks of 32 cache writes
SPRMAX = 64                     ; rows in a sprite
vex_tgt_srow_l:     .res SPRMAX         ; the address of each row (low, middle, bit 16)
vex_tgt_srow_m:     .res SPRMAX
vex_tgt_srow_b:     .res SPRMAX

; Arithmetic scratch: vex_muldiv's operands (math.inc), and the clipping quantities that
; vex_clip_line and the near-plane cut share with it
.segment "BSS"
vex_dd0:        .res 1              ; muldiv: dividend; quotient in vex_dd1:vex_dd0,
vex_dd1:        .res 1              ; remainder in vex_dd3:vex_dd2
vex_dd2:        .res 1
vex_dd3:        .res 1
.segment "BSS"
vex_cn:         .res 2              ; |edge - P.u|
vex_cdu:        .res 2              ; |Q.u - P.u|
vex_cdv:        .res 2              ; |Q.v - P.v|
vex_clip_cneg:       .res 1              ; $FF if Q.v < P.v
vex_near_npd:        .res 1              ; vex_near_point: destination slot, behind and
vex_near_npb:        .res 1              ; front vertices
vex_near_npf:        .res 1

; The clip edges: written by the target routines, read by vex_clip_line
.segment "DATA"
; vex_clip_edge_lo/hi[edge outcode bit] = that edge's coordinate. The right and bottom
; edges are the target's largest x and y (set by vex_target_screen/vex_target_sprite);
; a window is at most 256 pixels, so the high bytes are always 0.
vex_clip_edge_lo:    .byte 0, 0, SCREEN_W - 1, 0, 0, 0, 0, 0, SCREEN_H - 1
.segment "CODE"                        ; (small constant tables live in CODE: lib/src/vex.inc)
vex_clip_edge_hi:    .byte 0, 0, 0, 0, 0, 0, 0, 0, 0

; Hooks: how the target and frame routines (target.inc, buffer.inc) reach the line and
; filled-triangle modules without linking them, so that a program which draws no lines
; (or no filled triangles on the screen) leaves those modules out. Each hook is a JMP to
; vex_core_rts until its module installs its routine, the first time the module is used:
; vex_line_install (the first line), vex_draw_triangle (the first triangle recorded on
; the screen). Before that there are no lines or triangles to plot or erase.
.segment "DATA"
vex_hook_lflush: jmp vex_core_rts   ; plot the pending lines (vex_lines_flush)
vex_hook_lcore:  jmp vex_core_rts   ; X = curbuf: point vex_line_core at its routine (vex_line_set_core)
vex_hook_lerase: jmp vex_core_rts   ; erase the current buffer's lines vex_rs..vex_re-1 (vex_line_erase)
vex_hook_terase: jmp vex_core_rts   ; erase the current buffer's triangles (vex_tri_erase)
.segment "CODE"
vex_core_rts:   rts

.segment "CODE"

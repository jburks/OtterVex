; C adapter, "frame": Frames and erasing. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_begin_frame, _vex_end_frame, _vex_set_erase_mode, _vex_set_dirty_rect

.segment "CODE"

; void vex_begin_frame(void): erase the last frame drawn in this buffer.
_vex_begin_frame = vex_begin_frame

; void vex_end_frame(void): finish the frame's drawing.
_vex_end_frame = vex_end_frame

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

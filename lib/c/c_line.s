; C adapter, "line": Lines. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_line

.segment "CODE"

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

; C adapter, "vertex": The strip and mesh vertex arrays. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_vertex2, _vex_vertex3, _vex_strip_x, _vex_strip_xh, _vex_strip_y, _vex_strip_yh, _vex_strip_z, _vex_strip_zh

.segment "CODE"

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

; The strip, 3D strip and mesh vertex arrays (one entry per vertex, at most VEX_MAX_VERTS).
_vex_strip_x = vex_strip_x
_vex_strip_xh = vex_strip_xh
_vex_strip_y = vex_strip_y
_vex_strip_yh = vex_strip_yh
_vex_strip_z = vex_strip_z
_vex_strip_zh = vex_strip_zh

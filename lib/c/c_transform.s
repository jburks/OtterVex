; C adapter, "transform": Transforming vertices. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_rotate, _vex_translate, _vex_transform, _vex_transform_to, _vex_xf_m

.segment "CODE"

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

_vex_xf_m = vex_xf_m               ; the matrix (vex_rotate, or set by the program)

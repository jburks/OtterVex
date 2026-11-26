; C adapter, "shape": Shapes. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_shape

.segment "CODE"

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

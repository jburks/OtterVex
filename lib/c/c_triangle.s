; C adapter, "triangle": Filled triangles. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_triangle

.segment "CODE"

; void vex_triangle(int x0, y0, x1, y1, x2, y2, unsigned char color):
; filled, clipped; counter-clockwise on screen is front-facing.
_vex_triangle:
        sta vex_tcolor
        GETW2 10, vex_tx, vex_txh
        GETW2 8, vex_ty, vex_tyh
        GETW2 6, vex_tx+1, vex_txh+1
        GETW2 4, vex_ty+1, vex_tyh+1
        GETW2 2, vex_tx+2, vex_txh+2
        GETW2 0, vex_ty+2, vex_tyh+2
        POP 12
        jmp vex_draw_triangle

; C adapter, "triangle": Filled triangles. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_triangle

.segment "CODE"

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

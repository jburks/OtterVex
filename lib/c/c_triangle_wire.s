; C adapter, "triangle_wire": Wireframe triangles. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_triangle_wire

.segment "CODE"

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

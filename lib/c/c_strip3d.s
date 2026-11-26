; C adapter, "strip3d": Perspective wireframe strips. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_strip3d_wire

.segment "CODE"

; void vex_strip3d_wire(unsigned char n, unsigned char color): perspective wireframe of
; the vertices in vex_strip_x/y/z.
_vex_strip3d_wire:
        STRIP_CALL vex_draw_strip3d_wire

; C adapter, "strip_wire": Wireframe triangle strips. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_strip_wire

.segment "CODE"

; void vex_strip_wire(unsigned char n, unsigned char color): the strip in vex_strip_x/y,
; as a clipped wireframe.
_vex_strip_wire:
        STRIP_CALL vex_draw_strip_wire

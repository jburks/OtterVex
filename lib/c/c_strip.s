; C adapter, "strip": Filled triangle strips. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_strip

.segment "CODE"

; void vex_strip(unsigned char n, unsigned char color): the strip in vex_strip_x/y, filled.
_vex_strip:
        STRIP_CALL vex_draw_strip

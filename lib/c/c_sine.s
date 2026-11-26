; C adapter, "sine": The sine table. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_sintab

; The sine table: 127 * sin(2 pi a / 256), a = 0..255.
_vex_sintab = vex_sintab

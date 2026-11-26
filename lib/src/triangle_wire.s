; OtterVeX module "triangle_wire": one object of build/ottervex.lib. The linker takes it only
; if a program (or another module it takes) uses one of its labels. See lib/src/vex.inc.
.include "vex.inc"
.segment "CODE"
.include "triangle_wire.inc"

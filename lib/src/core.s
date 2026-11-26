; OtterVeX module "core": one object of build/ottervex.lib. The linker takes it only
; if a program (or another module it takes) uses one of its labels. See lib/src/vex.inc.
.include "vex.inc"
.segment "CODE"
.include "vex_zp.inc"
.include "core.inc"
.include "exports.inc"

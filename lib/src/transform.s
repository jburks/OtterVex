; OtterVeX module "transform": one object of build/ottervex.lib. The linker takes it only
; if a program (or another module it takes) uses one of its labels. See lib/src/vex.inc.
.include "vex.inc"
.segment "RODATA"
.include "tab_sin16.inc"                ; its tables first, page-aligned (gen_tables.py)
.segment "CODE"
.include "transform.inc"

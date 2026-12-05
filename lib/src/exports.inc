; The configuration this library was built with, which every program checks at link time
; against the VEX_* constants it assembled with (see inc/ottervex.inc). Part of the core
; module, so every program links core.
;
; (The library's other public symbols, vex_..., are exported by the modules that define
; them, through the .global declarations in vex_globals.inc. inc/ottervex.inc imports
; them; the test suite checks that the two agree.)
.export vex_cfg_screen_w : absolute = SCREEN_W
.export vex_cfg_screen_h : absolute = SCREEN_H
.export vex_cfg_bpp : absolute = BPP
.export vex_cfg_max_shape_verts : absolute = MAXVERTS
.export vex_cfg_max_strip : absolute = MAXSTRIP
.export vex_cfg_max_verts : absolute = VSLOTS
.export vex_cfg_focal : absolute = FOCAL
.export vex_cfg_z_near : absolute = Z_NEAR
.export vex_cfg_proj_size : absolute = PROJ_SIZE

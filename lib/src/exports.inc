; The library's public symbols: everything a program linking ottervex.lib can use. Each
; is defined in the library under its public name (vex_..., constants vex_cfg_...), and
; every other label the library defines starts with ovx_ (ovx_<area>_<name>, or
; ovx_<name> for the shared zero page), so no library name can collide with a program's:
; programs keep away from both prefixes. The matching imports are in inc/ottervex.inc
; (the test suite checks that the two agree, and that the library defines nothing else).

; Routines
.export vex_begin_frame
.export vex_end_frame
.export vex_clear_buffer
.export vex_clear_visible
.export vex_target_sprite
.export vex_target_screen
.export vex_clear_target
.export vex_draw_line
.export vex_draw_shape
.export vex_draw_triangle
.export vex_draw_triangle_wire
.export vex_draw_strip
.export vex_draw_strip_wire
.export vex_draw_strips_indexed
.export vex_draw_strip3d_wire
.export vex_draw_mesh_wire
.export vex_transform
.export vex_xf_rotate
.export vex_xf_dst_strip
.export vex_project
.export vex_project_verts
.export vex_mult_begin
.export vex_line_core
.export vex_clip_line
.export vex_lines_flush
.export vex_smul8
.export vex_smul7
.export vex_shr6
.export vex_sext
.export vex_muldiv
.export vex_save_state
.export vex_init_video
.export vex_install_irq
.export vex_wait_vsync
.export vex_flip
.export vex_restore_state

; Zero-page variables
.exportzp vex_lx0
.exportzp vex_ly0
.exportzp vex_lx1
.exportzp vex_ly1
.exportzp vex_lcolor
.exportzp vex_shp
.exportzp vex_scx
.exportzp vex_scy
.exportzp vex_sang
.exportzp vex_sscale
.exportzp vex_scolor
.exportzp vex_m1
.exportzp vex_m2
.exportzp vex_plo
.exportzp vex_phi
.exportzp vex_frames

; Other variables and tables
.export vex_draw_base
.export vex_erase_mode
.export vex_dirty_x0
.export vex_dirty_y0
.export vex_dirty_x1
.export vex_dirty_y1
.export vex_spr_addr
.export vex_spr_size
.export vex_tx
.export vex_txh
.export vex_ty
.export vex_tyh
.export vex_tcolor
.export vex_strip_x
.export vex_strip_xh
.export vex_strip_y
.export vex_strip_yh
.export vex_strip_z
.export vex_strip_zh
.export vex_strip_n
.export vex_strip_color
.export vex_istrip_n
.export vex_istrip_sizes
.export vex_istrip_index
.export vex_istrip_colors
.export vex_mesh_nv
.export vex_mesh_nf
.export vex_mesh_faces
.export vex_mesh_ne
.export vex_mesh_edges
.export vex_mesh_color
.export vex_px3
.export vex_py3
.export vex_pz3
.export vex_prx
.export vex_pry
.export vex_xf_m
.export vex_xf_t
.export vex_xf_n
.export vex_xf_src
.export vex_xf_dst
.export vex_xf_yaw
.export vex_xf_pitch
.export vex_vsxl
.export vex_vsxh
.export vex_vsy
.export vex_vsyh
.export vex_von
.export vex_vfront
.export vex_cdv
.export vex_cn
.export vex_cdu
.export vex_dd0
.export vex_dd1
.export vex_dd2
.export vex_dd3
.export vex_sintab

; The configuration this library was built with, which the program checks at link
; time against the VEX_* constants it assembled with (see inc/ottervex.inc)
.export vex_cfg_screen_w : absolute = SCREEN_W
.export vex_cfg_screen_h : absolute = SCREEN_H
.export vex_cfg_max_shape_verts : absolute = MAXVERTS
.export vex_cfg_max_strip : absolute = MAXSTRIP
.export vex_cfg_max_verts : absolute = VSLOTS
.export vex_cfg_focal : absolute = FOCAL
.export vex_cfg_z_near : absolute = Z_NEAR
.export vex_cfg_proj_size : absolute = PROJ_SIZE

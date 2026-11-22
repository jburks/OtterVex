; The library's public symbols: everything a program linking ottervex.lib can use, each
; exported as vex_<name> for the library's internal <name>. Nothing else leaves the
; object, so the library's other names cannot collide with a program's. The matching
; imports are in inc/ottervex.inc (the test suite checks that the two agree).

; Routines
.export vex_begin_frame = begin_frame
.export vex_end_frame = end_frame
.export vex_clear_buffer = clear_buffer
.export vex_clear_visible = clear_visible
.export vex_target_sprite = target_sprite
.export vex_target_screen = target_screen
.export vex_clear_target = clear_target
.export vex_draw_line = draw_line
.export vex_draw_shape = draw_shape
.export vex_draw_triangle = draw_triangle
.export vex_draw_triangle_wire = draw_triangle_wire
.export vex_draw_strip = draw_strip
.export vex_draw_strip_wire = draw_strip_wire
.export vex_draw_strips_indexed = draw_strips_indexed
.export vex_draw_strip3d_wire = draw_strip3d_wire
.export vex_draw_mesh_wire = draw_mesh_wire
.export vex_transform = transform
.export vex_xf_rotate = xf_rotate
.export vex_xf_dst_strip = xf_dst_strip
.export vex_project = project
.export vex_project_verts = project_verts
.export vex_mult_begin = mult_begin
.export vex_line_core = line_core
.export vex_clip_line = clip_line
.export vex_lines_flush = lines_flush
.export vex_smul8 = smul8
.export vex_smul7 = smul7
.export vex_shr6 = shr6
.export vex_sext = sext
.export vex_muldiv = muldiv
.export vex_save_state = save_state
.export vex_init_video = init_video
.export vex_install_irq = install_irq
.export vex_wait_vsync = wait_vsync
.export vex_flip = flip
.export vex_restore_state = restore_state

; Zero-page variables
.exportzp vex_lx0 = lx0
.exportzp vex_ly0 = ly0
.exportzp vex_lx1 = lx1
.exportzp vex_ly1 = ly1
.exportzp vex_lcolor = lcolor
.exportzp vex_shp = shp
.exportzp vex_scx = scx
.exportzp vex_scy = scy
.exportzp vex_sang = sang
.exportzp vex_sscale = sscale
.exportzp vex_scolor = scolor
.exportzp vex_m1 = m1
.exportzp vex_m2 = m2
.exportzp vex_plo = plo
.exportzp vex_phi = phi
.exportzp vex_frames = frames

; Other variables and tables
.export vex_draw_base = draw_base
.export vex_erase_mode = erase_mode
.export vex_dirty_x0 = dirty_x0
.export vex_dirty_y0 = dirty_y0
.export vex_dirty_x1 = dirty_x1
.export vex_dirty_y1 = dirty_y1
.export vex_spr_addr = spr_addr
.export vex_spr_size = spr_size
.export vex_tx = tx
.export vex_txh = txh
.export vex_ty = ty
.export vex_tyh = tyh
.export vex_tcolor = tcolor
.export vex_strip_x = strip_x
.export vex_strip_xh = strip_xh
.export vex_strip_y = strip_y
.export vex_strip_yh = strip_yh
.export vex_strip_z = strip_z
.export vex_strip_zh = strip_zh
.export vex_strip_n = strip_n
.export vex_strip_color = strip_color
.export vex_istrip_n = istrip_n
.export vex_istrip_sizes = istrip_sizes
.export vex_istrip_index = istrip_index
.export vex_istrip_colors = istrip_colors
.export vex_mesh_nv = mesh_nv
.export vex_mesh_nf = mesh_nf
.export vex_mesh_faces = mesh_faces
.export vex_mesh_ne = mesh_ne
.export vex_mesh_edges = mesh_edges
.export vex_mesh_color = mesh_color
.export vex_px3 = px3
.export vex_py3 = py3
.export vex_pz3 = pz3
.export vex_prx = prx
.export vex_pry = pry
.export vex_xf_m = xf_m
.export vex_xf_t = xf_t
.export vex_xf_n = xf_n
.export vex_xf_src = xf_src
.export vex_xf_dst = xf_dst
.export vex_xf_yaw = xf_yaw
.export vex_xf_pitch = xf_pitch
.export vex_vsxl = vsxl
.export vex_vsxh = vsxh
.export vex_vsy = vsy
.export vex_vsyh = vsyh
.export vex_von = von
.export vex_vfront = vfront
.export vex_cdv = cdv
.export vex_cn = cn
.export vex_cdu = cdu
.export vex_dd0 = dd0
.export vex_dd1 = dd1
.export vex_dd2 = dd2
.export vex_dd3 = dd3
.export vex_sintab = sintab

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

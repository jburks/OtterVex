; Every file-scope label of the library, declared global: each module that defines one
; exports it, and a module that uses one imports it (ca65 imports only what a module
; references, so the linker pulls in only the modules a program needs). All names, public
; and internal, are vex_... (docs: README, "Names"). A label used by another
; module must be listed here, or that module will not assemble; one used only in its
; own module may be listed or not.

; zero page
.globalzp vex_ady, vex_bxl, vex_bxr, vex_byb, vex_byt, vex_cur, vex_curbuf, vex_dxl, vex_fl
.globalzp vex_inside, vex_ln, vex_mat_a, vex_mat_b, vex_mat_nb, vex_minor, vex_mptr, vex_nib
.globalzp vex_nverts, vex_pent, vex_plot_ret, vex_pptr, vex_re, vex_rs, vex_spos, vex_srad, vex_t
.globalzp vex_tgt_maxx, vex_tgt_maxy, vex_trk_x0, vex_trk_x1, vex_trk_y0, vex_trk_y1, vex_trp
.globalzp vex_video_last, vex_xhalf, vex_yh, vex_ystep, vex_frames, vex_lcolor, vex_lx0, vex_lx1
.globalzp vex_ly0, vex_ly1, vex_m1, vex_m2, vex_phi, vex_plo, vex_sang, vex_scolor, vex_scx
.globalzp vex_scy, vex_shp, vex_sscale

; RAM, code and tables
.global vex_clip_intersect, vex_tri_clip, vex_tri_draw_inside
.global vex_near_cut, vex_near_edge3
.global vex_hook_lflush, vex_hook_lcore, vex_hook_lerase, vex_hook_terase, vex_core_rts
.global vex_line_install, vex_line_erase, vex_clear_setup, vex_clear_finish
.global vex_buf0_addr, vex_buf1_addr, vex_scratch_addr, vex_draw_bank, vex_check_vram, vex_tgt_check
.global vex_vram_sl, vex_vram_sm, vex_vram_sh, vex_vram_el, vex_vram_em, vex_vram_eh, vex_vram_t
.global vex_vram_n, vex_vram_set, vex_vram_overlap, vex_clear_hinc
.global vex_math_scr_m0, vex_math_scr_h0, vex_math_scr_m1, vex_math_scr_h1
.global vex_buf_clear_rect, vex_buf_lend
.global vex_buf_needclear, vex_buf_rc_ent, vex_buf_rc_g0, vex_buf_rc_off, vex_buf_rc_x0
.global vex_buf_rc_x1, vex_buf_rc_y0, vex_buf_rc_y1, vex_buf_rc_yend, vex_buf_rect_entry_hi
.global vex_buf_rect_entry_lo, vex_buf_tend, vex_buf_trk_on, vex_clip_cc0, vex_clip_cc1
.global vex_clip_cedge, vex_clip_cneg, vex_clip_cpo, vex_clip_cpt, vex_clip_cqo, vex_clip_cub
.global vex_clip_cuo, vex_clip_cvo, vex_clip_edge, vex_clip_edge_hi, vex_clip_edge_lo
.global vex_line_core0, vex_line_core0t, vex_line_core1, vex_line_core1t, vex_line_core2
.global vex_line_erase_list0, vex_line_erase_list1, vex_line_lc_hi, vex_line_lc_lo
.global vex_line_list_last, vex_line_lr0_ah, vex_line_lr0_al, vex_line_lr0_am, vex_line_lr0_col
.global vex_line_lr0_eh, vex_line_lr0_el, vex_line_lr0_inc0, vex_line_lr0_sh, vex_line_lr0_sl
.global vex_line_lr1_ah, vex_line_lr1_al, vex_line_lr1_am, vex_line_lr1_col, vex_line_lr1_eh
.global vex_line_lr1_el, vex_line_lr1_inc0, vex_line_lr1_sh, vex_line_lr1_sl, vex_line_lr2_ah
.global vex_line_lr2_al, vex_line_lr2_am, vex_line_lr2_col, vex_line_lr2_eh, vex_line_lr2_el
.global vex_line_lr2_inc0, vex_line_lr2_sh, vex_line_lr2_sl, vex_line_overflow, vex_plot_end
.global vex_plot_entry_hi, vex_plot_entry_lo, vex_line_plot_list0, vex_line_plot_list1
.global vex_line_plot_list2, vex_plot_run, vex_line_set_core, vex_line_small_base
.global vex_mesh_eol, vex_mesh_i, vex_mesh_mface, vex_near_facing, vex_near_point
.global vex_near_onscreen, vex_proj_pv_behind, vex_proj_pv_n, vex_near_cut_next, vex_near_cutk
.global vex_near_cv, vex_near_cw, vex_near_e3i, vex_near_e3j, vex_near_npb, vex_near_npd, vex_near_npf
.global vex_near_npoly, vex_near_nvnext, vex_near_poly, vex_near_tri3, vex_strip_area, vex_strip_front
.global vex_strip_i, vex_strip_is_i, vex_strip_is_k, vex_strip_is_o, vex_strip_is_odd
.global vex_strip_is_t, vex_strip_left, vex_strip_sva, vex_strip_svb, vex_strip_svc
.global vex_tab_nib_hi, vex_tab_nib_lo, vex_tab_proj_hi, vex_tab_proj_lo, vex_tab_recip_hi
.global vex_tab_recip_lo, vex_tab_rowhi, vex_tab_rowlo, vex_tab_sin16hi, vex_tab_sin16lo
.global vex_tab_slope_small_hi, vex_tab_slope_small_lo, vex_tab_sq0hi, vex_tab_sq0lo
.global vex_tab_sq1hi, vex_tab_sq1lo, vex_tab_trecip_hi, vex_tab_trecip_lo, vex_tgt_clr
.global vex_tgt_cx, vex_tgt_cy, vex_tgt_incm, vex_tgt_incp, vex_tgt_scr_ln, vex_tgt_spr_last
.global vex_tgt_srow_b, vex_tgt_srow_l, vex_tgt_srow_m, vex_tri_a0h, vex_tri_a0l, vex_tri_a0m
.global vex_tri_check, vex_tri_cnt, vex_tri_col, vex_tri_erase, vex_tri_fill, vex_tri_front
.global vex_tri_ls1h, vex_tri_ls1l, vex_tri_lx, vex_tri_n1, vex_tri_n2, vex_tri_rs1h, vex_tri_rs1l
.global vex_tri_rx, vex_tri_s2h, vex_tri_s2l, vex_tri_side, vex_tri_slope, vex_tri_t
.global vex_tri_tdneg, vex_tri_tdq, vex_tri_tdy, vex_tri_tl_fields, vex_tri_tn, vex_tri_tq
.global vex_tri_track, vex_tri_trec_ptr, vex_tri_tvx, vex_tri_tvy, vex_tri_x2, vex_video_irq
.global vex_video_oldirq, vex_video_palette, vex_video_palette_addr, vex_video_save_hscale
.global vex_video_save_hstart, vex_video_save_hstop, vex_video_save_l0cfg, vex_video_save_l0hs
.global vex_video_save_l0tile, vex_video_save_pal, vex_video_save_video, vex_video_save_vscale
.global vex_xf_a, vex_xf_xr_a, vex_xf_xr_b, vex_xf_xr_ca, vex_xf_xr_cb, vex_xf_xr_r, vex_xf_xr_sa
.global vex_xf_xr_sb, vex_begin_frame, vex_cdu, vex_cdv, vex_clear_buffer, vex_clear_target
.global vex_clear_visible, vex_clip_line, vex_cn, vex_dd0, vex_dd1, vex_dd2, vex_dd3, vex_dirty_x0
.global vex_dirty_x1, vex_dirty_y0, vex_dirty_y1, vex_draw_base, vex_draw_line, vex_draw_mesh_wire
.global vex_draw_shape, vex_draw_strip, vex_draw_strip3d_wire, vex_draw_strip_wire
.global vex_draw_strips_indexed, vex_draw_triangle, vex_draw_triangle_wire, vex_end_frame
.global vex_erase_mode, vex_flip, vex_init_video, vex_install_irq, vex_istrip_colors
.global vex_istrip_index, vex_istrip_n, vex_istrip_sizes, vex_line_core, vex_lines_flush
.global vex_mesh_color, vex_mesh_edges, vex_mesh_faces, vex_mesh_ne, vex_mesh_nf, vex_mesh_nv
.global vex_draw_mesh_wire_shaded, vex_mesh_shade, vex_mesh_shade_map
.global vex_draw_mesh_wire_face_shaded, vex_mesh_face_shade, vex_mesh_face_shade_map
.global vex_muldiv, vex_mult_begin, vex_project, vex_project_verts, vex_prx, vex_pry, vex_px3
.global vex_py3, vex_pz3, vex_restore_state, vex_save_state, vex_sext, vex_shr6, vex_sintab
.global vex_smul7, vex_smul8, vex_spr_addr, vex_spr_size, vex_strip_color, vex_strip_n
.global vex_strip_x, vex_strip_xh, vex_strip_y, vex_strip_yh, vex_strip_z, vex_strip_zh
.global vex_target_screen, vex_target_sprite, vex_tcolor, vex_transform, vex_tx, vex_txh, vex_ty
.global vex_tyh, vex_vfront, vex_von, vex_vsxh, vex_vsxl, vex_vsy, vex_vsyh, vex_wait_vsync
.global vex_xf_dst, vex_xf_dst_strip, vex_xf_m, vex_xf_n, vex_xf_pitch, vex_xf_rotate, vex_xf_src
.global vex_xf_t, vex_xf_yaw

; OtterVeX: the assembly interface to ottervex.lib. Include this in a program that links
; the library:
;
;       .include "vera.inc"             ; optional: VERA register equates
;       .include "ottervex.inc"
;       ...
;       jsr vex_begin_frame
;
; Assemble with the include directory lib/inc, and link build/ottervex.lib with
; lib/cx16-ottervex-asm.cfg: cc65's cx16-asm.cfg with RODATA, DATA and BSS page-aligned,
; so the library's arrays and tables are (cx16-asm.cfg works too, at a speed that
; depends on where they land). The library's zero page is the EXTZP segment, $A9-$FF:
;
;       cl65 -t cx16 -C lib/cx16-ottervex-asm.cfg -u __EXEHDR__ --asm-include-dir lib/inc \
;            -o PROG.PRG prog.s build/ottervex.lib
;
; Every name the library makes visible starts with vex_ (or VEX_ for constants), so it
; cannot collide with the program's own. Routines take their arguments in the
; variables below, not registers, and may clobber A, X, Y and the library's own zero
; page; see docs/reference.md.

.ifndef OTTERVEX_INC
OTTERVEX_INC = 1

; --- Configuration -----------------------------------------------------------------
; These must equal what the library was built with; the defaults are the standard
; build (`make`). To use a library built with another size, define VEX_SCREEN_W and
; VEX_SCREEN_H before this include. The link fails if they disagree with the library.

.ifndef VEX_SCREEN_W
VEX_SCREEN_W        = 180       ; screen window width, at most 256
.endif
.ifndef VEX_BPP
VEX_BPP = 4
.endif
.ifndef VEX_SCREEN_H
.if VEX_BPP = 8
VEX_SCREEN_H = 120
.else
VEX_SCREEN_H = 240
.endif
.endif
VEX_ERASE_REDRAW    = 0         ; vex_erase_mode: erase a frame by redrawing it in color 0
VEX_ERASE_FILL      = 1         ;   ... or by clearing the window
VEX_ERASE_RECT      = 2         ;   ... or by clearing the rectangle vex_dirty_* said was drawn
VEX_ERASE_AUTO      = 3         ;   ... or by clearing the rectangle the library saw drawn
VEX_MAX_SHAPE_VERTS = 32        ; vertices in a shape
VEX_MAX_STRIP       = 48        ; vertices in a triangle strip
VEX_MAX_VERTS       = 248       ; vertices in a mesh (the vex_strip_* arrays)
VEX_MAX_FACES       = 254       ; faces in a mesh
VEX_FOCAL           = 200       ; perspective focal length
VEX_Z_NEAR          = 32        ; nearest visible z (camera space)
VEX_PROJ_SIZE       = 1024      ; z must be below this to project
.if VEX_BPP = 8
VEX_BUF_SIZE = 320 * (VEX_SCREEN_H + 1)
.else
VEX_BUF_SIZE = 38400
.endif
VEX_VRAM_LIMIT      = $1F9C0    ; VERA's registers in VRAM start here: nothing of the library's may reach past it

; Errors (carry set, A = the error) from vex_init_video / vex_check_vram (the VRAM layout)
; and vex_target_sprite (the sprite image)
VEX_ERR_ALIGN       = 1         ; an address is not aligned as required
VEX_ERR_RANGE       = 2         ; a region runs past VEX_VRAM_LIMIT
VEX_ERR_OVERLAP     = 3         ; two regions overlap
VEX_ERR_SIZE        = 4         ; a sprite size other than 32 or 64

; --- Routines ----------------------------------------------------------------------
; Video: set up and restore the display, the VSYNC interrupt (which counts vex_frames), flip
.import vex_init_video, vex_save_state, vex_install_irq, vex_restore_state
; The VRAM layout, set before vex_init_video (which checks it; vex_check_vram checks it alone):
; the two screen buffers (2 KB aligned, VEX_BUF_SIZE bytes each) and the multiplier scratch
; (256-byte aligned, 4 bytes), 3 bytes each (low, middle, bit 16).
; Defaults $00000, $0A000, $13600 ($13800 scratch in 8bpp).
.import vex_buf0_addr, vex_buf1_addr, vex_scratch_addr, vex_check_vram
.import vex_wait_vsync, vex_flip

; Frames
.import vex_begin_frame, vex_end_frame, vex_clear_buffer, vex_clear_visible

; Render targets (sprites): inputs vex_spr_addr, vex_spr_size
.import vex_target_sprite, vex_target_screen, vex_clear_target

; Lines: inputs vex_lx0 (16-bit), vex_ly0, vex_lx1 (16-bit), vex_ly1, vex_lcolor
.import vex_draw_line

; Shapes: inputs vex_shp (pointer), vex_scx, vex_scy (16-bit), vex_sang, vex_sscale, vex_scolor
.import vex_draw_shape

; Triangles: inputs vex_tx/txh, vex_ty/tyh (3 each), vex_tcolor
.import vex_draw_triangle, vex_draw_triangle_wire

; Strips: inputs vex_strip_x/xh/y/yh/z/zh, vex_strip_n, vex_strip_color
.import vex_draw_strip, vex_draw_strip_wire, vex_draw_strip3d_wire
; Filled strips from vertex slots: vex_istrip_n strips, tables vex_istrip_sizes, vex_istrip_index
; (slot numbers), vex_istrip_colors (pointers)
.import vex_draw_strips_indexed, vex_istrip_n, vex_istrip_sizes, vex_istrip_index, vex_istrip_colors

; Meshes: inputs the strip arrays and vex_mesh_*
.import vex_draw_mesh_wire
.import vex_draw_mesh_wire_shaded, vex_mesh_shade, vex_mesh_shade_map
.import vex_draw_mesh_wire_face_shaded, vex_mesh_face_shade, vex_mesh_face_shade_map

; Transform: matrix (8.8, 256 = 1.0) and translation applied to vertices, into the strip
; arrays. Inputs vex_xf_m (9 words), vex_xf_t (3 words), vex_xf_n, vex_xf_src (six arrays
; of n bytes: x lo, x hi, y lo, y hi, z lo, z hi) and vex_xf_dst (six words: the addresses
; of the six output arrays, same order; vex_xf_dst_strip points them at the strip arrays).
; vex_xf_rotate sets vex_xf_m to yaw (vex_xf_yaw) then pitch (vex_xf_pitch).
.import vex_transform, vex_xf_rotate, vex_xf_dst_strip
.import vex_xf_m, vex_xf_t, vex_xf_n, vex_xf_src, vex_xf_dst, vex_xf_yaw, vex_xf_pitch

; Projection (after vex_mult_begin): inputs vex_px3/py3/pz3, outputs vex_prx/pry; or a whole
; array: vex_project_verts projects vex_strip_x/y/z 0..X-1 into the vertex slots (vex_vsxl ...,
; with the flags vex_vfront and vex_von)
.import vex_project, vex_project_verts

; Low-level line routines
.import vex_mult_begin, vex_line_core, vex_clip_line, vex_lines_flush

; Arithmetic helpers
.import vex_smul8, vex_smul7, vex_shr6, vex_sext, vex_muldiv

; --- Variables and tables ------------------------------------------------------------
; Zero page: draw_line
.importzp vex_lx0, vex_ly0, vex_lx1, vex_ly1, vex_lcolor

; Zero page: draw_shape
.importzp vex_shp, vex_scx, vex_scy, vex_sang, vex_sscale, vex_scolor

; Zero page: smul8 (product in vex_phi:vex_plo)
.importzp vex_m1, vex_m2, vex_plo, vex_phi

; Zero page: incremented by the VSYNC interrupt
.importzp vex_frames

; Frame control
.import vex_draw_base, vex_draw_bank, vex_erase_mode
; ERASE_RECT: the rectangle (inclusive, window pixels) the frame draws within; set during a
; frame, whole window at vex_begin_frame
.import vex_dirty_x0, vex_dirty_y0, vex_dirty_x1, vex_dirty_y1

; Render target inputs
.import vex_spr_addr, vex_spr_size

; Triangle inputs (arrays of 3)
.import vex_tx, vex_txh, vex_ty, vex_tyh, vex_tcolor

; Strip, 3D strip and mesh vertices (arrays of VEX_MAX_VERTS)
.import vex_strip_x, vex_strip_xh, vex_strip_y, vex_strip_yh, vex_strip_z, vex_strip_zh
.import vex_strip_n, vex_strip_color

; Mesh inputs
.import vex_mesh_nv, vex_mesh_nf, vex_mesh_faces, vex_mesh_ne, vex_mesh_edges
.import vex_mesh_color

; project: camera-space point in, screen position out (16-bit each)
.import vex_px3, vex_py3, vex_pz3, vex_prx, vex_pry

; Vertex slots for line_core and clip_line (slots below VEX_MAX_VERTS)
.import vex_vsxl, vex_vsxh, vex_vsy, vex_vsyh
; per slot: vex_von 1 if on the target; vex_vfront $80 if in front of the near plane
.import vex_von, vex_vfront

; muldiv: dd1:dd0 = round(cdv * cn / cdu); remainder in dd3:dd2
.import vex_cdv, vex_cn, vex_cdu, vex_dd0, vex_dd1, vex_dd2, vex_dd3

; 127 * sin(2 pi a / 256), a = 0..255, signed bytes; cosine is sintab[(a + 64) & 255]
.import vex_sintab

; --- Link-time check of the configuration ----------------------------------------------
.import vex_cfg_screen_w
.import vex_cfg_screen_h
.import vex_cfg_bpp
.import vex_cfg_max_shape_verts
.import vex_cfg_max_strip
.import vex_cfg_max_verts
.import vex_cfg_focal
.import vex_cfg_z_near
.import vex_cfg_proj_size

.assert VEX_SCREEN_W = vex_cfg_screen_w, lderror, "ottervex.lib was built with a different SCREEN_W"
.assert VEX_SCREEN_H = vex_cfg_screen_h, lderror, "ottervex.lib was built with a different SCREEN_H"
.assert VEX_BPP = vex_cfg_bpp, lderror, "ottervex.lib was built with a different BPP"
.assert VEX_MAX_SHAPE_VERTS = vex_cfg_max_shape_verts, lderror, "ottervex.lib was built with a different MAX_SHAPE_VERTS"
.assert VEX_MAX_STRIP = vex_cfg_max_strip, lderror, "ottervex.lib was built with a different MAX_STRIP"
.assert VEX_MAX_VERTS = vex_cfg_max_verts, lderror, "ottervex.lib was built with a different MAX_VERTS"
.assert VEX_FOCAL = vex_cfg_focal, lderror, "ottervex.lib was built with a different FOCAL"
.assert VEX_Z_NEAR = vex_cfg_z_near, lderror, "ottervex.lib was built with a different Z_NEAR"
.assert VEX_PROJ_SIZE = vex_cfg_proj_size, lderror, "ottervex.lib was built with a different PROJ_SIZE"

.endif

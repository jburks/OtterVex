; Zero-page variables of the library (nearly all of the zero page the engine
; needs; other variables are in RAM). Included first so that every reference to
; them assembles as a zero-page access.

; The library's zero page is the EXTZP segment, which the linker configurations map to
; the upper zero page ($A9-$FF; cx16-asm.cfg, lib/cx16-ottervex-asm.cfg and
; lib/c/cx16-ottervex.cfg all do), so
; that the low zero page stays free for the program and, in C, for cc65's runtime.
.macro VEX_ZP_SEGMENT
        .segment "EXTZP" : zeropage
.endmacro

VEX_ZP_SEGMENT
vex_m1:         .res 1              ; vex_smul8 operands and product
vex_m2:         .res 1
vex_plo:        .res 1
vex_phi:        .res 1

vex_lx0:        .res 2              ; vex_draw_line endpoints (x 0..319, y 0..239)
vex_ly0:        .res 1
vex_lx1:        .res 2
vex_ly1:        .res 1
vex_lcolor:     .res 1              ; color index in both nibbles, e.g. $77

ovx_dxl:        .res 1              ; vex_line_core: x1 - x0
ovx_ady:        .res 1              ; |y1 - y0|
ovx_ystep:      .res 1              ; ADDR_H increment for one row step (+/-160)
ovx_xhalf:      .res 1              ; x0 / 2
ovx_nib:        .res 1              ; ADDR1_H bank and nibble bits
ovx_minor:      .res 1
ovx_t:          .res 1
ovx_ln:         .res 1              ; records in the current buffer's line list
ovx_fl:         .res 1              ; first record not yet plotted
ovx_rs:         .res 1              ; plot_list: first record, end, color mask
ovx_re:         .res 1
ovx_plot_ret:   .res 2              ; where ovx_line_plot_run returns to
ovx_curbuf:     .res 1              ; the target: 0 or 1 = screen buffer, 2 = sprite
ovx_tgt_maxx:   .res 1              ; the target's largest x and y (its size - 1)
ovx_tgt_maxy:   .res 1
ovx_pent:       .res 2              ; entry point into the unrolled pixel run
ovx_trp:        .res 2              ; a triangle record
ovx_pptr:       .res 2              ; project: entry in the projection table
ovx_mptr:       .res 2              ; vex_draw_mesh_wire: the face or edge being done;
                                    ; vex_draw_shape: the path

vex_shp:        .res 2              ; vex_draw_shape parameters
vex_scx:        .res 2              ; centre x (signed 16-bit)
vex_scy:        .res 2              ; centre y (signed 16-bit)
vex_sang:       .res 1              ; rotation, 256 = full turn
vex_sscale:     .res 1              ; 0..127, 127 = 1.0
vex_scolor:     .res 1
ovx_mat_a:      .res 2              ; scale * cos
ovx_mat_b:      .res 2              ; scale * sin
ovx_mat_nb:     .res 2              ; -ovx_mat_b
ovx_nverts:     .res 1
ovx_spos:       .res 1
ovx_cur:        .res 1
ovx_srad:       .res 1              ; bounding radius on screen
ovx_bxl:        .res 2              ; bounding box: left, right, top, bottom
ovx_bxr:        .res 2
ovx_byt:        .res 2
ovx_byb:        .res 2
ovx_inside:     .res 1              ; $80 if the shape is entirely on screen
ovx_yh:         .res 1
ovx_trk_x0:     .res 1              ; ERASE_AUTO: the rectangle drawn so far this frame (empty:
ovx_trk_x1:     .res 1              ; x0 > x1), widened by vex_line_core and vex_draw_triangle
ovx_trk_y0:     .res 1
ovx_trk_y1:     .res 1

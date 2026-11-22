; Zero-page variables of the library (nearly all of the zero page the engine
; needs; other variables are in RAM). Included first so that every reference to
; them assembles as a zero-page access.

; The library's zero page is the EXTZP segment, which the linker configurations map to
; the upper zero page ($A9-$FF; cx16-asm.cfg and lib/c/cx16-ottervex.cfg both do), so
; that the low zero page stays free for the program and, in C, for cc65's runtime.
.macro VEX_ZP_SEGMENT
        .segment "EXTZP" : zeropage
.endmacro

VEX_ZP_SEGMENT
m1:         .res 1              ; smul8 operands and product
m2:         .res 1
plo:        .res 1
phi:        .res 1

lx0:        .res 2              ; draw_line endpoints (x 0..319, y 0..239)
ly0:        .res 1
lx1:        .res 2
ly1:        .res 1
lcolor:     .res 1              ; color index in both nibbles, e.g. $77

dxl:        .res 1              ; line_core: x1 - x0
ady:        .res 1              ; |y1 - y0|
ystep:      .res 1              ; ADDR_H increment for one row step (+/-160)
xhalf:      .res 1              ; x0 / 2
nib:        .res 1              ; ADDR1_H bank and nibble bits
minor:      .res 1
t:          .res 1
ln:         .res 1              ; records in the current buffer's line list
fl:         .res 1              ; first record not yet plotted
rs:         .res 1              ; plot_list: first record, end, color mask
re:         .res 1
plot_ret:   .res 2              ; where plot_run returns to
curbuf:     .res 1              ; the target: 0 or 1 = screen buffer, 2 = sprite
tgt_maxx:   .res 1              ; the target's largest x and y (its size - 1)
tgt_maxy:   .res 1
pent:       .res 2              ; entry point into the unrolled pixel run
trp:        .res 2              ; a triangle record
pptr:       .res 2              ; project: entry in the projection table
mptr:       .res 2              ; draw_mesh_wire: the face or edge being done

shp:        .res 2              ; draw_shape parameters
scx:        .res 2              ; centre x (signed 16-bit)
scy:        .res 2              ; centre y (signed 16-bit)
sang:       .res 1              ; rotation, 256 = full turn
sscale:     .res 1              ; 0..127, 127 = 1.0
scolor:     .res 1
mat_a:      .res 2              ; scale * cos
mat_b:      .res 2              ; scale * sin
mat_nb:     .res 2              ; -mat_b
nverts:     .res 1
spos:       .res 1
cur:        .res 1
srad:       .res 1              ; bounding radius on screen
bxl:        .res 2              ; bounding box: left, right, top, bottom
bxr:        .res 2
byt:        .res 2
byb:        .res 2
inside:     .res 1              ; $80 if the shape is entirely on screen
yh:         .res 1
trk_x0:     .res 1              ; ERASE_AUTO: the rectangle drawn so far this frame (empty:
trk_x1:     .res 1              ; x0 > x1), widened by line_core and draw_triangle
trk_y0:     .res 1
trk_y1:     .res 1

; Definitions shared by the library's modules: macros and constants that more than one
; module uses. (Each module's own macros and constants stay in it.)

; The library's zero page is the EXTZP segment, which the linker configurations map to
; the upper zero page ($A9-$FF; cx16-asm.cfg, lib/cx16-ottervex-asm.cfg and
; lib/c/cx16-ottervex.cfg all do), so that the low zero page stays free for the program
; and, in C, for cc65's runtime.
.macro VEX_ZP_SEGMENT
        .segment "EXTZP" : zeropage
.endmacro

; Vertex slots above the general ones (vertex.inc), reserved for particular routines.
LV0 = VSLOTS                    ; vex_draw_line's vertex slots
LV1 = VSLOTS + 1
TV0 = VSLOTS + 2                ; vex_draw_triangle_wire's vertex slots
NV0 = VSLOTS + 5                ; vex_draw_strip3d_wire's near-plane crossing points
NV1 = VSLOTS + 6
.assert NV1 < 256, error, "vertex slots must fit a byte (and a page)"

; vex_strip_area's body (strip.inc), also inlined in vex_draw_mesh_wire's face loop.
; STRIP_AREA_CORE: the area, with Y = vertex sva and X = vertex svb already loaded (the mesh loop
; has them in registers); leaves the top byte in A. Needs svb and svc in memory.
.macro STRIP_AREA_CORE
        bit FX_ACCUM_RESET
        sec                     ; [xb - xa, yc - ya]
        lda vex_vsxl,x
        sbc vex_vsxl,y
        sta FX_CACHE_L
        lda vex_vsxh,x
        sbc vex_vsxh,y
        sta FX_CACHE_M
        ldx vex_strip_svc
        sec
        lda vex_vsy,x
        sbc vex_vsy,y
        sta FX_CACHE_H
        lda vex_vsyh,x
        sbc vex_vsyh,y
        sta FX_CACHE_U
        bit FX_ACCUM
        sec                     ; [xc - xa, ya - yb]
        lda vex_vsxl,x
        sbc vex_vsxl,y
        sta FX_CACHE_L
        lda vex_vsxh,x
        sbc vex_vsxh,y
        sta FX_CACHE_M
        ldx vex_strip_svb
        sec
        lda vex_vsy,y
        sbc vex_vsy,x
        sta FX_CACHE_H
        lda vex_vsyh,y
        sbc vex_vsyh,x
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = area (32-bit)
        lda #<SCRATCH + 3
        sta VERA_ADDR_L
        lda VERA_DATA1          ; its top byte
.endmacro

; Errors returned by vex_init_video (vex_check_vram) and vex_target_sprite: carry set, A =
VEX_ERR_ALIGN   = 1             ; an address is not aligned as required
VEX_ERR_RANGE   = 2             ; a region runs past VRAM_LIMIT (or starts beyond VRAM)
VEX_ERR_OVERLAP = 3             ; two regions overlap
VEX_ERR_SIZE    = 4             ; a sprite size other than 32 or 64

VIS_WRITES = (SCREEN_W * BPP / 8 + 3) / 4
.if BPP = 8
PIXEL_FX = 0
PIXEL_INC = $10
ROW_INCP = $E0
ROW_INCM = $E8
.else
PIXEL_FX = FX_4BIT
PIXEL_INC = INC_PLUS_HALF
ROW_INCP = INC_PLUS160
ROW_INCM = INC_MINUS160
.endif

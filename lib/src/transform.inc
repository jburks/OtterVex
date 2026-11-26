; Object transform: a 3x3 matrix and a translation applied to a list of vertices,
; on the VERA multiplier's multiply-accumulate.
;
;   out = floor((M * v) / 256) + t      for every vertex v = (x, y, z)
;
; M is 8.8 fixed point (256 = 1.0), so a rotation's entries are -256..256, but any
; matrix works (scale, shear). The sums are accumulated by VERA (three products per
; output coordinate) and read back as bytes 1 and 2 of the 32-bit result, so there is
; no shifting or rounding in software: the result is the floor, which is a constant
; half-pixel bias on average, never a random error.
;
; Inputs: vex_xf_m (9 words, row-major: x' = m0 x + vex_m1 y + vex_m2 z, y' = m3..m5, z' = m6..m8),
; vex_xf_t (3 words), vex_xf_n (1..VSLOTS vertices), and vex_xf_src, which points at six byte
; arrays of vex_xf_n entries each, one after the other: x low, x high, y low, y high,
; z low, z high (16-bit signed, as in vex_strip_x/xh...). Output: six arrays, whose addresses
; are the six words of vex_xf_dst (x low, x high, y low, y high, z low, z high; unlike the
; source, each is a separate array), entries 0..xf_n-1. vex_xf_dst_strip sets vex_xf_dst to
; vex_strip_x/xh, vex_strip_y/yh, vex_strip_z/zh, ready for vex_draw_mesh_wire or vex_draw_strip3d_wire. The
; results must fit 16 bits signed.
;
; The routine patches the matrix, translation, source addresses and count into
; its own code as immediate operands and absolute addresses (the code is in RAM), so the
; inner loop does no addressing arithmetic: about 376 cycles per vertex.
;
; Per output row the products go (vertex coordinate, matrix element) into the FX
; cache, two accumulate and the third is the cache write that stores accumulator +
; product at SCRATCH. The row order is x, y, z; z, y, x; x, y, z, so the vertex
; coordinate left in the cache by one row starts the next.

.segment "BSS"
vex_xf_m:       .res 18             ; matrix, 9 words, row-major, 8.8
vex_xf_t:       .res 6              ; translation, 3 words
vex_xf_n:       .res 1              ; vertex count
vex_xf_src:     .res 2              ; the six source arrays (x lo, x hi, y lo, ...)
vex_xf_dst:     .res 12             ; the six output arrays (x lo, x hi, y lo, ...)
vex_xf_a:       .res 12             ; the source arrays' addresses
vex_xf_yaw:     .res 1              ; vex_xf_rotate: angles, 256 = a full turn
vex_xf_pitch:   .res 1
.segment "CODE"

; One coordinate into the cache's multiplicand: c = 0, 1, 2 for x, y, z. The source
; addresses are patched in: <tag>l and <tag>h label the two instructions.
.macro XF_VLOAD tag
.ident(.concat(tag, "l")):
        lda $FFFF,x
        sta FX_CACHE_L
.ident(.concat(tag, "h")):
        lda $FFFF,x
        sta FX_CACHE_M
.endmacro

; Matrix element k into the cache's multiplier (immediates, patched).
.macro XF_MELEM k
.ident(.concat("xml", .string(k))):
        lda #0
        sta FX_CACHE_H
.ident(.concat("xmh", .string(k))):
        lda #0
        sta FX_CACHE_U
.endmacro

; The row's result: translate bytes 1 and 2 of SCRATCH and store them.
.macro XF_OUT i
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        clc
.ident(.concat("xtl", .string(i))):
        adc #0
.ident(.concat("xol", .string(i))):
        sta $FFFF,x
        lda VERA_DATA1
.ident(.concat("xth", .string(i))):
        adc #0
.ident(.concat("xoh", .string(i))):
        sta $FFFF,x
.endmacro

.macro XF_PATCH_V tag, arr
        lda vex_xf_a + 2 * (arr)
        sta .ident(.concat(tag, "l")) + 1
        lda vex_xf_a + 2 * (arr) + 1
        sta .ident(.concat(tag, "l")) + 2
.endmacro
.macro XF_PATCH_VH tag, arr
        lda vex_xf_a + 2 * (arr)
        sta .ident(.concat(tag, "h")) + 1
        lda vex_xf_a + 2 * (arr) + 1
        sta .ident(.concat(tag, "h")) + 2
.endmacro

; The coordinate with source arrays lo = 2c, hi = 2c + 1
.macro XF_PATCH tag, c
        XF_PATCH_V tag, 2 * c
        XF_PATCH_VH tag, 2 * c + 1
.endmacro

.macro XF_PATCH_M k
        lda vex_xf_m + 2 * k
        sta .ident(.concat("xml", .string(k))) + 1
        lda vex_xf_m + 2 * k + 1
        sta .ident(.concat("xmh", .string(k))) + 1
.endmacro

.macro XF_PATCH_T i
        lda vex_xf_t + 2 * i
        sta .ident(.concat("xtl", .string(i))) + 1
        lda vex_xf_t + 2 * i + 1
        sta .ident(.concat("xth", .string(i))) + 1
        lda vex_xf_dst + 4 * i
        sta .ident(.concat("xol", .string(i))) + 1
        lda vex_xf_dst + 4 * i + 1
        sta .ident(.concat("xol", .string(i))) + 2
        lda vex_xf_dst + 4 * i + 2
        sta .ident(.concat("xoh", .string(i))) + 1
        lda vex_xf_dst + 4 * i + 3
        sta .ident(.concat("xoh", .string(i))) + 2
.endmacro

; vex_xf_dst_strip: the output goes to vex_strip_x/xh, vex_strip_y/yh, vex_strip_z/zh.
.proc vex_xf_dst_strip
        lda #<vex_strip_x
        sta vex_xf_dst
        lda #>vex_strip_x
        sta vex_xf_dst + 1
        lda #<vex_strip_xh
        sta vex_xf_dst + 2
        lda #>vex_strip_xh
        sta vex_xf_dst + 3
        lda #<vex_strip_y
        sta vex_xf_dst + 4
        lda #>vex_strip_y
        sta vex_xf_dst + 5
        lda #<vex_strip_yh
        sta vex_xf_dst + 6
        lda #>vex_strip_yh
        sta vex_xf_dst + 7
        lda #<vex_strip_z
        sta vex_xf_dst + 8
        lda #>vex_strip_z
        sta vex_xf_dst + 9
        lda #<vex_strip_zh
        sta vex_xf_dst + 10
        lda #>vex_strip_zh
        sta vex_xf_dst + 11
        rts
.endproc

.proc vex_transform
        lda vex_xf_n
        bne :+
        rts
:       sta xcount + 1

        ; The addresses of the six source arrays: vex_xf_src + k * n
        lda vex_xf_src
        sta vex_xf_a
        lda vex_xf_src + 1
        sta vex_xf_a + 1
        ldy #0
:       clc
        lda vex_xf_a,y
        adc vex_xf_n
        sta vex_xf_a + 2,y
        lda vex_xf_a + 1,y
        adc #0
        sta vex_xf_a + 3,y
        iny
        iny
        cpy #10
        bne :-

        ; Row 0 loads x, y, z; row 1 loads y, x (z is still in the cache); row 2 y, z.
        XF_PATCH "a0", 0
        XF_PATCH "a1", 1
        XF_PATCH "a2", 2
        XF_PATCH "b1", 1
        XF_PATCH "b2", 0
        XF_PATCH "c1", 1
        XF_PATCH "c2", 2
        XF_PATCH_M 0
        XF_PATCH_M 1
        XF_PATCH_M 2
        XF_PATCH_M 3
        XF_PATCH_M 4
        XF_PATCH_M 5
        XF_PATCH_M 6
        XF_PATCH_M 7
        XF_PATCH_M 8
        XF_PATCH_T 0
        XF_PATCH_T 1
        XF_PATCH_T 2


        jsr vex_mult_begin
        ldx #0
loop:
        ; x' = m0 x + vex_m1 y + vex_m2 z
        bit FX_ACCUM_RESET
        XF_VLOAD "a0"
        XF_MELEM 0
        lda FX_ACCUM
        XF_VLOAD "a1"
        XF_MELEM 1
        lda FX_ACCUM
        XF_VLOAD "a2"
        XF_MELEM 2
        stz VERA_DATA0
        XF_OUT 0

        ; y' = m5 z + m4 y + m3 x   (z is already in the cache)
        bit FX_ACCUM_RESET
        XF_MELEM 5
        lda FX_ACCUM
        XF_VLOAD "b1"
        XF_MELEM 4
        lda FX_ACCUM
        XF_VLOAD "b2"
        XF_MELEM 3
        stz VERA_DATA0
        XF_OUT 1

        ; z' = m6 x + m7 y + m8 z   (x is already in the cache)
        bit FX_ACCUM_RESET
        XF_MELEM 6
        lda FX_ACCUM
        XF_VLOAD "c1"
        XF_MELEM 7
        lda FX_ACCUM
        XF_VLOAD "c2"
        XF_MELEM 8
        stz VERA_DATA0
        XF_OUT 2
        inx
xcount: cpx #0
        beq done
        jmp loop
done:   rts
.endproc

; ---------------------------------------------------------------------------------
; vex_xf_rotate: vex_xf_m = the rotation "yaw about the vertical axis, then pitch", for
; vex_xf_yaw and vex_xf_pitch (256 = a full turn), as the demos do by hand:
;   x1 = x cos a + z sin a,    z1 = z cos a - x sin a
;   y2 = y cos b - z1 sin b,   z2 = y sin b + z1 cos b
; i.e. the rows  [ca, 0, sa],  [sa sb, cb, -ca sb],  [-sa cb, sb, ca cb]  in 8.8,
; from the 16-bit sine table, the products rounded. vex_xf_t is not touched. Four products on the VERA
; multiplier; about 900 cycles.
.segment "BSS"
vex_xf_xr_sa:      .res 2              ; sin and cos of yaw and pitch, 8.8
vex_xf_xr_ca:      .res 2
vex_xf_xr_sb:      .res 2
vex_xf_xr_cb:      .res 2
vex_xf_xr_a:       .res 2              ; xr_mul operands and result
vex_xf_xr_b:       .res 2
vex_xf_xr_r:       .res 2
.segment "CODE"

.proc vex_xf_rotate
        ldx vex_xf_yaw
        lda vex_tab_sin16lo,x
        sta vex_xf_xr_sa
        lda vex_tab_sin16hi,x
        sta vex_xf_xr_sa + 1
        txa
        clc
        adc #64
        tax
        lda vex_tab_sin16lo,x
        sta vex_xf_xr_ca
        lda vex_tab_sin16hi,x
        sta vex_xf_xr_ca + 1
        ldx vex_xf_pitch
        lda vex_tab_sin16lo,x
        sta vex_xf_xr_sb
        lda vex_tab_sin16hi,x
        sta vex_xf_xr_sb + 1
        txa
        clc
        adc #64
        tax
        lda vex_tab_sin16lo,x
        sta vex_xf_xr_cb
        lda vex_tab_sin16hi,x
        sta vex_xf_xr_cb + 1

        jsr vex_mult_begin
        ; row 0: [ca, 0, sa]
        lda vex_xf_xr_ca
        sta vex_xf_m + 0
        lda vex_xf_xr_ca + 1
        sta vex_xf_m + 1
        stz vex_xf_m + 2
        stz vex_xf_m + 3
        lda vex_xf_xr_sa
        sta vex_xf_m + 4
        lda vex_xf_xr_sa + 1
        sta vex_xf_m + 5
        ; row 1: [sa sb, cb, -ca sb]
        lda vex_xf_xr_sa
        sta vex_xf_xr_a
        lda vex_xf_xr_sa + 1
        sta vex_xf_xr_a + 1
        lda vex_xf_xr_sb
        sta vex_xf_xr_b
        lda vex_xf_xr_sb + 1
        sta vex_xf_xr_b + 1
        jsr xmul
        lda vex_xf_xr_r
        sta vex_xf_m + 6
        lda vex_xf_xr_r + 1
        sta vex_xf_m + 7
        lda vex_xf_xr_cb
        sta vex_xf_m + 8
        lda vex_xf_xr_cb + 1
        sta vex_xf_m + 9
        lda vex_xf_xr_ca
        sta vex_xf_xr_a
        lda vex_xf_xr_ca + 1
        sta vex_xf_xr_a + 1
        jsr xneg_a
        jsr xmul
        lda vex_xf_xr_r
        sta vex_xf_m + 10
        lda vex_xf_xr_r + 1
        sta vex_xf_m + 11
        ; row 2: [-sa cb, sb, ca cb]
        lda vex_xf_xr_sa
        sta vex_xf_xr_a
        lda vex_xf_xr_sa + 1
        sta vex_xf_xr_a + 1
        jsr xneg_a
        lda vex_xf_xr_cb
        sta vex_xf_xr_b
        lda vex_xf_xr_cb + 1
        sta vex_xf_xr_b + 1
        jsr xmul
        lda vex_xf_xr_r
        sta vex_xf_m + 12
        lda vex_xf_xr_r + 1
        sta vex_xf_m + 13
        lda vex_xf_xr_sb
        sta vex_xf_m + 14
        lda vex_xf_xr_sb + 1
        sta vex_xf_m + 15
        lda vex_xf_xr_ca
        sta vex_xf_xr_a
        lda vex_xf_xr_ca + 1
        sta vex_xf_xr_a + 1
        jsr xmul
        lda vex_xf_xr_r
        sta vex_xf_m + 16
        lda vex_xf_xr_r + 1
        sta vex_xf_m + 17
        rts

; vex_xf_xr_r = round(vex_xf_xr_a * vex_xf_xr_b / 256) (requires vex_mult_begin)
xmul:   bit FX_ACCUM_RESET
        lda vex_xf_xr_a
        sta FX_CACHE_L
        lda vex_xf_xr_a + 1
        sta FX_CACHE_M
        lda vex_xf_xr_b
        sta FX_CACHE_H
        lda vex_xf_xr_b + 1
        sta FX_CACHE_U
        stz VERA_DATA0
        lda #<SCRATCH
        sta VERA_ADDR_L
        lda VERA_DATA1          ; byte 0: bit 7 rounds
        asl a
        lda VERA_DATA1
        adc #0
        sta vex_xf_xr_r
        lda VERA_DATA1
        adc #0
        sta vex_xf_xr_r + 1
        rts

xneg_a: sec
        lda #0
        sbc vex_xf_xr_a
        sta vex_xf_xr_a
        lda #0
        sbc vex_xf_xr_a + 1
        sta vex_xf_xr_a + 1
        rts
.endproc

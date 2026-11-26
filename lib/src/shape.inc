; vex_draw_shape: 2D vector shapes (vertex list plus path), rotated, scaled and
; clipped.

; VCHECK: with A = the vertex's screen y high byte and X = its index, set
; von,x to 1 if the vertex is in the target (0 <= x <= vex_tgt_maxx, 0 <= y <= vex_tgt_maxy),
; else 0. Skipped when the whole shape is known to be on screen.
.macro VCHECK
        .local on, off, setv, vdone
        bit vex_inside
        bmi vdone
        ora #0
        bne off
        lda vex_tgt_maxy
        cmp vex_vsy,x
        bcc off
        lda vex_vsxh,x
        bne off
        lda vex_tgt_maxx
        cmp vex_vsxl,x
        bcc off
on:     lda #1
        bra setv
off:    lda #0
setv:   sta vex_von,x
vdone:
.endmacro

; vex_draw_shape: render the shape at shp, rotated by sang, scaled by sscale,
; centred at scx,scy, in scolor. Lines with an off-screen end are clipped; a
; shape whose bounding circle is entirely off screen is skipped outright, and
; one entirely on screen skips the per-vertex on-screen checks.
;
; Shape format:
;   .byte n, r                  number of vertices (<= MAXVERTS), bounding radius
;                               (>= the largest vertex distance from the origin)
;   .word x,y ...               n signed 16-bit vertex pairs, 127 units = 127 px at
;                               scale 127 (keep within -127..127)
;   .byte op ...                $80|i = move to vertex i, i = draw to vertex i, $FF = end
.proc vex_draw_shape
        ldy #1                  ; screen radius bound: (r * scale) >> 7, +2 covers
        lda (vex_shp),y         ; the transform's rounding. r is unsigned (up to 180 for
        pha                     ; a vertex at (127, 127)) but vex_smul7 is signed, so:
        and #$7F                ; ((r & 127) * scale) >> 7, both operands >= 0,
        ldy vex_sscale
        jsr vex_smul7
        sta vex_srad
        pla
        bpl :+
        lda vex_srad            ; + (128 * scale) >> 7 = scale when r >= 128 (exact:
        clc                     ; 128 * scale is a multiple of 128)
        adc vex_sscale
        sta vex_srad
:       lda vex_srad            ; at most 126 + 127 + 2 = 255: fits a byte
        clc
        adc #2
        sta vex_srad
        sec                     ; bounding box of the circle
        lda vex_scx
        sbc vex_srad
        sta vex_bxl
        lda vex_scx+1
        sbc #0
        sta vex_bxl+1
        clc
        lda vex_scx
        adc vex_srad
        sta vex_bxr
        lda vex_scx+1
        adc #0
        sta vex_bxr+1
        sec
        lda vex_scy
        sbc vex_srad
        sta vex_byt
        lda vex_scy+1
        sbc #0
        sta vex_byt+1
        clc
        lda vex_scy
        adc vex_srad
        sta vex_byb
        lda vex_scy+1
        adc #0
        sta vex_byb+1

        lda vex_bxr+1               ; entirely off screen?
        bmi culled              ; right < 0
        lda vex_byb+1
        bmi culled              ; bottom < 0
        lda vex_tgt_maxx
        cmp vex_bxl
        lda #0
        sbc vex_bxl+1
        bmi culled              ; left > vex_tgt_maxx
        lda vex_tgt_maxy
        cmp vex_byt
        lda #0
        sbc vex_byt+1
        bpl visible             ; top <= vex_tgt_maxy
culled: rts

visible:
        stz vex_inside              ; entirely on screen?
        lda vex_bxl+1
        ora vex_byt+1
        bmi partial             ; left or top < 0
        lda vex_tgt_maxx
        cmp vex_bxr
        lda #0
        sbc vex_bxr+1
        bmi partial             ; right > vex_tgt_maxx
        lda vex_tgt_maxy
        cmp vex_byb
        lda #0
        sbc vex_byb+1
        bmi partial             ; bottom > vex_tgt_maxy
        lda #$80
        sta vex_inside
partial:
        lda vex_scolor
        sta vex_lcolor

        ; Matrix = scale * (cos, sin) >> 6 as 16-bit values, so that each
        ; transformed coordinate is the multiplier result >> 8 (its middle bytes).
        lda vex_sang
        clc
        adc #64
        tax
        lda vex_sintab,x
        ldy vex_sscale
        jsr vex_smul8
        jsr vex_shr6
        sta vex_mat_a
        stx vex_mat_a+1
        ldx vex_sang
        lda vex_sintab,x
        ldy vex_sscale
        jsr vex_smul8
        jsr vex_shr6
        sta vex_mat_b
        stx vex_mat_b+1
        sec                     ; -b, so both coordinates are sums of products
        lda #0
        sbc vex_mat_b
        sta vex_mat_nb
        lda #0
        sbc vex_mat_b+1
        sta vex_mat_nb+1

        ; Transform: x' = (vx*a + vy*(-b)) >> 8, y' = (vx*b + vy*a) >> 8. Even
        ; vertices compute x' then y' and leave b in the cache's high half; odd
        ; vertices compute y' then x', starting from that b and leaving a. Either
        ; way the next vertex starts with the matrix value already in place.
        jsr vex_mult_begin
        ldy #0
        lda (vex_shp),y
        sta vex_nverts
        lda vex_mat_a               ; vertex 0 is even: start with a
        sta FX_CACHE_H
        lda vex_mat_a+1
        sta FX_CACHE_U
        ldy #2                  ; Y = offset of the vertex's x, X = vertex index
        ldx #0

veven:  bit FX_ACCUM_RESET
        lda (vex_shp),y             ; [vx, a]
        sta FX_CACHE_L
        iny
        lda (vex_shp),y
        sta FX_CACHE_M
        iny
        bit FX_ACCUM            ; accumulator = vx*a
        lda (vex_shp),y             ; [vy, -b]
        sta FX_CACHE_L
        iny
        lda (vex_shp),y
        sta FX_CACHE_M
        lda vex_mat_nb
        sta FX_CACHE_H
        lda vex_mat_nb+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = vx*a - vy*b
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L         ; re-latch ADDR1 after the write
        lda VERA_DATA1
        clc
        adc vex_scx
        sta vex_vsxl,x
        lda VERA_DATA1
        adc vex_scx+1
        sta vex_vsxh,x
        bit FX_ACCUM_RESET
        lda vex_mat_a               ; [vy, a]
        sta FX_CACHE_H
        lda vex_mat_a+1
        sta FX_CACHE_U
        bit FX_ACCUM            ; accumulator = vy*a
        dey
        dey
        dey
        lda (vex_shp),y             ; [vx, b]
        sta FX_CACHE_L
        iny
        lda (vex_shp),y
        sta FX_CACHE_M
        lda vex_mat_b
        sta FX_CACHE_H
        lda vex_mat_b+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = vy*a + vx*b
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        clc
        adc vex_scy
        sta vex_vsy,x
        lda VERA_DATA1
        adc vex_scy+1
        sta vex_vsyh,x
        VCHECK
        iny                     ; next vertex's x
        iny
        iny
        inx
        cpx vex_nverts
        bne :+
        jmp vend

:       bit FX_ACCUM_RESET
        lda (vex_shp),y             ; [vx, b]
        sta FX_CACHE_L
        iny
        lda (vex_shp),y
        sta FX_CACHE_M
        iny
        bit FX_ACCUM            ; accumulator = vx*b
        lda (vex_shp),y             ; [vy, a]
        sta FX_CACHE_L
        iny
        lda (vex_shp),y
        sta FX_CACHE_M
        lda vex_mat_a
        sta FX_CACHE_H
        lda vex_mat_a+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = vx*b + vy*a
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        clc
        adc vex_scy
        sta vex_vsy,x
        lda VERA_DATA1
        adc vex_scy+1
        sta vex_yh
        bit FX_ACCUM_RESET
        lda vex_mat_nb              ; [vy, -b]
        sta FX_CACHE_H
        lda vex_mat_nb+1
        sta FX_CACHE_U
        bit FX_ACCUM            ; accumulator = -vy*b
        dey
        dey
        dey
        lda (vex_shp),y             ; [vx, a]
        sta FX_CACHE_L
        iny
        lda (vex_shp),y
        sta FX_CACHE_M
        lda vex_mat_a
        sta FX_CACHE_H
        lda vex_mat_a+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = vx*a - vy*b
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        clc
        adc vex_scx
        sta vex_vsxl,x
        lda VERA_DATA1
        adc vex_scx+1
        sta vex_vsxh,x
        lda vex_yh
        sta vex_vsyh,x
        VCHECK
        iny
        iny
        iny
        inx
        cpx vex_nverts
        beq vend
        jmp veven
vend:   tya                     ; the path starts here: walk it through its own pointer,
        clc                     ; advanced a page whenever the offset wraps, so a shape
        adc vex_shp             ; may be longer than 256 bytes
        sta vex_mptr            ; (vex_draw_mesh_wire's pointer: free while drawing a shape)
        lda vex_shp+1
        adc #0
        sta vex_mptr+1
        stz vex_spos

        ; walk the path, adding lines to the list
ploop:  ldy vex_spos
        lda (vex_mptr),y
        iny
        sty vex_spos
        bne :+
        inc vex_mptr+1          ; 256 path bytes done: the next page
:       cmp #$FF
        beq done
        cmp #$80
        bcc draw
        and #$7F
        sta vex_cur
        bra ploop
draw:   tax
        ldy vex_cur
        stx vex_cur
        bit vex_inside
        bmi :+                  ; entirely on screen: every line is drawable
        lda vex_von,y
        and vex_von,x
        bne :+
        jsr vex_clip_line           ; at least one end off screen
        bra ploop
:       jsr vex_line_core
        bra ploop
done:   jmp vex_lines_flush
.endproc

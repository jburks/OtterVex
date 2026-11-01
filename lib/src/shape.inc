; draw_shape: 2D vector shapes (vertex list plus path), rotated, scaled and
; clipped.

; VCHECK: with A = the vertex's screen y high byte and X = its index, set
; von,x to 1 if the vertex is in the target (0 <= x <= tgt_maxx, 0 <= y <= tgt_maxy),
; else 0. Skipped when the whole shape is known to be on screen.
.macro VCHECK
        .local on, off, setv, vdone
        bit inside
        bmi vdone
        ora #0
        bne off
        lda tgt_maxy
        cmp vsy,x
        bcc off
        lda vsxh,x
        bne off
        lda tgt_maxx
        cmp vsxl,x
        bcc off
on:     lda #1
        bra setv
off:    lda #0
setv:   sta von,x
vdone:
.endmacro

; draw_shape: render the shape at shp, rotated by sang, scaled by sscale,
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
.proc draw_shape
        ldy #1                  ; screen radius bound: (r * scale) >> 7, +2 covers
        lda (shp),y             ; the transform's rounding
        ldy sscale
        jsr smul7
        clc
        adc #2
        sta srad
        sec                     ; bounding box of the circle
        lda scx
        sbc srad
        sta bxl
        lda scx+1
        sbc #0
        sta bxl+1
        clc
        lda scx
        adc srad
        sta bxr
        lda scx+1
        adc #0
        sta bxr+1
        sec
        lda scy
        sbc srad
        sta byt
        lda scy+1
        sbc #0
        sta byt+1
        clc
        lda scy
        adc srad
        sta byb
        lda scy+1
        adc #0
        sta byb+1

        lda bxr+1               ; entirely off screen?
        bmi culled              ; right < 0
        lda byb+1
        bmi culled              ; bottom < 0
        lda tgt_maxx
        cmp bxl
        lda #0
        sbc bxl+1
        bmi culled              ; left > tgt_maxx
        lda tgt_maxy
        cmp byt
        lda #0
        sbc byt+1
        bpl visible             ; top <= tgt_maxy
culled: rts

visible:
        stz inside              ; entirely on screen?
        lda bxl+1
        ora byt+1
        bmi partial             ; left or top < 0
        lda tgt_maxx
        cmp bxr
        lda #0
        sbc bxr+1
        bmi partial             ; right > tgt_maxx
        lda tgt_maxy
        cmp byb
        lda #0
        sbc byb+1
        bmi partial             ; bottom > tgt_maxy
        lda #$80
        sta inside
partial:
        lda scolor
        sta lcolor

        ; Matrix = scale * (cos, sin) >> 6 as 16-bit values, so that each
        ; transformed coordinate is the multiplier result >> 8 (its middle bytes).
        lda sang
        clc
        adc #64
        tax
        lda sintab,x
        ldy sscale
        jsr smul8
        jsr shr6
        sta mat_a
        stx mat_a+1
        ldx sang
        lda sintab,x
        ldy sscale
        jsr smul8
        jsr shr6
        sta mat_b
        stx mat_b+1
        sec                     ; -b, so both coordinates are sums of products
        lda #0
        sbc mat_b
        sta mat_nb
        lda #0
        sbc mat_b+1
        sta mat_nb+1

        ; Transform: x' = (vx*a + vy*(-b)) >> 8, y' = (vx*b + vy*a) >> 8. Even
        ; vertices compute x' then y' and leave b in the cache's high half; odd
        ; vertices compute y' then x', starting from that b and leaving a. Either
        ; way the next vertex starts with the matrix value already in place.
        jsr mult_begin
        ldy #0
        lda (shp),y
        sta nverts
        lda mat_a               ; vertex 0 is even: start with a
        sta FX_CACHE_H
        lda mat_a+1
        sta FX_CACHE_U
        ldy #2                  ; Y = offset of the vertex's x, X = vertex index
        ldx #0

veven:  bit FX_ACCUM_RESET
        lda (shp),y             ; [vx, a]
        sta FX_CACHE_L
        iny
        lda (shp),y
        sta FX_CACHE_M
        iny
        bit FX_ACCUM            ; accumulator = vx*a
        lda (shp),y             ; [vy, -b]
        sta FX_CACHE_L
        iny
        lda (shp),y
        sta FX_CACHE_M
        lda mat_nb
        sta FX_CACHE_H
        lda mat_nb+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = vx*a - vy*b
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L         ; re-latch ADDR1 after the write
        lda VERA_DATA1
        clc
        adc scx
        sta vsxl,x
        lda VERA_DATA1
        adc scx+1
        sta vsxh,x
        bit FX_ACCUM_RESET
        lda mat_a               ; [vy, a]
        sta FX_CACHE_H
        lda mat_a+1
        sta FX_CACHE_U
        bit FX_ACCUM            ; accumulator = vy*a
        dey
        dey
        dey
        lda (shp),y             ; [vx, b]
        sta FX_CACHE_L
        iny
        lda (shp),y
        sta FX_CACHE_M
        lda mat_b
        sta FX_CACHE_H
        lda mat_b+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = vy*a + vx*b
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        clc
        adc scy
        sta vsy,x
        lda VERA_DATA1
        adc scy+1
        sta vsyh,x
        VCHECK
        iny                     ; next vertex's x
        iny
        iny
        inx
        cpx nverts
        bne :+
        jmp vend

:       bit FX_ACCUM_RESET
        lda (shp),y             ; [vx, b]
        sta FX_CACHE_L
        iny
        lda (shp),y
        sta FX_CACHE_M
        iny
        bit FX_ACCUM            ; accumulator = vx*b
        lda (shp),y             ; [vy, a]
        sta FX_CACHE_L
        iny
        lda (shp),y
        sta FX_CACHE_M
        lda mat_a
        sta FX_CACHE_H
        lda mat_a+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = vx*b + vy*a
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        clc
        adc scy
        sta vsy,x
        lda VERA_DATA1
        adc scy+1
        sta yh
        bit FX_ACCUM_RESET
        lda mat_nb              ; [vy, -b]
        sta FX_CACHE_H
        lda mat_nb+1
        sta FX_CACHE_U
        bit FX_ACCUM            ; accumulator = -vy*b
        dey
        dey
        dey
        lda (shp),y             ; [vx, a]
        sta FX_CACHE_L
        iny
        lda (shp),y
        sta FX_CACHE_M
        lda mat_a
        sta FX_CACHE_H
        lda mat_a+1
        sta FX_CACHE_U
        stz VERA_DATA0          ; SCRATCH = vx*a - vy*b
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        clc
        adc scx
        sta vsxl,x
        lda VERA_DATA1
        adc scx+1
        sta vsxh,x
        lda yh
        sta vsyh,x
        VCHECK
        iny
        iny
        iny
        inx
        cpx nverts
        beq vend
        jmp veven
vend:   sty spos

        ; walk the path, adding lines to the list
ploop:  ldy spos
        lda (shp),y
        iny
        sty spos
        cmp #$FF
        beq done
        cmp #$80
        bcc draw
        and #$7F
        sta cur
        bra ploop
draw:   tax
        ldy cur
        stx cur
        bit inside
        bmi :+                  ; entirely on screen: every line is drawable
        lda von,y
        and von,x
        bne :+
        jsr clip_line           ; at least one end off screen
        bra ploop
:       jsr line_core
        bra ploop
done:   jmp lines_flush
.endproc

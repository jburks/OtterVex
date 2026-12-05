; Camera headlight (0,0,-256). In object space it is minus rotation row 2:
; dot(M*n, L) = dot(n, transpose(M)*L). Never rotate normals per edge.
.assert WIRE_NFACE > 0 .and WIRE_NFACE <= VEX_MAX_FACES, error, "Face lighting requires 1..254 faces"

.segment "BSS"
wire_light: .res 6

.segment "CODE"
wire_diffuse_map:
.repeat 128, I
        .byte 3 + (I * 12 / 127)
.endrepeat

.macro WIRE_DOT k
        lda WIRE_NORMALS + (2 * k) * WIRE_NFACE,x
        sta FX_CACHE_L
        lda WIRE_NORMALS + (2 * k + 1) * WIRE_NFACE,x
        sta FX_CACHE_M
.ident(.concat("light_lo", .string(k))):
        lda #0
        sta FX_CACHE_H
.ident(.concat("light_hi", .string(k))):
        lda #0
        sta FX_CACHE_U
.endmacro

.macro WIRE_PATCH_LIGHT k
        lda wire_light + 2 * k
        sta .ident(.concat("light_lo", .string(k))) + 1
        lda wire_light + 2 * k + 1
        sta .ident(.concat("light_hi", .string(k))) + 1
.endmacro

.proc light_wire_faces
        ldx #4
light:  sec
        lda #0
        sbc vex_xf_m+12,x
        sta wire_light,x
        lda #0
        sbc vex_xf_m+13,x
        sta wire_light+1,x
        dex
        dex
        bpl light
        WIRE_PATCH_LIGHT 0
        WIRE_PATCH_LIGHT 1
        WIRE_PATCH_LIGHT 2
        jsr vex_mult_begin
        ldx #WIRE_NFACE-1
face:   bit FX_ACCUM_RESET
        WIRE_DOT 0
        lda FX_ACCUM
        WIRE_DOT 1
        lda FX_ACCUM
        WIRE_DOT 2
        stz VERA_DATA0
        lda #1                  ; Byte 1 of the page-aligned multiplier scratch.
        sta VERA_ADDR_L
        lda VERA_DATA1
        tay
        lda VERA_DATA1
        bmi ambient
        bne maximum
        cpy #128
        bcs maximum
        lda wire_diffuse_map,y
        bra store
ambient:
        lda #3
        bra store
maximum:
        lda #15
store:  sta wire_face_shades,x
        dex
        cpx #$FF
        bne face
        rts
.endproc

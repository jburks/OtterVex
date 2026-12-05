; Demo policy: a radius-100 mesh at CAMZ uses shades 3..15, nearer is brighter.
; WIRE_HUE bits select R/G/B; default white. Palette 0 remains the erase color.
.ifndef WIRE_HUE
WIRE_HUE = 7
.endif
.assert WIRE_HUE > 0 .and WIRE_HUE < 8, error, "WIRE_HUE must select R/G/B bits (1..7)"

.segment "BSS"
.ifdef WIRE_LIT
wire_face_shades: .res VEX_MAX_FACES
.else
wire_shades: .res VEX_MAX_VERTS

.segment "RODATA"
.align 256
wire_depth_lo:
.repeat 512, Z
.if Z >= CAMZ + 100
        .byte 3
.elseif Z <= CAMZ - 100
        .byte 15
.else
        .byte .min(15, .max(3, 3 + ((CAMZ + 100 - Z) >> 4)))
.endif
.endrepeat
.endif

.segment "CODE"
wire_color_map:
.repeat 16, I
.if ::VEX_BPP = 4
        .byte .max(1, I)*17
.else
        .byte .max(1, I)
.endif
.endrepeat
wire_palette:
.repeat 16, I
        .byte ((I * ((WIRE_HUE & 2) <> 0)) << 4) | (I * ((WIRE_HUE & 4) <> 0))
        .byte I * ((WIRE_HUE & 1) <> 0)
.endrepeat

.proc init_wire_shading
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_CTRL
        stz VERA_CTRL
        lda #$FA
        sta VERA_ADDR_M
        stz VERA_ADDR_L
        lda #$11
        sta VERA_ADDR_H
        ldx #0
:       lda wire_palette,x
        sta VERA_DATA0
        inx
        cpx #32
        bne :-
        lda #DCSEL2
        sta VERA_CTRL
.if ::VEX_BPP = 4
        lda #FX_4BIT | FX_LINE
.else
        lda #FX_LINE
.endif
        sta FX_CTRL
        stz VERA_CTRL
.ifdef WIRE_LIT
        lda #<wire_face_shades
        sta vex_mesh_face_shade
        lda #>wire_face_shades
        sta vex_mesh_face_shade+1
        lda #<wire_color_map
        sta vex_mesh_face_shade_map
        lda #>wire_color_map
        sta vex_mesh_face_shade_map+1
.else
        lda #<wire_shades
        sta vex_mesh_shade
        lda #>wire_shades
        sta vex_mesh_shade+1
        lda #<wire_color_map
        sta vex_mesh_shade_map
        lda #>wire_color_map
        sta vex_mesh_shade_map+1
.endif
        rts
.endproc

.ifdef WIRE_LIT
.include "wire_lighting.inc"
.else
; X = vertex count; camera depths may be signed, or beyond the ramp.
.proc depth_wire_shades
        dex
vertex:
        ldy vex_strip_z,x
        lda vex_strip_zh,x
        bmi near
        beq low
        cmp #1
        bne far
        lda wire_depth_lo+256,y
        bra store
low:    lda wire_depth_lo,y
        bra store
near:   lda #15
        bra store
far:    lda #3
store:  sta wire_shades,x
        dex
        cpx #$FF
        bne vertex
        rts
.endproc
.endif

; Rotating OBJ spaceship: wireframe, or FILLED with material-colored 8bpp shading
; (the default 4bpp build retains neutral gray).
; Model attribution: Spaceship by Liz Reddington [CC-BY]
; Import the model with tools/obj_to_asm.py --prefix ship into build/spaceship.inc.
; The indexed filled build needs --normals --materials. Depth sorting and lighting are demo code,
; not a general filled-mesh API; the radius-100 model stays ahead of the near plane.
; The normal and GIF builds report their frame rate counters after 360 VSYNCs.

.include "vera.inc"
.include "ottervex.inc"
.ifdef WIRE_LIT
WIRE_SHADED = 1
.endif

.segment "CODE"
        jmp start
.ifdef INTERACTIVE
.include "spaceship_controls.inc"
.else
.include "system.inc"
.endif

.segment "RODATA"
.ifdef SPUTNIK
.include "sputnik.inc"
.assert ::VEX_BPP = 8, error, "Sputnik requires the 8bpp bitmap library"
.else
.include "spaceship.inc"
.endif
.ifdef FILLED
.if ::VEX_BPP = 8
.ifndef ship_material_palette
        .error "Reimport with --prefix ship --normals --materials for 8bpp"
.endif
.endif
.ifndef ship_normals
        .error "Reimport build/spaceship.inc with --prefix ship --normals for the filled demo"
.endif
.assert SHIP_NFACE <= VEX_MAX_VERTS, error, "The demo's single normal-transform batch supports at most 248 faces"
face_addr_lo:
.repeat SHIP_NFACE, I
        .byte <(ship_faces+3*I)
.endrepeat
face_addr_hi:
.repeat SHIP_NFACE, I
        .byte >(ship_faces+3*I)
.endrepeat
gray_palette:
.repeat 16, I
        .byte I*17, I
.endrepeat

.segment "ZEROPAGE"
face_ptr: .res 2

.segment "BSS"
face_i: .res 1
draw_i: .res 1
shade_tmp: .res 1
depth_sum: .res 2
.align 256
depth_lo: .res SHIP_NFACE
.align 256
depth_hi: .res SHIP_NFACE
.align 256
face_order: .res SHIP_NFACE
.align 256
face_temp: .res SHIP_NFACE
.align 256
buckets: .res 256
.align 256
normal_z: .res SHIP_NFACE
.align 256
normal_zh: .res SHIP_NFACE
.align 256
face_colors: .res SHIP_NFACE
.endif

CAMZ = 330
PITCH = 14
YAW_RATE = $00B6                ; one revolution in approximately 360 VSYNCs
.ifdef WIRE_LIT
.ifndef ship_normals
        .error "Reimport with --prefix ship --normals for face-lit wireframes"
.endif
WIRE_NFACE = SHIP_NFACE
WIRE_NORMALS = ship_normals
.endif
.ifdef WIRE_SHADED
.ifdef FILLED
        .error "WIRE_SHADED requires the wireframe demo"
.endif
.include "wire_shading.inc"
.endif

.segment "DATA"
phase_lo: .byte 0
phase_hi: .byte 0
.ifdef TARGET_CLIP
clip_tick: .byte 0
clip_leg: .byte 0
clip_x: .word 0
clip_y: .word 0

.segment "RODATA"
; Eight 64-VSYNC legs: center/left/center/right/center/top/center/bottom/center.
clip_dx: .byte <-6, 6, 6, <-6, 0, 0, 0, 0
clip_dy: .byte 0, 0, 0, 0, <-4, 4, 4, <-4
.endif

.segment "CODE"
.ifndef INTERACTIVE
.proc animate
        ldx elapsed
step:   clc
        lda phase_lo
        adc #<YAW_RATE
        sta phase_lo
        lda phase_hi
        adc #>YAW_RATE
        sta phase_hi
.ifdef TARGET_CLIP
        jsr advance_clip
.endif
        dex
        bne step
        rts
.endproc
.endif

.ifdef TARGET_CLIP
; Translate the model, not the target or the already projected screen slots.
; Radius 100 / CAMZ 330 still bound camera z safely inside the projection table.
.proc advance_clip
        ldy clip_leg
        lda clip_dx,y
        clc
        adc clip_x
        sta clip_x
        lda clip_dx,y
        bpl :+
        lda #$FF
        bra :++
:       lda #0
:       adc clip_x+1
        sta clip_x+1
        lda clip_dy,y
        clc
        adc clip_y
        sta clip_y
        lda clip_dy,y
        bpl :+
        lda #$FF
        bra :++
:       lda #0
:       adc clip_y+1
        sta clip_y+1
        inc clip_tick
        lda clip_tick
        cmp #64
        bne done
        stz clip_tick
        iny
        tya
        and #7
        sta clip_leg
done:   rts
.endproc
.endif

.proc draw_scene
.ifdef FILLED
        lda #VEX_ERASE_FILL     ; More than 32 visible triangles require a full clear anyway.
.else
        lda #VEX_ERASE_AUTO
.endif
        sta vex_erase_mode
.ifdef FILLED
        jsr set_shades
.endif
.ifdef INTERACTIVE
        jsr controls_matrix
.else
        lda phase_hi
        sta vex_xf_yaw
        lda #PITCH
        sta vex_xf_pitch
        jsr vex_xf_rotate
.endif
        stz vex_xf_t
        stz vex_xf_t+1
        stz vex_xf_t+2
        stz vex_xf_t+3
.ifdef TARGET_CLIP
        lda clip_x
        sta vex_xf_t
        lda clip_x+1
        sta vex_xf_t+1
        lda clip_y
        sta vex_xf_t+2
        lda clip_y+1
        sta vex_xf_t+3
.endif
        lda #<CAMZ
        sta vex_xf_t+4
        lda #>CAMZ
        sta vex_xf_t+5
        lda #SHIP_NVERT
        sta vex_xf_n
        lda #<ship_src
        sta vex_xf_src
        lda #>ship_src
        sta vex_xf_src+1
        jsr vex_xf_dst_strip
        jsr vex_transform
.ifdef WIRE_LIT
        jsr light_wire_faces
.elseif .defined(WIRE_SHADED)
        ldx #SHIP_NVERT
        jsr depth_wire_shades
.endif
.ifdef FILLED
        ldx #SHIP_NVERT
        jsr vex_project_verts
        jsr build_depth
        jsr sort_faces
        jsr light_faces
        jmp draw_faces
.else
        lda #SHIP_NVERT
        sta vex_mesh_nv
        lda #SHIP_NFACE
        sta vex_mesh_nf
        lda #<ship_faces
        sta vex_mesh_faces
        lda #>ship_faces
        sta vex_mesh_faces+1
        lda #<SHIP_NEDGE
        sta vex_mesh_ne
        lda #>SHIP_NEDGE
        sta vex_mesh_ne+1
        lda #<ship_edges
        sta vex_mesh_edges
        lda #>ship_edges
        sta vex_mesh_edges+1
        lda #$77
        sta vex_mesh_color
.ifdef WIRE_LIT
        jmp vex_draw_mesh_wire_face_shaded
.elseif .defined(WIRE_SHADED)
        jmp vex_draw_mesh_wire_shaded
.else
        jmp vex_draw_mesh_wire
.endif
.endif
.endproc

.ifdef FILLED
.proc set_shades
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_CTRL
        stz VERA_CTRL
        stz VERA_ADDR_L
        lda #$FA
        sta VERA_ADDR_M
        lda #$11               ; Palette $1FA00, increment 1.
        sta VERA_ADDR_H
.if ::VEX_BPP = 8
        lda #<ship_material_palette
        sta face_ptr
        lda #>ship_material_palette
        sta face_ptr+1
        ldy #0
copy:   lda (face_ptr),y
.ifndef SPUTNIK
        jsr boost_palette_byte
.endif
        sta VERA_DATA0
        inc face_ptr
        bne :+
        inc face_ptr+1
:       lda face_ptr
        cmp #<ship_material_palette_end
        bne copy
        lda face_ptr+1
        cmp #>ship_material_palette_end
        bne copy
.else
        ldx #0
:       lda gray_palette,x
        sta VERA_DATA0
        inx
        cpx #32
        bne :-
.endif
        rts
.endproc

.if ::VEX_BPP = 8
.ifndef SPUTNIK
.proc boost_palette_byte
        sta shade_tmp
        and #$0F
        asl
        cmp #16
        bcc :+
        lda #15
:       tax
        lda shade_tmp
        and #$F0
        asl
        bcc :+
        lda #$F0
:       sta shade_tmp
        txa
        ora shade_tmp
        rts
.endproc
.endif
.endif

.proc build_depth
        lda #<ship_faces
        sta face_ptr
        lda #>ship_faces
        sta face_ptr+1
        stz face_i
next:   stz depth_sum
        stz depth_sum+1
        ldy #0
vertex: lda (face_ptr),y
        tax
        clc
        lda depth_sum
        adc vex_strip_z,x
        sta depth_sum
        lda depth_sum+1
        adc vex_strip_zh,x
        sta depth_sum+1
        iny
        cpy #3
        bne vertex
        ldx face_i
        lda depth_sum
        sta depth_lo,x
        lda depth_sum+1
        sta depth_hi,x
        txa
        sta face_order,x
        clc
        lda face_ptr
        adc #3
        sta face_ptr
        bcc :+
        inc face_ptr+1
:       inc face_i
        lda face_i
        cmp #SHIP_NFACE
        bne next
        rts
.endproc

; Stable byte radix passes: summed camera depths are positive 16-bit keys.
; Prefix counts fit a byte because the mesh has fewer than 255 triangles.
.macro RADIX_PASS depth, source, destination
.local clear, count, prefix, scatter
        ldx #0
clear:  stz buckets,x
        inx
        bne clear
        ldx #0
count:  lda depth,x
        tay
        lda buckets,y
        inc a
        sta buckets,y
        inx
        cpx #SHIP_NFACE
        bne count
        lda #0
        ldx #0
prefix: clc
        adc buckets,x
        sta buckets,x
        inx
        bne prefix
        ldy #SHIP_NFACE-1
scatter:
        ldx source,y
        lda depth,x
        tax
        dec buckets,x
        lda buckets,x
        tax
        lda source,y
        sta destination,x
        dey
        cpy #$FF               ; Counts above 128 cannot use a BPL countdown.
        bne scatter
.endmacro

.proc sort_faces
        RADIX_PASS depth_lo, face_order, face_temp
        RADIX_PASS depth_hi, face_temp, face_order
        rts
.endproc

.proc light_faces
        ; Rotate unit normals without translation. Camera x/y are no longer needed;
        ; reuse those arrays, preserving camera z and all projected vertex slots.
        stz vex_xf_t
        stz vex_xf_t+1
        stz vex_xf_t+2
        stz vex_xf_t+3
        stz vex_xf_t+4
        stz vex_xf_t+5
        lda #SHIP_NFACE
        sta vex_xf_n
        lda #<ship_normals
        sta vex_xf_src
        lda #>ship_normals
        sta vex_xf_src+1
        lda #<normal_z
        sta vex_xf_dst+8
        lda #>normal_z
        sta vex_xf_dst+9
        lda #<normal_zh
        sta vex_xf_dst+10
        lda #>normal_zh
        sta vex_xf_dst+11
        jsr vex_transform
        ldx #0
next:   lda normal_zh,x
        bpl ambient
        sec
        lda #0
        sbc normal_z,x
        cmp #128
        bcc intensity
        lda #127
        bra intensity
ambient:
        lda #0
intensity:
        lsr a
        lsr a
        lsr a
        lsr a
        clc
.if ::VEX_BPP = 8
        adc ship_face_material,x
.else
        adc #8                 ; Ambient gray plus a camera-facing directional light.
        sta shade_tmp
        asl a
        asl a
        asl a
        asl a
        ora shade_tmp
.endif
        sta face_colors,x
        inx
        cpx #SHIP_NFACE
        bne next
        rts
.endproc

.proc draw_faces
        lda #SHIP_NFACE-1
        sta draw_i
next:   ldx draw_i             ; Painter's order: far triangles first.
        lda face_order,x
        tax
        lda face_colors,x
        sta vex_tcolor
        lda face_addr_lo,x
        sta face_ptr
        lda face_addr_hi,x
        sta face_ptr+1
        ldy #2
vertex: lda (face_ptr),y
        tax
        lda vex_vsxl,x
        sta vex_tx,y
        lda vex_vsxh,x
        sta vex_txh,y
        lda vex_vsy,x
        sta vex_ty,y
        lda vex_vsyh,x
        sta vex_tyh,y
        dey
        bpl vertex
        jsr vex_draw_triangle  ; The library culls back faces and clips to the window.
        dec draw_i
        lda draw_i
        cmp #$FF
        bne next
        rts
.endproc
.endif

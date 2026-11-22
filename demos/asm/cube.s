.setcpu "65C02"

VEX_SCREEN_W = 256
VEX_SCREEN_H = 200
.include "vera.inc"
.include "ottervex.inc"

GETIN = $FFE4
VERA_DC_VSTART = $9F2B         ; DCSEL = 1; not defined by OtterVeX's vera.inc.
VERA_DC_VSTOP = $9F2C
SPRITE_IMAGE0 = $14000
SPRITE_IMAGE1 = $14800
SPRITE_ATTR = $1FC08            ; Sprite 1; sprite 0 belongs to the mouse.
SPRITE_SIZE = 64
DISPLAY_W = 320
DISPLAY_H = 240
PATH_AMPLITUDE = 96

.segment "LOADADDR"
        .word $0801

.segment "EXEHDR"
        .word basic_end
        .word 10
        .byte $9E, "2061", 0
basic_end:
        .word 0

.segment "BSS"
phase_lo:       .res 3
phase_hi:       .res 3
last_vsync:     .res 1
elapsed:        .res 1
offset_x:       .res 1
old_vstart:     .res 1
old_vstop:      .res 1
saved_zp:       .res $57
saved_sprite:   .res 8
sprite_buffer:  .res 1
sprite_x:       .res 1
.ifdef CAPTURE_GIF
capture_frames: .res 2
.endif

.segment "CODE"
start:
.ifdef CAPTURE_GIF
        stz capture_frames
        stz capture_frames+1
.endif
        ldx #$56
:       lda $A9,x              ; OtterVeX shares this zero page with BASIC.
        sta saved_zp,x
        dex
        bpl :-
        ldx #2
:       stz phase_lo,x
        lda initial_phase,x
        sta phase_hi,x
        dex
        bpl :-
        jsr vex_save_state
        jsr sprite_address
        ldx #0
:       lda VERA_DATA0
        sta saved_sprite,x
        inx
        cpx #8
        bne :-
        lda #<(SPRITE_ATTR+6)
        sta VERA_ADDR_L
        stz VERA_DATA0
        stz sprite_buffer
        lda #DCSEL1
        sta VERA_CTRL
        lda VERA_DC_VSTART
        sta old_vstart
        lda VERA_DC_VSTOP
        sta old_vstop
        jsr vex_init_video
        lda #DCSEL1
        sta VERA_CTRL
        stz VERA_DC_HSTART
        lda #DISPLAY_W/2
        sta VERA_DC_HSTOP
        lda #0
        sta VERA_DC_VSTART
        lda #DISPLAY_H
        sta VERA_DC_VSTOP
        jsr vex_install_irq
        lda vex_frames
        sta last_vsync

frame:
        ldx sprite_buffer
        stz vex_spr_addr
        lda image_mid,x
        sta vex_spr_addr+1
        lda #^SPRITE_IMAGE0
        sta vex_spr_addr+2
        lda #SPRITE_SIZE
        sta vex_spr_size
        jsr vex_target_sprite
        jsr vex_clear_target
        jsr transform_cube
vertices_ready:
        jsr draw_faces
        jsr vex_target_screen
        jsr vex_wait_vsync
        jsr show_sprite
frame_shown:
.ifdef CAPTURE_GIF
        inc capture_frames
        bne :+
        inc capture_frames+1
:       lda capture_frames+1
        beq capture_start
        cmp #2
        bne capture_done
        lda capture_frames
        cmp #2
        bne capture_done
        stz $9FB5
        jmp quit
capture_start:
        lda capture_frames
        cmp #2
        bne capture_done
        lda #2
        sta $9FB5
capture_done:
.endif
        lda vex_frames
        tax
        sec
        sbc last_vsync
        stx last_vsync
        sta elapsed
        beq check_key
animate:
        ldx #2
:       clc
        lda phase_lo,x
        adc rate_lo,x
        sta phase_lo,x
        lda phase_hi,x
        adc rate_hi,x
        sta phase_hi,x
        dex
        bpl :-
        dec elapsed
        bne animate
check_key:
        jsr GETIN
        bne quit
        jmp frame

quit:
        lda #DCSEL1
        sta VERA_CTRL
        lda old_vstart
        sta VERA_DC_VSTART
        lda old_vstop
        sta VERA_DC_VSTOP
        jsr sprite_address
        ldx #0
:       lda saved_sprite,x
        sta VERA_DATA0
        inx
        cpx #8
        bne :-
        jsr vex_restore_state
        ldx #$56
:       lda saved_zp,x
        sta $A9,x
        dex
        bpl :-
finished:
        rts

sprite_address:
        lda #DCSEL2             ; Raw attributes must overwrite zero nibbles too.
        sta VERA_CTRL
        stz FX_CTRL
        stz VERA_CTRL
        lda #<SPRITE_ATTR
        sta VERA_ADDR_L
        lda #>SPRITE_ATTR
        sta VERA_ADDR_M
        lda #$11
        sta VERA_ADDR_H
        rts

show_sprite:
        lda offset_x
        clc
        adc #(DISPLAY_W - SPRITE_SIZE)/2
        sta sprite_x
        jsr sprite_address
        ldx sprite_buffer
        lda image_attr,x
        sta VERA_DATA0
        lda #(SPRITE_IMAGE0 >> 13) & $0F
        sta VERA_DATA0
        lda sprite_x
        sta VERA_DATA0
        stz VERA_DATA0
        lda #(DISPLAY_H - SPRITE_SIZE)/2
        sta VERA_DATA0
        stz VERA_DATA0
        lda #$0C                ; In front of both layers, without flipping.
        sta VERA_DATA0
        lda #$F0                ; 64x64, palette offset 0.
        sta VERA_DATA0
        lda VERA_DC_VIDEO
        ora #$40
        sta VERA_DC_VIDEO
        lda sprite_buffer
        eor #1
        sta sprite_buffer
        rts

transform_cube:
        ldx phase_hi+2
        lda vex_sintab,x
        ldy #PATH_AMPLITUDE
        jsr vex_smul7
        sta offset_x
        lda phase_hi            ; yaw then pitch, on the VERA multiplier (vex_transform)
        sta vex_xf_yaw
        lda phase_hi+1
        sta vex_xf_pitch
        jsr vex_xf_rotate
        stz vex_xf_t            ; translation (0, 0, 200): the camera distance
        stz vex_xf_t+1
        stz vex_xf_t+2
        stz vex_xf_t+3
        lda #200
        sta vex_xf_t+4
        stz vex_xf_t+5
        lda #8
        sta vex_xf_n
        lda #<xf_source
        sta vex_xf_src
        lda #>xf_source
        sta vex_xf_src+1
        jsr vex_xf_dst_strip
        jsr vex_transform       ; camera space into vex_strip_x/y/z
        ldx #8                ; and all of them projected at once into the vertex slots
        jmp vex_project_verts

draw_faces:                     ; every face from the projected vertex pool (the slots)
        lda #6
        sta vex_istrip_n
        lda #<face_sizes
        sta vex_istrip_sizes
        lda #>face_sizes
        sta vex_istrip_sizes+1
        lda #<face_strips
        sta vex_istrip_index
        lda #>face_strips
        sta vex_istrip_index+1
        lda #<face_colors
        sta vex_istrip_colors
        lda #>face_colors
        sta vex_istrip_colors+1
        jmp vex_draw_strips_indexed

.segment "RODATA"
image_mid:     .byte >SPRITE_IMAGE0, >SPRITE_IMAGE1
image_attr:    .byte <(SPRITE_IMAGE0 >> 5), <(SPRITE_IMAGE1 >> 5)
initial_phase: .byte 24, 40, 0
rate_lo:       .lobytes $0091, $006B, $0080
rate_hi:       .hibytes $0091, $006B, $0080
; The vertices: x, y, z
.define VX_LIST -16, 16, 16, -16, -16, 16, 16, -16
.define VY_LIST -16, -16, 16, 16, -16, -16, 16, 16
.define VZ_LIST -16, -16, -16, -16, 16, 16, 16, 16
; ... as vex_transform reads them: six arrays, x/y/z low bytes then high bytes
xf_source:
        .lobytes VX_LIST
        .hibytes VX_LIST
        .lobytes VY_LIST
        .hibytes VY_LIST
        .lobytes VZ_LIST
        .hibytes VZ_LIST
; Four vertices per face: two outward-wound triangles with the odd swap.
face_strips:
        .byte 0, 3, 1, 2       ; near
        .byte 4, 5, 7, 6       ; far
        .byte 0, 4, 3, 7       ; left
        .byte 1, 2, 5, 6       ; right
        .byte 0, 1, 4, 5       ; top
        .byte 3, 7, 2, 6       ; bottom
face_sizes:    .byte 4, 4, 4, 4, 4, 4
face_colors:
        .byte $99, $CC, $AA, $88, $BB, $77

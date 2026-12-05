.setcpu "65C02"

VEX_SCREEN_W = 256
VEX_SCREEN_H = 200
.include "vera.inc"
.include "ottervex.inc"

GETIN = $FFE4
VERA_DC_VSTART = $9F2B
VERA_DC_VSTOP = $9F2C
VERA_L0_HSCROLL_L = $9F30
GRID_MAP = $00000
GRID_TILE = $01000
GRID_PALETTE = $1FA1C          ; Colors 14 and 15; sphere uses 9 and 13.
SPRITE_IMAGE0 = $14000
SPRITE_IMAGE1 = $14800
SPRITE_ATTR = $1FC08            ; Sprite 1; sprite 0 belongs to the mouse.
SPRITE_SIZE = 64
; The drop shadow: sprite 2 (drawn behind sprite 1 at the same depth), a fixed disc of the
; sphere's size in a one-pixel checkerboard of black, offset up and to the right (the light
; is behind the observer, to the left and a little below), so a crescent shows past the ball.
SHADOW_IMAGE = $15000
SHADOW_ATTR = $1FC10
SHADOW_PALETTE = $1FA22         ; Entry 17: colour 1 at palette offset 1.
SHADOW_COLOR = $000             ; $RGB
SHADOW_RADIUS = 28
SHADOW_DX = 6
SHADOW_DY = -4
SHADOW_LIMIT = 4*SHADOW_RADIUS*SHADOW_RADIUS + 1    ; inside: (2x-63)^2 + (2y-63)^2 < this
DISPLAY_W = 320
DISPLAY_H = 240
BALL_RADIUS = 28
LEFT_WALL = BALL_RADIUS
RIGHT_WALL = DISPLAY_W - 1 - BALL_RADIUS
FLOOR_Y = DISPLAY_H - 1 - BALL_RADIUS - 32
PEAK_Y = 47
HORIZONTAL_SPEED = $0140        ; 8.8 fixed point: 1.25 pixels per VSYNC.
BOUNCE_PERIOD = 114
RINGS = 6                       ; latitude rings between the poles
RING_SIZE = 10                   ; vertices in each ring
VERTEX_COUNT = 2 + RINGS*RING_SIZE
FACE_COUNT = (RINGS+1)*RING_SIZE

.segment "LOADADDR"
        .word $0801

.segment "EXEHDR"
        .word basic_end
        .word 10
        .byte $9E, "2061", 0
basic_end:
        .word 0

.segment "BSS"
phase_lo:       .res 2
phase_hi:       .res 2
spin_lo:        .res 2
spin_hi:        .res 2
ball_x:         .res 2
ball_y:         .res 1
moving_left:    .res 1
bounce_phase:   .res 1
ball_x_frac:    .res 1
last_vsync:     .res 1
elapsed:        .res 1
old_vstart:     .res 1
old_vstop:      .res 1
old_mapbase:    .res 1
old_scroll:     .res 4
saved_zp:       .res $57
saved_sprite:   .res 16         ; Sprites 1 and 2.
saved_shadow_pal: .res 2
shadow_y:       .res 1
shadow_sum:     .res 1
shadow_left:    .res 1
sprite_buffer:  .res 1
sprite_x:       .res 2
sprite_y:       .res 2

.segment "RODATA"
.include "background.inc"

.segment "CODE"
start:
        ldx #$56
:       lda $A9,x              ; OtterVeX shares this zero page with BASIC.
        sta saved_zp,x
        dex
        bpl :-
        ldx #1
:       stz phase_lo,x
        lda initial_phase,x
        sta phase_hi,x
        lda rate_lo,x
        sta spin_lo,x
        lda rate_hi,x
        sta spin_hi,x
        dex
        bpl :-
        lda #< (DISPLAY_W/2)
        sta ball_x
        stz ball_x+1
        stz ball_x_frac
        stz moving_left
        lda #BOUNCE_PERIOD/2
        sta bounce_phase
        tax
        lda bounce_y,x
        sta ball_y
        jsr vex_save_state
        stz VERA_CTRL
        lda VERA_L0_MAPBASE
        sta old_mapbase
        ldx #3
:       lda VERA_L0_HSCROLL_L,x
        sta old_scroll,x
        dex
        bpl :-
        jsr sprite_address
        ldx #0
:       lda VERA_DATA0
        sta saved_sprite,x
        inx
        cpx #16
        bne :-
        lda #<(SPRITE_ATTR+6)
        sta VERA_ADDR_L
        stz VERA_DATA0
        lda #<(SHADOW_ATTR+6)
        sta VERA_ADDR_L
        stz VERA_DATA0
        jsr shadow_palette_address
        lda VERA_DATA0
        sta saved_shadow_pal
        lda VERA_DATA0
        sta saved_shadow_pal+1
        stz sprite_buffer
        lda #DCSEL1
        sta VERA_CTRL
        lda VERA_DC_VSTART
        sta old_vstart
        lda VERA_DC_VSTOP
        sta old_vstop
        jsr vex_init_video
        jsr init_background
        jsr init_shadow
        lda #DCSEL1
        sta VERA_CTRL
        stz VERA_DC_HSTART
        lda #DISPLAY_W/2
        sta VERA_DC_HSTOP
        stz VERA_DC_VSTART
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
        jsr transform_sphere
vertices_ready:
        jsr draw_faces
        jsr vex_target_screen
        jsr vex_wait_vsync
        jsr show_sprite
frame_shown:
        lda vex_frames
        tax
        sec
        sbc last_vsync
        stx last_vsync
        sta elapsed
        beq check_key
animate:
        jsr advance_motion
        ldx #1
:       clc
        lda phase_lo,x
        adc spin_lo,x
        sta phase_lo,x
        lda phase_hi,x
        adc spin_hi,x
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
        cpx #16
        bne :-
        jsr shadow_palette_address
        lda saved_shadow_pal
        sta VERA_DATA0
        lda saved_shadow_pal+1
        sta VERA_DATA0
        lda old_mapbase
        sta VERA_L0_MAPBASE
        ldx #3
:       lda old_scroll,x
        sta VERA_L0_HSCROLL_L,x
        dex
        bpl :-
        jsr vex_restore_state
        ldx #$56
:       lda saved_zp,x
        sta $A9,x
        dex
        bpl :-
finished:
        rts

init_background:
        lda #DCSEL2
        sta VERA_CTRL
        stz FX_CTRL
        stz VERA_CTRL
        lda #<GRID_MAP
        sta VERA_ADDR_L
        lda #>GRID_MAP
        sta VERA_ADDR_M
        lda #$10
        sta VERA_ADDR_H
.repeat 8, P
        ldx #0
:       lda background_map+P*256,x
        sta VERA_DATA0
        inx
        bne :-
.endrepeat
        lda #<GRID_TILE
        sta VERA_ADDR_L
        lda #>GRID_TILE
        sta VERA_ADDR_M
.repeat (background_tiles_end-background_tiles)/256, P
        ldx #0
:       lda background_tiles+P*256,x
        sta VERA_DATA0
        inx
        bne :-
.endrepeat
        lda #<GRID_PALETTE
        sta VERA_ADDR_L
        lda #>GRID_PALETTE
        sta VERA_ADDR_M
        lda #$11
        sta VERA_ADDR_H
        ldx #0
:       lda grid_palette,x
        sta VERA_DATA0
        inx
        cpx #4
        bne :-
        lda #$02                ; 4bpp tiles, 32x32 map.
        sta VERA_L0_CONFIG
        lda #GRID_MAP >> 9
        sta VERA_L0_MAPBASE
        lda #(GRID_TILE >> 9) | $03
        sta VERA_L0_TILEBASE     ; 16x16 tile dimensions.
        ldx #3
:       stz VERA_L0_HSCROLL_L,x
        dex
        bpl :-
        rts

; The shadow's colour and its 64x64 4bpp image: pixel (x, y) is colour 1 when it lies inside
; the disc and x+y is odd (a checkerboard, so half the background shows through), else 0.
init_shadow:
        jsr shadow_palette_address
        lda #<SHADOW_COLOR      ; $GB, then $0R
        sta VERA_DATA0
        lda #>SHADOW_COLOR
        sta VERA_DATA0
        lda #<SHADOW_IMAGE      ; FX is off (init_background)
        sta VERA_ADDR_L
        lda #>SHADOW_IMAGE
        sta VERA_ADDR_M
        lda #$10 | ^SHADOW_IMAGE
        sta VERA_ADDR_H
        stz shadow_y
@row:   ldx #0
@pair:  jsr shadow_pixel        ; two pixels a byte, the left one in the high nibble
        asl
        asl
        asl
        asl
        sta shadow_left
        inx
        jsr shadow_pixel
        ora shadow_left
        sta VERA_DATA0
        inx
        cpx #SPRITE_SIZE
        bne @pair
        inc shadow_y
        lda shadow_y
        cmp #SPRITE_SIZE
        bne @row
        rts

shadow_pixel:                   ; X = x, shadow_y = y -> A = 1 or 0 (keeps X)
        txa
        eor shadow_y
        lsr
        bcc @clear              ; x+y even
        ldy shadow_y
        clc
        lda shadow_sq_lo,x
        adc shadow_sq_lo,y
        sta shadow_sum
        lda shadow_sq_hi,x
        adc shadow_sq_hi,y
        tay
        lda shadow_sum
        cmp #<SHADOW_LIMIT
        tya
        sbc #>SHADOW_LIMIT
        bcs @clear
        lda #1
        rts
@clear: lda #0
        rts

shadow_palette_address:
        stz VERA_CTRL
        lda #<SHADOW_PALETTE
        sta VERA_ADDR_L
        lda #>SHADOW_PALETTE
        sta VERA_ADDR_M
        lda #$10 | ^SHADOW_PALETTE
        sta VERA_ADDR_H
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
        sec
        lda ball_x
        sbc #SPRITE_SIZE/2
        sta sprite_x
        lda ball_x+1
        sbc #0
        and #3                  ; VERA positions wrap at 1024, allowing negatives.
        sta sprite_x+1
        sec
        lda ball_y
        sbc #SPRITE_SIZE/2
        sta sprite_y
        lda #0
        sbc #0
        and #3
        sta sprite_y+1
        jsr sprite_address
        ldx sprite_buffer
        lda image_attr,x
        sta VERA_DATA0
        lda #(SPRITE_IMAGE0 >> 13) & $0F
        sta VERA_DATA0
        lda sprite_x
        sta VERA_DATA0
        lda sprite_x+1
        sta VERA_DATA0
        lda sprite_y
        sta VERA_DATA0
        lda sprite_y+1
        sta VERA_DATA0
        lda #$0C
        sta VERA_DATA0
        lda #$F0                ; 64x64, palette offset 0.
        sta VERA_DATA0
        lda #<(SHADOW_IMAGE >> 5)       ; Sprite 2 follows: the shadow.
        sta VERA_DATA0
        lda #(SHADOW_IMAGE >> 13) & $0F
        sta VERA_DATA0
        clc
        lda sprite_x
        adc #<SHADOW_DX
        sta VERA_DATA0
        lda sprite_x+1
        adc #>SHADOW_DX
        and #3
        sta VERA_DATA0
        clc
        lda sprite_y
        adc #<SHADOW_DY
        sta VERA_DATA0
        lda sprite_y+1
        adc #>SHADOW_DY
        and #3
        sta VERA_DATA0
        lda #$0C                ; Same depth as the sphere, which wins (lower index).
        sta VERA_DATA0
        lda #$F1                ; 64x64, palette offset 1.
        sta VERA_DATA0
        lda VERA_DC_VIDEO
        ora #$40
        sta VERA_DC_VIDEO
        lda sprite_buffer
        eor #1
        sta sprite_buffer
        rts

advance_motion:
        lda moving_left
        bne move_left
        clc
        lda ball_x_frac
        adc #<HORIZONTAL_SPEED
        sta ball_x_frac
        lda ball_x
        adc #>HORIZONTAL_SPEED
        sta ball_x
        lda ball_x+1
        adc #0
        sta ball_x+1
        cmp #>RIGHT_WALL
        bcc vertical_move
        bne hit_right
        lda ball_x
        cmp #<RIGHT_WALL
        bcc vertical_move
hit_right:
        sec                     ; Reflect overshoot instead of losing speed.
        lda #0
        sbc ball_x_frac
        sta ball_x_frac
        lda #<(2*RIGHT_WALL)
        sbc ball_x
        sta ball_x
        lda #>(2*RIGHT_WALL)
        sbc ball_x+1
        sta ball_x+1
        lda #1
        sta moving_left
        jsr reverse_spin
        bra vertical_move
move_left:
        sec
        lda ball_x_frac
        sbc #<HORIZONTAL_SPEED
        sta ball_x_frac
        lda ball_x
        sbc #>HORIZONTAL_SPEED
        sta ball_x
        lda ball_x+1
        sbc #0
        sta ball_x+1
        bne vertical_move
        lda ball_x
        cmp #LEFT_WALL
        bcc hit_left
        bne vertical_move
        lda ball_x_frac
        bne vertical_move
hit_left:
        sec
        lda #0
        sbc ball_x_frac
        sta ball_x_frac
        lda #2*LEFT_WALL
        sbc ball_x
        sta ball_x
        lda #0
        sbc ball_x+1
        sta ball_x+1
        stz moving_left
        jsr reverse_spin
vertical_move:
        inc bounce_phase
        lda bounce_phase
        cmp #BOUNCE_PERIOD
        bne :+
        stz bounce_phase
:       ldx bounce_phase
        lda bounce_y,x
        sta ball_y
        rts

reverse_spin:
        sec
        lda #0
        sbc spin_lo
        sta spin_lo
        lda #0
        sbc spin_hi
        sta spin_hi
        rts

transform_sphere:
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
        lda #VERTEX_COUNT
        sta vex_xf_n
        lda #<xf_source
        sta vex_xf_src
        lda #>xf_source
        sta vex_xf_src+1
        jsr vex_xf_dst_strip
        jsr vex_transform       ; camera space into vex_strip_x/y/z
        ldx #VERTEX_COUNT                ; and all of them projected at once into the vertex slots
        jmp vex_project_verts

draw_faces:                     ; every face from the projected vertex pool (the slots), in two
        ldx #0                  ; calls (northern and southern halves): one call takes at most
        jsr draw_half           ; 256 strip indices
        ldx #1
draw_half:                      ; X = 0 or 1
        lda half_faces,x
        sta vex_istrip_n
        lda half_sizes_lo,x
        sta vex_istrip_sizes
        lda half_sizes_hi,x
        sta vex_istrip_sizes+1
        lda half_strips_lo,x
        sta vex_istrip_index
        lda half_strips_hi,x
        sta vex_istrip_index+1
        lda half_colors_lo,x
        sta vex_istrip_colors
        lda half_colors_hi,x
        sta vex_istrip_colors+1
        jmp vex_draw_strips_indexed

.segment "RODATA"
grid_palette: .byte $CC, $0C, $1A, $0B  ; Light gray $CCC, magenta $B1A.
; (2i-63)^2 for i = 0..63: twice the distance from the image centre, squared
shadow_sq_lo:
.repeat SPRITE_SIZE, I
        .byte <((2*I-63)*(2*I-63))
.endrepeat
shadow_sq_hi:
.repeat SPRITE_SIZE, I
        .byte >((2*I-63)*(2*I-63))
.endrepeat
image_mid:     .byte >SPRITE_IMAGE0, >SPRITE_IMAGE1
image_attr:    .byte <(SPRITE_IMAGE0 >> 5), <(SPRITE_IMAGE1 >> 5)
initial_phase: .byte 24, 40
rate_lo:       .lobytes $00A7, $007B
rate_hi:       .hibytes $00A7, $007B

; Normalize the height to keep the apex exact with a whole-VSYNC period.
bounce_y:
.repeat BOUNCE_PERIOD, T
        .byte FLOOR_Y - (4*(FLOOR_Y-PEAK_Y)*T*(BOUNCE_PERIOD-T))/(BOUNCE_PERIOD*BOUNCE_PERIOD)
.endrepeat

; North pole, the latitude rings (-64.2857, -38.5714, -12.8571, 12.8571, 38.5714, 64.2857 degrees), then south pole; radius 28 (the
; largest whose projection stays inside the 64x64 sprite at every rotation, allowing for rounding).
; The vertices: x, y, z
.define VX_LIST 0, 12, 10, 4, -4, -10, -12, -10, -4, 4, 10, 22, 18, 7, -7, -18, -22, -18, -7, 7, 18, 27, 22, 8, -8, -22, -27, -22, -8, 8, 22, 27, 22, 8, -8, -22, -27, -22, -8, 8, 22, 22, 18, 7, -7, -18, -22, -18, -7, 7, 18, 12, 10, 4, -4, -10, -12, -10, -4, 4, 10, 0
.define VY_LIST -28, -25, -25, -25, -25, -25, -25, -25, -25, -25, -25, -17, -17, -17, -17, -17, -17, -17, -17, -17, -17, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 25, 25, 25, 25, 25, 25, 25, 25, 25, 25, 28
.define VZ_LIST 0, 0, 7, 12, 12, 7, 0, -7, -12, -12, -7, 0, 13, 21, 21, 13, 0, -13, -21, -21, -13, 0, 16, 26, 26, 16, 0, -16, -26, -26, -16, 0, 16, 26, 26, 16, 0, -16, -26, -26, -16, 0, 13, 21, 21, 13, 0, -13, -21, -21, -13, 0, 7, 12, 12, 7, 0, -7, -12, -12, -7, 0
; ... as vex_transform reads them: six arrays, x/y/z low bytes then high bytes
xf_source:
        .lobytes VX_LIST
        .hibytes VX_LIST
        .lobytes VY_LIST
        .hibytes VY_LIST
        .lobytes VZ_LIST
        .hibytes VZ_LIST
; One strip per checker: polar triangles and outward-wound middle quads.
face_strips:
.repeat RING_SIZE, I
        .byte 0, 1+I, 1+((I+1) .mod RING_SIZE)
.endrepeat
.repeat RINGS-1, B
    .repeat RING_SIZE, I
        .byte 1+RING_SIZE*B+I, 1+RING_SIZE*(B+1)+I
        .byte 1+RING_SIZE*B+((I+1) .mod RING_SIZE), 1+RING_SIZE*(B+1)+((I+1) .mod RING_SIZE)
    .endrepeat
.endrepeat
.repeat RING_SIZE, I
        .byte 1+RING_SIZE*(RINGS-1)+I, VERTEX_COUNT-1, 1+RING_SIZE*(RINGS-1)+((I+1) .mod RING_SIZE)
.endrepeat
face_strips_end:
; The two halves, split between bands: the northern cap and NORTH_BANDS bands of quads, then
; the rest (with an even RINGS, the southern half has one band more)
NORTH_BANDS = (RINGS-1)/2
NORTH_FACES = RING_SIZE*(1+NORTH_BANDS)
HALF_STRIPS = 3*RING_SIZE + 4*RING_SIZE*NORTH_BANDS
.assert RING_SIZE .mod 2 = 0, error, "RING_SIZE must be even (the checkerboard wraps around)"
.assert HALF_STRIPS <= 256 && face_strips_end-face_strips-HALF_STRIPS <= 256, error, "a half has more than 256 strip indices"
half_faces:     .byte NORTH_FACES, FACE_COUNT-NORTH_FACES
half_strips_lo: .lobytes face_strips, face_strips+HALF_STRIPS
half_strips_hi: .hibytes face_strips, face_strips+HALF_STRIPS
half_sizes_lo:  .lobytes face_sizes, face_sizes+NORTH_FACES
half_sizes_hi:  .hibytes face_sizes, face_sizes+NORTH_FACES
half_colors_lo: .lobytes face_colors, face_colors+NORTH_FACES
half_colors_hi: .hibytes face_colors, face_colors+NORTH_FACES
face_sizes:                     ; triangles at the poles, quads between the rings
.repeat FACE_COUNT, F
        .byte 4 - (F < RING_SIZE) - (F >= FACE_COUNT-RING_SIZE)
.endrepeat
face_colors:                    ; a checkerboard: alternate along each band and from band to band
.repeat FACE_COUNT, F
        .byte $99 + ($DD-$99) * (((F / RING_SIZE) + F) & 1)
.endrepeat

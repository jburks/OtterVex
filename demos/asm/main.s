; Vector engine demo for Commander X16 / OtterX.
;
; 320x240 4bpp bitmap on layer 0, double buffered at VRAM $00000 and $0A000,
; shown through a centred SCREEN_W x 240 window (black bars at the sides).
; Each frame: erase the back buffer, draw the scene with VERA FX, then flip on
; VSYNC (system.inc). Animation advances by the number of VSYNCs elapsed, so it
; keeps its speed if a frame takes longer than 1/60 s. Press any key to exit.

.include "vera.inc"
.include "ottervex.inc"

.segment "CODE"
        jmp start               ; (system.inc: the frame loop)

.include "system.inc"

NRINGS  = 7

.segment "ZEROPAGE"
ring:       .res 1              ; scene drawing state
ringz:      .res 1
far:        .res 1
oi:         .res 1
orx:        .res 1              ; crystal orbit radii
ory:        .res 1
t1:         .res 1
t2:         .res 1

.segment "CODE"

; --- scene ------------------------------------------------------------------
;
; Motion is driven by 16-bit phase accumulators: every VSYNC adds a rate, and the
; high byte is used as an angle into the sine table. The rates are unrelated odd
; values, so the combined motion takes a long time to repeat.

NOBJ    = 6                     ; free-flying objects
CX      = VEX_SCREEN_W / 2          ; screen centre
CY      = VEX_SCREEN_H / 2

.assert (320 - VEX_SCREEN_W) .mod 4 = 0, error, "SCREEN_W must make HSTART a multiple of 4 pixels"

; Accumulators: tunnel and other oscillators, then each object's angle and
; scale phase
A_SPIN  = 0                     ; tunnel rotation
A_PATHX = 1                     ; tunnel centre path
A_PATHY = 2
A_TWIST = 3                     ; tunnel twist
A_SPEED = 4                     ; tunnel speed variation
A_SHIP  = 5
A_ORBIT = 6                     ; crystal orbit angle and radius
A_ORAD  = 7
A_OANG  = 8                     ; NOBJ object angles
A_OSCL  = A_OANG + NOBJ         ; NOBJ object scale phases
A_TRI1  = A_OSCL + NOBJ         ; spinning triangle
A_TRI2  = A_TRI1 + 1            ; flipping triangle
A_TRI3  = A_TRI2 + 1            ; large wireframe triangle
NACC    = A_TRI3 + 1

.proc animate
        lda elapsed
        sta oi                  ; VSYNCs to step
step:   ldx #NACC - 1
:       clc
        lda acc_lo,x
        adc rate_lo,x
        sta acc_lo,x
        lda acc_hi,x
        adc rate_hi,x
        sta acc_hi,x
        dex
        bpl :-

        ; Tunnel depth: $0180 per VSYNC, +/- 2 * sin(speed phase)
        clc
        lda depth
        adc #<$0180
        sta depth
        lda depth+1
        adc #>$0180
        sta depth+1
        ldx acc_hi+A_SPEED
        lda vex_sintab,x
        jsr vex_sext
        sta t1
        stx t2
        ldy #2
:       clc
        lda depth
        adc t1
        sta depth
        lda depth+1
        adc t2
        sta depth+1
        dey
        bne :-

        ; Objects: move each axis and bounce off its limits. Index x = 0..NOBJ-1
        ; are the objects' x axes, NOBJ..2*NOBJ-1 their y axes.
        ldx #2 * NOBJ - 1
axis:   ldy #0                  ; position (24-bit, 8 fraction bits) += velocity
        lda vel_h,x
        bpl :+
        dey
:       clc
        lda pos_f,x
        adc vel_l,x
        sta pos_f,x
        lda pos_l,x
        adc vel_h,x
        sta pos_l,x
        tya
        adc pos_h,x
        sta pos_h,x
        lda pos_l,x             ; below the low limit?
        cmp lim_lo,x
        lda pos_h,x
        sbc #0
        bpl notlow
        lda lim_lo,x
        sta pos_l,x
        stz pos_h,x
        lda vel_h,x             ; bounce: velocity becomes positive
        bpl next
        jsr negvel
        bra next
notlow: lda lim_hi_l,x          ; above the high limit?
        cmp pos_l,x
        lda lim_hi_h,x
        sbc pos_h,x
        bpl next
        lda lim_hi_l,x
        sta pos_l,x
        lda lim_hi_h,x
        sta pos_h,x
        lda vel_h,x             ; bounce: velocity becomes negative
        bmi next
        jsr negvel
next:   dex
        bpl axis

        dec oi
        beq :+
        jmp step
:       rts

negvel: sec
        lda #0
        sbc vel_l,x
        sta vel_l,x
        lda #0
        sbc vel_h,x
        sta vel_h,x
        rts
.endproc

.proc draw_scene
        ; A large wireframe triangle turning about the screen centre. It is wider
        ; than the screen, so its corners keep crossing the edges and are clipped.
        ; Vertices at decreasing angles: counter-clockwise on screen, front-facing.
        stz oi
        lda acc_hi+A_TRI3
        sta t1
t3loop: lda t1                  ; vertex = (CX, CY) + 120 * (cos, sin)(t1)
        clc
        adc #64
        tax
        lda vex_sintab,x
        ldy #120
        jsr vex_smul7
        jsr vex_sext
        clc
        adc #<CX
        sta t2
        txa
        adc #>CX
        ldx oi
        sta vex_txh,x
        lda t2
        sta vex_tx,x
        ldx t1
        lda vex_sintab,x
        ldy #120
        jsr vex_smul7
        jsr vex_sext
        clc
        adc #<CY
        sta t2
        txa
        adc #>CY
        ldx oi
        sta vex_tyh,x
        lda t2
        sta vex_ty,x
        lda t1
        sec
        sbc #85
        sta t1
        inc oi
        lda oi
        cmp #3
        bne t3loop
        lda #$EE
        sta vex_tcolor
        jsr vex_draw_triangle_wire
        ldx #2                  ; the other triangles are on screen: high bytes 0
:       stz vex_txh,x
        stz vex_tyh,x
        dex
        bpl :-

        ; A filled triangle spinning in place. Its vertices go round at decreasing
        ; angles, which is counter-clockwise on screen (y grows downwards), so it
        ; always faces the front.
        stz oi
        lda acc_hi+A_TRI1
        sta t1
t1loop: lda t1                  ; vertex = (40, 50) + 22 * (cos, sin)(t1)
        clc
        adc #64
        tax
        lda vex_sintab,x
        ldy #22
        jsr vex_smul7
        clc
        adc #40
        ldx oi
        sta vex_tx,x
        ldx t1
        lda vex_sintab,x
        ldy #22
        jsr vex_smul7
        clc
        adc #50
        ldx oi
        sta vex_ty,x
        lda t1                  ; next vertex a third of a turn back
        sec
        sbc #85
        sta t1
        inc oi
        lda oi
        cmp #3
        bne t1loop
        lda #$CC
        sta vex_tcolor
        jsr vex_draw_triangle

        ; A triangle flipping like a coin: x is scaled by cos(phase), so for half
        ; of each turn it is mirrored and wound clockwise. Its front is drawn
        ; filled; its back (the same points in reverse order, so front-facing
        ; exactly when the front is not) as a wireframe.
        lda acc_hi+A_TRI2
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta far
        ldx #2
t2loop: stx oi
        lda flip_x,x            ; vertex = (140, 55) + (x * cos, y)
        ldy far
        jsr vex_smul7
        clc
        adc #140
        ldx oi
        sta vex_tx,x
        lda flip_y,x
        clc
        adc #55
        sta vex_ty,x
        dex
        bpl t2loop
        lda #$99
        sta vex_tcolor
        jsr vex_draw_triangle
        lda vex_tx+1                ; swap vertices 1 and 2: the back face
        ldx vex_tx+2
        sta vex_tx+2
        stx vex_tx+1
        lda vex_ty+1
        ldx vex_ty+2
        sta vex_ty+2
        stx vex_ty+1
        lda #$DD
        sta vex_tcolor
        jsr vex_draw_triangle_wire

        ; Tunnel: rings spaced evenly in depth and scaled by perspective. Each
        ; ring is rotated a little more the deeper it is, by an amount that swings
        ; back and forth, and the centre follows a slow path that moves far rings
        ; most, so the tunnel bends.
        stz ring
rloop:  ldx ring
        lda depth+1
        clc
        adc ring_z,x
        sta ringz
        tax
        lda depth_scale,x
        sta vex_sscale
        lda depth_color,x
        sta vex_scolor

        ldx acc_hi+A_TWIST      ; sang = spin + (ringz/2 * sin(twist)) >> 7
        ldy vex_sintab,x
        lda ringz
        lsr a
        jsr vex_smul7
        clc
        adc acc_hi+A_SPIN
        sta vex_sang

        lda #127                ; far = 127 - scale
        sec
        sbc vex_sscale
        sta far
        ldx acc_hi+A_PATHX      ; scx = CX + (sin(pathx)/2 * far) >> 7
        lda vex_sintab,x
        cmp #$80
        ror a
        ldy far
        jsr vex_smul7
        jsr vex_sext
        clc
        adc #<CX
        sta vex_scx
        txa
        adc #>CX
        sta vex_scx+1
        ldx acc_hi+A_PATHY      ; scy = CY + (sin(pathy)/2 * far) >> 7
        lda vex_sintab,x
        cmp #$80
        ror a
        ldy far
        jsr vex_smul7
        jsr vex_sext
        clc
        adc #CY
        sta vex_scy
        txa
        adc #0
        sta vex_scy+1

        lda #<shape_ring
        sta vex_shp
        lda #>shape_ring
        sta vex_shp+1
        jsr vex_draw_shape
        inc ring
        lda ring
        cmp #NRINGS
        bne rloop

        ; Two crystals on opposite sides of an orbit whose size breathes.
        ldx acc_hi+A_ORAD
        lda vex_sintab,x
        ldy #25
        jsr vex_smul7
        clc
        adc #45
        sta orx                 ; 20..70
        ldx acc_hi+A_ORAD
        lda vex_sintab,x
        ldy #20
        jsr vex_smul7
        clc
        adc #60
        sta ory                 ; 40..80
        lda acc_hi+A_ORBIT
        ldy #$BB
        jsr draw_crystal
        lda acc_hi+A_ORBIT
        eor #$80
        ldy #$AA
        jsr draw_crystal

        ; Free-flying objects.
        stz oi
oloop:  ldx oi
        lda pos_l,x
        sta vex_scx
        lda pos_h,x
        sta vex_scx+1
        lda pos_l+NOBJ,x
        sta vex_scy
        lda pos_h+NOBJ,x
        sta vex_scy+1
        lda acc_hi+A_OANG,x
        sta vex_sang
        lda obj_col,x
        sta vex_scolor
        lda obj_shp_lo,x
        sta vex_shp
        lda obj_shp_hi,x
        sta vex_shp+1
        ldy acc_hi+A_OSCL,x     ; sscale = base + (sin(scale phase) * amp) >> 7
        lda vex_sintab,y
        ldy obj_amp,x
        jsr vex_smul7
        ldx oi
        clc
        adc obj_base,x
        sta vex_sscale
        jsr vex_draw_shape
        inc oi
        lda oi
        cmp #NOBJ
        bne oloop

        ; Ship sweeping along the bottom, banking into its motion and bobbing.
        ldx acc_hi+A_SHIP       ; scx = CX + sin(ship) * 70 >> 7
        lda vex_sintab,x
        ldy #70
        jsr vex_smul7
        jsr vex_sext
        clc
        adc #<CX
        sta vex_scx
        txa
        adc #>CX
        sta vex_scx+1
        lda acc_hi+A_SHIP       ; scy = 205 + sin(2 * ship) * 6 >> 7
        asl a
        tax
        lda vex_sintab,x
        ldy #6
        jsr vex_smul7
        clc
        adc #205
        sta vex_scy
        stz vex_scy+1
        lda acc_hi+A_SHIP       ; bank: -cos(ship) / 8 (cos is the velocity)
        clc
        adc #64
        tax
        lda vex_sintab,x
        eor #$FF
        cmp #$80
        ror a
        cmp #$80
        ror a
        cmp #$80
        ror a
        sta vex_sang
        lda #64
        sta vex_sscale
        lda #$88
        sta vex_scolor
        lda #<shape_ship
        sta vex_shp
        lda #>shape_ship
        sta vex_shp+1
        jmp vex_draw_shape
.endproc

; draw_crystal: A = orbit angle, Y = color; orbit radii in orx, ory
.proc draw_crystal
        sty vex_scolor
        pha
        clc                     ; scx = CX + cos(a) * orx >> 7
        adc #64
        tax
        lda vex_sintab,x
        ldy orx
        jsr vex_smul7
        jsr vex_sext
        clc
        adc #<CX
        sta vex_scx
        txa
        adc #>CX
        sta vex_scx+1
        pla
        pha
        tax                     ; scy = 110 + sin(a) * ory >> 7
        lda vex_sintab,x
        ldy ory
        jsr vex_smul7
        jsr vex_sext
        clc
        adc #110
        sta vex_scy
        txa
        adc #0
        sta vex_scy+1
        pla
        pha
        asl a                   ; spin three times per orbit
        sta vex_sang
        pla
        adc vex_sang
        sta vex_sang
        asl a                   ; pulse size
        tax
        lda vex_sintab,x
        cmp #$80
        ror a
        cmp #$80
        ror a
        cmp #$80
        ror a
        clc
        adc #40
        sta vex_sscale
        lda #<shape_crystal
        sta vex_shp
        lda #>shape_crystal
        sta vex_shp+1
        jmp vex_draw_shape
.endproc

.segment "DATA"

acc_lo:     .res NACC           ; phase accumulators (start at 0)
acc_hi:     .res NACC
depth:      .word 0             ; tunnel depth phase

; Object positions (24-bit: fraction, low, high) and velocities (1/256 pixel
; per VSYNC); x axes at index 0..NOBJ-1, y axes at NOBJ..2*NOBJ-1
pos_f:      .res 2 * NOBJ
pos_l:      .lobytes  30, 150,  60, 140,  90,  20,   50,  60, 170, 180,  40, 140
pos_h:      .hibytes  30, 150,  60, 140,  90,  20,   50,  60, 170, 180,  40, 140
vel_l:      .lobytes 300,-210, 150,-380, 260,-110,  170, 260,-330,-120,  90, 310
vel_h:      .hibytes 300,-210, 150,-380, 260,-110,  170, 260,-330,-120,  90, 310

.segment "RODATA"

; Accumulator rates per VSYNC: spin, pathx, pathy, twist, speed, ship, orbit,
; orbit radius, then object spins, object scale phases, and the two triangles
rate_lo:    .lobytes $00B3, $0071, $00E5, $0047, $0033, $0097, $00C5, $0029
            .lobytes $0180,-$0230, $0095,-$00D0, $0300,-$0140
            .lobytes $0090, $0130, $00B0, $0210, $0070, $0170
            .lobytes $00D7, $0061, -$0049
rate_hi:    .hibytes $00B3, $0071, $00E5, $0047, $0033, $0097, $00C5, $0029
            .hibytes $0180,-$0230, $0095,-$00D0, $0300,-$0140
            .hibytes $0090, $0130, $00B0, $0210, $0070, $0170
            .hibytes $00D7, $0061, -$0049

; Objects: shape, color, and scale = base +/- amp. They bounce when their centre
; reaches a screen edge, so they travel half off screen and get clipped.
obj_shp_lo: .lobytes shape_square, shape_triangle, shape_star5, shape_diamond, shape_square, shape_star5
obj_shp_hi: .hibytes shape_square, shape_triangle, shape_star5, shape_diamond, shape_square, shape_star5
obj_col:    .byte $CC, $99, $DD, $EE, $77, $88
obj_base:   .byte  40,  45,  50,  40,  25,  30
obj_amp:    .byte  15,  20,  25,  10,  10,  12
lim_lo:     .res 2 * NOBJ, 0    ; low limits: 0 on both axes
lim_hi_l:   .res NOBJ, <(VEX_SCREEN_W - 1)
            .res NOBJ, <(VEX_SCREEN_H - 1)
lim_hi_h:   .res NOBJ, >(VEX_SCREEN_W - 1)
            .res NOBJ, >(VEX_SCREEN_H - 1)

; The flipping triangle, counter-clockwise on screen while cos(phase) > 0
flip_x:     .lobytes   0, -21,  21
flip_y:     .lobytes -24,  12,  12

ring_z:
        .repeat NRINGS, i
        .byte i * 256 / NRINGS
        .endrepeat

.include "shapes.inc"
.include "demo_tables.inc"

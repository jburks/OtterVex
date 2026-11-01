; Triangle strip demo for Commander X16 / OtterX.
;
; Two objects, each drawn as a triangle strip twice: once in its own order (its
; front face) and once with each pair of vertices swapped, which reverses the
; winding (its back face). Back-face culling then shows exactly one of the two
; for every triangle:
;   - a twisting ribbon (filled): orange where it faces you, blue where it has
;     turned over;
;   - a ring tumbling end over end (wireframe): bright on its front, dim on its
;     back.
; Uses the same system layer as the main demo (system.inc); press any key to exit.
; Assemble with --asm-define NO_RIBBON to draw only the ring.

.include "vera.inc"
.include "ottervex.inc"

.segment "CODE"
        jmp start               ; (system.inc: the frame loop)

.include "system.inc"

CX      = VEX_SCREEN_W / 2

NCOL    = 9                     ; ribbon: columns of two vertices each
COL_X0  = 10                    ;   first column's x, and spacing
COL_DX  = 20
RIB_Y   = 70                    ;   centre line, half-width, wave height
RIB_W   = 30
RIB_WAVE = 12

NSEG    = 16                    ; ring: segments (16 angle units each)
RING_Y  = 175                   ;   centre, outer and inner radius
RING_RO = 60
RING_RI = 38

A_TWIST = 0                     ; phase accumulators
A_WAVE  = 1
A_SPIN  = 2
A_FLIP  = 3
NACC    = 4

.segment "ZEROPAGE"
j:          .res 1              ; loop index
si:         .res 1              ; strip vertex index
t1:         .res 1
t2:         .res 1
cf:         .res 1              ; the ring's flip: cos(flip angle)

.segment "CODE"

; Advance the phase accumulators by "elapsed" VSYNCs.
.proc animate
        ldy elapsed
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
        dey
        bne step
        rts
.endproc

.proc draw_scene
.ifndef NO_RIBBON                       ; --asm-define NO_RIBBON: the ring only
        jsr ribbon
.endif
        jmp ring
.endproc

; The ribbon: column j has a top and a bottom vertex, at the centre line +/- a
; half-width w = RIB_W * cos(twist + 16j). Where w goes negative the top and
; bottom swap over, so those triangles are wound the other way: the ribbon has
; turned over there.
.proc ribbon
        ldx #0
col:    stx j
        txa                     ; t1 = w
        asl a
        asl a
        asl a
        asl a
        clc
        adc acc_hi+A_TWIST
        clc
        adc #64
        tax
        lda vex_sintab,x
        ldy #RIB_W
        jsr vex_smul7
        sta t1
        lda j                   ; t2 = centre line: RIB_Y + RIB_WAVE * sin(wave + 24j)
        asl a
        asl a
        asl a
        sta t2
        asl a
        clc
        adc t2
        clc
        adc acc_hi+A_WAVE
        tax
        lda vex_sintab,x
        ldy #RIB_WAVE
        jsr vex_smul7
        clc
        adc #RIB_Y
        sta t2
        lda j                   ; front face order: top, bottom, top, bottom...
        asl a
        tay
        ldx j
        lda colx,x
        sta vex_strip_x,y
        sta vex_strip_x+1,y
        lda t2
        sec
        sbc t1
        sta vex_strip_y,y           ; top = centre - w
        lda t2
        clc
        adc t1
        sta vex_strip_y+1,y         ; bottom = centre + w
        inx
        cpx #NCOL
        bne col
        lda #NCOL * 2
        sta vex_strip_n
        jsr clear_high

        lda #$CC                ; front face: orange
        sta vex_strip_color
        jsr vex_draw_strip
        jsr swap_pairs          ; back face: blue
        lda #$55
        sta vex_strip_color
        jmp vex_draw_strip
.endproc

; The ring: NSEG + 1 spokes around the centre, each with an outer and an inner
; vertex, spinning in the plane and tumbling about the horizontal axis (y scaled
; by cos(flip)), so its two faces take turns facing you.
.proc ring
        lda acc_hi+A_FLIP
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta cf
        stz j
        stz si
spoke:  lda j                   ; t1 = spoke angle: spin + 16j
        asl a
        asl a
        asl a
        asl a
        clc
        adc acc_hi+A_SPIN
        sta t1
        ldy #RING_RO            ; front face order: outer, inner, outer, inner...
        jsr point
        ldy #RING_RI
        jsr point
        inc j
        lda j
        cmp #NSEG + 1
        bne spoke
        lda si
        sta vex_strip_n
        jsr clear_high

        jsr swap_pairs          ; back face first (dim), then the front over it
        lda #$22
        sta vex_strip_color
        jsr vex_draw_strip_wire
        jsr swap_pairs
        lda #$77
        sta vex_strip_color
        jmp vex_draw_strip_wire

; point: strip vertex si = the point at angle t1, radius Y, tumbled; si += 1
point:  sty t2
        lda t1                  ; x = CX + r * cos(t1)
        clc
        adc #64
        tax
        lda vex_sintab,x
        ldy t2
        jsr vex_smul7
        clc
        adc #CX
        ldx si
        sta vex_strip_x,x
        ldx t1                  ; y = RING_Y + (r * sin(t1)) * cos(flip)
        lda vex_sintab,x
        ldy t2
        jsr vex_smul7
        ldy cf
        jsr vex_smul7
        clc
        adc #RING_Y
        ldx si
        sta vex_strip_y,x
        inc si
        rts
.endproc

; swap_pairs: swap each pair of strip vertices (0-1, 2-3, ...), which reverses
; the strip's winding: its other face.
.proc swap_pairs
        ldy #0
:       lda vex_strip_x,y
        ldx vex_strip_x+1,y
        sta vex_strip_x+1,y
        txa
        sta vex_strip_x,y
        lda vex_strip_y,y
        ldx vex_strip_y+1,y
        sta vex_strip_y+1,y
        txa
        sta vex_strip_y,y
        iny
        iny
        cpy vex_strip_n
        bcc :-
        rts
.endproc

; clear_high: all strip vertices here are on screen, so their high bytes are 0
.proc clear_high
        ldx #VEX_MAX_STRIP - 1
:       stz vex_strip_xh,x
        stz vex_strip_yh,x
        dex
        bpl :-
        rts
.endproc

.segment "DATA"
acc_lo:     .res NACC           ; phase accumulators (start at 0)
acc_hi:     .res NACC

.segment "RODATA"
; Accumulator rates per VSYNC: twist, wave, spin, flip
rate_lo:    .lobytes $0093, $0151, $0107, $00A3
rate_hi:    .hibytes $0093, $0151, $0107, $00A3

colx:
.repeat NCOL, i
        .byte COL_X0 + i * COL_DX
.endrepeat


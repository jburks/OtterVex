; Arithmetic: signed 8x8 multiply (quarter squares), FX multiplier setup, the
; exact multiply-and-divide used by clipping and near-plane cutting, and small
; fixed-point helpers.

.segment "BSS"
dd0:        .res 1              ; muldiv: dividend; quotient in dd1:dd0,
dd1:        .res 1              ; remainder in dd3:dd2
dd2:        .res 1
dd3:        .res 1
.segment "CODE"

; smul8: signed A * Y -> phi:plo (quarter-square method). Clobbers A, X, Y.
.proc smul8
        sta m1
        sty m2
        sec
        sbc m2                  ; |m1 - m2|
        bcs :+
        eor #$FF
        adc #1
:       tay
        lda m1
        clc
        adc m2                  ; m1 + m2 (9-bit)
        tax
        bcs hisum
        lda sq0lo,x
        sec
        sbc sq0lo,y
        sta plo
        lda sq0hi,x
        sbc sq0hi,y
        sta phi
        bra sign
hisum:  lda sq1lo,x
        sec
        sbc sq0lo,y
        sta plo
        lda sq1hi,x
        sbc sq0hi,y
        sta phi
sign:   lda m1                  ; unsigned -> signed correction
        bpl :+
        lda phi
        sec
        sbc m2
        sta phi
:       lda m2
        bpl :+
        lda phi
        sec
        sbc m1
        sta phi
:       rts
.endproc

; smul7: A = (A * Y) >> 7, signed. For scaling by a 127 = 1.0 factor.
.proc smul7
        jsr smul8
        asl plo
        lda phi
        rol a
        rts
.endproc

; mult_begin: switch FX to multiplier mode. Each cache write through ADDR0
; stores accumulator + cache product at SCRATCH; ADDR1 reads it back.
; Leaves CTRL = DCSEL 6 with ADDRSEL 1.
.proc mult_begin
        lda #DCSEL2
        sta VERA_CTRL
        lda #FX_CACHE_WRITE
        sta FX_CTRL
        lda #FX_MULT_ENABLE
        sta FX_MULT
        stz VERA_CTRL
        lda #<SCRATCH
        sta VERA_ADDR_L
        lda #>SCRATCH
        sta VERA_ADDR_M
        lda #SCRATCH_BANK       ; no increment
        sta VERA_ADDR_H
        lda #DCSEL6 | ADDRSEL1  ; cache registers; ADDR registers now mean ADDR1
        sta VERA_CTRL
        lda #>SCRATCH
        sta VERA_ADDR_M
        lda #$10 | SCRATCH_BANK ; increment 1
        sta VERA_ADDR_H
        rts
.endproc

; muldiv: dd1:dd0 = round(cdv * cn / cdu), for 0 <= cn <= cdu < 32768 and
; 0 <= cdv < 32768 (so the quotient is at most cdv). The product comes from the
; FX multiplier (requires mult_begin); the division is a restoring division of
; the 32-bit dividend by the 16-bit cdu.
.proc muldiv
        bit FX_ACCUM_RESET      ; dd = cdv * cn + cdu / 2
        lda cdv
        sta FX_CACHE_L
        lda cdv+1
        sta FX_CACHE_M
        lda cn
        sta FX_CACHE_H
        lda cn+1
        sta FX_CACHE_U
        stz VERA_DATA0
        lda #<SCRATCH
        sta VERA_ADDR_L         ; re-latch ADDR1 after the write
        lda cdu+1
        lsr a
        sta dd1
        lda cdu
        ror a
        clc
        adc VERA_DATA1
        sta dd0
        lda dd1
        adc VERA_DATA1
        sta dd1
        lda #0
        adc VERA_DATA1
        sta dd2
        lda #0
        adc VERA_DATA1
        sta dd3

        ldx #16                 ; dd3:dd2 (< cdu) is the remainder; shift the 16
div:    asl dd0                 ; low bits through it, one quotient bit each
        rol dd1
        rol dd2
        rol dd3
        bcs sub                 ; the remainder passed 16 bits: certainly >= cdu
        lda dd2
        cmp cdu
        lda dd3
        sbc cdu+1
        bcc next
sub:    lda dd2
        sec
        sbc cdu
        sta dd2
        lda dd3
        sbc cdu+1
        sta dd3
        inc dd0
next:   dex
        bne div
        rts
.endproc

; shr6: A (lo), X (hi) = phi:plo >> 6, signed. Needs |phi:plo| < $4000, which
; holds for sin * scale (at most 127 * 127).
.proc shr6
        ldx #0
        bit phi
        bpl :+
        dex
:       lda plo
        asl a
        rol phi
        asl a
        rol phi
        lda phi
        rts
.endproc

; sext: sign-extend A -> A (lo), X (hi)
.proc sext
        ldx #0
        cmp #$80
        bcc :+
        dex
:       rts
.endproc

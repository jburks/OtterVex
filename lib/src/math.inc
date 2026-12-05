; Arithmetic: signed 8x8 multiply (quarter squares), FX multiplier setup, the
; exact multiply-and-divide used by clipping and near-plane cutting, and small
; fixed-point helpers.

.segment "CODE"

; vex_smul8: signed A * Y -> phi:plo (quarter-square method). Clobbers A, X, Y.
.proc vex_smul8
        sta vex_m1
        sty vex_m2
        sec
        sbc vex_m2                  ; |vex_m1 - vex_m2|
        bcs :+
        eor #$FF
        adc #1
:       tay
        lda vex_m1
        clc
        adc vex_m2                  ; vex_m1 + vex_m2 (9-bit)
        tax
        bcs hisum
        lda vex_tab_sq0lo,x
        sec
        sbc vex_tab_sq0lo,y
        sta vex_plo
        lda vex_tab_sq0hi,x
        sbc vex_tab_sq0hi,y
        sta vex_phi
        bra sign
hisum:  lda vex_tab_sq1lo,x
        sec
        sbc vex_tab_sq0lo,y
        sta vex_plo
        lda vex_tab_sq1hi,x
        sbc vex_tab_sq0hi,y
        sta vex_phi
sign:   lda vex_m1                  ; unsigned -> signed correction
        bpl :+
        lda vex_phi
        sec
        sbc vex_m2
        sta vex_phi
:       lda vex_m2
        bpl :+
        lda vex_phi
        sec
        sbc vex_m1
        sta vex_phi
:       rts
.endproc

; vex_smul7: A = (A * Y) >> 7, signed. For scaling by a 127 = 1.0 factor.
.proc vex_smul7
        jsr vex_smul8
        asl vex_plo
        lda vex_phi
        rol a
        rts
.endproc

; vex_mult_begin: switch FX to multiplier mode. Each cache write through ADDR0
; stores accumulator + cache product at the scratch (vex_scratch_addr); ADDR1 reads it back.
; Leaves CTRL = DCSEL 6 with ADDRSEL 1.
.proc vex_mult_begin
        lda #DCSEL2
        sta VERA_CTRL
        lda #FX_CACHE_WRITE
        sta FX_CTRL
        lda #FX_MULT_ENABLE
        sta FX_MULT
        stz VERA_CTRL
        lda #<SCRATCH           ; (the scratch's middle byte and bit 16 are patched into
        sta VERA_ADDR_L         ; these immediates by vex_check_vram: vex_math_scr_*)
sm0:    lda #>$13600
        sta VERA_ADDR_M
sh0:    lda #^$13600            ; no increment
        sta VERA_ADDR_H
        lda #DCSEL6 | ADDRSEL1  ; cache registers; ADDR registers now mean ADDR1
        sta VERA_CTRL
sm1:    lda #>$13600
        sta VERA_ADDR_M
sh1:    lda #$10 | ^$13600      ; increment 1
        sta VERA_ADDR_H
        rts
.endproc

; The operands vex_check_vram patches with the scratch's address (scoped labels cannot be
; imported): its middle byte (twice), bit 16, and $10 | bit 16.
vex_math_scr_m0 = vex_mult_begin::sm0 + 1
vex_math_scr_h0 = vex_mult_begin::sh0 + 1
vex_math_scr_m1 = vex_mult_begin::sm1 + 1
vex_math_scr_h1 = vex_mult_begin::sh1 + 1

; muldiv: vex_dd1:vex_dd0 = round(cdv * cn / cdu), with positive cdu and nonnegative
; cn/cdv, all <32768. The rounded dividend's high word must be <cdu (the quotient
; fits 16 bits); cn <= cdu guarantees this for clipping. Wide triangle slopes
; use cn=256, with the one overflowing quotient handled by the caller.
; The product comes from the
; FX multiplier (requires vex_mult_begin); the division is a restoring division of
; the 32-bit dividend by the 16-bit cdu.
.proc vex_muldiv
        bit FX_ACCUM_RESET      ; dd = cdv * cn + cdu / 2
        lda vex_cdv
        sta FX_CACHE_L
        lda vex_cdv+1
        sta FX_CACHE_M
        lda vex_cn
        sta FX_CACHE_H
        lda vex_cn+1
        sta FX_CACHE_U
        stz VERA_DATA0
        lda #<SCRATCH
        sta VERA_ADDR_L         ; re-latch ADDR1 after the write
        lda vex_cdu+1
        lsr a
        sta vex_dd1
        lda vex_cdu
        ror a
        clc
        adc VERA_DATA1
        sta vex_dd0
        lda vex_dd1
        adc VERA_DATA1
        sta vex_dd1
        lda #0
        adc VERA_DATA1
        sta vex_dd2
        lda #0
        adc VERA_DATA1
        sta vex_dd3

        ldx #16                 ; vex_dd3:vex_dd2 (< cdu) is the remainder; shift the 16
div:    asl vex_dd0                 ; low bits through it, one quotient bit each
        rol vex_dd1
        rol vex_dd2
        rol vex_dd3
        bcs sub                 ; the remainder passed 16 bits: certainly >= cdu
        lda vex_dd2
        cmp vex_cdu
        lda vex_dd3
        sbc vex_cdu+1
        bcc next
sub:    lda vex_dd2
        sec
        sbc vex_cdu
        sta vex_dd2
        lda vex_dd3
        sbc vex_cdu+1
        sta vex_dd3
        inc vex_dd0
next:   dex
        bne div
        rts
.endproc

; vex_shr6: A (lo), X (hi) = phi:plo >> 6, signed. Needs |phi:plo| < $4000, which
; holds for sin * scale (at most 127 * 127).
.proc vex_shr6
        ldx #0
        bit vex_phi
        bpl :+
        dex
:       lda vex_plo
        asl a
        rol vex_phi
        asl a
        rol vex_phi
        lda vex_phi
        rts
.endproc

; sext: sign-extend A -> A (lo), X (hi)
.proc vex_sext
        ldx #0
        cmp #$80
        bcc :+
        dex
:       rts
.endproc

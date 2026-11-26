; C adapter, "math": Arithmetic. One object of ottervex.lib (see c_common.inc).

.include "c_common.inc"

.export _vex_smul7

.segment "CODE"

; signed char vex_smul7(signed char a, signed char b): (a * b) >> 7, so that a
; factor of 127 is 1.0.
_vex_smul7:
        sta tmp1
        ldy #0
        lda (sp),y
        ldy tmp1
        jsr vex_smul7
        sta tmp1
        POP 1
        lda tmp1
        ldx #0                  ; sign-extend: the caller may widen the result to an int
        cmp #$80
        bcc :+
        dex
:       rts

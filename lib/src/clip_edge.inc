; Shared rounded intersection for line and filled-polygon clipping.
.segment "BSS"
vex_clip_cpt:    .res 8          ; P and Q, x/y signed words
vex_clip_cpo:    .res 1
vex_clip_cqo:    .res 1
vex_clip_cuo:    .res 1          ; boundary axis (0 = x, 2 = y)
vex_clip_cvo:    .res 1          ; other axis
vex_clip_cub:    .res 2          ; boundary coordinate
.segment "CODE"

; Move P onto cub towards Q. P is outside, Q inside; coordinates within +/-16383.
; Requires vex_mult_begin. v += round(dv * n / du), u = cub.
.proc vex_clip_intersect
        lda vex_clip_cpo
        clc
        adc vex_clip_cuo
        tax
        lda vex_clip_cqo
        clc
        adc vex_clip_cuo
        tay
        sec
        lda vex_clip_cub
        sbc vex_clip_cpt,x
        sta vex_cn
        lda vex_clip_cub+1
        sbc vex_clip_cpt+1,x
        sta vex_cn+1
        sec
        lda vex_clip_cpt,y
        sbc vex_clip_cpt,x
        sta vex_cdu
        lda vex_clip_cpt+1,y
        sbc vex_clip_cpt+1,x
        sta vex_cdu+1
        bpl :+
        sec
        lda #0
        sbc vex_cn
        sta vex_cn
        lda #0
        sbc vex_cn+1
        sta vex_cn+1
        sec
        lda #0
        sbc vex_cdu
        sta vex_cdu
        lda #0
        sbc vex_cdu+1
        sta vex_cdu+1

:       lda vex_clip_cpo
        clc
        adc vex_clip_cvo
        tax
        lda vex_clip_cqo
        clc
        adc vex_clip_cvo
        tay
        stz vex_clip_cneg
        sec
        lda vex_clip_cpt,y
        sbc vex_clip_cpt,x
        sta vex_cdv
        lda vex_clip_cpt+1,y
        sbc vex_clip_cpt+1,x
        sta vex_cdv+1
        bpl :+
        dec vex_clip_cneg
        sec
        lda #0
        sbc vex_cdv
        sta vex_cdv
        lda #0
        sbc vex_cdv+1
        sta vex_cdv+1
:       jsr vex_muldiv
        lda vex_clip_cpo
        clc
        adc vex_clip_cvo
        tax
        bit vex_clip_cneg
        bmi :+
        clc
        lda vex_clip_cpt,x
        adc vex_dd0
        sta vex_clip_cpt,x
        lda vex_clip_cpt+1,x
        adc vex_dd1
        sta vex_clip_cpt+1,x
        bra :++
:       sec
        lda vex_clip_cpt,x
        sbc vex_dd0
        sta vex_clip_cpt,x
        lda vex_clip_cpt+1,x
        sbc vex_dd1
        sta vex_clip_cpt+1,x
:       lda vex_clip_cpo
        clc
        adc vex_clip_cuo
        tax
        lda vex_clip_cub
        sta vex_clip_cpt,x
        lda vex_clip_cub+1
        sta vex_clip_cpt+1,x
        rts
.endproc

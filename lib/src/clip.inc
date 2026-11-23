; 2D line clipping (Cohen-Sutherland, with exact crossing points).

.segment "BSS"
; vex_clip_line working storage
ovx_clip_cpt:        .res 8              ; the line's ends: x0, y0, x1, y1 (16-bit signed)
ovx_clip_cc0:        .res 1              ; their outcodes
ovx_clip_cc1:        .res 1
ovx_clip_cedge:      .res 1              ; edge being clipped against (an outcode bit)
ovx_clip_cpo:        .res 1              ; offsets into cpt: the end being moved (P), the
ovx_clip_cqo:        .res 1              ; other end (Q), the edge's axis (u), the other (v)
ovx_clip_cuo:        .res 1
ovx_clip_cvo:        .res 1
ovx_clip_cub:        .res 2              ; the edge's coordinate
vex_cn:         .res 2              ; |edge - P.u|
vex_cdu:        .res 2              ; |Q.u - P.u|
vex_cdv:        .res 2              ; |Q.v - P.v|
ovx_clip_cneg:       .res 1              ; $FF if Q.v < P.v
.segment "DATA"
; ovx_clip_edge_lo/hi[edge outcode bit] = that edge's coordinate. The right and bottom
; edges are the target's largest x and y (set by vex_target_screen/vex_target_sprite);
; a window is at most 256 pixels, so the high bytes are always 0.
ovx_clip_edge_lo:    .byte 0, 0, SCREEN_W - 1, 0, 0, 0, 0, 0, SCREEN_H - 1
.segment "RODATA"
ovx_clip_edge_hi:    .byte 0, 0, 0, 0, 0, 0, 0, 0, 0
.segment "CODE"

; Outcode bits: which screen edges a point is beyond
OC_LEFT   = 1                   ; x < 0
OC_RIGHT  = 2                   ; x > ovx_tgt_maxx
OC_TOP    = 4                   ; y < 0
OC_BOTTOM = 8                   ; y > ovx_tgt_maxy


; OUTCODE px, py: A = the outcode of the 16-bit signed point px, py.
.macro OUTCODE px, py
        .local xright, ychk, ybottom, done
        ldx #0
        lda px+1
        bpl :+
        ldx #OC_LEFT
        bra ychk
:       bne xright              ; x >= 256
        lda ovx_tgt_maxx
        cmp px
        bcs ychk                ; x <= ovx_tgt_maxx
xright: ldx #OC_RIGHT
ychk:   lda py+1
        bpl :+
        txa
        ora #OC_TOP
        bra done
:       bne ybottom             ; y >= 256
        lda ovx_tgt_maxy
        cmp py
        txa
        bcs done                ; y <= ovx_tgt_maxy
ybottom: txa
        ora #OC_BOTTOM
done:
.endmacro

; vex_clip_line: draw the part of the line from vertex Y to vertex X that is on
; screen (Cohen-Sutherland). While the line is neither entirely on screen nor
; entirely beyond one edge, an end beyond an edge is moved along the line onto
; that edge. Coordinates must be within +/-16383. Requires vex_mult_begin.
.proc vex_clip_line
        lda vex_vsxl,y              ; cpt = end 0 (x, y), end 1 (x, y)
        sta ovx_clip_cpt+0
        lda vex_vsxh,y
        sta ovx_clip_cpt+1
        lda vex_vsy,y
        sta ovx_clip_cpt+2
        lda vex_vsyh,y
        sta ovx_clip_cpt+3
        lda vex_vsxl,x
        sta ovx_clip_cpt+4
        lda vex_vsxh,x
        sta ovx_clip_cpt+5
        lda vex_vsy,x
        sta ovx_clip_cpt+6
        lda vex_vsyh,x
        sta ovx_clip_cpt+7

loop:   OUTCODE ovx_clip_cpt+0, ovx_clip_cpt+2
        sta ovx_clip_cc0
        OUTCODE ovx_clip_cpt+4, ovx_clip_cpt+6
        sta ovx_clip_cc1
        ora ovx_clip_cc0
        beq accept              ; both ends on screen
        lda ovx_clip_cc0
        and ovx_clip_cc1
        beq :+
        rts                     ; both beyond the same edge: nothing to draw
:       lda ovx_clip_cc0
        beq :+
        ldx #0                  ; move end 0, towards end 1
        ldy #4
        bra :++
:       lda ovx_clip_cc1                 ; move end 1, towards end 0
        ldx #4
        ldy #0
:       stx ovx_clip_cpo
        sty ovx_clip_cqo
        sta ovx_clip_cedge               ; the edge: the code's lowest set bit (A & -A)
        eor #$FF
        inc a
        and ovx_clip_cedge
        sta ovx_clip_cedge
        jsr ovx_clip_edge
        jmp loop

accept: lda ovx_clip_cpt+0               ; draw it from vex_draw_line's vertex slots
        sta vex_vsxl+LV0
        lda ovx_clip_cpt+1
        sta vex_vsxh+LV0
        lda ovx_clip_cpt+2
        sta vex_vsy+LV0
        lda ovx_clip_cpt+4
        sta vex_vsxl+LV1
        lda ovx_clip_cpt+5
        sta vex_vsxh+LV1
        lda ovx_clip_cpt+6
        sta vex_vsy+LV1
        ldy #LV0
        ldx #LV1
        jmp vex_line_core
.endproc

; ovx_clip_edge: move point P (at cpt+cpo, beyond edge cedge) along the line towards
; Q (at cpt+cqo, not beyond it) onto the edge. With u the axis the edge is on and
; v the other:  P.v += round(dv * n / du),  P.u = the edge,  where n = edge - P.u,
; du = Q.u - P.u (same sign as n, and |n| <= |du|), dv = Q.v - P.v.
.proc ovx_clip_edge
        ldx #0                  ; u = x for the left/right edges, y for top/bottom
        lda ovx_clip_cedge
        cmp #OC_TOP
        bcc :+
        ldx #2
:       stx ovx_clip_cuo
        txa
        eor #2
        sta ovx_clip_cvo
        ldx ovx_clip_cedge
        lda ovx_clip_edge_lo,x
        sta ovx_clip_cub
        lda ovx_clip_edge_hi,x
        sta ovx_clip_cub+1

        lda ovx_clip_cpo                 ; n = edge - P.u, du = Q.u - P.u, made positive
        clc
        adc ovx_clip_cuo
        tax
        lda ovx_clip_cqo
        clc
        adc ovx_clip_cuo
        tay
        sec
        lda ovx_clip_cub
        sbc ovx_clip_cpt,x
        sta vex_cn
        lda ovx_clip_cub+1
        sbc ovx_clip_cpt+1,x
        sta vex_cn+1
        sec
        lda ovx_clip_cpt,y
        sbc ovx_clip_cpt,x
        sta vex_cdu
        lda ovx_clip_cpt+1,y
        sbc ovx_clip_cpt+1,x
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

:       lda ovx_clip_cpo                 ; dv = Q.v - P.v: sign in cneg, magnitude in cdv
        clc
        adc ovx_clip_cvo
        tax
        lda ovx_clip_cqo
        clc
        adc ovx_clip_cvo
        tay
        stz ovx_clip_cneg
        sec
        lda ovx_clip_cpt,y
        sbc ovx_clip_cpt,x
        sta vex_cdv
        lda ovx_clip_cpt+1,y
        sbc ovx_clip_cpt+1,x
        sta vex_cdv+1
        bpl :+
        dec ovx_clip_cneg
        sec
        lda #0
        sbc vex_cdv
        sta vex_cdv
        lda #0
        sbc vex_cdv+1
        sta vex_cdv+1

:       jsr vex_muldiv              ; vex_dd0/vex_dd1 = round(|dv| * n / du)

        lda ovx_clip_cpo                 ; P.v += (or -=) that, P.u = the edge
        clc
        adc ovx_clip_cvo
        tax
        bit ovx_clip_cneg
        bmi :+
        clc
        lda ovx_clip_cpt,x
        adc vex_dd0
        sta ovx_clip_cpt,x
        lda ovx_clip_cpt+1,x
        adc vex_dd1
        sta ovx_clip_cpt+1,x
        bra :++
:       sec
        lda ovx_clip_cpt,x
        sbc vex_dd0
        sta ovx_clip_cpt,x
        lda ovx_clip_cpt+1,x
        sbc vex_dd1
        sta ovx_clip_cpt+1,x
:       lda ovx_clip_cpo
        clc
        adc ovx_clip_cuo
        tax
        lda ovx_clip_cub
        sta ovx_clip_cpt,x
        lda ovx_clip_cub+1
        sta ovx_clip_cpt+1,x
        rts
.endproc

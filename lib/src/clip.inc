; 2D line clipping (Cohen-Sutherland, with exact crossing points).

.segment "BSS"
; clip_line working storage
cpt:        .res 8              ; the line's ends: x0, y0, x1, y1 (16-bit signed)
cc0:        .res 1              ; their outcodes
cc1:        .res 1
cedge:      .res 1              ; edge being clipped against (an outcode bit)
cpo:        .res 1              ; offsets into cpt: the end being moved (P), the
cqo:        .res 1              ; other end (Q), the edge's axis (u), the other (v)
cuo:        .res 1
cvo:        .res 1
cub:        .res 2              ; the edge's coordinate
cn:         .res 2              ; |edge - P.u|
cdu:        .res 2              ; |Q.u - P.u|
cdv:        .res 2              ; |Q.v - P.v|
cneg:       .res 1              ; $FF if Q.v < P.v
.segment "DATA"
; edge_lo/hi[edge outcode bit] = that edge's coordinate. The right and bottom
; edges are the target's largest x and y (set by target_screen/target_sprite);
; a window is at most 256 pixels, so the high bytes are always 0.
edge_lo:    .byte 0, 0, SCREEN_W - 1, 0, 0, 0, 0, 0, SCREEN_H - 1
.segment "RODATA"
edge_hi:    .byte 0, 0, 0, 0, 0, 0, 0, 0, 0
.segment "CODE"

; Outcode bits: which screen edges a point is beyond
OC_LEFT   = 1                   ; x < 0
OC_RIGHT  = 2                   ; x > tgt_maxx
OC_TOP    = 4                   ; y < 0
OC_BOTTOM = 8                   ; y > tgt_maxy


; OUTCODE px, py: A = the outcode of the 16-bit signed point px, py.
.macro OUTCODE px, py
        .local xright, ychk, ybottom, done
        ldx #0
        lda px+1
        bpl :+
        ldx #OC_LEFT
        bra ychk
:       bne xright              ; x >= 256
        lda tgt_maxx
        cmp px
        bcs ychk                ; x <= tgt_maxx
xright: ldx #OC_RIGHT
ychk:   lda py+1
        bpl :+
        txa
        ora #OC_TOP
        bra done
:       bne ybottom             ; y >= 256
        lda tgt_maxy
        cmp py
        txa
        bcs done                ; y <= tgt_maxy
ybottom: txa
        ora #OC_BOTTOM
done:
.endmacro

; clip_line: draw the part of the line from vertex Y to vertex X that is on
; screen (Cohen-Sutherland). While the line is neither entirely on screen nor
; entirely beyond one edge, an end beyond an edge is moved along the line onto
; that edge. Coordinates must be within +/-16383. Requires mult_begin.
.proc clip_line
        lda vsxl,y              ; cpt = end 0 (x, y), end 1 (x, y)
        sta cpt+0
        lda vsxh,y
        sta cpt+1
        lda vsy,y
        sta cpt+2
        lda vsyh,y
        sta cpt+3
        lda vsxl,x
        sta cpt+4
        lda vsxh,x
        sta cpt+5
        lda vsy,x
        sta cpt+6
        lda vsyh,x
        sta cpt+7

loop:   OUTCODE cpt+0, cpt+2
        sta cc0
        OUTCODE cpt+4, cpt+6
        sta cc1
        ora cc0
        beq accept              ; both ends on screen
        lda cc0
        and cc1
        beq :+
        rts                     ; both beyond the same edge: nothing to draw
:       lda cc0
        beq :+
        ldx #0                  ; move end 0, towards end 1
        ldy #4
        bra :++
:       lda cc1                 ; move end 1, towards end 0
        ldx #4
        ldy #0
:       stx cpo
        sty cqo
        sta cedge               ; the edge: the code's lowest set bit (A & -A)
        eor #$FF
        inc a
        and cedge
        sta cedge
        jsr edge_clip
        jmp loop

accept: lda cpt+0               ; draw it from draw_line's vertex slots
        sta vsxl+LV0
        lda cpt+1
        sta vsxh+LV0
        lda cpt+2
        sta vsy+LV0
        lda cpt+4
        sta vsxl+LV1
        lda cpt+5
        sta vsxh+LV1
        lda cpt+6
        sta vsy+LV1
        ldy #LV0
        ldx #LV1
        jmp line_core
.endproc

; edge_clip: move point P (at cpt+cpo, beyond edge cedge) along the line towards
; Q (at cpt+cqo, not beyond it) onto the edge. With u the axis the edge is on and
; v the other:  P.v += round(dv * n / du),  P.u = the edge,  where n = edge - P.u,
; du = Q.u - P.u (same sign as n, and |n| <= |du|), dv = Q.v - P.v.
.proc edge_clip
        ldx #0                  ; u = x for the left/right edges, y for top/bottom
        lda cedge
        cmp #OC_TOP
        bcc :+
        ldx #2
:       stx cuo
        txa
        eor #2
        sta cvo
        ldx cedge
        lda edge_lo,x
        sta cub
        lda edge_hi,x
        sta cub+1

        lda cpo                 ; n = edge - P.u, du = Q.u - P.u, made positive
        clc
        adc cuo
        tax
        lda cqo
        clc
        adc cuo
        tay
        sec
        lda cub
        sbc cpt,x
        sta cn
        lda cub+1
        sbc cpt+1,x
        sta cn+1
        sec
        lda cpt,y
        sbc cpt,x
        sta cdu
        lda cpt+1,y
        sbc cpt+1,x
        sta cdu+1
        bpl :+
        sec
        lda #0
        sbc cn
        sta cn
        lda #0
        sbc cn+1
        sta cn+1
        sec
        lda #0
        sbc cdu
        sta cdu
        lda #0
        sbc cdu+1
        sta cdu+1

:       lda cpo                 ; dv = Q.v - P.v: sign in cneg, magnitude in cdv
        clc
        adc cvo
        tax
        lda cqo
        clc
        adc cvo
        tay
        stz cneg
        sec
        lda cpt,y
        sbc cpt,x
        sta cdv
        lda cpt+1,y
        sbc cpt+1,x
        sta cdv+1
        bpl :+
        dec cneg
        sec
        lda #0
        sbc cdv
        sta cdv
        lda #0
        sbc cdv+1
        sta cdv+1

:       jsr muldiv              ; dd0/dd1 = round(|dv| * n / du)

        lda cpo                 ; P.v += (or -=) that, P.u = the edge
        clc
        adc cvo
        tax
        bit cneg
        bmi :+
        clc
        lda cpt,x
        adc dd0
        sta cpt,x
        lda cpt+1,x
        adc dd1
        sta cpt+1,x
        bra :++
:       sec
        lda cpt,x
        sbc dd0
        sta cpt,x
        lda cpt+1,x
        sbc dd1
        sta cpt+1,x
:       lda cpo
        clc
        adc cuo
        tax
        lda cub
        sta cpt,x
        lda cub+1
        sta cpt+1,x
        rts
.endproc

; Sutherland-Hodgman clipping against [0,width] x [0,height], then a triangle fan.
; Seven vertices suffice for a triangle clipped against four half-planes.
.segment "BSS"
vex_tri_clip_poly:   .res 28
vex_tri_clip_out:    .res 28
vex_tri_clip_save:   .res 12
vex_tri_clip_end:    .res 1
vex_tri_clip_i:      .res 1
vex_tri_clip_prev:   .res 1
vex_tri_clip_po:     .res 1
vex_tri_clip_co:     .res 1
vex_tri_clip_o:      .res 1
vex_tri_clip_edge:   .res 1
vex_tri_clip_fan:    .res 1
.segment "CODE"

.proc vex_tri_clip
        jsr vex_tri_front
        bcs :+
        rts
:       ldx #0
        ldy #0
save:   lda vex_tx,x
        sta vex_tri_clip_poly,y
        sta vex_tri_clip_save,y
        lda vex_txh,x
        sta vex_tri_clip_poly+1,y
        sta vex_tri_clip_save+1,y
        lda vex_ty,x
        sta vex_tri_clip_poly+2,y
        sta vex_tri_clip_save+2,y
        lda vex_tyh,x
        sta vex_tri_clip_poly+3,y
        sta vex_tri_clip_save+3,y
        iny
        iny
        iny
        iny
        inx
        cpx #3
        bne save
        lda #12
        sta vex_tri_clip_end
        stz vex_tri_clip_edge

edge:   lda vex_tri_clip_edge
        and #2
        sta vex_clip_cuo
        eor #2
        sta vex_clip_cvo
        stz vex_clip_cub
        stz vex_clip_cub+1
        lda vex_tri_clip_edge
        and #1
        beq :+
        ldx vex_clip_cuo
        beq width
        lda vex_tgt_maxy
        bra bound
width:  lda vex_tgt_maxx
bound:
        clc
        adc #1
        sta vex_clip_cub
        lda #0
        adc #0
        sta vex_clip_cub+1
:       stz vex_tri_clip_o
        stz vex_tri_clip_i
        lda vex_tri_clip_end
        sec
        sbc #4
        sta vex_tri_clip_prev
        tax
        jsr outside
        sta vex_tri_clip_po

point:  ldx vex_tri_clip_i
        jsr outside
        sta vex_tri_clip_co
        eor vex_tri_clip_po
        beq current
        ldx vex_tri_clip_prev
        ldy #0
:       lda vex_tri_clip_poly,x
        sta vex_clip_cpt,y
        inx
        iny
        cpy #4
        bne :-
        ldx vex_tri_clip_i
:       lda vex_tri_clip_poly,x
        sta vex_clip_cpt,y
        inx
        iny
        cpy #8
        bne :-
        lda #0                  ; always round from the outside endpoint
        ldx #4
        ldy vex_tri_clip_po
        bne :+
        lda #4
        ldx #0
:       sta vex_clip_cpo
        stx vex_clip_cqo
        jsr vex_clip_intersect
        ldx vex_clip_cpo
        ldy vex_tri_clip_o
        lda vex_clip_cpt,x
        sta vex_tri_clip_out,y
        lda vex_clip_cpt+1,x
        sta vex_tri_clip_out+1,y
        lda vex_clip_cpt+2,x
        sta vex_tri_clip_out+2,y
        lda vex_clip_cpt+3,x
        sta vex_tri_clip_out+3,y
        tya
        clc
        adc #4
        sta vex_tri_clip_o
current:
        lda vex_tri_clip_co
        bne advance
        ldx vex_tri_clip_i
        ldy vex_tri_clip_o
        lda vex_tri_clip_poly,x
        sta vex_tri_clip_out,y
        lda vex_tri_clip_poly+1,x
        sta vex_tri_clip_out+1,y
        lda vex_tri_clip_poly+2,x
        sta vex_tri_clip_out+2,y
        lda vex_tri_clip_poly+3,x
        sta vex_tri_clip_out+3,y
        tya
        clc
        adc #4
        sta vex_tri_clip_o
advance:
        lda vex_tri_clip_co
        sta vex_tri_clip_po
        lda vex_tri_clip_i
        sta vex_tri_clip_prev
        clc
        adc #4
        sta vex_tri_clip_i
        cmp vex_tri_clip_end
        beq :+
        jmp point
:       lda vex_tri_clip_o
        cmp #12
        bcs :+
        jmp restore
:       sta vex_tri_clip_end
        tax
copy:   dex
        lda vex_tri_clip_out,x
        sta vex_tri_clip_poly,x
        cpx #0
        bne copy
        inc vex_tri_clip_edge
        lda vex_tri_clip_edge
        cmp #4
        beq :+
        jmp edge

:       lda #4
        sta vex_tri_clip_fan
fan:    ldx #0
        ldy #0
        jsr vertex
        ldx vex_tri_clip_fan
        ldy #1
        jsr vertex
        ldx vex_tri_clip_fan
        inx
        inx
        inx
        inx
        ldy #2
        jsr vertex
        jsr vex_tri_draw_inside
        lda vex_tri_clip_fan
        clc
        adc #4
        sta vex_tri_clip_fan
        adc #4
        cmp vex_tri_clip_end
        bcc fan

restore:
        ldx #0
        ldy #0
:       lda vex_tri_clip_save,y
        sta vex_tx,x
        lda vex_tri_clip_save+1,y
        sta vex_txh,x
        lda vex_tri_clip_save+2,y
        sta vex_ty,x
        lda vex_tri_clip_save+3,y
        sta vex_tyh,x
        iny
        iny
        iny
        iny
        inx
        cpx #3
        bne :-
        rts

vertex: lda vex_tri_clip_poly,x
        sta vex_tx,y
        lda vex_tri_clip_poly+1,x
        sta vex_txh,y
        lda vex_tri_clip_poly+2,x
        sta vex_ty,y
        lda vex_tri_clip_poly+3,x
        sta vex_tyh,y
        rts

outside:
        txa
        clc
        adc vex_clip_cuo
        tax
        lda vex_tri_clip_edge
        and #1
        bne upper
        lda vex_tri_clip_poly+1,x
        bmi no
        lda #0
        rts
upper:  lda vex_tri_clip_poly+1,x
        bmi inside
        cmp vex_clip_cub+1
        bcc inside
        bne no
        lda vex_clip_cub
        cmp vex_tri_clip_poly,x
        bcc no
inside: lda #0
        rts
no:     lda #1
        rts
.endproc

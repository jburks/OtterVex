; Ship-local rotations use a normalized Q14 quaternion, right-multiplied by
; one 1/256-turn step. The IRQ collects held-key steps at the VGA VSYNC rate.
KEY_HANDLER = $032E
CONTROL_IRQ = $0314
GETIN = $FFE4
CONTROL_RATE = 184              ; 60.16 degrees/second at 59.5238095 VSYNCs/second.

.segment "RODATA"
control_keys: .byte $12, $20, $1F, $21, $11, $13, $6E ; W S A D Q E Escape, KERNAL keynums.
control_bits: .byte 1, 2, 4, 8, 16, 32, 64
control_positive: .byte 2, 32, 8
control_negative: .byte 1, 16, 4
control_masks: .byte 3, 48, 12
control_first: .byte 2, 4, 6
control_second_a: .byte 4, 2, 2
control_second_b: .byte 6, 6, 4
control_initial: .word 16143, 2801, 0, 0 ; w,x,y,z: yaw 0, pitch 14/256 turns.
control_product_a: .byte 2, 4, 6, 2, 2, 4, 0, 0, 0
control_product_b: .byte 2, 4, 6, 4, 6, 6, 2, 4, 6
control_matrix_a: .byte 2, 6, 8, 6, 0, 10, 8, 10, 0
control_matrix_b: .byte 4, 16, 14, 16, 4, 12, 14, 12, 2
control_matrix_op: .byte 0, 1, 2, 2, 0, 1, 1, 2, 0 ; diagonal, subtract, add.

.segment "BSS"
control_quat: .res 8
control_next: .res 8
control_pending: .res 6
control_steps: .res 6
control_held: .res 1
control_exit: .res 1
control_phase: .res 1
control_event: .res 1
control_old_key: .res 2
control_old_irq: .res 2
control_axis: .res 1
control_index: .res 1
control_left: .res 1
control_right: .res 1
control_sine: .res 2
control_a: .res 2
control_b: .res 2
control_result: .res 2
control_raw: .res 1
control_pair: .res 2
control_norm: .res 2
control_factor: .res 2
control_products: .res 18

.segment "CODE"
start:  jsr vex_save_state
        jsr vex_init_video
        jsr vex_install_irq
        jsr controls_init
frame:  lda control_exit
        bne quit
        jsr animate
        jsr vex_begin_frame
        jsr draw_scene
        jsr vex_end_frame
        jsr vex_wait_vsync
        jsr vex_flip
drain:  jsr GETIN
        bne drain
        bra frame
quit:   jsr controls_restore
        jsr vex_restore_state
        rts

.proc controls_init
        php
        sei
        stz control_held
        stz control_exit
        stz control_phase
        ldx #5
:       stz control_pending,x
        dex
        bpl :-
        ldx #7
:       lda control_initial,x
        sta control_quat,x
        dex
        bpl :-
        lda KEY_HANDLER
        sta control_old_key
        lda KEY_HANDLER+1
        sta control_old_key+1
        lda CONTROL_IRQ
        sta control_old_irq
        lda CONTROL_IRQ+1
        sta control_old_irq+1
        lda #<controls_key
        sta KEY_HANDLER
        lda #>controls_key
        sta KEY_HANDLER+1
        lda #<controls_irq
        sta CONTROL_IRQ
        lda #>controls_irq
        sta CONTROL_IRQ+1
        plp
        rts
.endproc

.proc controls_restore
        php
        sei
        lda control_old_key
        sta KEY_HANDLER
        lda control_old_key+1
        sta KEY_HANDLER+1
        lda control_old_irq
        sta CONTROL_IRQ
        lda control_old_irq+1
        sta CONTROL_IRQ+1
        plp
        rts
.endproc

.proc controls_key
        sta control_event
        phx
        phy
        and #$7F
        ldx #6
search: cmp control_keys,x
        beq found
        dex
        bpl search
        ply
        plx
        lda control_event
        jmp (control_old_key)
found:  lda control_bits,x
        ldy control_event
        bmi release
        ora control_held
        sta control_held
        cpx #6
        bne done
        lda #1
        sta control_exit
        bra done
release:
        eor #$FF
        and control_held
        sta control_held
done:   ply
        plx
        lda #0
        rts
.endproc

.proc controls_irq
        pha
        phx
        phy
        lda VERA_ISR
        and #1
        beq done
        jsr controls_tick
done:   ply
        plx
        pla
        jmp (control_old_irq)
.endproc

.proc controls_tick
        clc
        lda control_phase
        adc #CONTROL_RATE
        sta control_phase
        bcc done
        ldx #2
axis:   lda control_held
        and control_masks,x
        cmp control_positive,x
        beq positive
        cmp control_negative,x
        bne next
        txa
        asl
        tay
        sec
        lda control_pending,y
        sbc #1
        sta control_pending,y
        lda control_pending+1,y
        sbc #0
        sta control_pending+1,y
        bra next
positive:
        txa
        asl
        tay
        clc
        lda control_pending,y
        adc #1
        sta control_pending,y
        lda control_pending+1,y
        adc #0
        sta control_pending+1,y
next:   dex
        bpl axis
done:   rts
.endproc

.proc animate
        php
        sei
        ldx #5
:       lda control_pending,x
        sta control_steps,x
        stz control_pending,x
        dex
        bpl :-
        plp
        jsr vex_mult_begin
        stz control_axis
axis:   lda control_axis
        asl
        tax
step:   lda control_steps,x
        ora control_steps+1,x
        beq next
        lda control_steps+1,x
        bmi negative
        lda control_steps,x
        bne :+
        dec control_steps+1,x
:       dec control_steps,x
        lda #<201
        sta control_sine
        stz control_sine+1
        bra rotate
negative:
        inc control_steps,x
        bne :+
        inc control_steps+1,x
:       lda #<-201
        sta control_sine
        lda #>-201
        sta control_sine+1
rotate: jsr controls_rotate
        lda control_axis
        asl
        tax
        bra step
next:   inc control_axis
        lda control_axis
        cmp #3
        bne axis
        rts
.endproc

.proc controls_rotate
        ldx control_axis
        stz control_left
        lda control_first,x
        sta control_right
        jsr controls_pair
        ldx control_axis
        cpx #1
        beq :+
        sec
        lda #0
        sbc control_sine
        sta control_sine
        lda #0
        sbc control_sine+1
        sta control_sine+1
:       lda control_second_a,x
        sta control_left
        lda control_second_b,x
        sta control_right
        jsr controls_pair
        ldx #7
:       lda control_next,x
        sta control_quat,x
        dex
        bpl :-
        jmp controls_normalize
.endproc

.macro CONTROL_LOAD offset, destination
        ldx offset
        lda control_quat,x
        sta destination
        lda control_quat+1,x
        sta destination+1
.endmacro
.macro CONTROL_COS
        lda #<16383
        sta control_b
        lda #>16383
        sta control_b+1
.endmacro
.macro CONTROL_SIN
        lda control_sine
        sta control_b
        lda control_sine+1
        sta control_b+1
.endmacro

.proc controls_pair
        CONTROL_LOAD control_left, control_a
        CONTROL_COS
        jsr controls_mul
        lda control_result
        sta control_pair
        lda control_result+1
        sta control_pair+1
        CONTROL_LOAD control_right, control_a
        CONTROL_SIN
        jsr controls_mul
        ldx control_left
        sec
        lda control_pair
        sbc control_result
        sta control_next,x
        lda control_pair+1
        sbc control_result+1
        sta control_next+1,x
        CONTROL_LOAD control_right, control_a
        CONTROL_COS
        jsr controls_mul
        lda control_result
        sta control_pair
        lda control_result+1
        sta control_pair+1
        CONTROL_LOAD control_left, control_a
        CONTROL_SIN
        jsr controls_mul
        ldx control_right
        clc
        lda control_pair
        adc control_result
        sta control_next,x
        lda control_pair+1
        adc control_result+1
        sta control_next+1,x
        rts
.endproc

; result = round(a*b / 16384), signed. ADDR1 reads the multiplier scratch.
.proc controls_mul
        bit FX_ACCUM_RESET
        lda control_a
        sta FX_CACHE_L
        lda control_a+1
        sta FX_CACHE_M
        lda control_b
        sta FX_CACHE_H
        lda control_b+1
        sta FX_CACHE_U
        stz VERA_DATA0
        stz VERA_ADDR_L
        lda VERA_DATA1
        lda VERA_DATA1
        clc
        adc #$20
        sta control_raw
        lda VERA_DATA1
        adc #0
        sta control_result
        lda VERA_DATA1
        adc #0
        sta control_result+1
        asl control_raw
        rol control_result
        rol control_result+1
        asl control_raw
        rol control_result
        rol control_result+1
        rts
.endproc

; One Newton normalization step: q *= (3 - dot(q,q)) / 2.
.proc controls_normalize
        stz control_norm
        stz control_norm+1
        ldx #0
sum:    lda control_quat,x
        sta control_a
        sta control_b
        lda control_quat+1,x
        sta control_a+1
        sta control_b+1
        jsr controls_mul
        clc
        lda control_norm
        adc control_result
        sta control_norm
        lda control_norm+1
        adc control_result+1
        sta control_norm+1
        inx
        inx
        cpx #8
        bne sum
        sec
        lda #0
        sbc control_norm
        sta control_factor
        lda #$C0
        sbc control_norm+1
        lsr
        sta control_factor+1
        ror control_factor
        ldx #0
scale:  lda control_quat,x
        sta control_a
        lda control_quat+1,x
        sta control_a+1
        lda control_factor
        sta control_b
        lda control_factor+1
        sta control_b+1
        jsr controls_mul
        lda control_result
        sta control_quat,x
        lda control_result+1
        sta control_quat+1,x
        inx
        inx
        cpx #8
        bne scale
        rts
.endproc

.proc controls_matrix
        jsr vex_mult_begin
        stz control_index
product:
        ldy control_index
        ldx control_product_a,y
        lda control_quat,x
        sta control_a
        lda control_quat+1,x
        sta control_a+1
        ldx control_product_b,y
        lda control_quat,x
        sta control_b
        lda control_quat+1,x
        sta control_b+1
        jsr controls_mul
        tya
        asl
        tax
        lda control_result
        sta control_products,x
        lda control_result+1
        sta control_products+1,x
        inc control_index
        lda control_index
        cmp #9
        bne product
        stz control_index
matrix: ldy control_index
        ldx control_matrix_a,y
        lda control_products,x
        sta control_a
        lda control_products+1,x
        sta control_a+1
        ldx control_matrix_b,y
        lda control_products,x
        sta control_b
        lda control_products+1,x
        sta control_b+1
        lda control_matrix_op,y
        beq diagonal
        cmp #1
        beq subtract
        clc
        lda control_a
        adc control_b
        sta control_result
        lda control_a+1
        adc control_b+1
        bra convert
subtract:
        sec
        lda control_a
        sbc control_b
        sta control_result
        lda control_a+1
        sbc control_b+1
        bra convert
diagonal:
        clc
        lda control_a
        adc control_b
        sta control_result
        lda control_a+1
        adc control_b+1
        sta control_result+1
        sec
        lda #0
        sbc control_result
        sta control_result
        lda #$20
        sbc control_result+1
convert:
        sta control_result+1
        clc
        lda control_result
        adc #16
        sta control_result
        lda control_result+1
        adc #0
        sta control_result+1
        ldx #5
shift:  lda control_result+1
        cmp #$80
        ror control_result+1
        ror control_result
        dex
        bne shift
        tya
        asl
        tax
        lda control_result
        sta vex_xf_m,x
        lda control_result+1
        sta vex_xf_m+1,x
        inc control_index
        lda control_index
        cmp #9
        beq done
        jmp matrix
done:
        rts
.endproc

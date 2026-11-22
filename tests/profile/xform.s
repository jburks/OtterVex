; Profiling harness for the vertex transform: the demos' original software transform
; ("old": two rotations from vex_smul7, as demos/asm/teapot.s did it) next to the
; library's vex_transform, on the teapot's vertices. Run by tests/profile_transform.py,
; which loads this program into the emulator over MCP, sets the inputs below, runs an
; entry point between two breakpoints, and reads the cycle counter.
;
; Entry points (set pc, run, stop at the label ending in _end):
;   run_setup   builds the 16-bit source block from the teapot's 8-bit vertices
;   run_old     old_start .. old_end:   the demos' transform
;   run_rot     rot_start .. rot_end:   vex_xf_rotate
;   run_new     new_start .. new_end:   vex_transform
; Inputs (python writes them): h_n, h_yaw, h_pitch.

.include "vera.inc"
.include "ottervex.inc"

CAMZ = 330

.segment "CODE"
        jmp run_setup           ; (the program is only ever entered at the entry points)

TP_BYTES = 1
.segment "RODATA"
.include "teapot.inc"
.segment "CODE"

.segment "ZEROPAGE"
k:          .res 1
ca:         .res 1
sa:         .res 1
cb:         .res 1
sb:         .res 1
x1:         .res 1
z1:         .res 1
y2:         .res 1
t1:         .res 1
pl:         .res 2
ph:         .res 2

.segment "BSS"
h_n:        .res 1
h_yaw:      .res 1
h_pitch:    .res 1
src:        .res 6 * 256

.segment "CODE"
; The six source arrays at src, each h_n entries: x lo, x hi, y lo, y hi, z lo, z hi
.macro BUILD tab
        clc
        lda pl
        adc h_n
        sta ph
        lda pl + 1
        adc #0
        sta ph + 1
        ldy #0
:       lda tab,y
        sta (pl),y
        jsr sign
        sta (ph),y
        iny
        cpy h_n
        bne :-
        clc
        lda ph
        adc h_n
        sta pl
        lda ph + 1
        adc #0
        sta pl + 1
.endmacro

.proc run_setup
        sei
        lda #<src
        sta pl
        lda #>src
        sta pl + 1
        BUILD tp_x
        BUILD tp_y
        BUILD tp_z
setup_end:
        bra setup_end
sign:   cmp #$80
        lda #0
        bcc :+
        lda #$FF
:       rts
.endproc

; The original software transform (verbatim from the old teapot demo, loop count h_n)
.proc run_old
        sei
        ldx h_yaw
        lda vex_sintab,x
        sta sa
        txa
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta ca
        ldx h_pitch
        lda vex_sintab,x
        sta sb
        txa
        clc
        adc #64
        tax
        lda vex_sintab,x
        sta cb
old_start:
        jsr old_transform
old_end:
        bra old_end
.endproc

.proc old_transform
        stz k
vertex: ldx k
        lda tp_x,x
        ldy ca
        jsr vex_smul7
        sta t1
        ldx k
        lda tp_z,x
        ldy sa
        jsr vex_smul7
        clc
        adc t1
        sta x1
        ldx k
        lda tp_z,x
        ldy ca
        jsr vex_smul7
        sta t1
        ldx k
        lda tp_x,x
        ldy sa
        jsr vex_smul7
        eor #$FF
        sec
        adc t1
        sta z1
        ldx k
        lda tp_y,x
        ldy cb
        jsr vex_smul7
        sta t1
        lda z1
        ldy sb
        jsr vex_smul7
        eor #$FF
        sec
        adc t1
        sta y2
        ldx k
        lda tp_y,x
        ldy sb
        jsr vex_smul7
        sta t1
        lda z1
        ldy cb
        jsr vex_smul7
        clc
        adc t1
        jsr vex_sext
        clc
        adc #<CAMZ
        ldy k
        sta vex_strip_z,y
        txa
        adc #>CAMZ
        sta vex_strip_zh,y
        lda x1
        jsr vex_sext
        ldy k
        sta vex_strip_x,y
        txa
        sta vex_strip_xh,y
        lda y2
        jsr vex_sext
        ldy k
        sta vex_strip_y,y
        txa
        sta vex_strip_yh,y
        inc k
        lda k
        cmp h_n
        beq :+
        jmp vertex
:       rts
.endproc

.proc run_rot
        sei
        lda h_yaw
        sta vex_xf_yaw
        lda h_pitch
        sta vex_xf_pitch
rot_start:
        jsr vex_xf_rotate
rot_end:
        bra rot_end
.endproc

.proc run_new
        sei
        lda h_n
        sta vex_xf_n
        lda #<src
        sta vex_xf_src
        lda #>src
        sta vex_xf_src + 1
        stz vex_xf_t
        stz vex_xf_t + 1
        stz vex_xf_t + 2
        stz vex_xf_t + 3
        lda #<CAMZ
        sta vex_xf_t + 4
        lda #>CAMZ
        sta vex_xf_t + 5
        jsr vex_xf_dst_strip
new_start:
        jsr vex_transform
new_end:
        bra new_end
.endproc

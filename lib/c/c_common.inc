; Common header of the C adapter's objects (lib/c/c_*.s): the routines C calls, as
; wrappers around the library's public assembly interface (inc/ottervex.inc), which they
; are a client of like any assembly program. The C names are the public names with a
; leading underscore; declarations are in include/ottervex.h. Each group of wrappers is
; its own object in ottervex.lib, so a C program links only the groups it calls (and
; through them only the library modules those use); assembly programs link none. The
; library's zero page is in EXTZP (see cx16-ottervex.cfg).
;
; Calling convention (cc65 __fastcall__): the last argument is in A (and X, sreg for
; wider types), the others are on the C stack with the first deepest, a byte as one
; byte and an int as two (low first). The callee removes them. Results: A (X = 0).

.include "vera.inc"
.include "ottervex.inc"

.importzp sp, ptr1, tmp1, sreg
.import incsp1, incsp2, incsp6, addysp

; --- argument helpers ---------------------------------------------------------

; GETB off, dest: the byte at (sp)+off to dest
.macro GETB off, dest
        ldy #off
        lda (sp),y
        sta dest
.endmacro

; GETW off, dest: the 16-bit value at (sp)+off to dest, dest+1
.macro GETW off, dest
        ldy #off
        lda (sp),y
        sta dest
        iny
        lda (sp),y
        sta dest+1
.endmacro

; GETW2 off, lo, hi: the 16-bit value at (sp)+off, low byte to lo, high byte to hi
.macro GETW2 off, lo, hi
        ldy #off
        lda (sp),y
        sta lo
        iny
        lda (sp),y
        sta hi
.endmacro

; POP n: remove n bytes of arguments from the C stack
.macro POP n
.if n = 1
        jsr incsp1
.elseif n = 2
        jsr incsp2
.elseif n = 6
        jsr incsp6
.else
        ldy #n
        jsr addysp
.endif
.endmacro

; GETFAR off, dest: the unsigned long at (sp)+off as a 17-bit VRAM address (3 bytes) to
; dest; if its top byte is not 0, dest+2 = $FF, which the library's checks reject
.macro GETFAR off, dest
        ldy #off
        lda (sp),y
        sta dest
        iny
        lda (sp),y
        sta dest+1
        iny
        lda (sp),y
        sta dest+2
        iny
        lda (sp),y
        beq :+
        lda #$FF
        sta dest+2
:
.endmacro

; RESULT: return the library's result as an unsigned char: 0 if carry is clear, else A
; (the VEX_ERR_* code)
.macro RESULT
        bcs :+
        lda #0
:       ldx #0
        rts
.endmacro

; STRIP_CALL target: the strip wrappers (n on the stack, the colour in A)
.macro STRIP_CALL target
        sta vex_strip_color
        GETB 0, vex_strip_n
        POP 1
        jmp target
.endmacro

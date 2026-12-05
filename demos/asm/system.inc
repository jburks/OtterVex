; The demos' frame loop and its statistics, built on the library's video routines
; (vex_init_video, vex_wait_vsync, vex_flip ...). Not part of the library: include it
; as it is, or copy it as a starting point for your own loop. It defines the names
; start, frame, quit, elapsed, total, drawn, idle, last, report and hexout.
;
; The program including this file provides:
;   draw_scene   draw the current frame (between vex_begin_frame and vex_end_frame)
;   animate      advance the animation by "elapsed" VSYNCs
; and execution starts at "start". Include it after ottervex.inc.
;
; The wait for VSYNC sleeps the CPU (WAI). Assemble with --asm-define SPIN_WAIT to
; wait in a counting loop instead: `idle` then measures spare CPU time, which the
; benchmarks use (the report's IDLE is 0 without it).
;
; In AUTOEXIT builds each frame's busy time is also measured from VERA's scan line
; (see sample_lines), which works with either wait.
;
; Assemble with --asm-define AUTOEXIT=n to quit after n VSYNCs and print frame
; statistics. Add --asm-define GIFREC to record the run when the emulator is
; started with "-gif <file>,wait".

CHROUT  = $FFD2
GETIN   = $FFE4
EMU_GIF = $9FB5                 ; emulator GIF recorder: 2 = record, 0 = pause

.segment "ZEROPAGE"
last:       .res 1              ; vex_frames at the previous frame
elapsed:    .res 1              ; VSYNCs since the previous frame
total:      .res 2              ; VSYNCs since start
drawn:      .res 2              ; frames drawn since start
idle:       .res 3              ; VSYNC wait loop iterations since start

.ifdef AUTOEXIT
.segment "BSS"
fstart:     .res 1              ; frames when the current frame's work began
sfr:        .res 1              ; sample_lines: frames at the sample
sline:      .res 1              ; and the scan line's bit 8 and bits 7:0
lines:      .res 3              ; busy scan lines, all frames
linemax:    .res 2              ; busy scan lines, longest frame
rel:        .res 2
.endif

.segment "CODE"
start:  jsr vex_save_state
        jsr vex_init_video
.ifdef WIRE_SHADED
        jsr init_wire_shading
.endif
        jsr vex_install_irq
.ifdef REDRAW
        lda #VEX_ERASE_REDRAW   ; (assemble with --asm-define REDRAW to erase by redrawing)
        sta vex_erase_mode
.endif

        lda vex_frames
        sta last
.ifdef AUTOEXIT
        sta fstart
        stz lines               ; (BSS is not cleared)
        stz lines+1
        stz lines+2
        stz linemax
        stz linemax+1
.endif
frame:
        jsr vex_begin_frame
        jsr draw_scene
        jsr vex_end_frame
.ifdef AUTOEXIT
        jsr sample_lines
.endif

.ifdef SPIN_WAIT
        lda vex_frames              ; wait for the next VSYNC in a loop that counts its
:       inc idle                ; iterations: a measure of spare CPU time
        bne :+
        inc idle+1
        bne :+
        inc idle+2
:       cmp vex_frames
        beq :--
.else
        jsr vex_wait_vsync          ; the CPU sleeps (WAI) until the VSYNC
.endif
.ifdef AUTOEXIT
        lda vex_frames              ; the next frame's work starts now
        sta fstart
.endif
        jsr vex_flip

        lda vex_frames
        sec
        sbc last
        sta elapsed
        lda vex_frames
        sta last
        clc
        lda total
        adc elapsed
        sta total
        bcc :+
        inc total+1
:       inc drawn
        bne :+
        inc drawn+1
:
.ifdef GIFREC
        lda drawn+1             ; start recording once the first frame is on screen
        bne :+
        lda drawn
        cmp #2
        bne :+
        lda #2
        sta EMU_GIF
:
.endif
        jsr animate

.ifdef AUTOEXIT
        lda total
        cmp #<AUTOEXIT
        lda total+1
        sbc #>AUTOEXIT
        bcs quit                ; total >= AUTOEXIT
.endif
        jsr GETIN
        beq frame
quit:
.ifdef GIFREC
        stz EMU_GIF
.endif
        jsr vex_restore_state
        jmp report

.ifdef AUTOEXIT
; sample_lines: add this frame's busy time, in scan lines, to `lines` and update
; `linemax`. The work starts just after a VSYNC (scan line 480, where the interrupt
; is) and the sample is taken when drawing ends, so the busy time is
;       VSYNCs since the start * 525 + (scan line - 480) mod 525.
; VERA's scan line is 9 bits (bit 8 is IEN bit 6) and reads 511 for lines 511-524,
; so a sample of 511 is counted as line 518 (the middle): at most 7 lines wrong, in
; frames that end 31-44 lines after the VSYNC. (The emulator instead reads lines
; 512-524 as 0-12, which counts those samples 13 lines too long.) One line is 256 CPU cycles (VGA timing: 8 MHz / 60 Hz
; / 525 lines). The scan line and the frame count are read together, repeating
; if a VSYNC or the line's bit 8 changes between the reads.
.proc sample_lines
again:  lda vex_frames
        sta sfr
        lda VERA_IEN
        and #$40
        tax                     ; X = bit 8 (as $40)
        lda VERA_SCANLINE
        tay                     ; Y = bits 7:0
        lda VERA_IEN
        and #$40
        stx sline
        cmp sline
        bne again
        lda vex_frames
        cmp sfr
        bne again

        cpx #0
        beq early
        cpy #$FF
        beq saturated
        cpy #$E0
        bcs late
        tya                     ; lines 256-479: line + 45 = low + 301
        clc
        adc #<301
        sta rel
        lda #>301
        adc #0
        sta rel+1
        bra have
early:  tya                     ; lines 0-255: line + 45
        clc
        adc #45
        sta rel
        lda #0
        adc #0
        sta rel+1
        bra have
late:   tya                     ; lines 480-510: line - 480
        sec
        sbc #$E0
        sta rel
        stz rel+1
        bra have
saturated:
        lda #38                 ; 511-524: line 518 - 480
        sta rel
        stz rel+1

have:   lda sfr                 ; + 525 per VSYNC since the work began
        sec
        sbc fstart
        tax
        beq add
:       clc
        lda rel
        adc #<525
        sta rel
        lda rel+1
        adc #>525
        sta rel+1
        dex
        bne :-
add:    clc
        lda lines
        adc rel
        sta lines
        lda lines+1
        adc rel+1
        sta lines+1
        bcc :+
        inc lines+2
:       lda rel+1
        cmp linemax+1
        bcc done
        bne big
        lda rel
        cmp linemax
        bcc done
big:    lda rel
        sta linemax
        lda rel+1
        sta linemax+1
done:   rts
.endproc
.endif

; Print "FRAMES DRAWN $xxxx IN $xxxx VSYNCS, IDLE $xxxxxx".
.proc report
        ldx #0
:       lda msg1,x
        beq :+
        jsr CHROUT
        inx
        bra :-
:       lda drawn+1
        jsr hexout
        lda drawn
        jsr hexout
        ldx #0
:       lda msg2,x
        beq :+
        jsr CHROUT
        inx
        bra :-
:       lda total+1
        jsr hexout
        lda total
        jsr hexout
        ldx #0
:       lda msg3,x
        beq :+
        jsr CHROUT
        inx
        bra :-
:       lda idle+2
        jsr hexout
        lda idle+1
        jsr hexout
        lda idle
        jsr hexout
.ifdef AUTOEXIT
        ldx #0
:       lda msg5,x
        beq :+
        jsr CHROUT
        inx
        bra :-
:       lda lines+2
        jsr hexout
        lda lines+1
        jsr hexout
        lda lines
        jsr hexout
        ldx #0
:       lda msg6,x
        beq :+
        jsr CHROUT
        inx
        bra :-
:       lda linemax+1
        jsr hexout
        lda linemax
        jsr hexout
.endif
        ldx #0
:       lda msg4,x
        beq :+
        jsr CHROUT
        inx
        bra :-
:       rts
msg1:   .byte "frames drawn $", 0
msg2:   .byte " in $", 0
msg3:   .byte " vsyncs, idle $", 0
.ifdef AUTOEXIT
msg5:   .byte ", lines $", 0
msg6:   .byte ", max $", 0
.endif
msg4:   .byte $0D, 0
.endproc

.proc hexout
        pha
        lsr a
        lsr a
        lsr a
        lsr a
        jsr digit
        pla
        and #$0F
digit:  cmp #10
        bcc :+
        adc #6                  ; carry set: +7 to reach 'A'
:       adc #'0'
        jmp CHROUT
.endproc

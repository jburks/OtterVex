; The unrolled pixel run that VERA's line helper is fed through, shared by lines (each
; line is a run of major+1 pixel writes) and filled triangles (each span is one), and
; the table of where to enter it. Its own module, so that a program drawing only
; filled shapes does not link the line routines and their records.

.segment "CODE"
vex_plot_run:
.repeat 320
        sta VERA_DATA1
.endrepeat
vex_plot_end:
        jmp (vex_plot_ret)

.segment "RODATA"
; plot_entry[major] = where to enter vex_plot_run for major+1 pixels
; (Read with X, so 256 entries; page-aligned, see vertex.inc.)
.align 256
vex_plot_entry_lo:
.repeat 256, i
        .byte <(vex_plot_end - 3 * (i + 1))
.endrepeat
vex_plot_entry_hi:
.repeat 256, i
        .byte >(vex_plot_end - 3 * (i + 1))
.endrepeat
.segment "CODE"

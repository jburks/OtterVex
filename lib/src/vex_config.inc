; Library configuration and sizes. Define SCREEN_W, SCREEN_H or ERASE_MODE (e.g.
; with --asm-define, as the Makefile's VEX_DEFINES does) to override the defaults.

.ifndef SCREEN_W
SCREEN_W     = 180              ; visible playfield (bitmap rows stay 320 wide)
.endif
.ifndef SCREEN_H
SCREEN_H     = 240
.endif
; Ways to erase the draw buffer at the start of a frame (vex_erase_mode)
ERASE_REDRAW = 0                ; redraw what was drawn there, in color 0
ERASE_FILL   = 1                ; clear the visible window with 32-bit cache writes
ERASE_RECT   = 2                ; clear only the rectangle the program said it drew in
ERASE_AUTO   = 3                ; clear only the rectangle the library tracked (lines, triangles)
.ifndef ERASE_MODE
ERASE_MODE   = ERASE_FILL       ; default; override with --asm-define ERASE_MODE=0
.endif
; Coordinates inside a drawing window are single bytes, so a window is at most 256
; pixels each way (and the screen bitmap has 240 rows).
.assert SCREEN_W <= 256, error, "SCREEN_W must be at most 256"
.assert SCREEN_H <= 240, error, "SCREEN_H must be at most 240"

; The VRAM layout (the two screen buffers and the multiplier scratch) is chosen at run time:
; vex_buf0_addr, vex_buf1_addr, vex_scratch_addr (core.inc), checked by vex_init_video.
SCRATCH      = $00              ; the scratch's low byte: it is 256-byte aligned, so the code
                                ; addresses its bytes with immediates (#<SCRATCH + n)
BUF_SIZE     = 38400            ; bytes in a screen buffer (320 x 240, 4 bits a pixel)
VRAM_LIMIT   = $1F9C0           ; VERA's registers in VRAM (PSG, palette, sprite attributes) start here

MAXVERTS = 32
MAXSTRIP = 48                   ; triangle strip vertices
VSLOTS   = 248                  ; vertex slots for shapes, strips and meshes; the
                                ; special slots below take the rest of a byte
MAXREC   = 255                  ; line records per buffer
SPRREC   = 64                   ; line records when drawing into a sprite (the list is
                                ; plotted early when full, and is not kept for erasing)

MAXTRI   = 32                   ; triangle records per buffer

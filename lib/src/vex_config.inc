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

SCRATCH      = $3600            ; VRAM $13600, just past the second buffer:
SCRATCH_BANK = 1                ; multiplier results are written here

MAXVERTS = 32
MAXSTRIP = 48                   ; triangle strip vertices
VSLOTS   = 248                  ; vertex slots for shapes, strips and meshes; the
                                ; special slots below take the rest of a byte
MAXREC   = 255                  ; line records per buffer
SPRREC   = 64                   ; line records when drawing into a sprite (the list is
                                ; plotted early when full, and is not kept for erasing)

MAXTRI   = 32                   ; triangle records per buffer

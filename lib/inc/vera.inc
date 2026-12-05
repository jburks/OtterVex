; VERA register equates (see x16-docs chapters 9 and 10)

VERA_ADDR_L     = $9F20
VERA_ADDR_M     = $9F21
VERA_ADDR_H     = $9F22
VERA_DATA0      = $9F23
VERA_DATA1      = $9F24
VERA_CTRL       = $9F25
VERA_IEN        = $9F26
VERA_ISR        = $9F27
VERA_SCANLINE   = $9F28         ; read: current scan line, bits 7:0 (bit 8 is VERA_IEN bit 6)

; DCSEL = 0
VERA_DC_VIDEO   = $9F29
VERA_DC_HSCALE  = $9F2A
VERA_DC_VSCALE  = $9F2B

; DCSEL = 1
VERA_DC_VSTART  = $9F2B
VERA_DC_VSTOP   = $9F2C
VERA_DC_HSTART  = $9F29         ; active area, in 4-pixel units of the 640-pixel line
VERA_DC_HSTOP   = $9F2A

VERA_L0_CONFIG  = $9F2D
VERA_L0_MAPBASE = $9F2E
VERA_L0_TILEBASE = $9F2F
VERA_L0_HSCROLL_H = $9F31       ; bitmap mode: palette offset

; DCSEL = 2
FX_CTRL         = $9F29
FX_MULT         = $9F2C
; DCSEL = 3
FX_X_INCR_L     = $9F29
FX_X_INCR_H     = $9F2A
FX_Y_INCR_L     = $9F2B             ; polygon fill: the right edge's increment
FX_Y_INCR_H     = $9F2C
; DCSEL = 4
FX_X_POS_L      = $9F29             ; polygon fill: left and right edge positions
FX_X_POS_H      = $9F2A
FX_Y_POS_L      = $9F2B
FX_Y_POS_H      = $9F2C
; DCSEL = 5
FX_POLY_FILL_L  = $9F2B             ; read: polygon fill length (low / high)
FX_POLY_FILL_H  = $9F2C
; DCSEL = 6
FX_CACHE_L      = $9F29
FX_CACHE_M      = $9F2A
FX_CACHE_H      = $9F2B
FX_CACHE_U      = $9F2C
FX_ACCUM_RESET  = $9F29         ; read: reset multiplier accumulator
FX_ACCUM        = $9F2A         ; read: accumulator += cache multiply

; CTRL values: DCSEL in bits 6:1, ADDRSEL in bit 0. (Plain constants: a ca65
; .define macro like DCSEL(n) swallows a following "| 1" into its argument.)
DCSEL1          = 1 << 1
DCSEL2          = 2 << 1
DCSEL3          = 3 << 1
DCSEL4          = 4 << 1
DCSEL5          = 5 << 1
DCSEL6          = 6 << 1
ADDRSEL1        = 1

; FX_CTRL bits
FX_TRANSP       = $80
FX_CACHE_WRITE  = $40
FX_4BIT         = $04
FX_LINE         = $01
FX_POLY         = $02

; FX_MULT bits
FX_MULT_ENABLE  = $10

; ADDRx_H: increment index in bits 7:4, DECR bit 3, nibble increment bit 2,
; nibble address bit 1, VRAM address bit 16 in bit 0
INC_4           = $30
INC_PLUS160     = $D0
INC_MINUS160    = $D8
INC_PLUS_HALF   = $04           ; nibble increment, no main increment

PALETTE         = $FA00         ; VRAM $1FA00 (bank bit 1)

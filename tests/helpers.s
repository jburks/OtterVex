; Test helpers, built to build/helpers.bin and loaded at $9400 by the tests
; (not part of the demos). The emulator's testbench can't stream VRAM (its
; memory reads don't advance VERA's address), so these read VRAM through DATA0
; for it. VERA ADDR0 must be set to the start address, with increment 1, before
; calling either.
.setcpu "65C02"
; Below the C software stack's reserved $9700-$9EFF area.
COUNT = $9300                   ; scan result (16-bit)
PAGES = $9302                   ; copy, hash: pages to copy to $5000 / to hash
HASH  = $9304                   ; hash result: 16-bit rotating hash, then 16-bit byte sum

.org $9400
; scan: COUNT = the number of non-zero bytes in one 38400-byte buffer
scan:   ldx #150                ; 150 pages
        ldy #0
        stz COUNT
        stz COUNT+1
@loop:  lda $9F23
        beq @skip
        inc COUNT
        bne @skip
        inc COUNT+1
@skip:  iny
        bne @loop
        dex
        bne @loop
        rts

.res $9440 - *
; copy: copy PAGES pages of VRAM to $5000
copy:   ldx PAGES
        ldy #0
        lda #$50
        sta @dst+2
@loop:  lda $9F23
@dst:   sta $5000,y
        iny
        bne @loop
        inc @dst+2
        dex
        bne @loop
        rts

.res $9480 - *
; hash: HASH = a 16-bit hash (rotate left, xor the byte) and HASH+2 = the 16-bit sum
; of the bytes, over PAGES pages of VRAM. Compares VRAM contents without reading
; every byte over the testbench's RPC.
hash:   ldx PAGES
        ldy #0
        stz HASH
        stz HASH+1
        stz HASH+2
        stz HASH+3
@loop:  lda $9F23
        pha
        clc
        adc HASH+2
        sta HASH+2
        bcc @s
        inc HASH+3
@s:     pla
        eor HASH
        sta HASH
        asl HASH
        rol HASH+1
        bcc @c
        inc HASH
@c:     iny
        bne @loop
        dex
        bne @loop
        rts

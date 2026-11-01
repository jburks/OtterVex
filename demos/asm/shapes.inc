; Demo shapes. See draw_shape in lib/shape.inc for the format. Vertex words are
; masked with $FFFF because ca65's .word rejects negative values.

; Eight-pointed star, used for the tunnel rings.
shape_ring:
        .byte 16, 118           ; vertices, bounding radius
        .word    0 & $FFFF, -118 & $FFFF,   32 & $FFFF,  -77 & $FFFF
        .word   83 & $FFFF,  -83 & $FFFF,   77 & $FFFF,  -32 & $FFFF
        .word  118 & $FFFF,    0 & $FFFF,   77 & $FFFF,   32 & $FFFF
        .word   83 & $FFFF,   83 & $FFFF,   32 & $FFFF,   77 & $FFFF
        .word    0 & $FFFF,  118 & $FFFF,  -32 & $FFFF,   77 & $FFFF
        .word  -83 & $FFFF,   83 & $FFFF,  -77 & $FFFF,   32 & $FFFF
        .word -118 & $FFFF,    0 & $FFFF,  -77 & $FFFF,  -32 & $FFFF
        .word  -83 & $FFFF,  -83 & $FFFF,  -32 & $FFFF,  -77 & $FFFF
        .byte $80, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,0
        .byte $FF

; Dart-shaped ship with a centre spine.
shape_ship:
        .byte 8, 44             ; vertices, bounding radius
        .word    0 & $FFFF,  -44 & $FFFF,   32 & $FFFF,   28 & $FFFF
        .word   10 & $FFFF,   16 & $FFFF,    0 & $FFFF,   30 & $FFFF
        .word  -10 & $FFFF,   16 & $FFFF,  -32 & $FFFF,   28 & $FFFF
        .word    0 & $FFFF,  -22 & $FFFF,    0 & $FFFF,   10 & $FFFF
        .byte $80, 1,2,3,4,5,0
        .byte $86, 7
        .byte $FF

; Hexagon with its three long diagonals.
shape_crystal:
        .byte 6, 41             ; vertices, bounding radius
        .word    0 & $FFFF,  -40 & $FFFF,   35 & $FFFF,  -20 & $FFFF
        .word   35 & $FFFF,   20 & $FFFF
        .word    0 & $FFFF,   40 & $FFFF,  -35 & $FFFF,   20 & $FFFF
        .word  -35 & $FFFF,  -20 & $FFFF
        .byte $80, 1,2,3,4,5,0
        .byte $80, 3
        .byte $81, 4
        .byte $82, 5
        .byte $FF

; Square with a diamond inside it.
shape_square:
        .byte 8, 57             ; vertices, bounding radius
        .word  -40 & $FFFF,  -40 & $FFFF,   40 & $FFFF,  -40 & $FFFF
        .word   40 & $FFFF,   40 & $FFFF,  -40 & $FFFF,   40 & $FFFF
        .word    0 & $FFFF,  -28 & $FFFF,   28 & $FFFF,    0 & $FFFF
        .word    0 & $FFFF,   28 & $FFFF,  -28 & $FFFF,    0 & $FFFF
        .byte $80, 1,2,3,0
        .byte $84, 5,6,7,4
        .byte $FF

; Triangle with the triangle joining its edge midpoints.
shape_triangle:
        .byte 6, 50             ; vertices, bounding radius
        .word    0 & $FFFF,  -50 & $FFFF,   43 & $FFFF,   25 & $FFFF
        .word  -43 & $FFFF,   25 & $FFFF,   22 & $FFFF,  -12 & $FFFF
        .word    0 & $FFFF,   25 & $FFFF,  -22 & $FFFF,  -12 & $FFFF
        .byte $80, 1,2,0
        .byte $83, 4,5,3
        .byte $FF

; Five-pointed star drawn as one continuous line.
shape_star5:
        .byte 5, 51             ; vertices, bounding radius
        .word    0 & $FFFF,  -50 & $FFFF,   47 & $FFFF,  -15 & $FFFF
        .word   29 & $FFFF,   40 & $FFFF,  -29 & $FFFF,   40 & $FFFF
        .word  -47 & $FFFF,  -15 & $FFFF
        .byte $80, 2,4,1,3,0
        .byte $FF

; Tall diamond with a crossbar.
shape_diamond:
        .byte 4, 50             ; vertices, bounding radius
        .word    0 & $FFFF,  -50 & $FFFF,   30 & $FFFF,    0 & $FFFF
        .word    0 & $FFFF,   50 & $FFFF,  -30 & $FFFF,    0 & $FFFF
        .byte $80, 1,2,3,0
        .byte $83, 1
        .byte $FF

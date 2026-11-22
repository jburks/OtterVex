; 3D support: perspective projection, projecting whole vertex arrays, facing of
; a possibly near-plane-crossing triangle, and cutting edges at the near plane.

.segment "BSS"
pv_n:       .res 1              ; project_verts: the count,
pv_behind:  .res 1              ; and nonzero if some vertex was behind the near plane
px3:        .res 2              ; project: camera-space point in (16-bit signed;
py3:        .res 2              ; x right, y down, z = depth ahead of the camera)
pz3:        .res 2
prx:        .res 2              ; ... and its screen position out
pry:        .res 2
.segment "CODE"

; project: perspective-project the camera-space point px3, py3, pz3 (x right,
; y down, z = depth ahead of the camera) to the screen position prx, pry:
;   screen = centre + coordinate * FOCAL / z
; using proj[z] = round(FOCAL * 4096 / z) and the FX multiplier: the product of
; (coordinate * 16) and proj[z] has the projected offset in its top two bytes,
; rounded to nearest with bit 15.
; Needs Z_NEAR <= z < PROJ_SIZE and |x|, |y| < 2048; the result may be off
; screen. Requires mult_begin.
.proc project
        clc                     ; pptr = proj_lo + z; proj_hi follows at +PROJ_SIZE
        lda pz3
        adc #<proj_lo
        sta pptr
        lda pz3+1
        adc #>proj_lo
        sta pptr+1
        bit FX_ACCUM_RESET
        lda (pptr)
        sta FX_CACHE_H
        lda pptr+1
        clc
        adc #>PROJ_SIZE
        sta pptr+1
        lda (pptr)
        sta FX_CACHE_U

        lda px3+1               ; x * 16
        sta pptr+1              ; (pptr is free again)
        lda px3
        jsr times16
        stz VERA_DATA0          ; SCRATCH = x * 16 * proj[z]
        lda #<SCRATCH + 1
        sta VERA_ADDR_L
        lda VERA_DATA1          ; bit 15 rounds
        asl a
        lda VERA_DATA1
        adc tgt_cx
        sta prx
        lda VERA_DATA1
        adc #0
        sta prx+1

        lda py3+1               ; y * 16 (proj[z] is still in the cache)
        sta pptr+1
        lda py3
        jsr times16
        stz VERA_DATA0
        lda #<SCRATCH + 1
        sta VERA_ADDR_L
        lda VERA_DATA1          ; bit 15 rounds
        asl a
        lda VERA_DATA1
        adc tgt_cy
        sta pry
        lda VERA_DATA1
        adc #0
        sta pry+1
        rts

; times16: the cache's low half = (pptr+1 : A) * 16
times16:
        ldx #4
:       asl a
        rol pptr+1
        dex
        bne :-
        sta FX_CACHE_L
        lda pptr+1
        sta FX_CACHE_M
        rts
.endproc

; project_verts: for strip/mesh vertices 0..X-1 (camera space, in strip_x,
; strip_y, strip_z): vfront = $80 if in front of the near plane (z >= Z_NEAR),
; and if so its projected screen position in the vertex slot and its on-screen
; flag. Requires mult_begin. The same arithmetic as project (and bit-exact with it),
; fused into one loop that reads the arrays and writes the slots directly:
;   - proj[z] is looked up with the table's page address patched into the two
;     loads (z's high byte selects the page), and written to the cache once;
;   - the coordinate times 16 comes from two nibble tables, not shifts;
;   - the accumulator is reset once, since only cache writes follow;
;   - the on-screen test is inline.
; About 270 cycles a vertex in front of the near plane, against about 500 for
; copying each vertex through px3.. and calling project and onscreen.
.assert proj_hi - proj_lo = PROJ_SIZE, error, "proj_hi must follow proj_lo"
.proc project_verts
        stx pv_n
        stz pv_behind
        bit FX_ACCUM_RESET
        ldx #0
vert:   cpx pv_n
        bne :+
        rts
:       lda strip_zh,x          ; z >= Z_NEAR? (signed; Z_NEAR < 256)
        bmi behind
        bne front
        lda strip_z,x
        cmp #<Z_NEAR
        bcs front
behind: stz vfront,x
        stz von,x
        inc pv_behind
        inx
        jmp vert
front:  lda #$80
        sta vfront,x
        lda strip_zh,x          ; proj[z]: the table pages for z's high byte
        clc
        adc #>proj_lo
        sta pl1 + 2
        adc #>PROJ_SIZE         ; (proj_hi is PROJ_SIZE bytes on; carry is clear)
        sta pl2 + 2
        ldy strip_z,x
pl1:    lda proj_lo,y
        sta FX_CACHE_H
pl2:    lda proj_hi,y
        sta FX_CACHE_U

        lda strip_x,x           ; x * 16: low byte and the nibble that moves up
        tay
        lda nib_lo,y
        sta FX_CACHE_L
        lda nib_hi,y
        sta t
        lda strip_xh,x
        tay
        lda nib_lo,y
        ora t
        sta FX_CACHE_M
        stz VERA_DATA0          ; SCRATCH = x * 16 * proj[z]
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1          ; bit 15 rounds
        asl a
        lda VERA_DATA1
        adc tgt_cx
        sta vsxl,x
        lda VERA_DATA1
        adc #0
        sta vsxh,x

        lda strip_y,x           ; y * 16 (proj[z] is still in the cache)
        tay
        lda nib_lo,y
        sta FX_CACHE_L
        lda nib_hi,y
        sta t
        lda strip_yh,x
        tay
        lda nib_lo,y
        ora t
        sta FX_CACHE_M
        stz VERA_DATA0
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        asl a
        lda VERA_DATA1
        adc tgt_cy
        sta vsy,x
        lda VERA_DATA1
        adc #0
        sta vsyh,x

        bne off                 ; on screen? (A = y's high byte)
        lda tgt_maxy
        cmp vsy,x
        bcc off
        lda vsxh,x
        bne off
        lda tgt_maxx
        cmp vsxl,x
        bcc off
        lda #1
        bra set
off:    lda #0
set:    sta von,x
        inx
        jmp vert
.endproc

; facing3d: A = the facing of triangle sva, svb, svc (vertices projected by
; project_verts), bit 7 set = front: wholly in front of the near plane, its
; winding on screen; crossing it, the winding of its part in front (cut); wholly
; behind, 0.
.proc facing3d
        ldx sva                 ; all three in front?
        lda vfront,x
        ldx svb
        and vfront,x
        ldx svc
        and vfront,x
        bmi area
        ldx sva                 ; none in front: not drawn (A = 0)
        lda vfront,x
        ldx svb
        ora vfront,x
        ldx svc
        ora vfront,x
        bpl done
        jsr draw_strip3d_wire::cut
area:   jmp strip_area
done:   rts
.endproc

; near_point: vertex slot A = the point where the edge from strip vertex Y
; (behind the near plane) to strip vertex X (in front of it) crosses the plane,
; projected; with n = Z_NEAR - z(Y) and du = z(X) - z(Y), each of x and y is
;   v(Y) + round((v(X) - v(Y)) * n / du)
; Requires mult_begin.
.proc near_point
        sta npd
        sty npb
        stx npf
        sec                     ; n and du
        lda #<Z_NEAR
        sbc strip_z,y
        sta cn
        lda #>Z_NEAR
        sbc strip_zh,y
        sta cn+1
        sec
        lda strip_z,x
        sbc strip_z,y
        sta cdu
        lda strip_zh,x
        sbc strip_zh,y
        sta cdu+1
        sec                     ; x
        lda strip_x,x
        sbc strip_x,y
        sta cdv
        lda strip_xh,x
        sbc strip_xh,y
        sta cdv+1
        jsr lerp
        ldy npb
        clc
        lda strip_x,y
        adc dd0
        sta px3
        lda strip_xh,y
        adc dd1
        sta px3+1
        ldx npf                 ; y
        ldy npb
        sec
        lda strip_y,x
        sbc strip_y,y
        sta cdv
        lda strip_yh,x
        sbc strip_yh,y
        sta cdv+1
        jsr lerp
        ldy npb
        clc
        lda strip_y,y
        adc dd0
        sta py3
        lda strip_yh,y
        adc dd1
        sta py3+1
        lda #<Z_NEAR
        sta pz3
        lda #>Z_NEAR
        sta pz3+1
        jsr project
        ldx npd
        lda prx
        sta vsxl,x
        lda prx+1
        sta vsxh,x
        lda pry
        sta vsy,x
        lda pry+1
        sta vsyh,x
        lda #$80
        sta vfront,x
        jmp onscreen

; lerp: dd1:dd0 = round(cdv * cn / cdu), for signed cdv
lerp:   stz cneg
        lda cdv+1
        bpl :+
        dec cneg
        sec
        lda #0
        sbc cdv
        sta cdv
        lda #0
        sbc cdv+1
        sta cdv+1
:       jsr muldiv
        bit cneg
        bpl :+
        sec
        lda #0
        sbc dd0
        sta dd0
        lda #0
        sbc dd1
        sta dd1
:       rts
.endproc

; onscreen: von,X = 1 if vertex slot X is on screen, else 0
.proc onscreen
        stz von,x
        lda vsyh,x
        bne :+
        lda tgt_maxy
        cmp vsy,x
        bcc :+
        lda vsxh,x
        bne :+
        lda tgt_maxx
        cmp vsxl,x
        bcc :+
        inc von,x
:       rts
.endproc

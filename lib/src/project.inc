; 3D support: perspective projection, projecting whole vertex arrays, facing of
; a possibly near-plane-crossing triangle, and cutting edges at the near plane.

.segment "BSS"
ovx_proj_pv_n:       .res 1              ; vex_project_verts: the count,
ovx_proj_pv_behind:  .res 1              ; and nonzero if some vertex was behind the near plane
vex_px3:        .res 2              ; project: camera-space point in (16-bit signed;
vex_py3:        .res 2              ; x right, y down, z = depth ahead of the camera)
vex_pz3:        .res 2
vex_prx:        .res 2              ; ... and its screen position out
vex_pry:        .res 2
.segment "CODE"

; project: perspective-project the camera-space point vex_px3, vex_py3, vex_pz3 (x right,
; y down, z = depth ahead of the camera) to the screen position prx, pry:
;   screen = centre + coordinate * FOCAL / z
; using proj[z] = round(FOCAL * 4096 / z) and the FX multiplier: the product of
; (coordinate * 16) and proj[z] has the projected offset in its top two bytes,
; rounded to nearest with bit 15.
; Needs Z_NEAR <= z < PROJ_SIZE and |x|, |y| < 2048; the result may be off
; screen. Requires vex_mult_begin.
.proc vex_project
        clc                     ; pptr = ovx_tab_proj_lo + z; ovx_tab_proj_hi follows at +PROJ_SIZE
        lda vex_pz3
        adc #<ovx_tab_proj_lo
        sta ovx_pptr
        lda vex_pz3+1
        adc #>ovx_tab_proj_lo
        sta ovx_pptr+1
        bit FX_ACCUM_RESET
        lda (ovx_pptr)
        sta FX_CACHE_H
        lda ovx_pptr+1
        clc
        adc #>PROJ_SIZE
        sta ovx_pptr+1
        lda (ovx_pptr)
        sta FX_CACHE_U

        lda vex_px3+1               ; x * 16
        sta ovx_pptr+1              ; (pptr is free again)
        lda vex_px3
        jsr times16
        stz VERA_DATA0          ; SCRATCH = x * 16 * proj[z]
        lda #<SCRATCH + 1
        sta VERA_ADDR_L
        lda VERA_DATA1          ; bit 15 rounds
        asl a
        lda VERA_DATA1
        adc ovx_tgt_cx
        sta vex_prx
        lda VERA_DATA1
        adc #0
        sta vex_prx+1

        lda vex_py3+1               ; y * 16 (proj[z] is still in the cache)
        sta ovx_pptr+1
        lda vex_py3
        jsr times16
        stz VERA_DATA0
        lda #<SCRATCH + 1
        sta VERA_ADDR_L
        lda VERA_DATA1          ; bit 15 rounds
        asl a
        lda VERA_DATA1
        adc ovx_tgt_cy
        sta vex_pry
        lda VERA_DATA1
        adc #0
        sta vex_pry+1
        rts

; times16: the cache's low half = (pptr+1 : A) * 16
times16:
        ldx #4
:       asl a
        rol ovx_pptr+1
        dex
        bne :-
        sta FX_CACHE_L
        lda ovx_pptr+1
        sta FX_CACHE_M
        rts
.endproc

; vex_project_verts: for strip/mesh vertices 0..X-1 (camera space, in vex_strip_x,
; vex_strip_y, vex_strip_z): vfront = $80 if in front of the near plane (z >= Z_NEAR),
; and if so its projected screen position in the vertex slot and its on-screen
; flag. Requires vex_mult_begin. The same arithmetic as project (and bit-exact with it),
; fused into one loop that reads the arrays and writes the slots directly:
;   - proj[z] is looked up with the table's page address patched into the two
;     loads (z's high byte selects the page), and written to the cache once;
;   - the coordinate times 16 comes from two nibble tables, not shifts;
;   - the accumulator is reset once, since only cache writes follow;
;   - the on-screen test is inline.
; About 270 cycles a vertex in front of the near plane, against about 500 for
; copying each vertex through vex_px3.. and calling project and onscreen.
.assert ovx_tab_proj_hi - ovx_tab_proj_lo = PROJ_SIZE, error, "proj_hi must follow proj_lo"
.proc vex_project_verts
        stx ovx_proj_pv_n
        stz ovx_proj_pv_behind
        bit FX_ACCUM_RESET
        ldx #0
vert:   cpx ovx_proj_pv_n
        bne :+
        rts
:       lda vex_strip_zh,x          ; z >= Z_NEAR? (signed; Z_NEAR < 256)
        bmi behind
        bne front
        lda vex_strip_z,x
        cmp #<Z_NEAR
        bcs front
behind: stz vex_vfront,x
        stz vex_von,x
        inc ovx_proj_pv_behind
        inx
        jmp vert
front:  lda #$80
        sta vex_vfront,x
        lda vex_strip_zh,x          ; proj[z]: the table pages for z's high byte
        clc
        adc #>ovx_tab_proj_lo
        sta pl1 + 2
        adc #>PROJ_SIZE         ; (ovx_tab_proj_hi is PROJ_SIZE bytes on; carry is clear)
        sta pl2 + 2
        ldy vex_strip_z,x
pl1:    lda ovx_tab_proj_lo,y
        sta FX_CACHE_H
pl2:    lda ovx_tab_proj_hi,y
        sta FX_CACHE_U

        lda vex_strip_x,x           ; x * 16: low byte and the nibble that moves up
        tay
        lda ovx_tab_nib_lo,y
        sta FX_CACHE_L
        lda ovx_tab_nib_hi,y
        sta ovx_t
        lda vex_strip_xh,x
        tay
        lda ovx_tab_nib_lo,y
        ora ovx_t
        sta FX_CACHE_M
        stz VERA_DATA0          ; SCRATCH = x * 16 * proj[z]
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1          ; bit 15 rounds
        asl a
        lda VERA_DATA1
        adc ovx_tgt_cx
        sta vex_vsxl,x
        lda VERA_DATA1
        adc #0
        sta vex_vsxh,x

        lda vex_strip_y,x           ; y * 16 (proj[z] is still in the cache)
        tay
        lda ovx_tab_nib_lo,y
        sta FX_CACHE_L
        lda ovx_tab_nib_hi,y
        sta ovx_t
        lda vex_strip_yh,x
        tay
        lda ovx_tab_nib_lo,y
        ora ovx_t
        sta FX_CACHE_M
        stz VERA_DATA0
        lda #<(SCRATCH + 1)
        sta VERA_ADDR_L
        lda VERA_DATA1
        asl a
        lda VERA_DATA1
        adc ovx_tgt_cy
        sta vex_vsy,x
        lda VERA_DATA1
        adc #0
        sta vex_vsyh,x

        bne off                 ; on screen? (A = y's high byte)
        lda ovx_tgt_maxy
        cmp vex_vsy,x
        bcc off
        lda vex_vsxh,x
        bne off
        lda ovx_tgt_maxx
        cmp vex_vsxl,x
        bcc off
        lda #1
        bra set
off:    lda #0
set:    sta vex_von,x
        inx
        jmp vert
.endproc

; ovx_proj_facing3d: A = the facing of triangle sva, svb, svc (vertices projected by
; vex_project_verts), bit 7 set = front: wholly in front of the near plane, its
; winding on screen; crossing it, the winding of its part in front (cut); wholly
; behind, 0.
.proc ovx_proj_facing3d
        ldx ovx_strip_sva                 ; all three in front?
        lda vex_vfront,x
        ldx ovx_strip_svb
        and vex_vfront,x
        ldx ovx_strip_svc
        and vex_vfront,x
        bmi area
        ldx ovx_strip_sva                 ; none in front: not drawn (A = 0)
        lda vex_vfront,x
        ldx ovx_strip_svb
        ora vex_vfront,x
        ldx ovx_strip_svc
        ora vex_vfront,x
        bpl done
        jsr vex_draw_strip3d_wire::cut
area:   jmp ovx_strip_area
done:   rts
.endproc

; ovx_proj_near_point: vertex slot A = the point where the edge from strip vertex Y
; (behind the near plane) to strip vertex X (in front of it) crosses the plane,
; projected; with n = Z_NEAR - z(Y) and du = z(X) - z(Y), each of x and y is
;   v(Y) + round((v(X) - v(Y)) * n / du)
; Requires vex_mult_begin.
.proc ovx_proj_near_point
        sta ovx_s3d_npd
        sty ovx_s3d_npb
        stx ovx_s3d_npf
        sec                     ; n and du
        lda #<Z_NEAR
        sbc vex_strip_z,y
        sta vex_cn
        lda #>Z_NEAR
        sbc vex_strip_zh,y
        sta vex_cn+1
        sec
        lda vex_strip_z,x
        sbc vex_strip_z,y
        sta vex_cdu
        lda vex_strip_zh,x
        sbc vex_strip_zh,y
        sta vex_cdu+1
        sec                     ; x
        lda vex_strip_x,x
        sbc vex_strip_x,y
        sta vex_cdv
        lda vex_strip_xh,x
        sbc vex_strip_xh,y
        sta vex_cdv+1
        jsr lerp
        ldy ovx_s3d_npb
        clc
        lda vex_strip_x,y
        adc vex_dd0
        sta vex_px3
        lda vex_strip_xh,y
        adc vex_dd1
        sta vex_px3+1
        ldx ovx_s3d_npf                 ; y
        ldy ovx_s3d_npb
        sec
        lda vex_strip_y,x
        sbc vex_strip_y,y
        sta vex_cdv
        lda vex_strip_yh,x
        sbc vex_strip_yh,y
        sta vex_cdv+1
        jsr lerp
        ldy ovx_s3d_npb
        clc
        lda vex_strip_y,y
        adc vex_dd0
        sta vex_py3
        lda vex_strip_yh,y
        adc vex_dd1
        sta vex_py3+1
        lda #<Z_NEAR
        sta vex_pz3
        lda #>Z_NEAR
        sta vex_pz3+1
        jsr vex_project
        ldx ovx_s3d_npd
        lda vex_prx
        sta vex_vsxl,x
        lda vex_prx+1
        sta vex_vsxh,x
        lda vex_pry
        sta vex_vsy,x
        lda vex_pry+1
        sta vex_vsyh,x
        lda #$80
        sta vex_vfront,x
        jmp ovx_proj_onscreen

; lerp: vex_dd1:vex_dd0 = round(cdv * cn / cdu), for signed cdv
lerp:   stz ovx_clip_cneg
        lda vex_cdv+1
        bpl :+
        dec ovx_clip_cneg
        sec
        lda #0
        sbc vex_cdv
        sta vex_cdv
        lda #0
        sbc vex_cdv+1
        sta vex_cdv+1
:       jsr vex_muldiv
        bit ovx_clip_cneg
        bpl :+
        sec
        lda #0
        sbc vex_dd0
        sta vex_dd0
        lda #0
        sbc vex_dd1
        sta vex_dd1
:       rts
.endproc

; onscreen: von,X = 1 if vertex slot X is on screen, else 0
.proc ovx_proj_onscreen
        stz vex_von,x
        lda vex_vsyh,x
        bne :+
        lda ovx_tgt_maxy
        cmp vex_vsy,x
        bcc :+
        lda vex_vsxh,x
        bne :+
        lda ovx_tgt_maxx
        cmp vex_vsxl,x
        bcc :+
        inc vex_von,x
:       rts
.endproc

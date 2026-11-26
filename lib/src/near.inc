; The near plane z = Z_NEAR, for the wireframe 3D routines (vex_draw_strip3d_wire,
; vex_draw_mesh_wire): the facing of a triangle that may cross it, the cut of such a
; triangle, the projected point where an edge crosses it, and a 3D edge drawn up to it.
; (A program that projects only vertices in front of the plane, with vex_project_verts,
; does not link this module.)

.segment "BSS"
vex_near_tri3:       .res 3              ; vex_near_cut: a triangle being cut,
vex_near_poly:       .res 4              ; the vertices of its part in front,
vex_near_npoly:      .res 1
vex_near_nvnext:     .res 1              ; the next slot for a crossing point,
vex_near_cutk:       .res 1              ; the corner being walked,
vex_near_cv:         .res 1              ; and that corner and the next
vex_near_cw:         .res 1
vex_near_e3i:        .res 1              ; an edge's ends
vex_near_e3j:        .res 1
.segment "CODE"                        ; (small constant tables live in CODE: lib/src/vex.inc)
vex_near_cut_next:   .byte 1, 2, 0       ; vex_near_cut: the next corner of a triangle

; vex_near_facing: A = the facing of triangle sva, svb, svc (vertices projected by
; vex_project_verts), bit 7 set = front: wholly in front of the near plane, its
; winding on screen; crossing it, the winding of its part in front (cut); wholly
; behind, 0.
.proc vex_near_facing
        ldx vex_strip_sva                 ; all three in front?
        lda vex_vfront,x
        ldx vex_strip_svb
        and vex_vfront,x
        ldx vex_strip_svc
        and vex_vfront,x
        bmi area
        ldx vex_strip_sva                 ; none in front: not drawn (A = 0)
        lda vex_vfront,x
        ldx vex_strip_svb
        ora vex_vfront,x
        ldx vex_strip_svc
        ora vex_vfront,x
        bpl done
        jsr vex_near_cut
area:   jmp vex_strip_area
done:   rts
.endproc

; vex_near_point: vertex slot A = the point where the edge from strip vertex Y
; (behind the near plane) to strip vertex X (in front of it) crosses the plane,
; projected; with n = Z_NEAR - z(Y) and du = z(X) - z(Y), each of x and y is
;   v(Y) + round((v(X) - v(Y)) * n / du)
; Requires vex_mult_begin.
.proc vex_near_point
        sta vex_near_npd
        sty vex_near_npb
        stx vex_near_npf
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
        ldy vex_near_npb
        clc
        lda vex_strip_x,y
        adc vex_dd0
        sta vex_px3
        lda vex_strip_xh,y
        adc vex_dd1
        sta vex_px3+1
        ldx vex_near_npf                 ; y
        ldy vex_near_npb
        sec
        lda vex_strip_y,x
        sbc vex_strip_y,y
        sta vex_cdv
        lda vex_strip_yh,x
        sbc vex_strip_yh,y
        sta vex_cdv+1
        jsr lerp
        ldy vex_near_npb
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
        ldx vex_near_npd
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
        jmp vex_near_onscreen

; lerp: vex_dd1:vex_dd0 = round(cdv * cn / cdu), for signed cdv
lerp:   stz vex_clip_cneg
        lda vex_cdv+1
        bpl :+
        dec vex_clip_cneg
        sec
        lda #0
        sbc vex_cdv
        sta vex_cdv
        lda #0
        sbc vex_cdv+1
        sta vex_cdv+1
:       jsr vex_muldiv
        bit vex_clip_cneg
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
.proc vex_near_onscreen
        stz vex_von,x
        lda vex_vsyh,x
        bne :+
        lda vex_tgt_maxy
        cmp vex_vsy,x
        bcc :+
        lda vex_vsxh,x
        bne :+
        lda vex_tgt_maxx
        cmp vex_vsxl,x
        bcc :+
        inc vex_von,x
:       rts
.endproc

; vex_near_edge3: the 3D edge from strip vertex Y to strip vertex X (vex_draw_strip3d_wire,
; vex_draw_mesh_wire): drawn if any of it is in front of the near plane, cut there, and
; clipped to the target as needed. Requires vex_mult_begin.
.proc vex_near_edge3
        sty vex_near_e3i
        stx vex_near_e3j
        lda vex_vfront,y
        and vex_vfront,x
        bpl :+
        lda vex_von,y               ; both in front: projected already
        and vex_von,x
        beq clip
        jmp vex_line_core
clip:   jmp vex_clip_line
:       lda vex_vfront,y
        ora vex_vfront,x
        bmi :+
        rts                     ; both behind the near plane
:       lda vex_vfront,y
        bpl :+
        ldy vex_near_e3j                 ; Y in front, X behind: Y to X's crossing point
        ldx vex_near_e3i
        lda #NV0
        jsr vex_near_point
        ldy vex_near_e3i
        ldx #NV0
        jmp vex_clip_line
:       ldy vex_near_e3i                 ; X in front, Y behind: Y's crossing point to X
        ldx vex_near_e3j
        lda #NV0
        jsr vex_near_point
        ldy #NV0
        ldx vex_near_e3j
        jmp vex_clip_line
.endproc

; vex_near_cut: replace sva, svb, svc - a triangle crossing the near plane - with the
; first three vertices of its part in front of the plane, in the same order
; (walking its corners: a corner in front is kept, and where the next edge
; crosses the plane its crossing point is added, in slots NV0 and NV1).
.proc vex_near_cut
        lda vex_strip_sva
        sta vex_near_tri3
        lda vex_strip_svb
        sta vex_near_tri3+1
        lda vex_strip_svc
        sta vex_near_tri3+2
        stz vex_near_npoly
        lda #NV0
        sta vex_near_nvnext
        ldy #0
walk:   sty vex_near_cutk
        lda vex_near_tri3,y              ; cv = this corner, cw = the next
        sta vex_near_cv
        lda vex_near_cut_next,y
        tay
        lda vex_near_tri3,y
        sta vex_near_cw
        ldx vex_near_cv
        lda vex_vfront,x
        bpl :+
        ldy vex_near_npoly               ; in front: keep it
        txa
        sta vex_near_poly,y
        inc vex_near_npoly
:       ldx vex_near_cv                  ; does the edge to the next corner cross?
        lda vex_vfront,x
        ldx vex_near_cw
        eor vex_vfront,x
        bpl nocross
        ldx vex_near_cv
        lda vex_vfront,x
        bmi :+
        ldy vex_near_cv                  ; this corner behind, the next in front
        ldx vex_near_cw
        bra :++
:       ldy vex_near_cw                  ; this corner in front, the next behind
        ldx vex_near_cv
:       lda vex_near_nvnext
        jsr vex_near_point
        ldy vex_near_npoly
        lda vex_near_nvnext
        sta vex_near_poly,y
        inc vex_near_npoly
        inc vex_near_nvnext
nocross:
        ldy vex_near_cutk
        iny
        cpy #3
        bne walk
        lda vex_near_poly
        sta vex_strip_sva
        lda vex_near_poly+1
        sta vex_strip_svb
        lda vex_near_poly+2
        sta vex_strip_svc
        rts
.endproc

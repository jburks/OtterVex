"""clip_line: results match the bit-exact model (coordinates up to +/-16383);
clipped ends are on screen and within 1 pixel of the true line; whether a line is drawn agrees with exact
geometry (apart from lines grazing a corner within a pixel)."""
import random

from common import LV_SLOTS, Machine, Result, W, H, clip, distance_to_line, outcode, s16, segment_reaches_box


def run():
    mc = Machine()
    L = mc.L
    lv0, lv1 = LV_SLOTS
    res = Result('line clipping')
    random.seed(5)
    cases = [((-50, 100), (100, 100)), ((-50, -50), (230, 290)), ((90, -10), (90, 250)),
             ((-10, -10), (-5, 300)), ((-1, 0), (-1, H - 1)), ((0, -1), (W - 1, -1)),
             ((W - 1, 0), (200, H - 1)), ((W, 0), (W, H - 1)), ((-200, 120), (400, 120)),
             ((-100, -100), (-1, 0)), ((10, 10), (170, 230)), ((-300, 500), (480, -260)),
             ((200, -20), (-20, 260)), ((W - 1, H - 1), (500, 500)), ((0, 0), (-400, -400))]
    cases += [((random.randrange(-300, 480), random.randrange(-300, 540)),
               (random.randrange(-300, 480), random.randrange(-300, 540))) for _ in range(220)]
    # the full range (+/-16383), e.g. points projected close to the near plane
    cases += [((random.randrange(-16000, 16000), random.randrange(-16000, 16000)),
               (random.randrange(-16000, 16000), random.randrange(-16000, 16000))) for _ in range(120)]
    cases += [((random.randrange(-16000, 16000), random.randrange(-16000, 16000)),
               (random.randrange(W), random.randrange(H))) for _ in range(60)]
    drawn = grazes = 0
    for p0, p1 in cases:
        mc.call('vex_begin_frame')
        mc.call('vex_mult_begin')
        for i, (x, y) in ((0, p0), (1, p1)):
            mc.m(L['vex_vsxl'] + i, x)
            mc.m(L['vex_vsxh'] + i, x >> 8)
            mc.m(L['vex_vsy'] + i, y)
            mc.m(L['vex_vsyh'] + i, y >> 8)
        ln0 = mc.g(L['ovx_ln'])
        mc.call('vex_clip_line', y=0, x=1)
        added = mc.g(L['ovx_ln']) - ln0
        got = None
        if added:
            got = [[s16(mc.g(L['vex_vsxl'] + s) | mc.g(L['vex_vsxh'] + s) << 8), mc.g(L['vex_vsy'] + s)] for s in (lv0, lv1)]
        want = clip(p0, p1)
        errs = []
        if added not in (0, 1):
            errs.append(f'{added} lines added')
        if got != want:
            errs.append(f'6502 {got}, model {want}')
        if want is not None:
            drawn += 1
            for q in want:
                if outcode(*q):
                    errs.append(f'clipped end {q} is off screen')
                if distance_to_line(q, p0, p1) > 1.0:
                    errs.append(f'clipped end {q} is {distance_to_line(q, p0, p1):.2f} px from the line')
        if (want is not None) != segment_reaches_box(p0, p1):
            if segment_reaches_box(p0, p1, 1) and not segment_reaches_box(p0, p1, -1):
                grazes += 1                          # grazes a corner within a pixel
            else:
                errs.append('drawn/not drawn disagrees with exact geometry')
        if errs:
            res.fail((p0, p1), errs)
    return res.report(f'{len(cases)} lines ({drawn} drawn, {len(cases) - drawn} rejected, {grazes} corner grazes)')

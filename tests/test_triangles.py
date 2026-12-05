"""draw_triangle (filled): pixels match the model of its setup and the FX polygon
filler exactly; they match ideal coverage except within 1/8 pixel of an edge;
back-facing triangles draw nothing and are not recorded; nothing is written
outside the triangle; and begin_frame leaves the buffer blank afterwards (in
whichever erase_mode the build uses)."""
import random

from common import (BUILD, Machine, Result, W, H, clipped_triangle, clipped_triangle_pixels,
                    edge_distance, ideal_triangle_pixels, pixel_hash, triangle_pixels)


def run():
    return run_fill() & run_clipping() & run_wide() & run_slopes()


def run_fill():
    mc = Machine()
    L = mc.L
    res = Result('filled triangles')
    random.seed(21)
    cases = [((60, 20, 100), (10, 60, 60)), ((60, 100, 20), (10, 60, 60)),     # CCW, then the same CW
             ((10, 10, 50), (10, 50, 10)), ((50, 10, 10), (10, 10, 50)),       # flat top / bottom
             ((90, 89, 91), (5, 80, 80)), ((20, 160, 21), (100, 101, 101)),     # very steep; very shallow
             ((0, 0, W - 1), (0, 87, 87)), ((5, 6, 7), (5, 5, 6)), ((30, 31, 32), (40, 41, 40))]
    while len(cases) < 70:
        bx, by = random.randrange(0, W - 60), random.randrange(0, H - 86)
        cases.append((tuple(bx + random.randrange(60) for _ in range(3)),
                      tuple(by + random.randrange(86) for _ in range(3))))
    drawn = culled = edge_pixels = 0
    for xs, ys in cases:
        mc.call('vex_begin_frame')
        errs = []
        left = mc.nonzero_in_buffer()
        if left:
            errs.append(f'buffer not blank after erase ({left} bytes)')
        mc.set_triangle(xs, ys, 0x55)
        tn0 = mc.g(L['vex_tri_tn'])
        mc.call('vex_draw_triangle')
        mc.call('vex_end_frame')
        want = triangle_pixels(xs, ys)
        if want is None:
            culled += 1
            if mc.g(L['vex_tri_tn']) != tn0:
                errs.append('back-facing triangle was recorded')
            if mc.nonzero_in_buffer():
                errs.append('back-facing triangle drew pixels')
        else:
            drawn += 1
            y0, y1 = min(ys), max(ys)
            pixel = mc.read_rows(y0, y1 - y0 + 1)
            got = {(x, y) for y in range(y0, y1 + 1)
                   for x in range(min(xs) & ~1, max(xs) + 2) if pixel(x, y)}
            if got != want:
                errs.append(f'{len(got ^ want)} pixels differ from the model')
            if mc.nonzero_in_buffer() != len({(x // 2, y) for x, y in want}):
                errs.append('pixels written outside the triangle')
            for p in want ^ ideal_triangle_pixels(xs, ys):
                edge_pixels += 1
                if edge_distance(p, xs, ys) > 0.125:
                    errs.append(f'pixel {p} differs from ideal coverage away from an edge')
        if errs:
            res.fail((xs, ys), errs)
    return res.report(f'{len(cases)} triangles ({drawn} drawn, {culled} back-facing or flat; '
                      f'{edge_pixels} edge pixels within 1/8 px of an edge differ from ideal)')


def run_slopes():
    """tslope (the polygon filler's edge increment) against the model, across the whole range of
    dy (1..240) with a spread of |dx| (0..255, both signs): its quotient comes from a reciprocal
    multiply corrected by a multiply back, which must equal the exact division everywhere."""
    from common import _tslope
    mc = Machine()
    L = mc.L
    res = Result('filled-triangle edge slopes (tslope)')
    dxs = sorted({0, 1, 2, 3, 15, 16, 17, 31, 32, 63, 64, 100, 127, 128, 129, 191, 200, 254, 255})
    mc.call('vex_mult_begin')
    n = 0
    for dy in range(1, 241):
        for adx in dxs:
            for sgn in ((1, -1) if adx else (1,)):
                dx = sgn * adx
                x0 = 0 if dx >= 0 else 255
                x1 = x0 + dx
                mc.m(L['vex_tri_tvx'], x0); mc.m(L['vex_tri_tvy'], 0)
                mc.m(L['vex_tri_tvxh'], 0)
                mc.m(L['vex_tri_tvx'] + 1, x1); mc.m(L['vex_tri_tvy'] + 1, dy)
                mc.m(L['vex_tri_tvxh'] + 1, 0)
                mc.e.setX(0); mc.e.setY(1)
                mc.call('vex_tri_slope')
                got = (mc.e.getA(), mc.e.getX())
                want = _tslope(dx, dy)
                n += 1
                if got != want:
                    res.fail((dx, dy), [f'got {got}, model {want}'])
    return res.report(f'{n} edges (dy 1..240, |dx| 0..255)')


def run_clipping():
    mc = Machine()
    L = mc.L
    res = Result('clipped filled triangles')
    cases = [
        ((-50, 40, 120), (20, 180, 30)),
        ((30, 40, W + 100), (-70, 180, 40)),
        ((30, 40, W + 100), (30, H + 80, 40)),
        ((-1000, W // 2, 1000), (-1000, 1000, -1000)),  # covers the window
        ((W - 1, W - 1, W + 1), (0, H, H)),            # final column
        ((0, 0, W), (H - 1, H + 1, H + 1)),            # final row
        ((-20, -20, -10), (0, H, 40)),                  # wholly outside
        ((0, 0, 0), (-20, 30, H + 20)),                 # degenerate
        ((-16383, -16383, 16383), (-16383, 16383, 0)),
        ((0, 0, W), (-1, H, 0)),                       # boundary duplicates
        ((302, 23, -35), (-89, 53, 382)),               # seven-vertex clipped polygon
    ]
    rng = random.Random(87)
    while len(cases) < 35:
        xs = tuple(rng.randrange(-W, 2 * W) for _ in range(3))
        ys = tuple(rng.randrange(-H, 2 * H) for _ in range(3))
        cases.append((xs, ys))
    cases += [(tuple(reversed(xs)), tuple(reversed(ys))) for xs, ys in cases[:5]]
    for mode in (1, 0, 3):  # fill, replay, automatic rectangle
        mc.m(L['vex_erase_mode'], mode)
        for k, (xs, ys) in enumerate(cases):
            mc.call('vex_begin_frame')
            mc.set_triangle(xs, ys, 0x55)
            mc.call('vex_draw_triangle')
            errs = []
            for lo, hi, values in (('vex_tx', 'vex_txh', xs), ('vex_ty', 'vex_tyh', ys)):
                got = tuple(mc.g(L[lo] + i) | mc.g(L[hi] + i) << 8 for i in range(3))
                if got != tuple(v & 0xFFFF for v in values):
                    errs.append('triangle inputs changed')
            want = clipped_triangle_pixels(xs, ys)
            if k == 3:
                want = {(x, y) for y in range(H) for x in range(W)}
            if mc.vram_hash(mc.buffer_base(), 150) != pixel_hash(want, 5):
                errs.append('whole-buffer hash differs from clipped-polygon model')
            for y in {0, H // 2, H - 1}:
                pixel = mc.read_rows(y, 1)
                if {x for x in range(W) if pixel(x, y)} != {x for x, py in want if py == y}:
                    errs.append(f'row {y} differs from clipped-polygon model')
            if mc.nonzero_in_buffer() != len({(x // 2, y) for x, y in want}):
                errs.append('pixels written outside the window')
            if mode == 3 and want:
                if mc.g(L['vex_trk_x1']) >= W or mc.g(L['vex_trk_y1']) >= H:
                    errs.append('automatic erase bounds wrap or exceed the window')
            mc.call('vex_end_frame')
            mc.call('vex_begin_frame')
            if mc.nonzero_in_buffer():
                errs.append('clipped triangles leave erase trails')
            if errs:
                res.fail((mode, k, xs, ys, clipped_triangle(xs, ys)), errs)
            mc.call('vex_end_frame')
            mc.call('vex_flip')
    # Fan pieces consume ordinary records; overflow must still trigger a full clear.
    mc.m(L['vex_erase_mode'], 0)
    mc.call('vex_begin_frame')
    mc.set_triangle((-1000, W // 2, 1000), (-1000, 1000, -1000), 0x55)
    for _ in range(40):
        mc.call('vex_draw_triangle')
    if not mc.g(L['vex_buf_needclear'] + mc.g(L['vex_curbuf'])):
        res.fail('overflow', ['no full-clear fallback'])
    mc.call('vex_end_frame')
    mc.call('vex_begin_frame')
    if mc.nonzero_in_buffer():
        res.fail('overflow', ['buffer not blank after fallback clear'])
    return res.report(f'{len(cases)} triangles in both buffers, three erase modes and overflow')


def run_wide():
    """The 256-wide library must retain x=256 and plot spans of 256 pixels."""
    import os
    mc = Machine(prg=os.path.join(BUILD, 'VEX256TEST.PRG'), sym=os.path.join(BUILD, 'VEX256TEST.sym'))
    L = mc.L
    res = Result('256-wide clipped triangles')
    width, height = 256, 200
    cases = [((-1000, 128, 1000), (-1000, 1000, -1000)),
             ((0, 0, 256), (5, 6, 6)),             # 17-bit slope quotient
             ((256, 0, 256), (5, 6, 6)),           # negative wide slope
             ((255, 255, 257), (0, 200, 200))]
    for mode in (1, 0, 3):
        mc.m(L['vex_erase_mode'], mode)
        for xs, ys in cases:
            mc.call('vex_begin_frame')
            mc.set_triangle(xs, ys, 0x55)
            mc.call('vex_draw_triangle')
            want = clipped_triangle_pixels(xs, ys, width, height)
            errs = []
            if mc.vram_hash(mc.buffer_base(), 150) != pixel_hash(want, 5):
                errs.append('whole-buffer hash differs from model')
            for y in {5, height // 2, height - 1}:
                pixel = mc.read_rows(y, 1)
                if {x for x in range(width) if pixel(x, y)} != {x for x, py in want if py == y}:
                    errs.append(f'row {y} differs from model')
            if mc.nonzero_in_buffer() != len({(x // 2, y) for x, y in want}):
                errs.append('pixels outside the 256-wide window')
            mc.call('vex_end_frame')
            mc.call('vex_begin_frame')
            if mc.nonzero_in_buffer():
                errs.append('erase trails')
            if errs:
                res.fail((mode, xs, ys), errs)
            mc.call('vex_end_frame')
            mc.call('vex_flip')
    return res.report('full-width spans, signed wide slopes and erasing')

"""draw_triangle (filled): pixels match the model of its setup and the FX polygon
filler exactly; they match ideal coverage except within 1/8 pixel of an edge;
back-facing triangles draw nothing and are not recorded; nothing is written
outside the triangle; and begin_frame leaves the buffer blank afterwards (in
whichever erase_mode the build uses)."""
import random

from common import Machine, Result, W, H, edge_distance, ideal_triangle_pixels, triangle_pixels


def run():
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
        mc.call('begin_frame')
        errs = []
        left = mc.nonzero_in_buffer()
        if left:
            errs.append(f'buffer not blank after erase ({left} bytes)')
        mc.set_triangle(xs, ys, 0x55)
        tn0 = mc.g(L['tn'])
        mc.call('draw_triangle')
        mc.call('end_frame')
        want = triangle_pixels(xs, ys)
        if want is None:
            culled += 1
            if mc.g(L['tn']) != tn0:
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

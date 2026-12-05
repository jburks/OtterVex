"""draw_strip / draw_strip_wire: triangle i uses vertices i, i+1, i+2, with the
first two swapped on odd triangles, and back-face culling applies.

- A band authored with its first triangle counter-clockwise draws every edge
  (2n - 3 for n vertices); the same band with each vertex pair swapped draws none.
- Filled strips: pixels equal the union of the per-triangle model, nothing is
  written outside, and begin_frame erases them.
- Wireframe strips (including ones reaching off screen): each edge is drawn
  once, if a triangle that has it faces front, and every line record matches
  the clipping and line-record models, in the routine's order.
"""
import random

from common import Machine, Result, W, H, clip, clipped_triangle_pixels, front_facing, line_record, pixel_hash


def strip_triangles(pts):
    """The strip's triangles in drawing order, odd ones with the first two swapped."""
    tris = []
    for i in range(len(pts) - 2):
        a, b, c = (i + 1, i, i + 2) if i % 2 else (i, i + 1, i + 2)
        tris.append(([pts[a][0], pts[b][0], pts[c][0]], [pts[a][1], pts[b][1], pts[c][1]]))
    return tris


def set_strip(mc, pts, color):
    L = mc.L
    for i, (x, y) in enumerate(pts):
        mc.m(L['vex_strip_x'] + i, x)
        mc.m(L['vex_strip_xh'] + i, x >> 8)
        mc.m(L['vex_strip_y'] + i, y)
        mc.m(L['vex_strip_yh'] + i, y >> 8)
    mc.m(L['vex_strip_n'], len(pts))
    mc.m(L['vex_strip_color'], color)


def band(x0, y0, width, height, n):
    """A zigzag band: top, bottom, top, bottom... left to right (CCW first triangle)."""
    pts = []
    for j in range(n // 2):
        x = x0 + j * width // (n // 2 - 1)
        pts += [(x, y0), (x, y0 + height)]
    return pts


def swap_pairs(pts):
    out = []
    for i in range(0, len(pts) - 1, 2):
        out += [pts[i + 1], pts[i]]
    return out


def wire_records(pts, base, color, plot_end):
    """draw_strip_wire's records: per triangle t, the edge t-(t+1) if t or t-1
    faces front and the edge t-(t+2) if t does; then the edge (n-2)-(n-1) if the
    last triangle does. Each is clipped as needed."""
    front = [front_facing(xs, ys) for xs, ys in strip_triangles(pts)]
    want = []

    def add(a, b):
        c = clip(pts[a], pts[b])
        if c is not None:
            (x0, y0), (x1, y1) = c
            want.append(line_record(x0, y0, x1, y1, base, color, plot_end))
    for t in range(len(front)):
        if front[t] or (t > 0 and front[t - 1]):
            add(t, t + 1)
        if front[t]:
            add(t, t + 2)
    if front and front[-1]:
        add(len(pts) - 2, len(pts) - 1)
    return want


def run():
    return run_strips() & run_indexed()


def run_strips():
    mc = Machine()
    L = mc.L
    res = Result('triangle strips')
    random.seed(51)

    # The swap rule: a properly wound band draws all its edges, its reverse none.
    bands = 0
    for n in (3, 4, 5, 10, 18):
        pts = band(20, 30, 120, 50, n if n % 2 == 0 else n + 1)[:n]
        cases = [('band', pts, 2 * n - 3)]
        if n % 2 == 0:
            cases.append(('reversed band', swap_pairs(pts), 0))
        for label, p, want in cases:
            bands += 1
            mc.call('vex_begin_frame')
            set_strip(mc, p, 0x33)
            ln0 = mc.g(L['vex_ln'])
            mc.call('vex_draw_strip_wire')
            edges = mc.g(L['vex_ln']) - ln0
            if edges != want:
                res.fail((label, n), [f'{edges} edges drawn, want {want}'])

    # Filled strips: exact pixels and erasing.
    filled = [band(10, 20, 160, 60, 18), swap_pairs(band(10, 20, 160, 60, 18)),
              band(-50, -30, W + 100, H + 60, 10),
              swap_pairs(band(-50, -30, W + 100, H + 60, 10))]
    while len(filled) < 14:
        x0, y0 = random.randrange(0, W - 70), random.randrange(0, H - 70)
        filled.append([(x0 + random.randrange(70), y0 + random.randrange(70))
                       for _ in range(random.randrange(3, 12))])
    for pts in filled:
        mc.call('vex_begin_frame')
        errs = []
        left = mc.nonzero_in_buffer()
        if left:
            errs.append(f'buffer not blank after erase ({left} bytes)')
        set_strip(mc, pts, 0x66)
        mc.call('vex_draw_strip')
        mc.call('vex_end_frame')
        want = set()
        for xs, ys in strip_triangles(pts):
            want |= clipped_triangle_pixels(xs, ys)
        if all(0 <= x < W and 0 <= y < H for x, y in pts):
            xs = [p[0] for p in pts]
            ys = [p[1] for p in pts]
            pixel = mc.read_rows(min(ys), max(ys) - min(ys) + 1)
            got = {(x, y) for y in range(min(ys), max(ys) + 1)
                   for x in range(min(xs) & ~1, max(xs) + 2) if pixel(x, y)}
            if got != want:
                errs.append(f'{len(got ^ want)} pixels differ from the per-triangle model')
        elif mc.vram_hash(mc.buffer_base(), 150) != pixel_hash(want, 6):
            errs.append('clipped strip hash differs from the per-triangle model')
        if mc.nonzero_in_buffer() != len({(x // 2, y) for x, y in want}):
            errs.append('pixels written outside the strip')
        if errs:
            res.fail(('filled', pts[:4]), errs)

    # Wireframe strips, some reaching off screen: records match the models.
    wires = [band(10, 20, 160, 60, 18), swap_pairs(band(10, 20, 160, 60, 18)), band(-100, -40, 400, 320, 12)]
    while len(wires) < 30:
        lo_x, lo_y = (-150, -150) if len(wires) % 2 else (0, 0)
        hi_x, hi_y = (W + 150, H + 150) if len(wires) % 2 else (W, H)
        wires.append([(random.randrange(lo_x, hi_x), random.randrange(lo_y, hi_y))
                      for _ in range(random.randrange(3, 16))])
    total = 0
    for k, pts in enumerate(wires):
        mc.call('vex_begin_frame')
        color = 0x11 * (1 + k % 15)
        set_strip(mc, pts, color)
        ln0 = mc.g(L['vex_ln'])
        mc.call('vex_draw_strip_wire')
        want = wire_records(pts, mc.g(L['vex_draw_base']), color, L['vex_plot_end'])
        total += len(want)
        added = mc.g(L['vex_ln']) - ln0
        errs = []
        if added != len(want):
            errs.append(f'{added} lines added, want {len(want)}')
        else:
            for j, w in enumerate(want):
                got = mc.record(ln0 + j)
                if got != w:
                    errs.append(f'line {j}: ' + ', '.join(f'{f} {got[f]}/{w[f]}' for f in got if got[f] != w[f]))
        if errs:
            res.fail(('wire', pts[:4]), errs)
    return res.report(f'swap rule on {bands} bands, {len(filled)} filled strips, '
                      f'{len(wires)} wireframe strips ({total} edges)')


def run_indexed():
    """draw_strips_indexed: strips whose vertices are slot numbers draw exactly what draw_strip
    draws when each strip is gathered into the strip arrays first: random vertex pools (some
    vertices off the target, so those triangles are clipped), random strips of 0 to 7 vertices
    in random colours, both buffers; compared by VRAM hash and triangle-record count."""
    from common import SCRATCH
    mc = Machine()
    L = mc.L
    res = Result('indexed filled strips (draw_strips_indexed)')
    random.seed(57)
    SIZES, INDEX, COLORS = SCRATCH, SCRATCH + 0x100, SCRATCH + 0x200
    cases = 0
    for k in range(30):
        npool = random.randrange(3, 40)
        pool = []
        for _ in range(npool):
            x, y = random.randrange(W), random.randrange(H)
            if random.random() < 0.08:                      # off the target
                x = random.choice([-5, W + 3, 300])
            pool.append((x, y))
        strips, index = [], []
        while len(strips) < random.randrange(1, 12):
            n = random.choice([0, 1, 2, 3, 3, 4, 4, 5, 6, 7])
            if len(index) + n > 256:
                break
            ids = [random.randrange(npool) for _ in range(n)]
            strips.append((ids, 0x11 * random.randrange(1, 16)))
            index += ids
        for i, (x, y) in enumerate(pool):
            mc.m(L['vex_vsxl'] + i, x); mc.m(L['vex_vsxh'] + i, x >> 8)
            mc.m(L['vex_vsy'] + i, y); mc.m(L['vex_vsyh'] + i, y >> 8)
        hashes = []
        for method in ('gather', 'indexed'):
            mc.call('vex_begin_frame')
            tn0 = mc.g(L['vex_tri_tn'])
            if method == 'gather':
                for ids, col in strips:
                    if len(ids) < 3:
                        continue
                    for j, s in enumerate(ids):
                        x, y = pool[s]
                        mc.m(L['vex_strip_x'] + j, x); mc.m(L['vex_strip_xh'] + j, x >> 8)
                        mc.m(L['vex_strip_y'] + j, y); mc.m(L['vex_strip_yh'] + j, y >> 8)
                    mc.m(L['vex_strip_n'], len(ids)); mc.m(L['vex_strip_color'], col)
                    mc.call('vex_draw_strip')
            else:
                for j, (ids, col) in enumerate(strips):
                    mc.m(SIZES + j, len(ids)); mc.m(COLORS + j, col)
                for j, s in enumerate(index):
                    mc.m(INDEX + j, s)
                mc.m(L['vex_istrip_n'], len(strips))
                mc.set16('vex_istrip_sizes', SIZES); mc.set16('vex_istrip_index', INDEX); mc.set16('vex_istrip_colors', COLORS)
                mc.call('vex_draw_strips_indexed')
            hashes.append((mc.vram_hash(mc.buffer_base(), 150), mc.g(L['vex_tri_tn']) - tn0))
            mc.call('vex_end_frame')
        cases += 1
        if hashes[0] != hashes[1]:
            res.fail(k, [f'gathered {hashes[0]}, indexed {hashes[1]}'])
        if k % 2:
            mc.m(L['vex_draw_base'], mc.g(L['vex_draw_base']) ^ 0xA0)
    return res.report(f'{cases} sets of strips')

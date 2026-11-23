"""draw_shape: transformed vertices and on-screen flags match the model; the
bounding-circle cull is conservative (no culled shape has a visible vertex, no
"inside" shape has a hidden one); each shape adds exactly the lines expected,
including clipped ones."""
import math
import random

from common import Machine, Result, SIN, W, H, clip, s16


def load_shape(mc, addr):
    g = mc.g
    n, r = g(addr), g(addr + 1)
    verts = [(s16(g(addr + 2 + 4 * i) | g(addr + 3 + 4 * i) << 8),
              s16(g(addr + 4 + 4 * i) | g(addr + 5 + 4 * i) << 8)) for i in range(n)]
    p, ops = addr + 2 + 4 * n, []
    while g(p) != 0xFF:
        ops.append(g(p))
        p += 1
    return r, verts, ops


def run():
    mc = Machine()
    L = mc.L
    res = Result('shapes (transform, cull, clip)')
    names = [n for n in L if n.startswith('shape_')]
    shapes = {n: load_shape(mc, L[n]) for n in names}
    for n, (r, verts, _) in shapes.items():
        if r < max(math.hypot(x, y) for x, y in verts):
            res.fail(n, [f'bounding radius {r} is smaller than a vertex distance'])
    random.seed(12)
    stats = {'culled': 0, 'inside': 0, 'partial': 0}
    compared = 0
    for _ in range(150):
        name = random.choice(names)
        r, verts, ops = shapes[name]
        ang, sc = random.randrange(256), random.randrange(128)
        cx, cy = random.randrange(-60, W + 60), random.randrange(-60, H + 60)
        mc.call('vex_begin_frame')
        ln0 = mc.g(L['ovx_ln'])
        mc.set16('vex_shp', L[name])
        mc.set16('vex_scx', cx)
        mc.set16('vex_scy', cy)
        mc.m(L['vex_sang'], ang)
        mc.m(L['vex_sscale'], sc)
        mc.m(L['vex_scolor'], 0x77)
        mc.call('vex_draw_shape')
        a, b = (SIN[(ang + 64) & 255] * sc) >> 6, (SIN[ang] * sc) >> 6
        pts = [(cx + ((vx * a - vy * b) >> 8), cy + ((vx * b + vy * a) >> 8)) for vx, vy in verts]
        on = [int(0 <= x < W and 0 <= y < H) for x, y in pts]
        rad = ((r * sc) >> 7) + 2
        left, right, top, bottom = cx - rad, cx + rad, cy - rad, cy + rad
        if right < 0 or bottom < 0 or top >= H or left >= W:
            kind = 'culled'
        elif left >= 0 and top >= 0 and right < W and bottom < H:
            kind = 'inside'
        else:
            kind = 'partial'
        stats[kind] += 1
        errs = []
        if kind == 'culled' and any(on):
            errs.append('culled a shape with an on-screen vertex')
        if kind == 'inside' and not all(on):
            errs.append('"inside" shape has an off-screen vertex')
        if kind != 'culled':
            for i, (x, y) in enumerate(pts):
                got = (mc.g(L['vex_vsxl'] + i) | mc.g(L['vex_vsxh'] + i) << 8, mc.g(L['vex_vsy'] + i))
                if got != (x & 0xFFFF, y & 255):
                    errs.append(f'vertex {i}: got {got}, want {(x & 0xFFFF, y & 255)}')
                if kind == 'partial' and mc.g(L['vex_von'] + i) != on[i]:
                    errs.append(f'vertex {i}: on-screen flag wrong')
                compared += 1
        want_lines, cur = 0, None
        for op in ops:
            if op & 0x80:
                cur = op & 0x7F
            else:
                if kind != 'culled' and (on[cur] and on[op] or clip(pts[cur], pts[op]) is not None):
                    want_lines += 1
                cur = op
        got_lines = mc.g(L['ovx_ln']) - ln0
        if got_lines != want_lines:
            errs.append(f'{got_lines} lines added, want {want_lines}')
        if errs:
            res.fail((name, ang, sc, cx, cy, kind), errs)
    return res.report(f'150 shapes ({stats["culled"]} culled, {stats["inside"]} inside, '
                      f'{stats["partial"]} partial), {compared} vertices compared')

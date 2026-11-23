"""draw_shape: transformed vertices and on-screen flags match the model; the
bounding-circle cull is conservative (no culled shape has a visible vertex, no
"inside" shape has a hidden one); each shape adds exactly the lines expected,
including clipped ones."""
import math
import random

from common import Machine, Result, SCRATCH, SIN, W, H, clip, s16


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


# A shape at the limit of the format: vertices at (127, 127) and (127, -127) need radius 180
# (>= 127 * sqrt 2), more than a signed byte. A move to vertex 0 and a draw to vertex 1.
BIG_SHAPE = ([(127, 127), (127, -127)], 180, [0x80, 1])


def check_shape(mc, res, addr, r, verts, ops, ang, sc, cx, cy, label, stats):
    """Draw one shape and compare vertices, on-screen flags, culling and lines with the model.
    Returns the number of vertices compared."""
    L = mc.L
    mc.call('vex_begin_frame')
    ln0 = mc.g(L['ovx_ln'])
    mc.set16('vex_shp', addr)
    mc.set16('vex_scx', cx)
    mc.set16('vex_scy', cy)
    mc.m(L['vex_sang'], ang)
    mc.m(L['vex_sscale'], sc)
    mc.m(L['vex_scolor'], 0x77)
    mc.call('vex_draw_shape')
    a, b = (SIN[(ang + 64) & 255] * sc) >> 6, (SIN[ang] * sc) >> 6
    pts = [(cx + ((vx * a - vy * b) >> 8), cy + ((vx * b + vy * a) >> 8)) for vx, vy in verts]
    on = [int(0 <= x < W and 0 <= y < H) for x, y in pts]
    rad = ((r * sc) >> 7) + 2                    # r unsigned (0..255), scale 0..127
    left, right, top, bottom = cx - rad, cx + rad, cy - rad, cy + rad
    if right < 0 or bottom < 0 or top >= H or left >= W:
        kind = 'culled'
    elif left >= 0 and top >= 0 and right < W and bottom < H:
        kind = 'inside'
    else:
        kind = 'partial'
    stats[kind] += 1
    errs, compared = [], 0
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
        res.fail((label, ang, sc, cx, cy, kind), errs)
    return compared


def put_shape(mc, addr, verts, r, ops):
    data = [len(verts), r]
    for x, y in verts:
        data += [x & 255, (x >> 8) & 255, y & 255, (y >> 8) & 255]
    data += ops + [0xFF]
    for i, b in enumerate(data):
        mc.m(addr + i, b)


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
        compared += check_shape(mc, res, L[name], r, verts, ops, ang, sc, cx, cy, name, stats)

    # Radius above 127 (the format allows up to 180 for vertices within -127..127), at the
    # placements that once culled a visible shape or drew one outside the window unclipped,
    # and swept over scales, angles and the window's edges.
    verts, r, ops = BIG_SHAPE
    put_shape(mc, SCRATCH, verts, r, ops)
    big = {'culled': 0, 'inside': 0, 'partial': 0}
    cases = [(0, 2, -1, 100), (128, 2, 1, 100)]
    random.seed(13)
    for sc in (1, 2, 3, 5, 8, 16, 40, 64, 90, 127):
        for _ in range(6):
            ang = random.randrange(256)
            edge = random.choice([(random.randrange(-4, 5), random.randrange(H)),
                                  (W - 1 + random.randrange(-4, 5), random.randrange(H)),
                                  (random.randrange(W), random.randrange(-4, 5)),
                                  (random.randrange(W), H - 1 + random.randrange(-4, 5))])
            cases.append((ang, sc) + edge)
    for ang, sc, cx, cy in cases:
        compared += check_shape(mc, res, SCRATCH, r, verts, ops, ang, sc, cx, cy, 'radius 180', big)

    # Shapes longer than 256 bytes: the path is walked through its own pointer, a page at a
    # time. The review's case (2 vertices, a move and 245 draws: the $FF end at offset 256),
    # and one with 250 draws placed so that the path crosses a page boundary.
    long_ok = 0
    for draws, where in ((245, SCRATCH), (250, SCRATCH + 0x1C0)):
        verts, ops = [(0, 0), (40, 0)], [0x80] + [1 - (i & 1) for i in range(draws)]
        put_shape(mc, where, verts, 41, ops)
        n = len(res.messages)
        try:
            compared += check_shape(mc, res, where, 41, verts, ops, 64, 127, 90, 120, f'{draws + 12} bytes', stats)
            long_ok += len(res.messages) == n
        except Exception as exc:                 # (a path that never ends is a timeout)
            res.fail(f'{draws + 12}-byte shape', [f'did not finish: {type(exc).__name__}'])
    return res.report(f'150 shapes ({stats["culled"]} culled, {stats["inside"]} inside, '
                      f'{stats["partial"]} partial), {len(cases)} with radius 180 ({big["culled"]} culled, '
                      f'{big["inside"]} inside, {big["partial"]} partial), {long_ok} of 2 longer than 256 bytes, '
                      f'{compared} vertices compared')

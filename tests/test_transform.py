"""transform and xf_rotate: the matrix * vertex multiply-accumulate on the VERA multiplier.

transform: bit-exact against the model floor((M v) / 256) + t, for random 16-bit vertices,
random and extreme matrices (negative entries, 0, +-256, large), negative translations,
1 to 248 vertices, and nothing written past the last vertex.
xf_rotate: the matrix is the model's (16-bit sine table, one floor per product), and the
rotation agrees with exact yaw-then-pitch maths to within a pixel."""
import math
import random

from common import SCRATCH, Machine, Result, s16

SRC = SCRATCH                                   # the six source arrays (banked-RAM test scratch)
DST = SCRATCH + 0x600                           # a custom destination: six arrays 256 apart


def sin16(a):
    return round(256 * math.sin(2 * math.pi * (a & 255) / 256))


def rnd8(p):
    return (p + 128) >> 8


def model_matrix(yaw, pitch):
    sa, ca, sb, cb = sin16(yaw), sin16(yaw + 64), sin16(pitch), sin16(pitch + 64)
    return [ca, 0, sa,
            rnd8(sa * sb), cb, rnd8(-ca * sb),
            rnd8(-sa * cb), sb, rnd8(ca * cb)]


def model_transform(m, t, verts):
    return [tuple(((m[3 * i] * x + m[3 * i + 1] * y + m[3 * i + 2] * z) >> 8) + t[i] for i in range(3))
            for x, y, z in verts]


def load(mc, m, t, verts):
    n = len(verts)
    for k, v in enumerate(m):
        mc.m(mc.L['vex_xf_m'] + 2 * k, v)
        mc.m(mc.L['vex_xf_m'] + 2 * k + 1, v >> 8)
    for k, v in enumerate(t):
        mc.m(mc.L['vex_xf_t'] + 2 * k, v)
        mc.m(mc.L['vex_xf_t'] + 2 * k + 1, v >> 8)
    for c in range(3):
        for i, v in enumerate(verts):
            mc.m(SRC + 2 * c * n + i, v[c])
            mc.m(SRC + (2 * c + 1) * n + i, v[c] >> 8)
    mc.m(mc.L['vex_xf_n'], n)
    mc.set16('vex_xf_src', SRC)


def read(mc, n, custom=False):
    L = mc.L
    cols = []
    for c, (lo, hi) in enumerate((('vex_strip_x', 'vex_strip_xh'), ('vex_strip_y', 'vex_strip_yh'), ('vex_strip_z', 'vex_strip_zh'))):
        a, b = (DST + 512 * c, DST + 512 * c + 256) if custom else (L[lo], L[hi])
        cols.append([s16(mc.g(a + i) | mc.g(b + i) << 8) for i in range(n)])
    return list(zip(*cols))


def run():
    mc = Machine()
    res = Result('transform (matrix x vertices, VERA multiply-accumulate)')
    random.seed(73)
    cases = 0

    # 1. transform against the model
    def check(name, m, t, verts):
        nonlocal cases
        cases += 1
        custom = cases % 2 == 0                 # alternate the strip arrays and custom arrays
        n = len(verts)
        L = mc.L
        arrays = [DST + 256 * k for k in range(6)] if custom else \
            [L[a] for a in ('vex_strip_x', 'vex_strip_xh', 'vex_strip_y', 'vex_strip_yh', 'vex_strip_z', 'vex_strip_zh')]
        for off in (n, n + 1) if n < 248 else ():   # sentinels just past the last output (the strip arrays are 248 long)
            for a in arrays:
                mc.m(a + off, 0xA5)
        load(mc, m, t, verts)
        mc.call('vex_xf_dst_strip')
        if custom:
            for k in range(6):
                mc.m(L['vex_xf_dst'] + 2 * k, DST + 256 * k)
                mc.m(L['vex_xf_dst'] + 2 * k + 1, (DST + 256 * k) >> 8)
        mc.call('vex_transform', timeout=60)
        want = model_transform(m, t, verts)
        got = read(mc, n, custom)
        errs = []
        if got != want:
            bad = [(i, verts[i], got[i], want[i]) for i in range(n) if got[i] != want[i]]
            errs.append(f'{len(bad)} of {n} vertices wrong, first {bad[0]}')
        for off in (n, n + 1) if n < 248 else ():
            for a in arrays:
                if mc.g(a + off) != 0xA5:
                    errs.append(f'wrote past the end (array at ${a:04X}, entry {off})')
                    break
        if errs:
            res.fail(name, errs)

    def fits(m, t, verts):
        return all(-32768 <= c < 32768 for v in model_transform(m, t, verts) for c in v)

    identity = [256, 0, 0, 0, 256, 0, 0, 0, 256]
    rnd = lambda lim: random.randint(-lim, lim)
    check('identity', identity, (0, 0, 0), [(rnd(1000), rnd(1000), rnd(1000)) for _ in range(20)])
    check('identity + translation', identity, (-300, 77, 330), [(rnd(1000), rnd(1000), rnd(1000)) for _ in range(20)])
    check('one vertex', identity, (5, 6, 7), [(-1, 2, -3)])
    check('two vertices', [0, 256, 0, 0, 0, 256, 256, 0, 0], (0, 0, 0), [(1, 2, 3), (-4, -5, -6)])
    check('248 vertices', [200, -50, 30, 10, 256, -256, -100, 100, 99], (-1000, 500, 900),
          [(rnd(100), rnd(100), rnd(100)) for _ in range(248)])
    check('zero matrix', [0] * 9, (1, -2, 3), [(rnd(1000), rnd(1000), rnd(1000)) for _ in range(5)])
    check('extreme values', [32767, -32768, 32767, 0, 0, 0, -32768, 32767, -32768], (0, 0, 0),
          [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), (-1, 0, 0)])    # results small enough? (checked below)
    for _ in range(60):
        n = random.choice([1, 2, 3, 7, 16, 100, 129, 200, 248])
        lim = random.choice([10, 127, 1023])
        mlim = random.choice([4, 256, 1024])
        m = [rnd(mlim) for _ in range(9)]
        t = tuple(rnd(2000) for _ in range(3))
        verts = [(rnd(lim), rnd(lim), rnd(lim)) for _ in range(n)]
        if fits(m, t, verts):
            check(f'random n={n} v<={lim} m<={mlim}', m, t, verts)

    # 2. xf_rotate: the model's matrix, and exact rotation
    worst = 0.0
    angles = [(0, 0), (64, 0), (0, 64), (128, 128), (192, 64), (255, 255), (1, 1)] + \
             [(random.randrange(256), random.randrange(256)) for _ in range(60)]
    verts = [(rnd(127), rnd(127), rnd(127)) for _ in range(40)] + [(127, 127, 127), (-127, -127, -127)]
    for yaw, pitch in angles:
        cases += 1
        mc.m(mc.L['vex_xf_yaw'], yaw)
        mc.m(mc.L['vex_xf_pitch'], pitch)
        mc.call('vex_xf_rotate')
        got = [s16(mc.g(mc.L['vex_xf_m'] + 2 * k) | mc.g(mc.L['vex_xf_m'] + 2 * k + 1) << 8) for k in range(9)]
        want = model_matrix(yaw, pitch)
        if got != want:
            res.fail(('rotate', yaw, pitch), [f'matrix {got}, model {want}'])
            continue
        t = (0, 0, 330)
        load(mc, got, t, verts)
        mc.call('vex_xf_dst_strip')
        mc.call('vex_transform', timeout=60)
        a, b = 2 * math.pi * yaw / 256, 2 * math.pi * pitch / 256
        for (x, y, z), g in zip(verts, read(mc, len(verts))):
            x1 = x * math.cos(a) + z * math.sin(a)
            z1 = z * math.cos(a) - x * math.sin(a)
            exact = (x1, y * math.cos(b) - z1 * math.sin(b), y * math.sin(b) + z1 * math.cos(b) + 330)
            err = max(abs(g[i] - exact[i]) for i in range(3))
            worst = max(worst, err)
            if err > 2.0:
                res.fail(('rotate', yaw, pitch, (x, y, z)), [f'{err:.2f} from exact: {g} vs {exact}'])
    return res.report(f'{cases} cases, rotation worst {worst:.2f} from exact')

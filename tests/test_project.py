"""project: perspective projection matches the bit-exact model (table entry
round(FOCAL * 4096 / z), coordinate * 16 times it, top two bytes of the
product, rounded), and true projection (centre + coordinate * FOCAL / z) to
within 0.75 pixel, across the supported range of depths and coordinates."""
import random

from common import Machine, Result, W, H, s16

FOCAL, Z_NEAR, PROJ_SIZE = 200, 32, 1024        # as in gen_tables.py


def model(x, y, z):
    inv = round(FOCAL * 4096 / max(z, Z_NEAR))
    return W // 2 + ((x * 16 * inv + 0x8000) >> 16), H // 2 + ((y * 16 * inv + 0x8000) >> 16)


def run():
    mc = Machine()
    L = mc.L
    res = Result('perspective projection')
    random.seed(61)
    cases = [(0, 0, Z_NEAR), (1, -1, Z_NEAR), (100, -100, Z_NEAR), (-100, 100, PROJ_SIZE - 1),
             (2047, -2047, PROJ_SIZE - 1), (-2047, 2047, 1000), (80, 80, 200), (-80, -80, 360), (0, 50, 280)]
    while len(cases) < 300:
        z = random.randrange(Z_NEAR, PROJ_SIZE)
        lim = min(2047, z * 4)                  # keep results within a few screens
        cases.append((random.randrange(-lim, lim + 1), random.randrange(-lim, lim + 1), z))
    worst = 0.0
    mc.call('mult_begin')
    for x, y, z in cases:
        mc.set16('px3', x)
        mc.set16('py3', y)
        mc.set16('pz3', z)
        mc.call('project')
        got = (s16(mc.g(L['prx']) | mc.g(L['prx'] + 1) << 8), s16(mc.g(L['pry']) | mc.g(L['pry'] + 1) << 8))
        want = model(x, y, z)
        errs = []
        if got != want:
            errs.append(f'got {got}, model {want}')
        true = (W / 2 + x * FOCAL / z, H / 2 + y * FOCAL / z)
        err = max(abs(got[0] - true[0]), abs(got[1] - true[1]))
        worst = max(worst, err)
        if err > 0.75:
            errs.append(f'{err:.2f} px from true projection {true}')
        if errs:
            res.fail((x, y, z), errs)
    return res.report(f'{len(cases)} points, worst {worst:.2f} px from true projection')

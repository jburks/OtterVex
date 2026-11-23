"""project: perspective projection matches the bit-exact model (table entry
round(FOCAL * 4096 / z), coordinate * 16 times it, top two bytes of the
product, rounded), and true projection (centre + coordinate * FOCAL / z) to
within 0.75 pixel, across the supported range of depths and coordinates."""
import random

from common import Machine, Result, W, H, s16, projected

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
    mc.call('vex_mult_begin')
    for x, y, z in cases:
        mc.set16('vex_px3', x)
        mc.set16('vex_py3', y)
        mc.set16('vex_pz3', z)
        mc.call('vex_project')
        got = (s16(mc.g(L['vex_prx']) | mc.g(L['vex_prx'] + 1) << 8), s16(mc.g(L['vex_pry']) | mc.g(L['vex_pry'] + 1) << 8))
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
    # project_verts (public as vex_project_verts): whole arrays, the same model, with the flags
    arrays = 0
    for k in range(40):
        n = random.choice([1, 2, 5, 26, 129, 248])
        pts = []
        for _ in range(n):
            z = random.randrange(-200, PROJ_SIZE)
            lim = min(2047, max(z, Z_NEAR) * 4)
            pts.append((random.randrange(-lim, lim + 1), random.randrange(-lim, lim + 1), z))
        for i, (x, y, z) in enumerate(pts):
            for name, v in (('vex_strip_x', x), ('vex_strip_y', y), ('vex_strip_z', z)):
                mc.m(L[name] + i, v)
                mc.m(L[name + 'h'] + i, v >> 8)
        mc.call('vex_mult_begin')
        mc.call('vex_project_verts', x=n)
        front, proj = projected(pts)
        errs = []
        for i in range(n):
            vf, von = mc.g(L['vex_vfront'] + i), mc.g(L['vex_von'] + i)
            if vf != (0x80 if front[i] else 0):
                errs.append(f'vertex {i} {pts[i]}: vfront {vf:#x}')
                continue
            if front[i]:
                got = (s16(mc.g(L['vex_vsxl'] + i) | mc.g(L['vex_vsxh'] + i) << 8), s16(mc.g(L['vex_vsy'] + i) | mc.g(L['vex_vsyh'] + i) << 8))
                if list(got) != proj[i]:
                    errs.append(f'vertex {i} {pts[i]}: {got}, model {proj[i]}')
                if von != (1 if 0 <= got[0] < W and 0 <= got[1] < H else 0):
                    errs.append(f'vertex {i} {pts[i]}: von {von} at {got}')
            elif von:
                errs.append(f'vertex {i} {pts[i]}: behind, but von {von}')
        arrays += 1
        if errs:
            res.fail(('vex_project_verts', k, n), errs)
    return res.report(f'{len(cases)} points, worst {worst:.2f} px from true projection; '
                      f'{arrays} arrays through project_verts')

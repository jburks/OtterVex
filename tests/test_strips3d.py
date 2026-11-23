"""draw_strip3d_wire: camera-space strips drawn with perspective and near-plane
clipping. Every line record matches a bit-exact model of the routine:

- vertices in front of the near plane (z >= Z_NEAR) are projected;
- an edge crossing the plane is cut where it meets it: each of x and y is
  v_behind + round((v_front - v_behind) * n / du), then projected;
- facing: a triangle wholly in front uses its winding on screen; one crossing
  the plane uses the winding of the first three vertices of its part in front
  (corners kept in order, crossing points added between them); one wholly
  behind is not drawn;
- edges follow draw_strip_wire's rule, with an end behind the plane replaced
  by its crossing point, then the 2D clipping and line-record models.
"""
import random

from common import Machine, Result, Z_NEAR, clip, edge3d_ends, facing3d, line_record, projected

def model(pts, base, color, plot_end):
    n = len(pts)
    front, proj = projected(pts)
    facing = [facing3d(pts, front, proj, (t + 1, t, t + 2) if t % 2 else (t, t + 1, t + 2))
              for t in range(n - 2)]
    want = []

    def add(i, j):
        ends = edge3d_ends(pts, front, proj, i, j)
        c = clip(*ends) if ends else None
        if c is not None:
            (x0, y0), (x1, y1) = c
            want.append(line_record(x0, y0, x1, y1, base, color, plot_end))
    for t in range(n - 2):
        if facing[t] or (t > 0 and facing[t - 1]):
            add(t, t + 1)
        if facing[t]:
            add(t, t + 2)
    if n >= 3 and facing[-1]:
        add(n - 2, n - 1)
    return want


def set_strip(mc, pts, color):
    L = mc.L
    for i, (x, y, z) in enumerate(pts):
        for name, v in (('vex_strip_x', x), ('vex_strip_y', y), ('vex_strip_z', z)):
            mc.m(L[name] + i, v)
            mc.m(L[name + 'h'] + i, v >> 8)
    mc.m(L['vex_strip_n'], len(pts))
    mc.m(L['vex_strip_color'], color)


def run():
    mc = Machine()
    L = mc.L
    res = Result('3D strips (perspective, near-plane clipping)')
    random.seed(71)
    # A band at fixed depth (all in front), the same band reversed, one wholly
    # behind the camera, and bands tilted so they cross the near plane.
    cases = [[(-80 + 40 * (i // 2), -30 + 60 * (i % 2), 200) for i in range(10)],
             [(-80 + 40 * (i // 2), 30 - 60 * (i % 2), 200) for i in range(10)],
             [(-80 + 40 * (i // 2), -30 + 60 * (i % 2), -50) for i in range(10)],
             [(-80 + 40 * (i // 2), -30 + 60 * (i % 2), -60 + 30 * (i // 2)) for i in range(10)],
             [(-40 + 20 * (i // 2), -30 + 60 * (i % 2), 150 - 40 * (i // 2)) for i in range(12)],
             [(-60 + 30 * (i // 2), 20 - 40 * (i % 2), 10 + 15 * (i % 2) + 6 * (i // 2)) for i in range(10)]]
    while len(cases) < 60:
        cases.append([(random.randrange(-300, 301), random.randrange(-300, 301), random.randrange(-250, 950))
                      for _ in range(random.randrange(3, 14))])
    total = crossing = 0
    for k, pts in enumerate(cases):
        mc.call('vex_begin_frame')
        color = 0x11 * (1 + k % 15)
        set_strip(mc, pts, color)
        ln0 = mc.g(L['ovx_ln'])
        mc.call('vex_draw_strip3d_wire')
        want = model(pts, mc.g(L['vex_draw_base']), color, L['ovx_line_plot_end'])
        total += len(want)
        crossing += any(p[2] < Z_NEAR for p in pts) and any(p[2] >= Z_NEAR for p in pts)
        added = mc.g(L['ovx_ln']) - ln0
        errs = []
        if added != len(want):
            errs.append(f'{added} lines added, want {len(want)}')
        else:
            for j, w in enumerate(want):
                got = mc.record(ln0 + j)
                if got != w:
                    errs.append(f'line {j}: ' + ', '.join(f'{f} {got[f]}/{w[f]}' for f in got if got[f] != w[f]))
        if errs:
            res.fail((k, pts[:3]), errs)
    return res.report(f'{len(cases)} strips ({crossing} crossing the near plane), {total} lines')

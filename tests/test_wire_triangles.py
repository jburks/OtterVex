"""draw_triangle_wire: front-facing triangles add their edges, back-facing ones
add nothing. On-screen triangles add all three edges; triangles with vertices
off screen add the edges that survive clipping. Every record matches the
clipping and line-record models."""
import random

from common import Machine, Result, W, H, clip, front_facing, line_record


def check(mc, res, cases, label):
    L = mc.L
    front = edges = 0
    for k, (xs, ys) in enumerate(cases):
        if k % 20 == 0:                              # alternate buffers
            mc.m(L['vex_draw_base'], mc.g(L['vex_draw_base']) ^ 0xA0)
            mc.call('vex_begin_frame')
        color = 0x11 * (1 + k % 15)
        mc.set_triangle(xs, ys, color)
        ln0 = mc.g(L['ovx_ln'])
        mc.call('vex_draw_triangle_wire')
        added = mc.g(L['ovx_ln']) - ln0
        errs = []
        if front_facing(xs, ys):
            front += 1
            want = []
            for a, b in ((0, 1), (1, 2), (2, 0)):
                c = clip((xs[a], ys[a]), (xs[b], ys[b]))
                if c is not None:
                    (x0, y0), (x1, y1) = c
                    want.append(line_record(x0, y0, x1, y1, mc.g(L['vex_draw_base']), color, L['ovx_line_plot_end']))
            edges += len(want)
            if added != len(want):
                errs.append(f'{added} lines added, want {len(want)}')
            else:
                for j, w in enumerate(want):
                    got = mc.record(ln0 + j)
                    if got != w:
                        errs.append(f'edge {j}: ' + ', '.join(f'{f} {got[f]}/{w[f]}' for f in got if got[f] != w[f]))
        elif added:
            errs.append(f'back-facing triangle added {added} lines')
        if errs:
            res.fail((label, xs, ys), errs)
    return front, edges


def run():
    mc = Machine()
    res = Result('wireframe triangles')
    random.seed(31)
    onscreen = [((60, 20, 100), (10, 60, 60)), ((60, 100, 20), (10, 60, 60)), ((10, 10, 50), (10, 50, 10)),
                ((50, 10, 10), (10, 10, 50)), ((5, 6, 7), (5, 5, 6)), ((30, 30, 30), (5, 50, 90))]
    while len(onscreen) < 60:
        onscreen.append((tuple(random.randrange(W) for _ in range(3)), tuple(random.randrange(H) for _ in range(3))))
    random.seed(41)
    offscreen = [((90, -100, 280), (-80, 300, 300)), ((90, 280, -100), (-80, 300, 300)),
                 ((-50, -60, 300), (-50, 400, 120)), ((-200, -150, -100), (10, 200, 20)),
                 ((10, 20, 170), (10, 230, 120)), ((-300, 480, 90), (500, 500, -300))]
    while len(offscreen) < 60:
        offscreen.append((tuple(random.randrange(-300, 480) for _ in range(3)),
                          tuple(random.randrange(-300, 540) for _ in range(3))))
    f1, e1 = check(mc, res, onscreen, 'on screen')
    f2, e2 = check(mc, res, offscreen, 'clipped')
    return res.report(f'{len(onscreen)} on screen ({f1} front-facing, {e1} edges), '
                      f'{len(offscreen)} reaching off screen ({f2} front-facing, {e2} visible edges)')

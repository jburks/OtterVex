"""draw_line / line_core: every field of the line record (start address, both
increments, slope, plot entry, colour) matches the model, in both buffers."""
import random

from common import Machine, Result, line_record


def run():
    mc = Machine()
    L = mc.L
    res = Result('line records')
    random.seed(3)
    # Windows are at most 256 pixels wide, so line_core takes single-byte x (and y): the high
    # bytes of the vertex slots are not looked at.
    cases = [(0, 0, 0, 0), (10, 10, 20, 20), (0, 0, 16, 5), (0, 0, 17, 5), (0, 0, 255, 239),
             (0, 239, 255, 0), (5, 0, 250, 7), (100, 0, 101, 239), (0, 0, 255, 100),
             (0, 0, 255, 255 - 16), (0, 0, 200, 173), (255, 100, 0, 120), (50, 200, 60, 10),
             (7, 153, 250, 153), (250, 160, 7, 150), (1, 1, 1, 200), (254, 5, 255, 6)]
    cases += [(random.randrange(256), random.randrange(240), random.randrange(256), random.randrange(240))
              for _ in range(80)]
    for k, (x0, y0, x1, y1) in enumerate(cases):
        if k % 40 == 0:
            mc.call('vex_begin_frame')
        if k % 40 == 20:                             # switch buffers
            mc.m(L['vex_draw_base'], mc.g(L['vex_draw_base']) ^ 0xA0)
            mc.call('vex_begin_frame')
        mc.set16('vex_lx0', x0)
        mc.set16('vex_lx1', x1)
        mc.m(L['vex_ly0'], y0)
        mc.m(L['vex_ly1'], y1)
        color = 0x11 * (1 + k % 15)
        mc.m(L['vex_lcolor'], color)
        mc.call('vex_draw_line')
        got = mc.record(mc.g(L['ovx_ln']) - 1)
        want = line_record(x0, y0, x1, y1, mc.g(L['vex_draw_base']), color, L['ovx_line_plot_end'])
        if got != want:
            res.fail((x0, y0, x1, y1), [f'{f}: got {got[f]} want {want[f]}' for f in got if got[f] != want[f]])
    return res.report(f'{len(cases)} lines')

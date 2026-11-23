"""The demo's real frame loop (begin_frame, draw_scene, end_frame, flip, animate)
leaves each buffer blank right after begin_frame erases it: with erase_mode set
to fill, to redraw, and switching between them every three frames."""
from common import Machine, Result

FRAMES = 24


def run():
    ok = True
    for mode in ('fill', 'redraw', 'switch'):
        mc = Machine()
        L = mc.L
        res = Result(f'frame erase ({mode})')
        for f in range(FRAMES):
            if mode == 'fill':
                mc.m(L['vex_erase_mode'], 1)
            elif mode == 'redraw':
                mc.m(L['vex_erase_mode'], 0)
            else:
                mc.m(L['vex_erase_mode'], (f // 3) & 1)
            mc.call('vex_begin_frame')
            left = mc.nonzero_in_buffer()
            if left:
                res.fail(f'frame {f}', [f'{left} bytes left after erase'])
            mc.call('draw_scene')
            mc.call('vex_end_frame')
            mc.call('vex_flip')
            mc.m(L['elapsed'], 2)
            mc.call('animate')
        ok &= res.report(f'{FRAMES} frames')
    return ok

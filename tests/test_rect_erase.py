"""ERASE_RECT: begin_frame clears only the rectangle that the buffer's last frame said it drew in.

Frames draw lines inside random rectangles set through dirty_x0..y1 (corners, odd edges, one
pixel, full width, a rectangle reaching past the window, an empty one), switching erase modes
now and then. After every begin_frame the draw buffer must hold nothing but the markers that
were planted outside the previous rectangle's rows (so it clears exactly its rectangle, no
more), and a frame that never sets a rectangle must be cleared completely."""
import random

from common import Machine, Result, W, H

ERASE_REDRAW, ERASE_FILL, ERASE_RECT, ERASE_AUTO = 0, 1, 2, 3
FRAMES = 60


def run():
    return run_rect() & run_auto()


def run_rect():
    mc = Machine()
    L = mc.L
    res = Result('rectangle erase (ERASE_RECT)')
    random.seed(11)
    rects = []                                   # per frame: the rectangle it declared, or None
    fixed = [(0, 0, W - 1, H - 1), (5, 7, 5, 7), (0, 0, 0, 0), (W - 1, H - 1, W - 1, H - 1),
             (3, 10, 12, 20), (8, 0, 15, 239), (0, 100, W - 1, 100), (1, 1, 6, 238), (170, 5, 179, 60)]
    modes = {}
    for f in range(FRAMES):
        if f < len(fixed):
            r = fixed[f]
        else:
            x0, y0 = random.randrange(W), random.randrange(H)
            r = (x0, y0, random.randrange(x0, W), random.randrange(y0, H))
        rects.append(r)
        modes[f] = ERASE_RECT if f % 11 != 7 else random.choice([ERASE_FILL, ERASE_REDRAW])

    declared = []                                # what each frame actually told the library
    for f in range(FRAMES):
        mc.m(L['vex_erase_mode'], modes[f])
        # plant a marker just below the rows the buffer's previous frame drew in (it must survive
        # an ERASE_RECT clear: that rectangle ends above it)
        marker = None
        if f >= 2 and modes[f] == ERASE_RECT and declared[f - 2] is not None:
            y1 = declared[f - 2][3]
            if y1 + 1 < H:
                marker = mc.buffer_base() + (y1 + 1) * 160
                mc._vram_ptr(marker)
                mc.m(0x9F23, 0x77)
        mc.call('vex_begin_frame')
        left = mc.nonzero_in_buffer()
        want = 1 if marker is not None else 0
        if left != want:
            res.fail(f'frame {f} (mode {modes[f]})', [f'{left} bytes in the buffer after the erase, expected {want}'])
        if marker is not None:                   # clean up so later frames start from known contents
            mc._vram_ptr(marker)
            mc.m(0x9F23, 0)
        x0, y0, x1, y1 = rects[f]
        # the empty rectangle (x0 > x1) is only declared, never drawn in
        if f % 13 == 5:
            mc.m(L['vex_dirty_x0'], 9); mc.m(L['vex_dirty_x1'], 3)
            mc.m(L['vex_dirty_y0'], 0); mc.m(L['vex_dirty_y1'], 10)
            declared.append((9, 0, 3, 10))
        elif f % 13 == 6:
            declared.append(None)                # never says: the whole window
            x0, y0, x1, y1 = 0, 0, W - 1, H - 1
            r = (x0, y0, x1, y1)
        else:
            mc.m(L['vex_dirty_x0'], x0); mc.m(L['vex_dirty_y0'], y0)
            # (coordinates past the window are clamped by end_frame; draw only inside it)
            mc.m(L['vex_dirty_x1'], x1 if f % 5 else 255); mc.m(L['vex_dirty_y1'], y1 if f % 7 else 255)
            declared.append((x0, y0, x1 if f % 5 else W - 1, y1 if f % 7 else H - 1))
            if f % 5 == 0 or f % 7 == 0:
                x1 = W - 1 if f % 5 == 0 else x1
                y1 = H - 1 if f % 7 == 0 else y1
        if f % 13 != 5:
            for (ax, ay, bx, by) in ((x0, y0, x1, y1), (x1, y0, x0, y1), (x0, (y0 + y1) // 2, x1, (y0 + y1) // 2)):
                mc.set16('vex_lx0', ax); mc.set16('vex_lx1', bx)
                mc.m(L['vex_ly0'], ay); mc.m(L['vex_ly1'], by)
                mc.m(L['vex_lcolor'], 0x11 * (1 + f % 15))
                mc.call('vex_draw_line')
        mc.call('vex_end_frame')
        mc.call('vex_flip')
    return res.report(f'{FRAMES} frames, rectangles from one pixel to the whole window')


def run_auto():
    """ERASE_AUTO: the library tracks the rectangle of the lines and filled triangles it draws."""
    mc = Machine()
    L = mc.L
    res = Result('tracked rectangle erase (ERASE_AUTO)')
    random.seed(29)
    FR = 50
    prev = [None, None]                          # per buffer: the rectangle its last frame should have stored
    for f in range(FR):
        buf = 1 if mc.g(L['vex_draw_base']) else 0
        mode = ERASE_AUTO if f % 9 != 4 else ERASE_FILL
        mc.m(L['vex_erase_mode'], mode)
        marker = None
        if mode == ERASE_AUTO and prev[buf] and prev[buf][3] + 1 < H:
            marker = mc.buffer_base() + (prev[buf][3] + 1) * 160
            mc._vram_ptr(marker)
            mc.m(0x9F23, 0x77)
        mc.call('vex_begin_frame')
        left = mc.nonzero_in_buffer()
        want_left = 1 if marker is not None else 0
        if left != want_left:
            res.fail(f'frame {f}', [f'{left} bytes left after the erase, expected {want_left}'])
        if marker is not None:
            mc._vram_ptr(marker)
            mc.m(0x9F23, 0)
        # draw: some lines, sometimes a filled triangle, sometimes nothing; extend the rectangle
        # with a declared one now and then
        xs, ys = [], []
        kind = f % 5
        if kind != 3:
            cx, cy, r = random.randrange(10, W - 10), random.randrange(10, H - 10), random.randrange(1, 60)
            for _ in range(random.randrange(1, 6)):
                a = (max(0, min(W - 1, cx + random.randrange(-r, r + 1))), max(0, min(H - 1, cy + random.randrange(-r, r + 1))))
                b = (max(0, min(W - 1, cx + random.randrange(-r, r + 1))), max(0, min(H - 1, cy + random.randrange(-r, r + 1))))
                mc.set16('vex_lx0', a[0]); mc.m(L['vex_ly0'], a[1]); mc.set16('vex_lx1', b[0]); mc.m(L['vex_ly1'], b[1])
                mc.m(L['vex_lcolor'], 0x33)
                mc.call('vex_draw_line')
                xs += [a[0], b[0]]; ys += [a[1], b[1]]
        if kind == 1:
            tx = (random.randrange(W // 2), random.randrange(W // 2), random.randrange(W // 2, W))
            ty = (random.randrange(H // 2), random.randrange(H // 2, H), random.randrange(H))
            from common import triangle_pixels
            if triangle_pixels(tx, ty) is None:      # make it front-facing
                tx, ty = (tx[0], tx[2], tx[1]), (ty[0], ty[2], ty[1])
            mc.set_triangle(tx, ty, 0x99)
            mc.call('vex_draw_triangle')
            if triangle_pixels(tx, ty) is not None:
                xs += list(tx); ys += list(ty)
        if kind == 2 and mode == ERASE_AUTO:     # a declared rectangle is added to the tracked one
            d = (5, 5, 20, 12)
            for name, v in zip(('vex_dirty_x0', 'vex_dirty_y0', 'vex_dirty_x1', 'vex_dirty_y1'), d):
                mc.m(L[name], v)
            xs += [5, 20]; ys += [5, 12]
        mc.call('vex_end_frame')
        got = tuple(mc.g(L[n] + buf) for n in ('vex_buf_rc_x0', 'vex_buf_rc_y0', 'vex_buf_rc_x1', 'vex_buf_rc_y1'))
        if mode == ERASE_AUTO:
            want = (min(xs), min(ys), max(xs), max(ys)) if xs else None
            if want is None:
                if not got[0] > got[2]:
                    res.fail(f'frame {f}', [f'nothing drawn, but stored rectangle {got}'])
            elif got != want:
                res.fail(f'frame {f}', [f'stored rectangle {got}, drew within {want}'])
            prev[buf] = want
        else:
            if got != (0, 0, W - 1, H - 1):
                res.fail(f'frame {f}', [f'fill-mode frame stored {got}, not the whole window'])
            prev[buf] = None
        mc.call('vex_flip')
    return res.report(f'{FR} frames of lines and triangles, mode switches, a declared rectangle added')

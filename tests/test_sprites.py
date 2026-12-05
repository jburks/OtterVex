"""Drawing into sprites (target_sprite): 32x32 and 64x64 images at several VRAM
addresses - not 256-byte aligned, straddling the 64 KB bank boundary - against the
screen build in the same program:

  * lines, batches of lines (longer than the sprite list), and filled and
    wireframe triangles match the same drawing on the screen, pixel for pixel;
  * clipped lines match the clipping model for the sprite's window;
  * filled triangles match the exact model of the FX polygon filler;
  * a shape entirely inside matches the screen; one entirely outside draws nothing;
    a partly outside one writes nothing beyond the image;
  * projection is centred on the sprite;
  * nothing outside the image's bytes is written (the VRAM around it is zeroed first
    and counted afterwards); clear_target blanks exactly the image;
  * the screen is untouched by sprite drawing, and its line list carries on: after
    drawing into a sprite mid-frame, begin_frame still erases every screen line;
  * sprite triangles are not recorded for erasing.
"""
import random

import common
from common import COPY, COUNT, PAGES, SCAN, Machine, Result, clipped_triangle_pixels, triangle_pixels

DST = common.SCRATCH               # read-back buffer (32 pages: all of the banked-RAM scratch)
SCRATCH_ADDR = 0x13600             # the library's multiplier scratch (4 bytes)


BUF1_ADDR = 0x16000                # screen buffer 1, moved out of the way of the images below
                                   # (vex_target_sprite refuses an image inside a buffer)


class Env:
    def __init__(self):
        self.mc = Machine()
        self.mc.m(COPY + 6, DST >> 8)          # patch the read-back helper's destination page
        self.L = self.mc.L
        for i in range(3):
            self.mc.m(self.L['vex_buf1_addr'] + i, BUF1_ADDR >> (8 * i))
        self.mc.call('vex_init_video')
        assert not self.mc.e.getStatus() & 1, 'vex_init_video refused the layout'

    # --- VRAM ---
    def vram(self, addr, n):
        """n bytes of VRAM from addr (in chunks of 32 pages)."""
        mc, out = self.mc, []
        while n > 0:
            chunk = min(n, 32 * 256)
            mc._vram_ptr(addr)
            mc.m(PAGES, (chunk + 255) // 256)
            mc.call(COPY)
            out += [mc.g(DST + i) for i in range(chunk)]
            addr += chunk
            n -= chunk
        return out

    def image(self, addr, n, rows=None):
        """{(x, y): colour} of a sprite image (rows y0..y1 if given)."""
        stride = n // 2
        y0, y1 = rows or (0, n - 1)
        data = self.vram(addr + y0 * stride, (y1 - y0 + 1) * stride)
        out = {}
        for i, b in enumerate(data):
            y, xb = y0 + i // stride, i % stride
            if b >> 4:
                out[(2 * xb, y)] = b >> 4
            if b & 15:
                out[(2 * xb + 1, y)] = b & 15
        return out

    def screen(self, n):
        """{(x, y): colour} of the draw buffer's top-left n x n pixels."""
        base = self.mc.buffer_base()
        out = {}
        for y in range(n):
            for xb, b in enumerate(self.vram(base + y * 160, n // 2)):
                if b >> 4:
                    out[(2 * xb, y)] = b >> 4
                if b & 15:
                    out[(2 * xb + 1, y)] = b & 15
        return out

    def screen_pixel(self, x, y):
        b = self.vram(self.mc.buffer_base() + y * 160 + x // 2, 1)[0]
        return b >> 4 if x % 2 == 0 else b & 15

    def count_nonzero(self, page):
        """Non-zero bytes in the 150 pages from `page`, less the multiplier scratch."""
        mc = self.mc
        mc._vram_ptr(page << 8)
        mc.call(SCAN)
        count = mc.g(COUNT) | mc.g(COUNT + 1) << 8
        if page << 8 <= SCRATCH_ADDR < (page + 150) << 8:
            count -= sum(1 for b in self.vram(SCRATCH_ADDR, 4) if b)
        return count

    # --- targets ---
    def aim(self, n, addr):
        mc = self.mc
        mc.m(self.L['vex_spr_addr'], addr)
        mc.m(self.L['vex_spr_addr'] + 1, addr >> 8)
        mc.m(self.L['vex_spr_addr'] + 2, addr >> 16)
        mc.m(self.L['vex_spr_size'], n)
        mc.call('vex_target_sprite')

    def zero_around(self, addr):
        """Zero the 150 pages containing addr's neighbourhood; returns the first page."""
        page = min((addr >> 8) - 1, 0xFF)
        keep = self.mc.g(self.L['vex_draw_base']), self.mc.g(self.L['vex_draw_bank'])
        self.mc.m(self.L['vex_draw_base'], page)
        self.mc.m(self.L['vex_draw_bank'], 0)
        self.mc.call('vex_clear_buffer')
        self.mc.m(self.L['vex_draw_base'], keep[0])
        self.mc.m(self.L['vex_draw_bank'], keep[1])
        return page

    def fresh_screen(self):
        self.mc.m(self.L['vex_draw_base'], 0)       # draw into buffer 0 ($00000)
        self.mc.m(self.L['vex_draw_bank'], 0)
        self.mc.call('vex_begin_frame')

    # --- drawing ---
    def line(self, x0, y0, x1, y1, color):
        mc, L = self.mc, self.L
        mc.set16('vex_lx0', x0)
        mc.set16('vex_lx1', x1)
        mc.m(L['vex_ly0'], y0)
        mc.m(L['vex_ly1'], y1)
        mc.m(L['vex_lcolor'], color)
        mc.call('vex_draw_line')

    def slots(self, lines):
        mc, L = self.mc, self.L
        for i, (x0, y0, x1, y1) in enumerate(lines):
            for slot, (x, y) in ((2 * i, (x0, y0)), (2 * i + 1, (x1, y1))):
                mc.m(L['vex_vsxl'] + slot, x)
                mc.m(L['vex_vsxh'] + slot, x >> 8)
                mc.m(L['vex_vsy'] + slot, y)
                mc.m(L['vex_vsyh'] + slot, y >> 8)

    def batch(self, lines, color):
        """Several lines (both ends in the target) through line_core, flushed once."""
        mc = self.mc
        self.slots(lines)
        mc.call('vex_mult_begin')
        mc.m(self.L['vex_lcolor'], color)
        for i in range(len(lines)):
            mc.call('vex_line_core', x=2 * i + 1, y=2 * i)
        mc.call('vex_lines_flush')

    def clipped(self, x0, y0, x1, y1, color):
        mc = self.mc
        self.slots([(x0, y0, x1, y1)])
        mc.call('vex_mult_begin')
        mc.m(self.L['vex_lcolor'], color)
        mc.call('vex_clip_line', x=1, y=0)
        mc.call('vex_lines_flush')

    def triangle(self, xs, ys, color, wire=False):
        self.mc.set_triangle(xs, ys, color)
        self.mc.call('vex_draw_triangle_wire' if wire else 'vex_draw_triangle')


def bytes_of(pixels):
    return len({(x // 2, y) for x, y in pixels})


def clip_model(n, p0, p1):
    old = common.W, common.H
    common.W = common.H = n
    try:
        return common.clip(p0, p1)
    finally:
        common.W, common.H = old


def run():
    env = Env()
    mc, L = env.mc, env.L
    res = Result('sprite targets')
    rng = random.Random(11)
    targets = [(32, [0x14000, 0x142A0, 0x14060, 0x0FFE0, 0x0F020]),
               (64, [0x14020, 0x14540, 0x0FFE0, 0x0F7C0])]
    checks = 0

    for n, addrs in targets:
        for addr in addrs:
            tag = f'{n}x{n} @ ${addr:05X}'
            page = env.zero_around(addr)

            def begin(erase_sprite=True):
                """Blank screen, then the sprite as the target."""
                env.zero_around(addr)
                env.fresh_screen()
                env.aim(n, addr)
                if erase_sprite:
                    mc.call('vex_clear_target')

            def check(what, want):
                """The sprite holds exactly `want`, the screen is still blank, and no byte
                outside the image changed."""
                nonlocal checks
                checks += 1
                mc.call('vex_target_screen')
                errs = []
                got = env.image(addr, n)
                if got != want:
                    errs.append(f'{len(set(got.items()) ^ set(want.items()))} pixels differ')
                if env.count_nonzero(page) != bytes_of(want):
                    errs.append('bytes written outside the image (or missing inside it)')
                if mc.nonzero_in_buffer():
                    errs.append('the screen was drawn on')
                if errs:
                    res.fail((tag, what), errs)

            def on_screen(draw):
                """What `draw` makes on the screen (a reference; same coordinates)."""
                env.zero_around(addr)
                env.fresh_screen()
                draw()
                return env.screen(n)

            # --- lines in the target ---
            for k in range(14):
                if k < 6:
                    e = n - 1
                    x0, y0, x1, y1 = [(0, 0, e, e), (e, 0, 0, e), (0, 5, e, 5), (7, 0, 7, e),
                                      (3, 3, 3, 3), (0, 0, 1, e)][k]
                else:
                    x0, y0, x1, y1 = (rng.randrange(n) for _ in range(4))
                color = 0x11 * (1 + k % 15)
                want = on_screen(lambda: env.line(x0, y0, x1, y1, color))
                begin()
                env.line(x0, y0, x1, y1, color)
                check(('line', x0, y0, x1, y1), want)

            # --- clipped lines ---
            for k in range(12):
                lim = 3 * n
                p0, p1 = [(rng.randrange(-lim, lim), rng.randrange(-lim, lim)) for _ in range(2)]
                if k < 3:                                         # at least some that reach the sprite
                    p0 = (rng.randrange(-n, 2 * n), rng.randrange(-n, 2 * n))
                    p1 = (rng.randrange(n), rng.randrange(n))
                ends = clip_model(n, p0, p1)
                want = {} if ends is None else on_screen(lambda: env.line(ends[0][0], ends[0][1], ends[1][0], ends[1][1], 0x66))
                begin()
                env.clipped(p0[0], p0[1], p1[0], p1[1], 0x66)
                check(('clipped line', p0, p1), want)

            # --- batches, including one longer than the sprite's list ---
            for count in (9, 20, 150):
                lines = [tuple(rng.randrange(n) for _ in range(4)) for _ in range(count)]
                want = on_screen(lambda: [env.batch(lines[i:i + 100], 0x77) for i in range(0, count, 100)])
                begin()
                for i in range(0, count, 100):
                    env.batch(lines[i:i + 100], 0x77)
                check(('batch', count), want)

            # --- filled and wireframe triangles ---
            tris = [((n // 2, 2, n - 3), (1, n - 2, n - 2)), ((n // 2, n - 3, 2), (1, n - 2, n - 2)),
                    ((0, 0, n - 1), (0, n - 1, n - 1)), ((n - 1, n - 1, n - 2), (0, n - 1, n - 1))]
            tris += [(tuple(rng.randrange(n) for _ in range(3)), tuple(rng.randrange(n) for _ in range(3)))
                     for _ in range(12)]
            for xs, ys in tris:
                model = triangle_pixels(xs, ys)
                begin()
                tn0 = mc.g(L['vex_tri_tn'])
                env.triangle(xs, ys, 0x55)
                if mc.g(L['vex_tri_tn']) != tn0:
                    res.fail((tag, 'triangle', xs, ys), ['a sprite triangle was recorded for erasing'])
                check(('triangle', xs, ys), {p: 5 for p in model} if model else {})
                want = on_screen(lambda: env.triangle(xs, ys, 0x99, wire=True))
                begin()
                env.triangle(xs, ys, 0x99, wire=True)
                check(('wire triangle', xs, ys), want)

            for xs, ys in [((-100, n // 2, n + 100), (-100, n + 100, -100)),
                           ((-10, 8, n + 20), (4, n + 10, 2)),
                           ((n - 1, n - 1, n + 1), (0, n, n)),
                           ((-10, -20, -30), (0, n, n // 2))]:
                begin()
                tn0 = mc.g(L['vex_tri_tn'])
                env.triangle(xs, ys, 0x55)
                if mc.g(L['vex_tri_tn']) != tn0:
                    res.fail((tag, 'clipped triangle'), ['sprite triangle recorded for erasing'])
                check(('clipped triangle', xs, ys),
                      {p: 5 for p in clipped_triangle_pixels(xs, ys, n, n)})

            # --- shapes ---
            def shape(cx, cy, ang, sc):
                mc.set16('vex_shp', L['shape_ship'])
                mc.set16('vex_scx', cx)
                mc.set16('vex_scy', cy)
                mc.m(L['vex_sang'], ang)
                mc.m(L['vex_sscale'], sc)
                mc.m(L['vex_scolor'], 0xBB)
                mc.call('vex_draw_shape')
            for k in range(6):
                ang, sc = rng.randrange(256), rng.randrange(40, 100) * n // 128
                want = on_screen(lambda: shape(n // 2, n // 2, ang, sc))
                begin()
                shape(n // 2, n // 2, ang, sc)
                check(('shape inside', ang, sc), want)
            begin()
            shape(n * 3, n // 2, 0, 127)
            check(('shape outside',), {})
            begin()
            shape(n - 3, n - 3, 17, 127)                          # half outside: only the image is written
            mc.call('vex_target_screen')
            got = env.image(addr, n)
            checks += 1
            if not got or env.count_nonzero(page) != bytes_of(got):
                res.fail((tag, 'shape partly outside'), ['nothing drawn, or bytes written outside the image'])

            # --- projection is centred on the sprite ---
            begin()
            for x, y, z in [(0, 0, 32), (10, -20, 100), (-300, 250, 700), (100, 100, 1023)]:
                mc.set16('vex_px3', x)
                mc.set16('vex_py3', y)
                mc.set16('vex_pz3', z)
                mc.call('vex_mult_begin')
                mc.call('vex_project')
                got = (common.s16(mc.g(L['vex_prx']) | mc.g(L['vex_prx'] + 1) << 8),
                       common.s16(mc.g(L['vex_pry']) | mc.g(L['vex_pry'] + 1) << 8))
                m = common.project(x, y, z)
                want = (m[0] - common.W // 2 + n // 2, m[1] - common.H // 2 + n // 2)
                checks += 1
                if got != want:
                    res.fail((tag, 'vex_project', x, y, z), [f'got {got}, want {want}'])
            mc.call('vex_target_screen')

            # --- clear_target blanks exactly the image ---
            begin()
            for y in range(0, n, 3):
                env.line(0, y, n - 1, y, 0xFF)
            mc.call('vex_lines_flush')
            mc.call('vex_clear_target')
            check(('clear',), {})

            # --- the screen is untouched and its list carries on ---
            env.zero_around(addr)
            env.fresh_screen()
            mc.m(L['vex_erase_mode'], 0)                                # erase by replay
            mc.call('vex_begin_frame')
            env.line(5, 5, 50, 20, 0x22)                            # screen line 1 (pending, not flushed)
            env.aim(n, addr)
            env.line(1, 1, n - 2, n - 2, 0x33)                      # into the sprite
            mc.call('vex_target_screen')
            env.line(10, 100, 90, 130, 0x44)                        # screen line 2
            mc.call('vex_end_frame')
            checks += 1
            if (env.screen_pixel(5, 5), env.screen_pixel(10, 100), env.screen_pixel(1, 1)) != (2, 4, 0):
                res.fail((tag, 'screen lines'), ['screen lines missing, or the sprite line reached the screen'])
            if env.image(addr, n).get((1, 1)) != 3:
                res.fail((tag, 'sprite line'), ['the line drawn into the sprite is missing'])
            mc.call('vex_begin_frame')                                  # replay: erases both screen lines
            checks += 1
            if mc.nonzero_in_buffer():
                res.fail((tag, 'erase after sprite'), ['screen lines not erased after drawing a sprite mid-frame'])
            mc.m(L['vex_erase_mode'], 1)
            mc.call('vex_begin_frame')
    return res.report(f'{checks} drawings checked on 32x32 and 64x64 sprites at {sum(len(a) for _, a in targets)} addresses')

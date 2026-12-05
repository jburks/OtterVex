"""Shared setup and reference models for the vector engine tests.

Each test runs the built program (build/VECTEST.PRG: the vector demo with every module of
the library linked; labels from .sym) in
the emulator's headless testbench mode, calls engine routines directly, reads
back memory and VRAM, and compares the results with the models below. The models
reproduce the engine's integer arithmetic exactly, so most comparisons are
bit-for-bit; geometric checks against exact maths are done separately.
"""
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
BUILD = os.path.join(PROJECT, 'build')
sys.path.insert(0, HERE)
from emulator import EMU, ROM, TESTBENCH  # noqa: E402
sys.path.insert(0, TESTBENCH)
from testbench import X16TestBench  # noqa: E402


def _constant(name):
    """Read an assembly-time constant (e.g. SCREEN_W) from lib/src/vex_config.inc."""
    text = open(os.path.join(PROJECT, 'lib', 'src', 'vex_config.inc')).read()
    return int(re.search(r'^' + name + r'\s*=\s*(\d+)', text, re.M).group(1))


W = _constant('SCREEN_W')
H = _constant('SCREEN_H')
MAXREC = _constant('MAXREC')
MAXVERTS = _constant('MAXVERTS')
MAXSTRIP = _constant('MAXSTRIP')
VSLOTS = _constant('VSLOTS')
LV_SLOTS = (VSLOTS, VSLOTS + 1)          # draw_line's (and clip_line's output) vertex slots
SIN = [round(127 * math.sin(2 * math.pi * a / 256)) for a in range(256)]
RECORD_FIELDS = ['inc0', 'al', 'am', 'ah', 'sl', 'sh', 'el', 'eh', 'col']

SCAN, COPY = 0x9400, 0x9440              # below the C stack at $9700; tests/helpers.s
COUNT, PAGES = 0x9300, 0x9302
# Test scratch RAM: banked RAM $A000-$BFFF (bank 1, which no test program uses), so program images can grow
# up to the helper variables at $9300 without colliding with test data.
SCRATCH, SCRATCH_END = 0xA000, 0xC000
COPYBUF, CHUNK_ROWS = SCRATCH, 48             # read_rows copies 48 rows (30 pages) at a time
HASH_FN, HASH = 0x9480, 0x9304            # VRAM hash helper and its result (tests/helpers.s)


def program_end(prg):
    """The end of a program's image in RAM (code, data and BSS), from its linker map."""
    text = open(os.path.splitext(prg)[0] + '.map').read()
    seg = text[text.index('Segment list:'):]
    seg = seg[:seg.index('\n\n', seg.index('----'))]
    ends = [int(e, 16) for e in re.findall(r'^\w+\s+[0-9A-F]{6}\s+([0-9A-F]{6})', seg, re.M)]
    return max(e for e in ends if e < 0x9F00)


def s16(v):
    return v - 65536 if v & 0x8000 else v


class Machine:
    """The emulator with the program loaded and video initialised."""

    def __init__(self, prg=None, sym=None, init=True):
        prg = prg or os.environ.get('TEST_PRG', os.path.join(BUILD, 'VECTEST.PRG'))
        sym = sym or os.environ.get('TEST_SYM', os.path.join(BUILD, 'VECTEST.sym'))
        self.L = {}
        for line in open(sym):
            _, addr, name = line.split()
            self.L[name[1:]] = int(addr, 16)
        self.e = X16TestBench(EMU, ['-rom', ROM])
        self.e.waitReady()
        self.m(0, 1)                                 # RAM bank 1: the test scratch at $A000
        data = open(prg, 'rb').read()
        load = data[0] | data[1] << 8
        end = program_end(prg)
        if end >= COUNT:
            raise RuntimeError(f'{os.path.basename(prg)} reaches ${end:04X}: '
                               f'it would overwrite the test helpers at ${COUNT:04X}')
        for i, b in enumerate(data[2:]):
            self.e.setMemory(load + i, b)
        for i, b in enumerate(open(os.path.join(BUILD, 'helpers.bin'), 'rb').read()):
            self.e.setMemory(SCAN + i, b)
        if init:
            self.call('vex_save_state')
            self.call('vex_init_video')

    def m(self, addr, value):
        self.e.setMemory(addr, value & 255)

    def g(self, addr):
        return self.e.getMemory(addr)

    def set16(self, name, value):
        self.m(self.L[name], value)
        self.m(self.L[name] + 1, value >> 8)

    def call(self, name_or_addr, x=None, y=None, timeout=20):
        if x is not None:
            self.e.setX(x)
        if y is not None:
            self.e.setY(y)
        addr = self.L[name_or_addr] if isinstance(name_or_addr, str) else name_or_addr
        self.e.run(addr, timeout=timeout)

    # --- VRAM read-back (through tests/helpers.s) ---
    def _vram_ptr(self, addr):
        self.m(0x9F25, 2 << 1)                       # DCSEL 2: FX off for plain reads
        self.m(0x9F29, 0)
        self.m(0x9F25, 0)
        self.m(0x9F20, addr)
        self.m(0x9F21, addr >> 8)
        self.m(0x9F22, 0x10 | (addr >> 16))

    def buffer_base(self):
        return self.g(self.L['vex_draw_bank']) << 16 | self.g(self.L['vex_draw_base']) << 8

    def vram_hash(self, addr, pages):
        """(hash, sum) of `pages` pages of VRAM from addr, computed by tests/helpers.s."""
        self._vram_ptr(addr)
        self.m(PAGES, pages)
        self.call(HASH_FN)
        return (self.g(HASH) | self.g(HASH + 1) << 8, self.g(HASH + 2) | self.g(HASH + 3) << 8)

    def nonzero_in_buffer(self):
        """Number of non-zero bytes in the whole draw buffer."""
        self._vram_ptr(self.buffer_base())
        self.call(SCAN)
        return self.g(COUNT) | self.g(COUNT + 1) << 8

    def read_rows(self, y0, nrows):
        """Read nrows bitmap rows from y0 (a chunk at a time through RAM); returns pixel(x, y) -> colour."""
        data = bytearray()
        self.m(COPY + 6, COPYBUF >> 8)                 # (the helper's destination page)                 # the read-back helper's destination page
        for r in range(0, nrows, CHUNK_ROWS):
            n = min(CHUNK_ROWS, nrows - r)
            self._vram_ptr(self.buffer_base() + (y0 + r) * 160)
            self.m(PAGES, (n * 160 + 255) // 256)
            self.call(COPY)
            data += bytes(self.g(COPYBUF + i) for i in range(n * 160))

        def pixel(x, y):
            b = data[(y - y0) * 160 + x // 2]
            return b >> 4 if x % 2 == 0 else b & 15
        return pixel

    def record(self, index):
        """Line record `index` of the current buffer, as a dict of fields."""
        b = self.g(self.L['vex_curbuf'])
        return {f: self.g(self.L[f'vex_line_lr{b}_' + f] + index) for f in RECORD_FIELDS}

    def set_triangle(self, xs, ys, color):
        for i in range(3):
            self.m(self.L['vex_tx'] + i, xs[i])
            self.m(self.L['vex_txh'] + i, xs[i] >> 8)
            self.m(self.L['vex_ty'] + i, ys[i])
            self.m(self.L['vex_tyh'] + i, ys[i] >> 8)
        self.m(self.L['vex_tcolor'], color)


# --- line records (line_core) ---
def line_record(x0, y0, x1, y1, base, color, plot_end):
    """The record line_core makes for x0,y0 -> x1,y1 (both on screen)."""
    if x1 < x0:
        x0, y0, x1, y1 = x1, y1, x0, y0
    dx, dy = x1 - x0, y1 - y0
    ady = abs(dy)
    ystep = 0xD8 if dy < 0 else 0xD0
    if dx >= ady:
        inc1, inc0, major, minor = 0x04, ystep, dx, ady
    else:
        inc1, inc0, major, minor = ystep, 0x04, ady, dx
    if minor == major:
        slope = 512
    elif major <= 16:
        slope = (minor * 1024 + major) // (2 * major)                     # slope_small table
    else:
        slope = ((minor << 6) * (((1 << 19) + major // 2) // major) + 0x8000) >> 16  # reciprocal
    addr = base * 256 + y0 * 160 + x0 // 2
    entry = plot_end - 3 * (major + 1)
    return dict(inc0=inc0, al=addr & 255, am=(addr >> 8) & 255,
                ah=(addr >> 16) | (x0 & 1) << 1 | inc1,
                sl=slope & 255, sh=slope >> 8, el=entry & 255, eh=entry >> 8, col=color)


# --- clipping (clip_line) ---
def outcode(x, y):
    c = 1 if x < 0 else 2 if x >= W else 0
    return c | (4 if y < 0 else 8 if y >= H else 0)


def clip(p0, p1):
    """clip_line's result: the on-screen ends of p0 -> p1, or None."""
    p = [list(p0), list(p1)]
    while True:
        c = [outcode(*p[0]), outcode(*p[1])]
        if not (c[0] | c[1]):
            return p
        if c[0] & c[1]:
            return None
        i = 0 if c[0] else 1
        j = 1 - i
        e = c[i] & -c[i]
        u = 0 if e in (1, 2) else 1
        v = 1 - u
        ub = {1: 0, 2: W - 1, 4: 0, 8: H - 1}[e]
        n, du = ub - p[i][u], p[j][u] - p[i][u]
        if du < 0:
            n, du = -n, -du
        dv = p[j][v] - p[i][v]
        q = (abs(dv) * n + (du >> 1)) // du
        p[i][v] += -q if dv < 0 else q
        p[i][u] = ub


def segment_reaches_box(p0, p1, margin=0.0):
    """Exact (Liang-Barsky): does the segment reach the screen grown by margin?"""
    (x0, y0), (x1, y1) = p0, p1
    dx, dy = x1 - x0, y1 - y0
    t0, t1 = 0.0, 1.0
    for p, q in ((-dx, x0 + margin), (dx, W - 1 + margin - x0),
                 (-dy, y0 + margin), (dy, H - 1 + margin - y0)):
        if p == 0:
            if q < 0:
                return False
        else:
            r = q / p
            if p < 0:
                t0 = max(t0, r)
            else:
                t1 = min(t1, r)
    return t0 <= t1


def distance_to_line(pt, p0, p1):
    (x0, y0), (x1, y1) = p0, p1
    length = math.hypot(x1 - x0, y1 - y0)
    if length == 0:
        return math.hypot(pt[0] - x0, pt[1] - y0)
    return abs((x1 - x0) * (y0 - pt[1]) - (x0 - pt[0]) * (y1 - y0)) / length


# --- triangles (draw_triangle, draw_triangle_wire) ---
def front_facing(xs, ys):
    """Counter-clockwise on screen (y grows downwards): negative signed area."""
    return (xs[1] - xs[0]) * (ys[2] - ys[0]) - (xs[2] - xs[0]) * (ys[1] - ys[0]) < 0


def _tslope(dx, dy):
    q = (abs(dx) * 256 + dy // 2) // dy
    x32 = 0
    if q >= 0x4000:
        q, x32 = (q + 16) >> 5, 0x80
    if dx < 0:
        q = -q & 0xFFFF
    return q & 0xFF, ((q >> 8) & 0x7F) | x32


def _increment(lo, hi):
    """Decode an FX increment register pair (as the emulator does)."""
    v = ((hi & 0x7F) << 15) + (lo << 7)
    if hi & 0x40:
        v -= 1 << 22
    return v << 5 if hi & 0x80 else v


def triangle_pixels(xs, ys):
    """The pixels draw_triangle fills (its setup and the FX polygon filler), or
    None if it is culled."""
    if not front_facing(xs, ys):
        return None
    top = min(ys)
    k = next(i for i in range(3) if ys[i] == top and ys[(i + 1) % 3] != top)
    vx = [xs[(k + i) % 3] for i in range(3)]
    vy = [ys[(k + i) % 3] for i in range(3)]
    pixels = set()
    left = _increment(*_tslope(vx[1] - vx[0], vy[1] - vy[0]))
    right = _increment(*_tslope(vx[2] - vx[0], vy[2] - vy[0])) if vy[2] != vy[0] else 0
    pos = {'x1': (vx[0] << 16) | 0x8000, 'x2': (vx[0] << 16) | 0x8000, 'y': vy[0]}

    def rows(n):
        for _ in range(n):
            pos['x1'] += left
            pos['x2'] += right
            length = (pos['x2'] >> 16) - (pos['x1'] >> 16)
            if 0 < length < 768:
                for x in range(pos['x1'] >> 16, (pos['x1'] >> 16) + length):
                    pixels.add((x, pos['y']))
            pos['x1'] += left
            pos['x2'] += right
            pos['y'] += 1

    rows(min(vy[1], vy[2]) - vy[0])
    if vy[1] < vy[2]:
        left = _increment(*_tslope(vx[2] - vx[1], vy[2] - vy[1]))
        pos['x1'] = (vx[1] << 16) | 0x8000
        rows(vy[2] - vy[1])
    elif vy[2] < vy[1]:
        right = _increment(*_tslope(vx[1] - vx[2], vy[1] - vy[2]))
        pos['x2'] = (vx[2] << 16) | 0x8000
        rows(vy[1] - vy[2])
    return pixels


def clipped_triangle(xs, ys, width=W, height=H):
    """Rounded Sutherland-Hodgman polygon; intersections start at the outside end."""
    if not front_facing(xs, ys):
        return []
    poly = list(zip(xs, ys))
    for axis, bound, upper in ((0, 0, False), (0, width, True),
                               (1, 0, False), (1, height, True)):
        out = []
        if not poly:
            break
        prev = poly[-1]
        for cur in poly:
            po = prev[axis] > bound if upper else prev[axis] < bound
            co = cur[axis] > bound if upper else cur[axis] < bound
            if po != co:
                p, q = (prev, cur) if po else (cur, prev)
                du, n = abs(q[axis] - p[axis]), abs(bound - p[axis])
                dv = q[1 - axis] - p[1 - axis]
                delta = (abs(dv) * n + du // 2) // du
                v = p[1 - axis] + (-delta if dv < 0 else delta)
                out.append((bound, v) if axis == 0 else (v, bound))
            if not co:
                out.append(cur)
            prev = cur
        poly = out
    return poly


def clipped_triangle_pixels(xs, ys, width=W, height=H):
    poly = clipped_triangle(xs, ys, width, height)
    pixels = set()
    for i in range(1, len(poly) - 1):
        tri = (poly[0], poly[i], poly[i + 1])
        pixels |= triangle_pixels([p[0] for p in tri], [p[1] for p in tri]) or set()
    return pixels


def pixel_hash(pixels, color, nbytes=38400, stride=160):
    """The VRAM hash helper's rotate/XOR and sum for a modeled 4bpp bitmap."""
    data = bytearray(nbytes)
    for x, y in pixels:
        data[y * stride + x // 2] |= color << (4 if x % 2 == 0 else 0)
    h = total = 0
    for b in data:
        h ^= b
        h = ((h << 1) | (h >> 15)) & 0xFFFF
        total = (total + b) & 0xFFFF
    return h, total


def edge_distance(pixel, xs, ys):
    """Horizontal distance from a pixel's centre to the nearest triangle edge."""
    cx, cy = pixel[0] + 0.5, pixel[1] + 0.5
    best = math.inf
    for i in range(3):
        ax, ay, bx, by = xs[i], ys[i], xs[(i + 1) % 3], ys[(i + 1) % 3]
        if ay != by and min(ay, by) <= cy <= max(ay, by):
            best = min(best, abs(cx - (ax + (bx - ax) * (cy - ay) / (by - ay))))
    return best


def ideal_triangle_pixels(xs, ys):
    """Pixels whose centres are inside (or on the edge of) a CCW-on-screen triangle."""
    pixels = set()
    for py in range(min(ys), max(ys) + 1):
        for px in range(min(xs), max(xs) + 1):
            cx, cy = px + 0.5, py + 0.5
            if all((xs[(i + 1) % 3] - xs[i]) * (cy - ys[i]) - (ys[(i + 1) % 3] - ys[i]) * (cx - xs[i]) <= 0
                   for i in range(3)):
                pixels.add((px, py))
    return pixels


# --- 3D: perspective projection and near-plane clipping ---
FOCAL, Z_NEAR = 200, 32                         # as in gen_tables.py


def project(x, y, z):
    inv = round(FOCAL * 4096 / max(z, Z_NEAR))
    return [W // 2 + ((x * 16 * inv + 0x8000) >> 16), H // 2 + ((y * 16 * inv + 0x8000) >> 16)]


def near_point(b, f):
    """Where the edge from b (behind the near plane) to f (in front) crosses it."""
    n, du = Z_NEAR - b[2], f[2] - b[2]
    out = []
    for k in (0, 1):
        dv = f[k] - b[k]
        q = (abs(dv) * n + du // 2) // du
        out.append(b[k] + (q if dv >= 0 else -q))
    return project(out[0], out[1], Z_NEAR)


def area(a, b, c):
    return (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])


def facing3d(pts, front, proj, tri):
    """facing3d: a triangle wholly in front of the near plane uses its winding
    on screen; one crossing it, the winding of the first three vertices of its
    part in front; one wholly behind is not drawn."""
    a, b, c = tri
    if all(front[v] for v in tri):
        return area(proj[a], proj[b], proj[c]) < 0
    if not any(front[v] for v in tri):
        return False
    poly = []
    for k in range(3):
        v, w = tri[k], tri[(k + 1) % 3]
        if front[v]:
            poly.append(proj[v])
        if front[v] != front[w]:
            poly.append(near_point(pts[w], pts[v]) if front[v] else near_point(pts[v], pts[w]))
    return area(*poly[:3]) < 0


def edge3d_ends(pts, front, proj, i, j):
    """The 2D ends of the 3D edge i-j: an end behind the near plane is replaced
    by its crossing point; None if both are behind."""
    if front[i] and front[j]:
        return proj[i], proj[j]
    if front[i]:
        return proj[i], near_point(pts[j], pts[i])
    if front[j]:
        return near_point(pts[i], pts[j]), proj[j]
    return None


def projected(pts):
    front = [p[2] >= Z_NEAR for p in pts]
    return front, [project(*p) if front[i] else None for i, p in enumerate(pts)]


class Result:
    """Counts failures, keeping the first few messages."""

    def __init__(self, name):
        self.name, self.failures, self.messages = name, 0, []

    def fail(self, case, errors):
        self.failures += 1
        if len(self.messages) < 5:
            self.messages.append(f'{case}: {"; ".join(errors[:3])}')

    def report(self, summary):
        status = 'PASS' if self.failures == 0 else 'FAIL'
        print(f'{status}  {self.name}: {summary}, {self.failures} failures')
        for msg in self.messages:
            print(f'        {msg}')
        return self.failures == 0

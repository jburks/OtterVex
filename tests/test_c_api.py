"""The C API against the assembly library, scenario by scenario.

tests/c/apitest.c draws one scenario per call of main(); the same drawing is done by
calling the assembly routines directly (the library's documented variables and data
formats, built here independently of the C headers). After each scenario both
machines' two screen buffers and the sprite images are compared by hash, so any
difference in argument passing, data layout or routine selection shows up. Also:

  * the C stack pointer is unchanged by every call (the wrappers pop what they take);
  * the program's zero page ($3C-$7F, which the library must leave alone) is untouched;
  * every scenario that should draw something does (not just two blank screens);
  * the arithmetic and table wrappers return what the assembly routines do;
  * vex_init returns 0; vex_set_vram, vex_target_sprite and vex_sprite_set return the
    right error for bad addresses and sizes (and 0 for good ones), and a refused
    vex_set_vram leaves the layout as it was.
"""
import os

import ctest_data as data
from common import BUILD, PAGES, SCRATCH, Machine, Result, s16

ENTRY = 0x080D                     # crt0, after the BASIC stub
SPEC = 255                         # scenario that draws an empty frame (and starts the program)
BUFFERS = (0x00000, 0x0A000)
SPRITES = (('sprite 64x64', 0x14000, 8), ('sprite 32x32', 0x15000, 2))
SP, ZP_FREE = 0x22, range(0x3C, 0x80)
SHAPE_AT, FACES_AT, EDGES_AT = SCRATCH, SCRATCH + 0x200, SCRATCH + 0x300     # (banked-RAM test scratch)
XF_SRC, XF_DST = SCRATCH + 0x400, SCRATCH + 0x500      # transform source arrays and a custom destination (six arrays 16 apart)
SCENARIOS = list(range(20))
BLANK = {12, 19}                   # scenarios that draw nothing
# scenario 19: the checking wrappers' results (tests/c/apitest.c), 1 align, 2 range, 3 overlap, 4 size
ERRS = [1, 3, 2, 2, 0, 1, 4, 3, 2, 0, 1, 4, 2, 0]
LAYOUT = bytes([0x00, 0x00, 0x00, 0x00, 0xA0, 0x00, 0x00, 0x36, 0x01])    # vex_buf0_addr .. vex_scratch_addr


class Ref:
    """The assembly library driven directly."""

    def __init__(self):
        self.mc = Machine()
        self.L = self.mc.L
        self.shape_addr = {}
        at = SHAPE_AT
        for name, shape in data.SHAPES.items():
            raw = data.shape_bytes(shape)
            for i, b in enumerate(raw):
                self.mc.m(at + i, b)
            self.shape_addr[name] = at
            at += len(raw)
        verts, faces, edges, self.nf, self.ne = data.mesh_bytes()
        for i, b in enumerate(faces):
            self.mc.m(FACES_AT + i, b)
        for i, b in enumerate(edges):
            self.mc.m(EDGES_AT + i, b)

    def var(self, name, value, size=1):
        for i in range(size):
            self.mc.m(self.L[name] + i, (value >> (8 * i)) & 255)

    def line(self, x0, y0, x1, y1, color):
        self.var('vex_lx0', x0, 2); self.var('vex_ly0', y0); self.var('vex_lx1', x1, 2); self.var('vex_ly1', y1)
        self.var('vex_lcolor', color)
        self.mc.call('vex_draw_line')

    def triangle(self, pts, color, wire=False):
        for i, (x, y) in enumerate(pts):
            self.mc.m(self.L['vex_tx'] + i, x); self.mc.m(self.L['vex_txh'] + i, x >> 8)
            self.mc.m(self.L['vex_ty'] + i, y); self.mc.m(self.L['vex_tyh'] + i, y >> 8)
        self.var('vex_tcolor', color)
        self.mc.call('vex_draw_triangle_wire' if wire else 'vex_draw_triangle')

    def shape(self, name, x, y, angle, scale, color):
        self.var('vex_shp', self.shape_addr[name], 2)
        self.var('vex_scx', x, 2); self.var('vex_scy', y, 2)
        self.var('vex_sang', angle); self.var('vex_sscale', scale); self.var('vex_scolor', color)
        self.mc.call('vex_draw_shape')

    def vertices(self, pts):
        for i, p in enumerate(pts):
            for name, v in zip(('vex_strip_x', 'vex_strip_y', 'vex_strip_z'), p):
                self.mc.m(self.L[name] + i, v)
                self.mc.m(self.L[name + 'h'] + i, v >> 8)

    def strip(self, routine, pts, color):
        self.vertices(pts)
        self.var('vex_strip_n', len(pts)); self.var('vex_strip_color', color)
        self.mc.call(routine)

    def mesh(self, color):
        verts, _, _, nf, ne = data.mesh_bytes()
        self.vertices(verts)
        self.var('vex_mesh_nv', len(verts)); self.var('vex_mesh_nf', nf); self.var('vex_mesh_ne', ne, 2)
        self.var('vex_mesh_faces', FACES_AT, 2); self.var('vex_mesh_edges', EDGES_AT, 2)
        self.var('vex_mesh_color', color)
        self.mc.call('vex_draw_mesh_wire')

    def transform(self, yaw, pitch, t, to_custom):
        """The cube about its centre, rotated and moved by the library's transform; returns the
        points when they were written to custom arrays (else they are in the strip arrays)."""
        mc = self.mc
        verts = data.mesh_bytes()[0]
        n = len(verts)
        for c in range(3):
            for i, v in enumerate(verts):
                x = v[c] - (420 if c == 2 else 0)
                mc.m(XF_SRC + 2 * c * n + i, x)
                mc.m(XF_SRC + (2 * c + 1) * n + i, x >> 8)
        self.var('vex_xf_n', n); self.var('vex_xf_src', XF_SRC, 2)
        self.var('vex_xf_yaw', yaw); self.var('vex_xf_pitch', pitch)
        mc.call('vex_xf_rotate')
        for k, v in enumerate(t):
            mc.m(self.L['vex_xf_t'] + 2 * k, v)
            mc.m(self.L['vex_xf_t'] + 2 * k + 1, v >> 8)
        if to_custom:
            for k in range(6):
                mc.m(self.L['vex_xf_dst'] + 2 * k, XF_DST + 16 * k)
                mc.m(self.L['vex_xf_dst'] + 2 * k + 1, (XF_DST + 16 * k) >> 8)
        else:
            mc.call('vex_xf_dst_strip')
        mc.call('vex_transform')
        if to_custom:
            return [tuple(s16(mc.g(XF_DST + 16 * (2 * c) + i) | mc.g(XF_DST + 16 * (2 * c + 1) + i) << 8)
                          for c in range(3)) for i in range(n)]

    def sprite(self, addr, size):
        self.var('vex_spr_addr', addr, 3); self.var('vex_spr_size', size)
        self.mc.call('vex_target_sprite')

    def scenario(self, n):
        mc = self.mc
        if n == 0:
            self.line(0, 0, 179, 239, 0xDD); self.line(179, 0, 0, 239, 0x99)
            self.line(10, 120, 170, 120, 0xAA); self.line(90, 5, 90, 235, 0xBB)
            self.line(5, 5, 5, 5, 0xCC); self.line(100, 30, 20, 31, 0x77)
        elif n == 1:
            self.triangle([(90, 20), (20, 110), (160, 100)], 0x99)
            self.triangle([(30, 130), (30, 230), (150, 200)], 0xAA)
            self.triangle([(100, 140), (170, 140), (140, 190)], 0xCC)
            self.triangle([(-50, -20), (30, 280), (300, 40)], 0x55)
            self.triangle([(300, 40), (30, 280), (-50, -20)], 0xEE)
        elif n == 2:
            self.triangle([(90, 20), (20, 110), (160, 100)], 0x99, True)
            self.triangle([(-50, 120), (90, 300), (250, 100)], 0xAA, True)
            self.triangle([(100, 140), (170, 140), (140, 190)], 0xCC, True)
        elif n == 3:
            self.shape('box', 90, 120, 37, 100, 0xDD)
            self.shape('arrow', 10, 10, 200, 127, 0xAA)
            self.shape('box', -300, 50, 0, 127, 0xCC)
            self.shape('arrow', 150, 200, 0, 60, 0x99)
        elif n == 4:
            self.strip('vex_draw_strip', data.STRIP_FILLED, 0xBB)
        elif n == 5:
            self.strip('vex_draw_strip_wire', data.STRIP_WIRE, 0xDD)
        elif n == 6:
            self.strip('vex_draw_strip3d_wire', data.STRIP_3D, 0xEE)
        elif n == 7:
            self.mesh(0xDD)
        elif n == 8:
            self.line(0, 0, 100, 100, 0x55)
            self.sprite(0x14000, 64)
            mc.call('vex_clear_target')
            self.shape('box', 32, 32, 20, 70, 0xCC)
            self.triangle([(5, 5), (5, 58), (40, 30)], 0x99)
            self.line(0, 0, 63, 0, 0xEE)
            self.sprite(0x15000, 32)
            mc.call('vex_clear_target')
            self.triangle([(16, 2), (2, 29), (29, 29)], 0xAA)
            self.shape('arrow', 16, 16, 64, 40, 0xDD)
            mc.call('vex_target_screen')
            self.line(179, 0, 100, 100, 0x66)
        elif n == 13:
            self.transform(20, 9, (10, -5, 420), False)
            verts, _, _, nf, ne = data.mesh_bytes()
            self.var('vex_mesh_nv', len(verts)); self.var('vex_mesh_nf', nf); self.var('vex_mesh_ne', ne, 2)
            self.var('vex_mesh_faces', FACES_AT, 2); self.var('vex_mesh_edges', EDGES_AT, 2)
            self.var('vex_mesh_color', 0xDD)
            mc.call('vex_draw_mesh_wire')
        elif n == 14:
            pts = self.transform(200, 100, (-20, 8, 400), True)
            self.vertices(pts)
            verts, _, _, nf, ne = data.mesh_bytes()
            self.var('vex_mesh_nv', len(verts)); self.var('vex_mesh_nf', nf); self.var('vex_mesh_ne', ne, 2)
            self.var('vex_mesh_faces', FACES_AT, 2); self.var('vex_mesh_edges', EDGES_AT, 2)
            self.var('vex_mesh_color', 0xBB)
            mc.call('vex_draw_mesh_wire')
        elif n == 15:
            self.var('vex_erase_mode', 2)
            for name, v in zip(('vex_dirty_x0', 'vex_dirty_y0', 'vex_dirty_x1', 'vex_dirty_y1'), (20, 30, 100, 90)):
                self.var(name, v)
            self.line(20, 30, 100, 90, 0xDD)
        elif n == 16:
            for name, v in zip(('vex_dirty_x0', 'vex_dirty_y0', 'vex_dirty_x1', 'vex_dirty_y1'), (5, 100, 60, 200)):
                self.var(name, v)
            self.line(5, 100, 60, 200, 0xAA); self.line(5, 200, 60, 100, 0x99)
        elif n == 17:
            for name, v in zip(('vex_dirty_x0', 'vex_dirty_y0', 'vex_dirty_x1', 'vex_dirty_y1'), (70, 10, 150, 20)):
                self.var(name, v)
            self.line(70, 10, 150, 20, 0xCC)
        elif n == 18:
            self.var('vex_erase_mode', 1)
            self.line(0, 239, 100, 0, 0x88)
        elif n == 9:
            self.var('vex_erase_mode', 0)
            self.line(0, 0, 179, 100, 0xDD)
            self.triangle([(90, 20), (20, 110), (160, 100)], 0x99)
        elif n == 10:
            self.line(0, 239, 179, 150, 0xAA)
        elif n == 11:
            self.var('vex_erase_mode', 1)
            self.line(0, 100, 179, 100, 0xDD)

    def frame(self, n):
        self.mc.call('vex_begin_frame')
        self.scenario(n)
        self.mc.call('vex_end_frame')
        self.mc.call('vex_flip')

    def smul7(self, a, b):
        self.mc.e.setA(a & 255)
        self.mc.e.setY(b & 255)
        self.mc.call('vex_smul7')
        v = self.mc.e.getA()
        return v - 256 if v > 127 else v


def regions(mc, sprites):
    """Hashes of the two screen buffers and, once a scenario has drawn into them, the sprite
    images (before that they hold whatever VRAM started with, which differs per machine)."""
    out = {f'buffer {i}': mc.vram_hash(a, 150) for i, a in enumerate(BUFFERS)}
    if sprites:
        out.update({name: mc.vram_hash(a, p) for name, a, p in SPRITES})
    return out


def run():
    res = Result('C API (every wrapper against the assembly routines)')
    data.write_header(os.path.join(BUILD, 'ctest_data.h'))
    ref = Ref()
    cm = Machine(os.path.join(BUILD, 'CAPITEST.PRG'), os.path.join(BUILD, 'CAPITEST.sym'), init=False)
    scenario, results = cm.L['_scenario'], cm.L['_results']
    drew = 0

    for n in [SPEC] + SCENARIOS:
        checked = n != SPEC
        if checked:
            for a in ZP_FREE:
                cm.m(a, 0xA5)
        sp = (cm.g(SP), cm.g(SP + 1))
        cm.m(scenario, n)
        cm.call(ENTRY if n == SPEC else '_main', timeout=60)
        ref.frame(n)
        if n == SPEC and cm.g(cm.L['_errs']) != 0:
            res.fail('vex_init', [f'returned {cm.g(cm.L["_errs"])}'])

        if checked:
            if (cm.g(SP), cm.g(SP + 1)) != sp:
                res.fail(f'scenario {n}', [f'C stack pointer moved: {sp} -> {(cm.g(SP), cm.g(SP + 1))}'])
            bad = [hex(a) for a in ZP_FREE if cm.g(a) != 0xA5]
            if bad:
                res.fail(f'scenario {n}', [f'zero page {bad[:4]} changed'])

        want, got = regions(ref.mc, n >= 8 and n != SPEC), regions(cm, n >= 8 and n != SPEC)
        for name in want:
            if want[name] != got[name]:
                res.fail(f'scenario {n}', [f'{name} differs from the assembly library (hash {got[name]} vs {want[name]})'])
        if checked and n not in BLANK:
            if want['buffer 0'][1] + want['buffer 1'][1] == 0:
                res.fail(f'scenario {n}', ['nothing was drawn'])
            else:
                drew += 1
        if n == 8 and (want['sprite 64x64'][1] == 0 or want['sprite 32x32'][1] == 0):
            res.fail('scenario 8', ['a sprite image is blank'])

        if n == 14:
            m_c = [s16(cm.g(cm.L['_matrix'] + 2 * i) | cm.g(cm.L['_matrix'] + 2 * i + 1) << 8) for i in range(9)]
            m_a = [s16(ref.mc.g(ref.L['vex_xf_m'] + 2 * i) | ref.mc.g(ref.L['vex_xf_m'] + 2 * i + 1) << 8) for i in range(9)]
            if m_c != m_a or m_c == [0] * 9:
                res.fail('scenario 14', [f'vex_xf_m after vex_rotate: C {m_c}, assembly {m_a}'])
        if n == 19:
            got_e = [cm.g(cm.L['_errs'] + i) for i in range(len(ERRS))]
            if got_e != ERRS:
                res.fail('scenario 19', [f'results {got_e}, expected {ERRS}'])
            layout = bytes(cm.g(cm.L['vex_buf0_addr'] + i) for i in range(9))
            if layout != LAYOUT:
                res.fail('scenario 19', [f'layout {layout.hex()} after the refused vex_set_vram calls'])
        if n == 12:
            pairs = [(127, 127), (-100, 100), (50, -127), (-128, -128)]
            exp = [ref.smul7(a, b) for a, b in pairs]
            exp += [ref.mc.g(ref.L['vex_sintab'] + i) for i in (0, 64, 192, 37)]
            exp = [v - 256 if v > 127 else v for v in exp]
            got_r = [cm.g(results + i) for i in range(8)]
            got_r = [v - 256 if v > 127 else v for v in got_r]
            if exp != got_r:
                res.fail('scenario 12', [f'smul7/sintab: C gave {got_r}, assembly {exp}'])
            # the same values widened to int (the wrapper must sign-extend into X)
            wide = [cm.g(cm.L['_wide'] + 2 * i) | cm.g(cm.L['_wide'] + 2 * i + 1) << 8 for i in range(4)]
            wide = [v - 65536 if v > 32767 else v for v in wide]
            want_w = [exp[1], exp[0], 2 * exp[2], exp[6]]
            if wide != want_w:
                res.fail('scenario 12', [f'widened to int: C gave {wide}, expected {want_w}'])

    return res.report(f'{len(SCENARIOS)} scenarios ({drew} draw something) match the assembly library; '
                      f'stack and program zero page intact')

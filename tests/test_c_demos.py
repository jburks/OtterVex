"""The C ports of three demos (demos/c/{minimal,sprites,icosa}.c) against the assembly
demos they port: after a fixed number of frames (one VSYNC each, as the TEST builds run) both machines
must hold identical VRAM - the two screen buffers, and for the sprite demo the four
sprite images and the sprite attributes. The C icosa uses the same fixed-point
arithmetic as the assembly one (through vex_smul7), so even its 3D frames are
bit-identical; a mismatch means a wrapper, data layout or arithmetic port is wrong.
"""
import os

from common import BUILD, COPY, PAGES, SCRATCH, Machine, Result

ENTRY = 0x080D
DST = SCRATCH                      # read-back page (banked-RAM test scratch)
BUFFERS = (0x00000, 0x0A000)
IMAGES = (('image A0', 0x14000, 8), ('image A1', 0x14800, 8),
          ('image B0', 0x15000, 2), ('image B1', 0x15200, 2))
# (name, assembly demo, C test build, frames the C test build draws: see the Makefile).
# Icosa's 300 frames take its path past the near plane, where the solid is clipped.
DEMOS = (('minimal', 'MINIMAL', 'CMINIMALTEST', 5),
         ('sprites', 'SPRITES', 'CSPRITESTEST', 40),
         ('icosa', 'ICOSA', 'CICOSATEST', 300))


def attributes(mc):
    """Attribute bytes of sprites 1 and 2."""
    mc.m(COPY + 6, DST >> 8)
    mc._vram_ptr(0x1FC00)
    mc.m(PAGES, 1)
    mc.call(COPY)
    return [mc.g(DST + 8 + i) for i in range(16)]


def run():
    res = Result('C demos (minimal, sprites, icosa) against the assembly demos')
    checked = 0
    for name, asm_name, c_name, frames in DEMOS:
        ref = Machine(os.path.join(BUILD, asm_name + '.PRG'), os.path.join(BUILD, asm_name + '.sym'))
        for _ in range(frames):
            ref.call('vex_begin_frame')
            ref.call('draw_scene')
            ref.call('vex_end_frame')
            ref.call('vex_flip')
            ref.m(ref.L['elapsed'], 1)
            ref.call('animate')
        cm = Machine(os.path.join(BUILD, c_name + '.PRG'), os.path.join(BUILD, c_name + '.sym'), init=False)
        cm.call(ENTRY, timeout=300)

        regions = [(f'buffer {i}', a, 150) for i, a in enumerate(BUFFERS)]
        if name == 'sprites':
            regions += list(IMAGES)
        drew = 0
        for label, addr, pages in regions:
            want, got = ref.vram_hash(addr, pages), cm.vram_hash(addr, pages)
            if want != got:
                res.fail(name, [f'{label} differs from the assembly demo (hash {got} vs {want})'])
            drew += want[1] != 0
        if name == 'sprites':
            want, got = attributes(ref), attributes(cm)
            if want != got:
                res.fail(name, [f'sprite attributes differ: C {got} vs assembly {want}'])
            if not any(want):
                res.fail(name, ['sprite attributes are blank'])
        if drew == 0:
            res.fail(name, ['nothing was drawn'])
        checked += 1
    return res.report(f'{checked} demos, {sum(d[3] for d in DEMOS)} frames in all, bit-identical VRAM')

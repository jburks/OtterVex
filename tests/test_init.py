"""Initialisation: vex_init_video installs the library's palette exactly (whatever palette
and FX mode were there before) and vex_restore_state puts the previous one back; and
initialisation does not depend on what memory held before - the library's zero page is
BASIC's ($A9-$EE) and BSS is not cleared, so start-up must work from any contents,
including ones that look like a sprite target with lines pending."""
import os
import random
import re

from common import BUILD, COPY, COPYBUF, PAGES, Machine, Result

PALETTE = 0x1FA00
ZP = range(0xA9, 0xEF)                           # the library's zero page (EXTZP)


def read_palette(mc):
    mc.m(COPY + 6, COPYBUF >> 8)                 # the read-back helper's destination page
    mc._vram_ptr(PALETTE)                        # (FX off, plain reads)
    mc.m(PAGES, 1)
    mc.call(COPY)
    return bytes(mc.g(COPYBUF + i) for i in range(32))


def write_palette(mc, data):
    mc._vram_ptr(PALETTE)
    for b in data:
        mc.m(0x9F23, b)                          # DATA0, address incrementing by 1


def library_bss(prg):
    """[(start, size)] of the library modules' parts of BSS, from the program's linker map."""
    text = open(os.path.splitext(prg)[0] + '.map').read()
    seg = int(re.search(r'^BSS\s+([0-9A-F]{6})', text[text.index('Segment list:'):], re.M).group(1), 16)
    mods = text[text.index('Modules list:'):text.index('Segment list:')]
    out = []
    for block in re.split(r'\n(?=\S)', mods):
        if 'ottervex.lib(' in block:
            m = re.search(r'BSS\s+Offs=([0-9A-F]+)\s+Size=([0-9A-F]+)', block)
            if m:
                out.append((seg + int(m.group(1), 16), int(m.group(2), 16)))
    return out


def frame_counts(mc):
    """Draw two frames of the same few lines through the real frame loop; the non-zero
    bytes in the buffer drawn after each, before it is shown."""
    L = mc.L
    counts = []
    for f in range(2):
        mc.call('vex_begin_frame')
        for x0, y0, x1, y1 in ((0, 0, 150, 200), (20, 230, 170, 5), (90, 10, 91, 220)):
            mc.set16('vex_lx0', x0)
            mc.set16('vex_lx1', x1)
            mc.m(L['vex_ly0'], y0)
            mc.m(L['vex_ly1'], y1)
            mc.m(L['vex_lcolor'], 0x55 + 0x11 * f)
            mc.call('vex_draw_line')
        mc.call('vex_lines_flush')
        counts.append(mc.nonzero_in_buffer())
        mc.call('vex_end_frame')
        mc.call('vex_flip')
    return counts


def run():
    ok = True

    # --- palette ---
    res = Result('initialisation (palette)')
    mc = Machine(init=False)
    before = bytes((i * 37 + 11) & 255 for i in range(32))      # nothing like the library's
    write_palette(mc, before)
    mc.call('vex_save_state')
    mc.call('vex_init_video')
    want = bytes(mc.g(mc.L['vex_video_palette'] + i) for i in range(32))
    got = read_palette(mc)
    if got != want:
        res.fail('vex_init_video', [f'palette {got.hex()}', f'want {want.hex()}'])
    frame_counts(mc)                                             # draw (FX in line mode), then
    mc.call('vex_install_irq')                                   # put everything back
    mc.call('vex_restore_state')
    got = read_palette(mc)
    if got != before:
        res.fail('vex_restore_state', [f'palette {got.hex()}', f'want {before.hex()}'])
    ok &= res.report('32 bytes installed over a different palette, and restored')

    # --- start-up from arbitrary memory ---
    res = Result('initialisation (from arbitrary memory)')
    clean = Machine()
    want = frame_counts(clean)
    bss = library_bss(os.path.join(BUILD, 'VECTEST.PRG'))
    cases = 0
    for seed in ('review', 1, 2, 3):
        mc = Machine(init=False)
        L = mc.L
        if seed == 'review':                     # a sprite target with one line pending, whose
            mc.m(L['vex_curbuf'], 2)             # record's plot entry points nowhere
            mc.m(L['vex_ln'], 1)
            mc.m(L['vex_fl'], 0)
            mc.m(L['vex_line_lr2_el'], 0xFF)
            mc.m(L['vex_line_lr2_eh'], 0xFF)
        else:
            rnd = random.Random(seed)
            for a in ZP:
                mc.m(a, rnd.randrange(256))
            for start, size in bss:
                for a in range(start, start + size):
                    mc.m(a, rnd.randrange(256))
        cases += 1
        try:
            mc.call('vex_save_state', timeout=5)
            mc.call('vex_init_video', timeout=5)
        except Exception as exc:                 # (a hang is a timeout)
            res.fail(seed, [f'initialisation did not return: {type(exc).__name__}'])
            continue
        state = {n: mc.g(L[n]) for n in ('vex_curbuf', 'vex_ln', 'vex_fl', 'vex_tri_tn')}
        if state != {'vex_curbuf': 1, 'vex_ln': 0, 'vex_fl': 0, 'vex_tri_tn': 0}:
            res.fail(seed, [f'state after vex_init_video: {state}'])
        try:
            got = frame_counts(mc)
        except Exception as exc:
            res.fail(seed, [f'a frame did not finish: {type(exc).__name__}'])
            continue
        if got != want:
            res.fail(seed, [f'non-zero bytes after each frame {got}, from a clean start {want}'])
    ok &= res.report(f'{cases} starts (the seeded sprite list, and random zero page and library BSS), '
                     f'two frames each match a clean start')
    return ok

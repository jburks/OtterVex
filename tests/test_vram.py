"""The VRAM layout chosen at run time (vex_buf0_addr, vex_buf1_addr, vex_scratch_addr) and
the checks on it and on sprite images:

  * vex_check_vram / vex_init_video accept usable layouts and refuse, with the right
    error, buffers not 2 KB aligned, a scratch not 256-byte aligned, regions past
    $1F9C0 (or beyond 17 bits) and overlapping regions; a refused vex_init_video leaves
    the display and the draw buffer as they were;
  * with other layouts (a buffer starting in bank 1, one straddling $10000, the scratch
    elsewhere) the demo's frame loop draws, erases (each erase mode) and flips exactly as
    with the default layout: each frame's buffer has the same contents at its own
    address, and the layer shows the buffer just drawn;
  * vex_target_sprite refuses images that are misaligned, of another size, past $1F9C0
    or overlapping a buffer or the scratch (edges touching are fine), and leaves the
    target as it was.
"""
from common import Machine, Result

ERR_ALIGN, ERR_RANGE, ERR_OVERLAP, ERR_SIZE = 1, 2, 3, 4
DEFAULT = (0x00000, 0x0A000, 0x13600)
L0_TILEBASE = 0x9F2F
FRAMES = 24

LAYOUTS = [                                     # (buffer 0, buffer 1, scratch) -> error
    (DEFAULT, 0),
    ((0x00000, 0x09800, 0x12E00), 0),           # buffer 1 and the scratch right after buffer 0
    ((0x16000, 0x02000, 0x0C000), 0),           # buffer 0 wholly in bank 1, ending $1F600
    ((0x08000, 0x12000, 0x1F900), 0),           # buffer 0 straddling $10000; scratch near the top
    ((0x00100, 0x0A000, 0x13600), ERR_ALIGN),   # not 2 KB aligned
    ((0x00000, 0x0A400, 0x13600), ERR_ALIGN),   # 1 KB aligned
    ((0x00000, 0x0A000, 0x13610), ERR_ALIGN),   # scratch not 256-byte aligned
    ((0x00000, 0x0A000, 0x13680), ERR_ALIGN),
    ((0x00000, 0x16800, 0x13600), ERR_RANGE),   # buffer 1 would end at $1FE00
    ((0x00000, 0x0A000, 0x1F9C0), ERR_ALIGN),   # (not page-aligned: alignment is checked first)
    ((0x00000, 0x0A000, 0x1FA00), ERR_RANGE),   # scratch in the palette
    ((0x20000, 0x0A000, 0x13600), ERR_RANGE),   # beyond 17 bits
    ((0x00000, 0x09000, 0x13600), ERR_OVERLAP), # buffer 1 starts inside buffer 0
    ((0x0A000, 0x0A000, 0x13600), ERR_OVERLAP), # the same buffer twice
    ((0x00000, 0x0A000, 0x09500), ERR_OVERLAP), # scratch inside buffer 0
    ((0x00000, 0x0A000, 0x13500), ERR_OVERLAP), # scratch inside buffer 1's last page
]

SPRITES = [                                     # (address, size) -> error, with the default layout
    ((0x14000, 32), 0),
    ((0x14000, 64), 0),
    ((0x14060, 32), 0),
    ((0x14010, 32), ERR_ALIGN),                 # 16-byte aligned: VERA shows images from 32
    ((0x14001, 64), ERR_ALIGN),
    ((0x14000, 48), ERR_SIZE),
    ((0x14000, 0), ERR_SIZE),
    ((0x1F7C0, 32), 0),                         # ends exactly at $1F9C0
    ((0x1F7E0, 32), ERR_RANGE),
    ((0x1F800, 64), ERR_RANGE),
    ((0x20000, 32), ERR_RANGE),
    ((0x09400, 32), ERR_OVERLAP),               # the end of buffer 0
    ((0x09600, 32), 0),                         # just after it
    ((0x09E00, 32), 0),                         # just before buffer 1
    ((0x09E20, 32), ERR_OVERLAP),
    ((0x13400, 32), ERR_OVERLAP),               # buffer 1's last 512 bytes (it ends where the scratch starts)
    ((0x13420, 32), ERR_OVERLAP),               # covers the scratch
    ((0x13604, 32), ERR_ALIGN),
    ((0x13620, 32), 0),                         # (the scratch is 4 bytes)
]


def set_far(mc, name, value):
    for i in range(3):
        mc.m(mc.L[name] + i, value >> (8 * i))


def set_layout(mc, layout):
    for name, value in zip(('vex_buf0_addr', 'vex_buf1_addr', 'vex_scratch_addr'), layout):
        set_far(mc, name, value)


def result(mc):
    """The library's result: 0 if carry is clear, else A."""
    return mc.e.getA() if mc.e.getStatus() & 1 else 0


def tile_of(addr):
    return (addr >> 9) & 0xFC


def check_layouts(res):
    mc = Machine()
    L = mc.L
    for layout, want in LAYOUTS:
        tag = '(' + ', '.join(f'${a:05X}' for a in layout) + ')'
        set_layout(mc, DEFAULT)
        mc.call('vex_init_video')
        before = (mc.g(L['vex_draw_base']), mc.g(L['vex_draw_bank']), mc.g(L0_TILEBASE), mc.g(L['vex_curbuf']))
        set_layout(mc, layout)
        mc.call('vex_check_vram')
        got = result(mc)
        if got != want:
            res.fail(tag, [f'vex_check_vram gave {got}, expected {want}'])
            continue
        mc.call('vex_init_video')
        got = result(mc)
        if got != want:
            res.fail(tag, [f'vex_init_video gave {got}, expected {want}'])
            continue
        after = (mc.g(L['vex_draw_base']), mc.g(L['vex_draw_bank']), mc.g(L0_TILEBASE), mc.g(L['vex_curbuf']))
        if want and after != before:
            res.fail(tag, [f'refused, but the state changed: {before} -> {after}'])
        if not want:
            b0, b1, _ = layout
            expect = (b1 >> 8 & 0xFF, b1 >> 16, tile_of(b0), 1)
            if after != expect:
                res.fail(tag, [f'after init {after}, expected {expect} (draw buffer 1, show buffer 0)'])
    return len(LAYOUTS)


def check_drawing(res, layout):
    """The demo's frame loop with `layout` against the default layout, frame by frame."""
    ref, alt = Machine(), Machine()
    set_layout(alt, layout)
    alt.call('vex_init_video')
    if result(alt):
        res.fail(f'layout {layout}', ['refused'])
        return
    tag = '(' + ', '.join(f'${a:05X}' for a in layout) + ')'
    for f in range(FRAMES):
        mode = (f // 3) % 4                     # redraw, fill, rect, auto
        sums = []
        for mc in (ref, alt):
            L = mc.L
            mc.m(L['vex_erase_mode'], mode)
            mc.call('vex_begin_frame')
            left = mc.nonzero_in_buffer()
            if left:
                res.fail(f'{tag} frame {f}', [f'{left} bytes left after erase (mode {mode})'])
            mc.call('draw_scene')
            mc.call('vex_end_frame')
            drawn = mc.buffer_base()
            sums.append(mc.vram_hash(drawn, 150))
            mc.call('vex_flip')
            if mc.g(0x9F2F) != tile_of(drawn):
                res.fail(f'{tag} frame {f}', [f'tile base ${mc.g(0x9F2F):02X}, expected ${tile_of(drawn):02X}'])
            mc.m(L['elapsed'], 2)
            mc.call('animate')
        if sums[0] != sums[1]:
            res.fail(f'{tag} frame {f}', [f'buffer differs from the default layout (mode {mode})'])
    if alt.buffer_base() not in layout[:2]:
        res.fail(tag, [f'drawing into ${alt.buffer_base():05X}, not a buffer'])


def check_sprites(res):
    mc = Machine()
    L = mc.L
    for (addr, size), want in SPRITES:
        tag = f'{size}x{size} @ ${addr:05X}'
        mc.call('vex_target_screen')
        maxx = mc.g(L['vex_tgt_maxx'])
        set_far(mc, 'vex_spr_addr', addr)
        mc.m(L['vex_spr_size'], size)
        mc.call('vex_target_sprite')
        got = result(mc)
        if got != want:
            res.fail(tag, [f'vex_target_sprite gave {got}, expected {want}'])
        elif want and (mc.g(L['vex_curbuf']) == 2 or mc.g(L['vex_tgt_maxx']) != maxx):
            res.fail(tag, ['refused, but the target changed'])
        elif not want and (mc.g(L['vex_curbuf']) != 2 or mc.g(L['vex_tgt_maxx']) != size - 1):
            res.fail(tag, ['accepted, but the sprite is not the target'])
    mc.call('vex_target_screen')
    return len(SPRITES)


def run():
    res = Result('VRAM layout and address checks')
    n = check_layouts(res)
    drawn = [lay for lay, err in LAYOUTS[1:] if err == 0]
    for layout in drawn:
        check_drawing(res, layout)
    s = check_sprites(res)
    return res.report(f'{n} layouts checked, {len(drawn)} drawn for {FRAMES} frames in each erase mode '
                      f'against the default, {s} sprite images checked')

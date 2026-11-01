"""The C interface: a C program (demos/c/lines.c built with -DFRAMES=3) must leave the
same VRAM as the assembly library does when called directly with the same lines.

The C program runs from its entry point in the emulator's testbench, so this covers
the linker configuration (library zero page in EXTZP), the C start-up, the
__fastcall__ argument handling of vex_line and the frame functions.
"""
import os
import signal
import subprocess
import time

from common import BUILD, COPY, PAGES, Machine, Result

DST = 0x7000                       # read-back buffer (the helper's default, $5000, is in the program)
ENTRY = 0x080D                     # crt0, after the BASIC stub
LINES, FRAMES = 12, 3
BUFFERS = (0x00000, 0x0A000)       # the two screen buffers
BUFSIZE = 320 * 240 // 2


def vram(mc, addr, n):
    out = []
    while n > 0:
        chunk = min(n, 32 * 256)
        mc._vram_ptr(addr)
        mc.m(PAGES, (chunk + 255) // 256)
        mc.call(COPY)
        out += [mc.g(DST + i) for i in range(chunk)]
        addr += chunk
        n -= chunk
    return out


def run():
    res = Result('C interface (vex_line, frame loop)')

    asm = Machine()                                    # the assembly library, called directly
    asm.m(COPY + 6, DST >> 8)
    n = 0
    for _ in range(FRAMES):
        asm.call('begin_frame')
        for i in range(LINES):
            y0, x1, y1 = i * 19, 179, (i * 19 + n) % 240
            asm.set16('lx0', 0)
            asm.m(asm.L['ly0'], y0)
            asm.set16('lx1', x1)
            asm.m(asm.L['ly1'], y1)
            asm.m(asm.L['lcolor'], (i + 1) * 17)
            asm.call('draw_line')
        asm.call('end_frame')
        asm.call('flip')
        n += 2
    want = [vram(asm, b, BUFSIZE) for b in BUFFERS]

    c = Machine(os.path.join(BUILD, 'LINESCTEST.PRG'), os.path.join(BUILD, 'LINESCTEST.sym'), init=False)
    c.m(COPY + 6, DST >> 8)
    c.call(ENTRY, timeout=60)                          # returns when main returns
    got = [vram(c, b, BUFSIZE) for b in BUFFERS]

    # The real VSYNC wait (the test bench has no VSYNC): 120 frames take about 2 s.
    emu = os.environ.get('X16EMU_DIR', os.path.join(os.path.dirname(BUILD), '..', 'x16-emulator'))
    proc = subprocess.Popen([os.path.join(emu, 'build', 'x16emu'), '-rom', os.path.join(emu, 'build', 'rom.bin'),
                             '-prg', os.path.join(BUILD, 'LINESCRUN.PRG'), '-run', '-echo'],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    signal.alarm(0)                                    # the testbench leaves its timeout armed
    time.sleep(12)                                     # start-up, then 2 s of frames; stdout is
    proc.terminate()                                   # block-buffered, so flush by exiting
    out = proc.communicate(timeout=10)[0]
    if b'4242' not in out:
        res.fail('real run', ['120 frames with vex_wait_vsync did not finish within 12 s'])
    drawn = sum(1 for b in want[0] + want[1] if b)
    if drawn < 1000:
        res.fail('reference', [f'drew too little ({drawn} bytes)'])
    for k in range(2):
        diff = [i for i in range(BUFSIZE) if got[k][i] != want[k][i]]
        if diff:
            res.fail(f'buffer {k}', [f'{len(diff)} bytes differ from the assembly library, first at {diff[:5]}'])
    return res.report(f'{FRAMES} frames of {LINES} lines match the assembly library ({drawn} non-zero bytes); 120 frames with the VSYNC wait finish')

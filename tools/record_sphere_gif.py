#!/usr/bin/env python3
"""Record one horizontal round trip of the sphere demo as a GIF, at real speed.

Runs the emulator over MCP with its GIF recorder armed (-gif FILE,wait), starts the demo, and
switches the recorder on ($9FB5 = 2) one video frame after the first frame is shown - the sphere
at the centre, moving right - then runs exactly CYCLE video frames (one round trip: 542 pixels at 1.25
pixels a VSYNC = 433.6, rounded up; 7.29 s at the X16's 59.52 Hz) and pauses it. Never uses warp
(it renders one frame in 64). The emulator's raw GIF is then re-timed by retime_gif.py.

    python3 tools/record_sphere_gif.py [OUT.gif]      (default build/sphere.gif)
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tests'))
from x16mcp import Emu, PROJECT  # noqa: E402

CYCLE = 434


def main(out):
    raw = os.path.join(PROJECT, 'build', 'sphere-raw.gif')
    if os.path.exists(raw):
        os.remove(raw)
    with Emu(extra=('-gif', raw + ',wait')) as e:
        e.call('run_frames', frames=60)
        e.call('load_prg', path='build/SPHERE.PRG', run=True)
        for line in open(os.path.join(PROJECT, 'build', 'SPHERE.sym')):
            _, a, n = line.split()
            e.syms[n[1:]] = int(a, 16)
        e.call('set_breakpoint', address=e.addr('frame_shown'))
        e.call('continue', wait=True, timeout_ms=60000)          # first frame on screen
        e.call('clear_breakpoint', all=True)
        e.call('run_frames', frames=1)                          # (it appears in the next video frame)
        e.call('write_memory', address=0x9FB5, hex='02')         # record from the next video frame
        e.call('run_frames', frames=CYCLE, timeout_ms=120000)
        e.call('write_memory', address=0x9FB5, hex='00')         # pause; closing the emulator ends the file
    subprocess.run([sys.executable, os.path.join(HERE, 'retime_gif.py'), raw, out], check=True)


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(PROJECT, 'build', 'sphere.gif'))

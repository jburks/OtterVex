"""The sprite demos (cube, sphere) drawn at fixed rotations, checked against exact geometry.

Over MCP (the demos run their own frame loop): at each sampled frame the rotation phases are
set, the frame runs to `vertices_ready`, and every projected vertex (vertex slots, from
vex_transform + vex_project_verts) must be within 2 pixels of exact yaw-then-pitch rotation,
camera distance 200 and perspective (FOCAL / z, centred on the 64x64 sprite), in front of the
camera and on the sprite. The finished frame's sprite image must have every lit pixel inside the
projected outline's bounds, and some lit."""
import math
import os

from common import Result
from x16mcp import Emu, PROJECT

SAMPLES = [(24, 40), (0, 0), (37, 14), (64, 64), (100, 20), (128, 200), (160, 8), (200, 100),
           (230, 30), (250, 250), (16, 128), (90, 180),
           (26, 128), (26, 0), (0, 26), (0, 38)]   # the sphere's furthest reach right, left, down, up
FOCAL, CAMZ, CENTRE = 200, 200, 32


def vertices(name):
    text = open(os.path.join(PROJECT, 'demos', 'asm', f'{name}.s')).read()
    vals = []
    for tag in ('VX_LIST', 'VY_LIST', 'VZ_LIST'):
        line = next(l for l in text.splitlines() if l.startswith(f'.define {tag}'))
        vals.append([int(v) for v in line.split(tag, 1)[1].split(',')])
    return list(zip(*vals))


def exact(v, yaw, pitch):
    a, b = 2 * math.pi * yaw / 256, 2 * math.pi * pitch / 256
    x, y, z = v
    x1, z1 = x * math.cos(a) + z * math.sin(a), z * math.cos(a) - x * math.sin(a)
    y2, z2 = y * math.cos(b) - z1 * math.sin(b), y * math.sin(b) + z1 * math.cos(b)
    zc = z2 + CAMZ
    return CENTRE + x1 * FOCAL / zc, CENTRE + y2 * FOCAL / zc


def s16(lo, hi):
    return (lo | hi << 8) - (65536 if hi & 0x80 else 0)


def run():
    ok = True
    for name in ('cube', 'sphere'):
        res = Result(f'sprite demo geometry ({name})')
        verts = vertices(name)
        n = len(verts)
        worst = 0.0
        with Emu() as e:
            prg, sym = f'build/{name.upper()}.PRG', f'build/{name.upper()}.sym'
            e.call('run_frames', frames=60)
            e.call('load_prg', path=prg, run=True)
            for line in open(os.path.join(PROJECT, sym)):
                _, a, nm = line.split()
                e.syms[nm[1:]] = int(a, 16)
            for yaw, pitch in SAMPLES:
                e.call('clear_breakpoint', all=True)
                e.call('set_breakpoint', address=e.addr('frame'))
                e.call('continue', wait=True, timeout_ms=60000)
                e.poke(e.addr('phase_hi'), yaw)
                e.poke(e.addr('phase_hi') + 1, pitch)
                buf = e.peek('sprite_buffer')[0]
                e.call('clear_breakpoint', all=True)
                e.call('set_breakpoint', address=e.addr('vertices_ready'))
                e.call('continue', wait=True, timeout_ms=60000)
                xl, xh = e.peek('vex_vsxl', n), e.peek('vex_vsxh', n)
                yl, yh = e.peek('vex_vsy', n), e.peek('vex_vsyh', n)
                front, on = e.peek('vex_vfront', n), e.peek('vex_von', n)
                errs, pts = [], []
                for i, v in enumerate(verts):
                    got = (s16(xl[i], xh[i]), s16(yl[i], yh[i]))
                    want = exact(v, yaw, pitch)
                    err = max(abs(got[0] - want[0]), abs(got[1] - want[1]))
                    worst = max(worst, err)
                    pts.append(got)
                    if err > 2.0:                # floor in the transform (<1 unit, x FOCAL/z ~1.15) + projection (0.68)
                        errs.append(f'vertex {i}: {got}, exact ({want[0]:.2f}, {want[1]:.2f})')
                    if front[i] != 0x80 or on[i] != 1:
                        errs.append(f'vertex {i}: flags front {front[i]:#x} on {on[i]}')
                e.call('clear_breakpoint', all=True)
                e.call('set_breakpoint', address=e.addr('vex_wait_vsync'))
                e.call('continue', wait=True, timeout_ms=60000)
                img = bytes.fromhex(e.call('read_memory', space='vram', address=0x14000 + 0x800 * buf, count=2048)['hex'])
                lit = [(2 * (i % 32) + k, i // 32) for i, b in enumerate(img) for k, nib in enumerate((b >> 4, b & 15)) if nib]
                x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
                y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
                if not lit:
                    errs.append('nothing drawn')
                elif any(not (x0 <= x <= x1 and y0 <= y <= y1) for x, y in lit):
                    errs.append('pixels drawn outside the projected vertices\' bounds')
                if errs:
                    res.fail((yaw, pitch), errs)
        ok &= res.report(f'{len(SAMPLES)} rotations, {n} vertices each, worst {worst:.2f} px from exact')
    return ok

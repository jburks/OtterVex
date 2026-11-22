#!/usr/bin/env python3
"""Profile and check the vertex transform: the demos' original software transform
against vex_transform, on the teapot's vertices, in cycle-exact emulator runs (MCP).

    python3 profile_transform.py          (after `make build/XFORMBENCH.PRG`)

For several angles and vertex counts it reports the cycles of each, and each one's
error against exact floating-point rotation (the old code works in 7-bit fractions with
every product truncated; the new in 8.8 with one truncation per output).
"""
import math
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from x16mcp import Emu, PROJECT  # noqa: E402

CAMZ = 330
ANGLES = [(0, 0), (37, 14), (100, 200), (250, 31), (64, 64), (128, 5)]


def teapot():
    text = open(os.path.join(PROJECT, 'build', 'teapot.inc')).read()
    out = {}
    for name in ('tp_x', 'tp_y', 'tp_z'):
        body = re.search(name + r':\n((?:\s+\.lobytes.*\n)+)', text).group(1)
        out[name] = [int(v) for v in re.findall(r'-?\d+', body.replace('.lobytes', ''))]
    return out


def truth(v, yaw, pitch, n):
    a, b = 2 * math.pi * yaw / 256, 2 * math.pi * pitch / 256
    res = []
    for i in range(n):
        x, y, z = v['tp_x'][i], v['tp_y'][i], v['tp_z'][i]
        x1 = x * math.cos(a) + z * math.sin(a)
        z1 = z * math.cos(a) - x * math.sin(a)
        y2 = y * math.cos(b) - z1 * math.sin(b)
        z2 = y * math.sin(b) + z1 * math.cos(b)
        res.append((x1, y2, z2 + CAMZ))
    return res


def s16(lo, hi):
    return (lo | hi << 8) - (65536 if hi & 0x80 else 0)


def read_out(e, n):
    cols = []
    for lo, hi in (('vex_strip_x', 'vex_strip_xh'), ('vex_strip_y', 'vex_strip_yh'), ('vex_strip_z', 'vex_strip_zh')):
        l, h = e.peek(lo, n), e.peek(hi, n)
        cols.append([s16(l[i], h[i]) for i in range(n)])
    return list(zip(*cols))


def errors(got, ref):
    d = [abs(g - r) for gv, rv in zip(got, ref) for g, r in zip(gv, rv)]
    return max(d), sum(d) / len(d)


def main():
    v = teapot()
    results = {}
    with Emu() as e:
        e.load('build/XFORMBENCH.PRG', 'build/XFORMBENCH.sym')
        for n in (12, 129):
            e.poke('h_n', n)
            e.run_to('run_setup', 'setup_end')
            rows = []
            for yaw, pitch in ANGLES:
                e.poke('h_yaw', yaw)
                e.poke('h_pitch', pitch)
                ref = truth(v, yaw, pitch, n)
                c_old = e.time('run_old', 'old_start', 'old_end')
                old = read_out(e, n)
                c_rot = e.time('run_rot', 'rot_start', 'rot_end')
                c_new = e.time('run_new', 'new_start', 'new_end')
                new = read_out(e, n)
                rows.append((yaw, pitch, c_old, c_rot, c_new, errors(old, ref), errors(new, ref)))
            results[n] = rows
    for n, rows in results.items():
        print(f'\n{n} vertices        cycles                         error vs exact (max / mean px)')
        print('  yaw pitch      old   rotate     new  per vertex      old            new')
        for yaw, pitch, co, cr, cn, eo, en in rows:
            print(f'  {yaw:3} {pitch:4} {co:9} {cr:7} {cn:7} {co / n:6.0f} -> {cn / n:4.0f}   '
                  f'{eo[0]:4.1f} / {eo[1]:4.2f}   {en[0]:4.1f} / {en[1]:4.2f}')
        co = sum(r[2] for r in rows) / len(rows)
        cn = sum(r[4] for r in rows) / len(rows)
        cr = sum(r[3] for r in rows) / len(rows)
        print(f'  mean: old {co:.0f}, new {cn:.0f} + rotate {cr:.0f}: {co / (cn + cr):.2f}x faster')


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""Instruction-level profile of one piece of a program, over MCP: single-steps from a start
address to an end address, attributes the cycles of every instruction to the library routine
it is in (the nearest routine entry at or below its address), and reports instructions,
cycles, entries and cycles per entry for each routine. Slow (~5 ms per instruction), so it is
a tool for occasional deep looks, not a test. The raw trace (pc, cycles) goes to a file.

    python3 profile_trace.py [--angle YAW PITCH] [--out build/trace.txt]

The default run traces the edge loop of draw_mesh_wire on the teapot (tests/profile/mesh.s):
from the `edges` label to the `done` label inside draw_mesh_wire (not the final flush).
"""
import argparse
import bisect
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from x16mcp import Emu, PROJECT  # noqa: E402

EXTRA = ('edge3', 'cut', 'lerp')                 # entry points inside other procs, worth separating


def routine_starts(e):
    names = set(EXTRA)
    for f in os.listdir(os.path.join(PROJECT, 'lib', 'src')):
        if f.endswith('.inc'):
            names.update(re.findall(r'^\s*\.proc\s+(\w+)', open(os.path.join(PROJECT, 'lib', 'src', f)).read(), re.M))
    names.discard('name')
    starts = {}
    for n, a in e.all_syms:
        if n in names and a < 0x9F00:
            starts.setdefault(a, n)
    return sorted(starts.items())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--angle', nargs=2, type=int, default=[100, 20])
    ap.add_argument('--out', default='build/trace_edges.txt')
    args = ap.parse_args()
    with Emu() as e:
        e.load('build/MESHBENCH.PRG', 'build/MESHBENCH.sym')
        top = e.addr('vex_draw_mesh_wire')
        inside = sorted(a for n, a in e.all_syms if n in ('face', 'edges', 'done') and top < a < top + 0x200)
        start, end = inside[1], inside[2]
        e.poke('h_yaw', args.angle[0])
        e.poke('h_pitch', args.angle[1])
        e.run_to('run_prep', 'prep_end')
        e.run_to('run_mesh', 'mesh_start')
        e.call('clear_breakpoint', all=True)
        e.call('set_breakpoint', address=start)
        e.call('continue', wait=True, timeout_ms=60000)
        e.call('clear_breakpoint', all=True)
        regs = e.call('get_registers')
        pc, cyc = int(regs['pc'], 16), regs['cycles']
        c0 = cyc
        starts = routine_starts(e)
        addrs = [a for a, _ in starts]
        stat = {}                                  # routine -> [instructions, cycles, entries]
        trace = []
        while pc != end:
            r = e.call('step', count=1)
            npc, ncyc = int(r['pc'], 16), r['cycles']
            i = bisect.bisect_right(addrs, pc) - 1
            name = starts[i][1] if i >= 0 else '?'
            s = stat.setdefault(name, [0, 0, 0])
            s[0] += 1
            s[1] += ncyc - cyc
            trace.append((pc, ncyc - cyc))
            j = bisect.bisect_right(addrs, npc) - 1
            if npc in addrs and (npc != pc):         # jumped or fell to a routine's entry
                stat.setdefault(starts[j][1], [0, 0, 0])[2] += 1
            pc, cyc = npc, ncyc
    total = cyc - c0
    with open(os.path.join(PROJECT, args.out), 'w') as f:
        f.write('\n'.join(f'{p:04X} {d}' for p, d in trace) + '\n')
    print(f'edge loop at yaw {args.angle[0]} pitch {args.angle[1]}: {total} cycles, {len(trace)} instructions')
    print(f'{"routine":18}{"instr":>8}{"cycles":>9}{"share":>7}{"entries":>9}{"per entry":>10}')
    for name, (n, c, ent) in sorted(stat.items(), key=lambda kv: -kv[1][1]):
        per = f'{c / ent:10.0f}' if ent else ' ' * 10
        print(f'{name:18}{n:8}{c:9}{100 * c / total:6.1f}%{ent:9}{per}')


if __name__ == '__main__':
    main()

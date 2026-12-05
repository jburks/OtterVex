#!/usr/bin/env python3
"""Where does draw_mesh_wire spend its cycles? Times the phases of one teapot mesh draw
(cycle-exact, over MCP) at several angles:

    project   mult_begin + project_verts (every vertex projected once)
    faces     facing3d for every face
    edges     the edge loop: edge selection, near-plane cut and clip, line records
    flush     lines_flush: plotting the batch with the FX line helper

    python3 profile_mesh.py        (after `make build/MESHBENCH.PRG`)
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from x16mcp import Emu  # noqa: E402

ANGLES = [(0, 14), (37, 0), (100, 20), (160, 8), (230, 30)]


def main():
    shaded = '--shaded' in sys.argv[1:]
    lit = '--lit' in sys.argv[1:]
    with Emu() as e:
        program = 'MESHLITBENCH' if lit else 'MESHSHADEDBENCH' if shaded else 'MESHBENCH'
        e.load(f'build/{program}.PRG', f'build/{program}.sym')
        top = e.addr('vex_mesh_face_shaded_core' if lit else
                     'vex_mesh_shaded_core' if shaded else 'vex_draw_mesh_wire')
        # the labels inside draw_mesh_wire / lines_flush (the library's -g symbols); the mesh's
        # are the ones inside draw_mesh_wire's address range
        inside = sorted(a for n, a in e.all_syms if n in ('face', 'edges', 'done') and top < a < top + 0x200)
        face, edges, done = inside[0], inside[1], inside[2]
        stops = [('project', face), ('faces', edges), ('edges', done)]
        rows = []
        for yaw, pitch in ANGLES:
            e.poke('h_yaw', yaw)
            e.poke('h_pitch', pitch)
            e.run_to('run_prep', 'prep_end')
            e.run_to('run_mesh', 'mesh_start')
            c0 = e.cycles()
            t, last = {}, c0
            for name, addr in stops:
                e.call('clear_breakpoint', all=True)
                e.call('set_breakpoint', address=addr)
                e.call('continue', wait=True, timeout_ms=60000)
                c = e.cycles()
                t[name] = c - last
                last = c
            e.call('clear_breakpoint', all=True)
            e.call('set_breakpoint', address=e.addr('mesh_end'))
            e.call('continue', wait=True, timeout_ms=60000)
            t['flush'] = e.cycles() - last
            rows.append((yaw, pitch, t))
    names = ['project', 'faces', 'edges', 'flush']
    print('  yaw pitch ' + ''.join(f'{n:>9}' for n in names) + '    total')
    for yaw, pitch, t in rows:
        print(f'  {yaw:3} {pitch:4} ' + ''.join(f'{t[n]:9}' for n in names) + f'{sum(t.values()):9}')
    mean = {n: sum(r[2][n] for r in rows) / len(rows) for n in names}
    total = sum(mean.values())
    print('  mean     ' + ''.join(f'{mean[n]:9.0f}' for n in names) + f'{total:9.0f}')
    print('  share    ' + ''.join(f'{100 * mean[n] / total:8.0f}%' for n in names))
    if shaded or lit:
        with Emu() as e:
            e.load(f'build/{program}.PRG', f'build/{program}.sym')
            costs = []
            for yaw, pitch in ANGLES:
                e.poke('h_yaw', yaw)
                e.poke('h_pitch', pitch)
                costs.append(e.time('run_prep', 'lighting_start' if lit else 'depth_start',
                                    'lighting_end' if lit else 'depth_end'))
        print(f'  {"face lighting" if lit else "depth cue"} mean: '
              f'{sum(costs) / len(costs):.0f} cycles ({costs})')


if __name__ == '__main__':
    main()

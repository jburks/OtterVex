#!/usr/bin/env python3
"""Profile the sprite demos (cube, sphere) frame by frame, at fixed rotations.

The demos animate by elapsed VSYNCs, so a faster build would otherwise draw different
orientations. Here each sampled frame is stopped at `frame`, its rotation phases are set to
a fixed sample, and the frame is drawn to `vex_wait_vsync`. Reports, per demo:

  - drawing cycles per frame (mean, max), with and without the interrupts that land in it
    (KERNAL ISR in ROM, the library's VSYNC hook, and interrupt entry), as the emulator's
    profiler attributes them;
  - stages: target + clear (frame .. transform entry), transform + project (.. vertices_ready),
    faces (.. vex_wait_vsync);
  - the hottest routines over all samples (emulator profiler, by label);
  - a hash of the drawn sprite image per sample, so two builds can be checked for identical output.

    python3 profile_sprites.py [cube|sphere ...] [--save NAME] [--compare NAME]

--save writes build/profile_sprites_NAME.json; --compare prints the delta against one.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from x16mcp import Emu, PROJECT  # noqa: E402

SAMPLES = [(24, 40), (0, 0), (37, 14), (64, 64), (100, 20), (128, 200), (160, 8), (200, 100),
           (230, 30), (250, 250), (16, 128), (90, 180), (140, 60), (180, 220), (210, 150), (255, 1)]
DEMOS = {'cube': ('build/CUBE.PRG', 'build/CUBE.sym', 'transform_cube'),
         'sphere': ('build/SPHERE.PRG', 'build/SPHERE.sym', 'transform_sphere')}
IMAGES = (0x14000, 0x14800)


def profile(name):
    prg, sym, transform = DEMOS[name]
    with Emu() as e:
        e.call('run_frames', frames=60)
        e.call('load_prg', path=prg, run=True)
        e.syms = {}
        for line in open(os.path.join(PROJECT, sym)):
            _, a, n = line.split()
            e.syms[n[1:]] = int(a, 16)
        e.call('load_symbols', path=sym, replace=True)
        stops = [('clear', e.addr(transform)), ('transform', e.addr('vertices_ready')),
                 ('faces', e.addr('vex_wait_vsync'))]
        frames, first = [], True
        for yaw, pitch in SAMPLES:
            e.call('clear_breakpoint', all=True)
            e.call('set_breakpoint', address=e.addr('frame'))
            e.call('continue', wait=True, timeout_ms=60000)
            e.poke(e.addr('phase_hi'), yaw)
            e.poke(e.addr('phase_hi') + 1, pitch)
            buf = e.peek('sprite_buffer')[0]
            e.call('profile_start', reset=first)
            first = False
            c0 = last = e.cycles()
            stage = {}
            for sname, addr in stops:
                e.call('clear_breakpoint', all=True)
                e.call('set_breakpoint', address=addr)
                e.call('continue', wait=True, timeout_ms=60000)
                c = e.cycles()
                stage[sname] = c - last
                last = c
            e.call('profile_stop')
            image = e.call('hash_memory', address=IMAGES[buf], count=2048, space='vram', algorithm='crc32')['crc32']
            frames.append({'sample': [yaw, pitch], 'cycles': last - c0, 'stages': stage, 'image': image})
        report = e.call('profile_report', by='symbol', limit=1000)
    entries = report['entries']
    irq = sum(x['cycles'] for x in entries if x.get('symbol') is None or x['symbol'] == 'vex_video_irq') + report['other_cycles']
    total = sum(f['cycles'] for f in frames)
    top = [{'symbol': x['symbol'] or x.get('region'), 'cycles': x['cycles'], 'instructions': x['instructions']}
           for x in entries[:14]]
    return {'demo': name, 'frames': frames, 'total': total, 'interrupts': irq, 'top': top}


def summary(r):
    n = len(r['frames'])
    cyc = [f['cycles'] for f in r['frames']]
    st = {k: sum(f['stages'][k] for f in r['frames']) / n for k in ('clear', 'transform', 'faces')}
    return {'mean': sum(cyc) / n, 'max': max(cyc), 'mean_no_irq': (r['total'] - r['interrupts']) / n,
            'irq_per_frame': r['interrupts'] / n, 'stages': st}


def show(r, base=None):
    s = summary(r)
    print(f"\n{r['demo']}: {len(r['frames'])} frames at fixed rotations (cycles per frame, frame .. vex_wait_vsync)")
    rows = [('mean', s['mean']), ('max', s['max']), ('mean without interrupts', s['mean_no_irq'])] + \
           [(f'  stage: {k}', v) for k, v in s['stages'].items()]
    b = summary(base) if base else None
    for label, v in rows:
        line = f'  {label:28}{v:10.0f}'
        if b:
            bv = {'mean': b['mean'], 'max': b['max'], 'mean without interrupts': b['mean_no_irq']}.get(label)
            if bv is None:
                bv = b['stages'][label.split(': ')[1]]
            line += f'   was {bv:10.0f}   {v - bv:+9.0f} ({100 * (v - bv) / bv:+.1f}%)'
        print(line)
    print('  hottest labels (self time, all frames):')
    for t in r['top']:
        print(f"    {str(t['symbol']):22}{t['cycles']:9}{t['instructions']:9}")
    if base:
        same = all(a['image'] == b2['image'] for a, b2 in zip(r['frames'], base['frames']))
        print(f"  sprite images identical to the baseline at every sample: {same}")


def main(args):
    save = compare = None
    names = []
    i = 0
    while i < len(args):
        if args[i] == '--save':
            save = args[i + 1]; i += 2
        elif args[i] == '--compare':
            compare = args[i + 1]; i += 2
        else:
            names.append(args[i]); i += 1
    results = {n: profile(n) for n in (names or list(DEMOS))}
    base = None
    if compare:
        base = json.load(open(os.path.join(PROJECT, 'build', f'profile_sprites_{compare}.json')))
    for n, r in results.items():
        show(r, base.get(n) if base else None)
    if save:
        json.dump(results, open(os.path.join(PROJECT, 'build', f'profile_sprites_{save}.json'), 'w'), indent=1)


if __name__ == '__main__':
    main(sys.argv[1:])

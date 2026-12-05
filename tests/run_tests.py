#!/usr/bin/env python3
"""Run the vector engine tests: `python3 run_tests.py [name ...]`.

With no arguments runs every suite; otherwise only those whose module name
contains one of the arguments (e.g. `clip`, `triangles`). Exits non-zero if any
suite fails. Expects build/VECTEST.PRG, build/VECTEST.sym and build/helpers.bin
to be built (`make test` does this).
"""
import importlib
import sys
import time

SUITES = ['test_obj', 'test_indexed', 'test_interface', 'test_init', 'test_line_records', 'test_clip', 'test_shapes', 'test_triangles',
          'test_wire_triangles', 'test_strips', 'test_project', 'test_strips3d',
          'test_mesh', 'test_transform', 'test_frame_erase', 'test_rect_erase', 'test_sprites', 'test_vram', 'test_c', 'test_c_api', 'test_c_demos', 'test_sprite_demos', 'test_spaceship']


def main(args):
    chosen = [s for s in SUITES if not args or any(a in s for a in args)]
    if not chosen:
        print(f'no suite matches {args}; suites: {", ".join(SUITES)}')
        return 2
    passed = True
    start = time.time()
    for name in chosen:
        try:
            passed &= bool(importlib.import_module(name).run())
        except Exception as exc:                 # e.g. a routine that never returns
            print(f'FAIL  {name}: {type(exc).__name__}: {exc}')
            passed = False
    print(f'\n{"all passed" if passed else "FAILURES"} ({len(chosen)} suites, {time.time() - start:.0f} s)')
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

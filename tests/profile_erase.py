#!/usr/bin/env python3
"""Cycles of vex_begin_frame for each erase mode, and for ERASE_RECT over a range of
rectangles (cycle-exact, over MCP; uses the mesh harness, whose run_mesh begins a frame)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from x16mcp import Emu  # noqa: E402

W, H = 180, 240
RECTS = [('whole window', 0, 0, W - 1, H - 1), ('teapot-sized 113 x 68', 34, 90, 146, 157),
         ('half the window', 0, 0, W - 1, H // 2 - 1), ('64 x 64', 40, 80, 103, 143),
         ('32 x 32', 40, 80, 71, 111), ('one pixel', 10, 10, 10, 10)]


def main():
    with Emu() as e:
        e.load('build/MESHBENCH.PRG', 'build/MESHBENCH.sym')
        e.run_to('run_prep', 'prep_end')
        for mode, name in ((1, 'ERASE_FILL'), (0, 'ERASE_REDRAW (nothing recorded)')):
            e.poke('vex_erase_mode', mode)
            print(f'{name:34}{e.time("run_mesh", "run_mesh", "mesh_start"):8}')
        e.poke('vex_erase_mode', 2)
        for name, x0, y0, x1, y1 in RECTS:
            for k in range(2):
                e.poke(e.addr('ovx_buf_rc_x0') + k, x0)
                e.poke(e.addr('ovx_buf_rc_y0') + k, y0)
                e.poke(e.addr('ovx_buf_rc_x1') + k, x1)
                e.poke(e.addr('ovx_buf_rc_y1') + k, y1)
            print(f'ERASE_RECT {name:23}{e.time("run_mesh", "run_mesh", "mesh_start"):8}')


if __name__ == '__main__':
    main()

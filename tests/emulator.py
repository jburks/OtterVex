"""Where the emulator is: the one setting every test and profiler uses.

X16EMU_DIR is the emulator's repository folder: the program is build/x16emu, the ROM build/rom.bin,
and the test-bench client testbench/. `make` exports it (default ../x16-emu-stable, the same as below),
so set it once, on the make command line or in the environment.
"""
import os

PROJECT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# (a relative X16EMU_DIR is taken relative to the project folder, as the Makefile does)
EMU_DIR = os.path.normpath(os.path.join(PROJECT, os.environ.get('X16EMU_DIR', os.path.join('..', 'x16-emu-stable'))))
EMU = os.path.join(EMU_DIR, 'build', 'x16emu')
ROM = os.path.join(EMU_DIR, 'build', 'rom.bin')
TESTBENCH = os.path.join(EMU_DIR, 'testbench')

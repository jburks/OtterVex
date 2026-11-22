"""A minimal client for the X16 emulator's MCP server, for cycle-exact profiling.

    with Emu() as e:
        e.load('build/PROG.PRG', 'build/PROG.sym')
        cycles = e.time(entry='run', start='t_start', end='t_end')

The emulator runs windowless (-nowindow) and with -zeroram. Never use -warp when frames
matter: it renders only one frame in 64. Cycle counts are exact CPU cycles and do not
depend on host speed. Host paths (load_prg, load_symbols) are limited to the project folder.
"""
import json
import os
import subprocess

import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from emulator import EMU, PROJECT, ROM  # noqa: E402


class Emu:
    def __init__(self, extra=()):
        env = dict(os.environ, X16EMU_MCP_ROOT=PROJECT)
        self.p = subprocess.Popen([EMU, '-mcp', '-nowindow', '-zeroram', '-rom', ROM,
                                   *extra], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL, text=True, env=env, cwd=PROJECT)
        self.n = 0
        self.rpc('initialize', {'protocolVersion': '2025-11-25'})
        self.syms = {}
        self.all_syms = []              # (name, address) with duplicates (local labels repeat)

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()

    def close(self):
        try:
            self.p.stdin.close()
            self.p.wait(timeout=10)
        except Exception:
            self.p.kill()

    def rpc(self, method, params=None):
        self.n += 1
        msg = {'jsonrpc': '2.0', 'id': self.n, 'method': method}
        if params is not None:
            msg['params'] = params
        self.p.stdin.write(json.dumps(msg) + '\n')
        self.p.stdin.flush()
        r = json.loads(self.p.stdout.readline())
        assert r['id'] == self.n, r
        return r['result']

    def call(self, name, **args):
        r = self.rpc('tools/call', {'name': name, 'arguments': args})
        text = r['content'][0]['text']
        if r.get('isError'):
            raise RuntimeError(f'{name}{args}: {text}')
        return json.loads(text) if text[:1] in '{[' else text

    def load(self, prg, sym):
        """Boot to READY, load a PRG without running it, and read its labels (VICE format)."""
        self.call('run_frames', frames=60)
        self.call('load_prg', path=prg)
        for line in open(os.path.join(PROJECT, sym)):
            _, addr, name = line.split()
            self.syms[name[1:]] = int(addr, 16)
            self.all_syms.append((name[1:], int(addr, 16)))

    def addr(self, name):
        return self.syms[name]

    def poke(self, name, value, size=1):
        a = self.addr(name) if isinstance(name, str) else name
        self.call('write_memory', address=a, hex=value.to_bytes(size, 'little').hex())

    def peek(self, name, n=1):
        a = self.addr(name) if isinstance(name, str) else name
        return bytes.fromhex(self.call('read_memory', address=a, count=n)['hex'])

    def cycles(self):
        return self.call('get_registers')['cycles']

    def run_to(self, entry, stop, timeout_ms=60000):
        """Set pc to entry (a label) and run until the instruction at label `stop` is about to execute."""
        self.call('pause')
        self.call('clear_breakpoint', all=True)
        self.call('set_registers', pc=self.addr(entry), sp=0xFD, status=0x24)
        self.call('set_breakpoint', address=self.addr(stop))
        return self.call('continue', wait=True, timeout_ms=timeout_ms)

    def time(self, entry, start, end):
        """Exact CPU cycles from label `start` to label `end`, running from `entry`."""
        self.run_to(entry, start)
        c0 = self.cycles()
        self.call('clear_breakpoint', all=True)
        self.call('set_breakpoint', address=self.addr(end))
        self.call('continue', wait=True, timeout_ms=60000)
        return self.cycles() - c0

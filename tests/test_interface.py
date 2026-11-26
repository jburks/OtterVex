"""The library's assembly interface (its module objects build/lib/*.o, lib/inc/ottervex.inc):

  * the modules export only vex_ names (public ones, and internal ones shared between
    modules), and no name twice, so nothing of the library can collide with a program's
    names as long as the program keeps away from the prefix;
  * every label the library defines at file scope is vex_;
  * everything lib/inc/ottervex.inc imports is exported by the library (public and
    internal names share the prefix, so an export missing from the header isn't caught);
  * a program that defines every generic name the library uses internally and used to
    publish (strip_n, lx0, tx, draw_line, t, ln ...) assembles and links with it;
  * the link-time check of the configuration fails when a program was assembled for a
    different screen size;
  * the documented C build works from an empty build folder ("make build/ottervex.lib",
    then cl65 with -I build), with the default settings and with SCREEN_W=160 SCREEN_H=200.
"""
import glob
import os
import re
import subprocess
import tempfile

from common import BUILD, PROJECT

CC65 = os.path.expanduser('~/cc65/bin')
GENERIC = """t ln fl cur m1 m2 strip_n strip_x lx0 ly0 tx ty tcolor shp scx scolor
draw_line draw_shape begin_frame end_frame flip frames last project smul7 sext
mesh_nv px3 sintab draw_base erase_mode spr_addr clip_line line_core""".split()


def tool(name, *args, **kw):
    return subprocess.run([os.path.join(CC65, name), *args], capture_output=True, text=True, **kw)


def exports(obj):
    out = tool('od65', '--dump-exports', obj).stdout
    return re.findall(r'Name:\s+"([^"]+)"', out)


def file_labels(obj):
    """Labels at the object's file scope (not inside a .proc, not constants), from its -g info."""
    out = tool('od65', '--dump-dbgsyms', obj).stdout
    found = []
    for block in out.split('Index:')[1:]:
        typ = re.search(r'Type:.*\((.*)\)', block)
        owner = re.search(r'Owner:\s+(\d+)', block)
        name = re.search(r'Name:\s+"([^"]+)"', block)
        if typ and owner and name and 'SYM_LABEL' in typ.group(1) and owner.group(1) == '0':
            found.append(name.group(1))
    return found


def run():
    from common import Result
    res = Result('assembly interface (exports, header, namespace)')
    objs = sorted(glob.glob(os.path.join(BUILD, 'lib', '*.o')))
    if not objs:
        res.fail('objects', ['no module objects in build/lib'])
    every, labels = [], []
    for o in objs:
        every += exports(o)
        labels += file_labels(o)
    twice = sorted({n for n in every if every.count(n) > 1})
    if twice:
        res.fail('exports', [f'exported by more than one module: {twice[:6]}'])
    stray = [n for n in every if not n.startswith('vex_')]
    if stray:
        res.fail('exports', [f'not vex_: {stray[:6]}'])

    unprefixed = sorted(n for n in labels if not n.startswith('vex_'))
    if not labels:
        res.fail('prefixes', ['no file-scope labels found in the debug info (built without -g?)'])
    elif unprefixed:
        res.fail('prefixes', [f'{len(unprefixed)} file-scope labels not vex_: {unprefixed[:8]}'])

    inc = open(os.path.join(PROJECT, 'lib', 'inc', 'ottervex.inc')).read()
    declared = set()
    for m in re.finditer(r'^\.import(?:zp)?\s+(.*)$', inc, re.M):
        declared |= {n.strip() for n in m.group(1).split(',')}
    missing = sorted(declared - set(every))
    if missing:
        res.fail('header', [f'imported but not exported: {missing[:6]}'])

    with tempfile.TemporaryDirectory() as d:
        # A program defining and exporting the library's old generic names.
        src = os.path.join(d, 'clash.s')
        with open(src, 'w') as f:
            f.write('.include "ottervex.inc"\n.segment "ZEROPAGE"\n')
            for n in GENERIC:
                f.write(f'{n}: .res 1\n')
            f.write('.segment "CODE"\nstart: jsr vex_begin_frame\n       jsr vex_draw_line\n       rts\n')
            f.write('.export ' + ', '.join(GENERIC) + ', start\n')
        obj = os.path.join(d, 'clash.o')
        a = tool('ca65', '-t', 'cx16', '-I', os.path.join(PROJECT, 'lib', 'inc'), '-o', obj, src)
        if a.returncode:
            res.fail('namespace', [f'assembling a program with generic names: {a.stderr.strip()[:200]}'])
        else:
            l = tool('cl65', '-t', 'cx16', '-C', 'cx16-asm.cfg', '-o', os.path.join(d, 'clash.prg'),
                     obj, os.path.join(BUILD, 'ottervex.lib'))
            if l.returncode:
                res.fail('namespace', [f'linking with the library: {l.stderr.strip()[:300]}'])

        # A program built for another screen width must not link.
        src2 = os.path.join(d, 'wrong.s')
        open(src2, 'w').write('.include "ottervex.inc"\n.segment "CODE"\n jsr vex_begin_frame\n rts\n')
        obj2 = os.path.join(d, 'wrong.o')
        tool('ca65', '-t', 'cx16', '-D', 'VEX_SCREEN_W=160', '-I', os.path.join(PROJECT, 'lib', 'inc'), '-o', obj2, src2)
        l2 = tool('cl65', '-t', 'cx16', '-C', 'cx16-asm.cfg', '-o', os.path.join(d, 'wrong.prg'),
                  obj2, os.path.join(BUILD, 'ottervex.lib'))
        if l2.returncode == 0 or 'different SCREEN_W' not in l2.stderr:
            res.fail('configuration', ['a program assembled for another SCREEN_W linked'])

    # The documented C build, from empty build folders.
    for defines in ('', 'SCREEN_W=160 SCREEN_H=200'):
        with tempfile.TemporaryDirectory() as d:
            mk = subprocess.run(['make', '-s', f'BUILD={d}', f'VEX_DEFINES={defines}', f'{d}/ottervex.lib'],
                                cwd=PROJECT, capture_output=True, text=True)
            if mk.returncode:
                res.fail(f'C build ({defines or "default"})', [f'make: {mk.stderr.strip()[-300:]}'])
                continue
            cc = tool('cl65', '-t', 'cx16', '-C', os.path.join(PROJECT, 'lib', 'c', 'cx16-ottervex.cfg'), '-O',
                      '-I', os.path.join(PROJECT, 'include'), '-I', d, '-o', os.path.join(d, 'MIN.PRG'),
                      os.path.join(PROJECT, 'demos', 'c', 'minimal.c'), os.path.join(d, 'ottervex.lib'))
            if cc.returncode:
                res.fail(f'C build ({defines or "default"})', [f'cl65: {cc.stderr.strip()[-300:]}'])

    return res.report(f'{len(objs)} module objects, {len(every)} exports ({len(declared)} public), {len(labels)} file-scope labels, all vex_; every header import exported; {len(GENERIC)} generic names '
                      f'coexist; a wrong SCREEN_W is refused; '
                      f'the C build works from empty build folders (default, 160x200)')

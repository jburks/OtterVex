#!/usr/bin/env python3
"""Tessellate the Utah teapot into triangle strips for the teapot demo.

Input: assets/teapot_bezier - Martin Newell's original 28 bicubic Bezier patches
(with Jim Blinn), as published in human-readable form by the University of Utah
model repository (users.cs.utah.edu/~dejohnso/models/teapot.html). The data
has no bottom, and the lid floats slightly above the body.

Output (ca65 source), a mesh for draw_mesh_wire: the unique vertices of an
N x N grid on each patch, centred and scaled to fit RADIUS, in the demo's axes
(x right, y down, z into the screen); its triangles (3 vertex indices each,
counter-clockwise when seen from outside, so front-facing for back-face
culling), leaving out degenerate ones where a patch collapses to a point; and
its edges, each once: 2 vertex indices and the faces on either side ($FF for
none, along the open bottom).

usage: gen_teapot.py [-n N] output.inc   (N = 2 by default; 3 needs more than 248 vertices)
"""
import argparse
import math
import re
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.obj_to_asm import Mesh, face_normals

DATA = 'assets/teapot_bezier'
RADIUS = 100                     # largest vertex distance from the centre


def read_patches(path):
    text = open(path).read()
    num = r'([-\d.eE+]+)'
    patches = []
    for surf in text.split('surface(')[1:]:
        pts = [tuple(map(float, m)) for m in
               re.findall(r'pt\(\s*' + num + r'\s*,\s*' + num + r'\s*,\s*' + num + r'\s*\)', surf)]
        assert len(pts) == 16, 'expected bicubic patches'
        # the data has y up; ours has y down (z stays into the screen)
        patches.append([[(x, -y, z) for x, y, z in pts[r * 4:r * 4 + 4]] for r in range(4)])
    return patches


def bern(t):
    return [(1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3]


def point(patch, u, v):
    a, b = bern(u), bern(v)
    return tuple(sum(a[i] * b[j] * patch[i][j][k] for i in range(4) for j in range(4)) for k in range(3))


def dbern(t):
    return [-3 * (1 - t) ** 2, 3 * (1 - t) ** 2 - 6 * t * (1 - t), 6 * t * (1 - t) - 3 * t * t, 3 * t * t]


def dpoint(patch, u, v, wrt):
    """The patch's partial derivative with respect to u or v."""
    a = dbern(u) if wrt == 'u' else bern(u)
    b = dbern(v) if wrt == 'v' else bern(v)
    return tuple(sum(a[i] * b[j] * patch[i][j][k] for i in range(4) for j in range(4)) for k in range(3))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('-n', type=int, default=2, help='grid size per patch (default 2)')
    ap.add_argument('output')
    args = ap.parse_args()
    n = args.n
    patches = read_patches(DATA)

    # Grid points of every patch, then centre and scale.
    grids = [[[point(p, i / n, j / n) for j in range(n + 1)] for i in range(n + 1)] for p in patches]
    allp = [q for g in grids for row in g for q in row]
    centre = tuple((min(q[k] for q in allp) + max(q[k] for q in allp)) / 2 for k in range(3))
    scale = RADIUS / max(math.dist(q, centre) for q in allp)

    # Unique integer vertices (patches share their edges).
    verts, index = [], {}

    def vid(q):
        key = tuple(round((q[k] - centre[k]) * scale) for k in range(3))
        if key not in index:
            index[key] = len(verts)
            verts.append(key)
        return index[key]

    # Strips: for each patch, each grid row j (v_j to v_j+1) runs along u:
    #   P(u0, vj), P(u0, vj+1), P(u1, vj), P(u1, vj+1), ...
    # Its first triangle's (B - A) x (C - A) is then Pv x Pu, which points out of
    # the teapot in these axes (the y flip mirrors the data, whose Pu x Pv points
    # out), so its triangles are counter-clockwise seen from outside.
    strips = []
    for g in grids:
        for j in range(n):
            strips.append([vid(g[i][jj]) for i in range(n + 1) for jj in (j, j + 1)])

    # Check the winding, per patch: the strips' triangles point along Pv x Pu, so
    # that must point out of the teapot. Sampled at a 3 x 3 grid of parameters
    # and summed, against an outward direction: for the handle and spout (tubes,
    # each patch half way round) away from the midpoint of the patch's two z = 0
    # edges; for the lid, radially out and up; elsewhere radially out.
    bad = 0
    for p_index, p in enumerate(patches):
        tube = 12 <= p_index <= 19
        lid = p_index >= 20
        d = 0.0
        for u in (.25, .5, .75):
            for v in (.25, .5, .75):
                c = point(p, u, v)
                nrm = cross(dpoint(p, u, v, 'v'), dpoint(p, u, v, 'u'))      # Pv x Pu
                if tube:
                    mid = [(a + b) / 2 for a, b in zip(point(p, u, 0), point(p, u, 1))]
                    out = sub(c, mid)
                else:
                    out = (c[0], -1.0 if lid else 0.0, c[2])
                d += sum(nrm[k] * out[k] for k in range(3))
        if d <= 0:
            bad += 1
    assert bad == 0, f'{bad} patches wound inward'
    # Faces: the strips' triangles (odd ones with their first two vertices
    # swapped, which keeps every one wound like the first), less degenerate ones.
    faces = []
    for st in strips:
        for t in range(len(st) - 2):
            a, b, c = (st[t + 1], st[t], st[t + 2]) if t % 2 else (st[t], st[t + 1], st[t + 2])
            if cross(sub(verts[b], verts[a]), sub(verts[c], verts[a])) != (0, 0, 0):
                faces.append((a, b, c))

    # Edges, each once, in the order they first appear, with the faces beside them.
    edges, where = [], {}
    for f, tri in enumerate(faces):
        for a, b in ((tri[0], tri[1]), (tri[1], tri[2]), (tri[2], tri[0])):
            key = (min(a, b), max(a, b))
            if key not in where:
                where[key] = len(edges)
                edges.append([a, b, f, 0xFF])
            else:
                e = edges[where[key]]
                assert e[3] == 0xFF, f'edge {key} has more than two faces'
                e[3] = f

    assert len(verts) <= 248, f'{len(verts)} vertices: more than the engine has slots for (use a smaller -n)'
    assert len(faces) < 255
    assert all(-128 <= c <= 127 for v in verts for c in v)

    out = [f'; Generated by gen_teapot.py -n {n} from {DATA} - do not edit',
           f'; {len(patches)} patches: {len(verts)} vertices, {len(faces)} faces, {len(edges)} edges '
           f'({sum(e[3] == 0xFF for e in edges)} with one face); all patches wound outward',
           f'TP_NVERT    = {len(verts)}',
           f'TP_NFACE    = {len(faces)}',
           f'TP_NEDGE    = {len(edges)}']
    # The vertices as vex_transform wants them: six arrays one after the other
    # (x low, x high, y low, y high, z low, z high), 16-bit signed.
    out.append('tp_src:')
    for k in range(3):
        for kind in ('.lobytes', '.hibytes'):
            vals = [v[k] for v in verts]
            for i in range(0, len(vals), 16):
                out.append(f'        {kind} ' + ', '.join(str(x) for x in vals[i:i + 16]))
    # ... and, for the profiling harness (define TP_BYTES first), as three byte arrays.
    out.append('.ifdef TP_BYTES')
    for name, k in (('tp_x', 0), ('tp_y', 1), ('tp_z', 2)):
        vals = [v[k] for v in verts]
        out.append(f'{name}:')
        for i in range(0, len(vals), 16):
            out.append('        .lobytes ' + ', '.join(str(x) for x in vals[i:i + 16]))
    out.append('.endif')
    out.append('tp_faces:')
    for i in range(0, len(faces), 6):
        out.append('        .byte ' + ',  '.join(f'{a},{b},{c}' for a, b, c in faces[i:i + 6]))
    out.append('tp_edges:')
    for i in range(0, len(edges), 6):
        out.append('        .byte ' + ',  '.join(f'{a},{b},${f0:02X},${f1:02X}' for a, b, f0, f1 in edges[i:i + 6]))
    normals = face_normals(Mesh(verts, faces, edges, [], len(patches)))
    out += ['.ifdef WIRE_LIT', 'tp_normals:']
    for k in range(3):
        for kind in ('.lobytes', '.hibytes'):
            vals = [v[k] for v in normals]
            for i in range(0, len(vals), 16):
                out.append(f'        {kind} ' + ', '.join(str(x) for x in vals[i:i + 16]))
    out.append('.endif')
    with open(args.output, 'w') as f:
        f.write('\n'.join(out) + '\n')
    print(f'teapot: {len(verts)} vertices, {len(faces)} faces, {len(edges)} edges, all patches wound outward')


if __name__ == '__main__':
    main()

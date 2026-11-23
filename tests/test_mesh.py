"""draw_mesh_wire: a camera-space triangle mesh (vertices, faces, and an edge list
naming the faces on either side of each edge). Every line record matches a
bit-exact model: each vertex projected if in front of the near plane, each
face's facing decided as for 3D strips (with near-plane cutting), and each edge
in the list drawn - once - if a face on either side faces front, with an end
behind the near plane replaced by its crossing point, then the 2D clipping and
line-record models. Meshes: a closed icosahedron at random orientations and
depths, bumpy open sheets (with one-face edges) through the near plane, and a
sheet of 150 vertices (more than 128)."""
import math
import random

from common import SCRATCH, Machine, Result, clip, edge3d_ends, facing3d, line_record, projected

FACES, EDGES = SCRATCH, SCRATCH + 0x400        # mesh tables, in the banked-RAM test scratch


def edge_list(faces):
    """Each edge once, in order of first appearance: a, b, face, other face ($FF)."""
    edges, where = [], {}
    for f, tri in enumerate(faces):
        for a, b in ((tri[0], tri[1]), (tri[1], tri[2]), (tri[2], tri[0])):
            key = (min(a, b), max(a, b))
            if key not in where:
                where[key] = len(edges)
                edges.append([a, b, f, 0xFF])
            else:
                edges[where[key]][3] = f
    return edges


def icosahedron():
    """Vertices (circumradius 80) and outward-CCW faces, as in icosa.s."""
    r, h = 2 * 80 / math.sqrt(5), 80 / math.sqrt(5)
    v = [(0, -80, 0)]
    v += [(r * math.cos(2 * math.pi * i / 5), -h, r * math.sin(2 * math.pi * i / 5)) for i in range(5)]
    v += [(r * math.cos(2 * math.pi * (i + .5) / 5), h, r * math.sin(2 * math.pi * (i + .5) / 5)) for i in range(5)]
    v += [(0, 80, 0)]
    faces = []
    for i in range(5):
        s = [0, 1 + i, 1 + (i + 1) % 5, 6 + i, 6 + (i + 1) % 5, 11]
        for t in range(4):
            faces.append((s[t + 1], s[t], s[t + 2]) if t % 2 else (s[t], s[t + 1], s[t + 2]))
    return v, faces


def rotate(p, yaw, pitch):
    x, y, z = p
    x, z = x * math.cos(yaw) + z * math.sin(yaw), z * math.cos(yaw) - x * math.sin(yaw)
    y, z = y * math.cos(pitch) - z * math.sin(pitch), y * math.sin(pitch) + z * math.cos(pitch)
    return x, y, z


def sheet(nx, ny):
    """A bumpy open grid sheet, two triangles per cell."""
    z0, tilt = random.randrange(-40, 120), random.uniform(-4, 4)
    pts = [(-150 + 300 * i // (nx - 1), -120 + 240 * j // (ny - 1),
            round(z0 + tilt * 20 * (j / (ny - 1)) + random.randrange(-30, 31)))
           for j in range(ny) for i in range(nx)]
    faces = []
    for j in range(ny - 1):
        for i in range(nx - 1):
            a, b, c, d = j * nx + i, j * nx + i + 1, (j + 1) * nx + i, (j + 1) * nx + i + 1
            faces += [(a, c, b), (b, c, d)]
    return pts, faces


def run():
    mc = Machine()
    L = mc.L
    res = Result('meshes (draw_mesh_wire)')
    random.seed(81)
    base_v, base_f = icosahedron()
    cases = []
    for _ in range(30):
        yaw, pitch = random.uniform(0, 2 * math.pi), random.uniform(0, 2 * math.pi)
        off = (random.randrange(-150, 151), random.randrange(-100, 101), random.randrange(-60, 250))
        pts = [tuple(round(c + o) for c, o in zip(rotate(p, yaw, pitch), off)) for p in base_v]
        cases.append(('icosahedron', pts, base_f))
    for _ in range(20):
        pts, faces = sheet(random.randrange(3, 7), random.randrange(3, 7))
        cases.append(('sheet', pts, faces))
    # Over 128 vertices (15 x 10): rows run from far above the screen down into
    # it, so only the last rows - the highest vertex numbers - are drawn.
    for z in (300, 60):
        pts = [(-210 + 30 * i, -1000 + 110 * j, z + 5 * i) for j in range(10) for i in range(15)]
        faces = []
        for j in range(9):
            for i in range(14):
                a, b, c, d = j * 15 + i, j * 15 + i + 1, (j + 1) * 15 + i, (j + 1) * 15 + i + 1
                faces += [(a, b, c), (b, d, c)]
        cases.append(('large sheet', pts, faces))
    tri = [(0, 0, 200), (40, 0, 200), (0, 40, 200)]
    cases.append(('no faces, no edges', tri, []))     # empty lists must draw nothing and not hang
    cases.append(('no edges', tri, [(0, 2, 1)]))
    total = crossing = 0
    for k, (kind, pts, faces) in enumerate(cases):
        edges = [] if kind == 'no edges' else edge_list(faces)
        mc.call('vex_begin_frame')
        for i, (x, y, z) in enumerate(pts):
            for name, v in (('vex_strip_x', x), ('vex_strip_y', y), ('vex_strip_z', z)):
                mc.m(L[name] + i, v)
                mc.m(L[name + 'h'] + i, v >> 8)
        for i, tri in enumerate(faces):
            for j, v in enumerate(tri):
                mc.m(FACES + 3 * i + j, v)
        for i, e in enumerate(edges):
            for j, v in enumerate(e):
                mc.m(EDGES + 4 * i + j, v)
        color = 0x11 * (1 + k % 15)
        mc.m(L['vex_mesh_nv'], len(pts))
        mc.m(L['vex_mesh_nf'], len(faces))
        mc.set16('vex_mesh_faces', FACES)
        mc.set16('vex_mesh_ne', len(edges))
        mc.set16('vex_mesh_edges', EDGES)
        mc.m(L['vex_mesh_color'], color)
        ln0 = mc.g(L['ovx_ln'])
        mc.call('vex_draw_mesh_wire')

        front, proj = projected(pts)
        facing = [facing3d(pts, front, proj, tri) for tri in faces]
        want = []
        for a, b, f0, f1 in edges:
            if facing[f0] or (f1 != 0xFF and facing[f1]):
                ends = edge3d_ends(pts, front, proj, a, b)
                c = clip(*ends) if ends else None
                if c is not None:
                    (x0, y0), (x1, y1) = c
                    want.append(line_record(x0, y0, x1, y1, mc.g(L['vex_draw_base']), color, L['ovx_line_plot_end']))
        total += len(want)
        crossing += any(front) and not all(front)
        added = mc.g(L['ovx_ln']) - ln0
        errs = []
        if added != len(want):
            errs.append(f'{added} lines added, want {len(want)}')
        else:
            for j, w in enumerate(want):
                got = mc.record(ln0 + j)
                if got != w:
                    errs.append(f'line {j}: ' + ', '.join(f'{f} {got[f]}/{w[f]}' for f in got if got[f] != w[f]))
        if errs:
            res.fail((kind, k), errs)
    return res.report(f'{len(cases)} meshes ({crossing} crossing the near plane), {total} lines')

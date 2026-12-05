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
from pathlib import Path
import subprocess

from common import BUILD, PROJECT, SCRATCH, Machine, Result, clip, edge3d_ends, facing3d, line_record, projected, s16
from test_indexed import read_vram
from test_transform import model_matrix, model_transform

FACES, EDGES = SCRATCH, SCRATCH + 0x400        # mesh tables, in the banked-RAM test scratch
SHADES, SHADE_MAP = SCRATCH + 0x1000, SCRATCH + 0x1100


def face_light_shades(matrix, normals):
    light = [-v for v in matrix[6:9]]
    return [3 + min(127, max(0, sum(a * b for a, b in zip(n, light)) // 256)) * 12 // 127
            for n in normals]


def check_lit_demo(res):
    subprocess.run(['make', 'build-teapot-lit'], cwd=PROJECT, check=True,
                   stdout=subprocess.DEVNULL)
    prg = str(Path(BUILD) / 'TEAPOTLIT.PRG')
    mc = Machine(prg=prg, sym=prg.replace('.PRG', '.sym'))
    L = mc.L
    mc.call('init_wire_shading')
    nv = (L['tp_faces'] - L['tp_src']) // 6
    nf = (L['tp_edges'] - L['tp_faces']) // 3

    def vectors(name, count):
        data = [mc.g(L[name] + i) for i in range(6 * count)]
        return [tuple(s16(data[2 * k * count + i] | data[(2 * k + 1) * count + i] << 8)
                      for k in range(3)) for i in range(count)]

    vertices = vectors('tp_src', nv)
    faces = [tuple(mc.g(L['tp_faces'] + 3 * i + j) for j in range(3)) for i in range(nf)]
    normals = vectors('tp_normals', nf)
    expected_normals = []
    for a, b, c in faces:
        u = [vertices[b][k] - vertices[a][k] for k in range(3)]
        v = [vertices[c][k] - vertices[a][k] for k in range(3)]
        cross = [u[(k + 1) % 3] * v[(k + 2) % 3] - u[(k + 2) % 3] * v[(k + 1) % 3]
                 for k in range(3)]
        length = math.sqrt(sum(value * value for value in cross))
        expected_normals.append(tuple(round(value * 127 / length) for value in cross))
    if normals != expected_normals:
        res.fail('teapot face normals', ['generated normals do not match triangle winding/geometry'])
    mc.m(L['wire_face_shades'] + nf, 0xA5)
    matrices = [model_matrix(yaw, pitch) for yaw, pitch in ((0, 0), (37, 14), (100, 20), (0, 64))]
    matrices += [[256, 0, 0, 0, 256, 0, 0, 0, z] for z in (512, -512)]
    for matrix in matrices:
        for i, value in enumerate(matrix):
            mc.m(L['vex_xf_m'] + 2 * i, value)
            mc.m(L['vex_xf_m'] + 2 * i + 1, value >> 8)
        mc.call('light_wire_faces')
        if [mc.g(L['wire_face_shades'] + i) for i in range(nf)] != face_light_shades(matrix, normals):
            res.fail('face lighting', ['dot products, negative light, ambient or saturation differ from model'])
        light = [s16(mc.g(L['wire_light'] + 2 * k) | mc.g(L['wire_light'] + 2 * k + 1) << 8)
                 for k in range(3)]
        if light != [-v for v in matrix[6:9]]:
            res.fail('object-space light', ['light is not the transpose-rotated camera headlight'])
        if mc.g(L['wire_face_shades'] + nf) != 0xA5:
            res.fail('face lighting bounds', ['wrote past the final face'])
    ne = (L['tp_normals'] - L['tp_edges']) // 4
    edges = [tuple(mc.g(L['tp_edges'] + 4 * i + j) for j in range(4)) for i in range(ne)]
    for yaw in (0, 37):
        mc.m(L['acc_hi'], yaw)
        mc.m(L['acc_hi'] + 1, 0)
        mc.call('vex_begin_frame')
        mc.call('draw_scene')
        shades = face_light_shades(model_matrix(yaw, 14), normals)
        camera = model_transform(model_matrix(yaw, 14), (0, 0, 330), vertices)
        if [tuple(s16(mc.g(L[name] + i) | mc.g(L[name + 'h'] + i) << 8)
                  for name in ('vex_strip_x', 'vex_strip_y', 'vex_strip_z')) for i in range(nv)] != camera:
            res.fail('lit camera vertices', ['lighting overwrote transformed vertices'])
        front, proj = projected(camera)
        facing = [facing3d(camera, front, proj, face) for face in faces]
        want = []
        for a, b, f0, f1 in edges:
            visible = [f for f in (f0, f1) if f != 255 and facing[f]]
            if visible:
                ends = edge3d_ends(camera, front, proj, a, b)
                clipped = clip(*ends) if ends else None
                if clipped:
                    (x0, y0), (x1, y1) = clipped
                    shade = sum(shades[f] for f in visible) // len(visible)
                    want.append(line_record(x0, y0, x1, y1, mc.g(L['vex_draw_base']),
                                            shade * 17, L['vex_plot_end']))
        if [mc.record(i) for i in range(mc.g(L['vex_ln']))] != want:
            res.fail('lit teapot lines', ['face-lit line records differ from independent geometry/light model'])


def check_shaded_demo(res):
    subprocess.run(['make', 'build-teapot-shaded'], cwd=PROJECT, check=True,
                   stdout=subprocess.DEVNULL)
    prg = str(Path(BUILD) / 'TEAPOTSHADED.PRG')
    mc = Machine(prg=prg, sym=prg.replace('.PRG', '.sym'), init=False)
    L = mc.L
    palette = bytes((i * 37 + 11) & 255 for i in range(32))
    mc._vram_ptr(0x1FA00)
    for value in palette:
        mc.m(0x9F23, value)
    mc.call('vex_save_state')
    mc.call('vex_init_video')
    mc.call('init_wire_shading')
    if read_vram(mc, 0x1FA00, 32) != bytes(v for i in range(16) for v in (i * 17, i)):
        res.fail('gray palette', ['palette is not a monotonic gray ramp with black entry 0'])
    depths = [-32768, -1, 0, 229, 230, 255, 256, 329, 330, 429, 430, 511, 512, 1023, 32767]
    for i in range(248):
        z = depths[i % len(depths)]
        mc.m(L['vex_strip_z'] + i, z)
        mc.m(L['vex_strip_zh'] + i, z >> 8)
    mc.call('depth_wire_shades', x=248)
    want = [min(15, max(3, 3 + (430 - depths[i % len(depths)]) // 16)) for i in range(248)]
    if [mc.g(L['wire_shades'] + i) for i in range(248)] != want:
        res.fail('depth cue', ['signed depths, clamping, or vertices above 127 failed'])
    for yaw in (0, 37):
        mc.m(L['acc_hi'], yaw)
        mc.call('vex_begin_frame')
        mc.call('draw_scene')
        n = mc.g(L['vex_mesh_nv'])
        depths = [s16(mc.g(L['vex_strip_z'] + i) | mc.g(L['vex_strip_zh'] + i) << 8)
                  for i in range(n)]
        want = [min(15, max(3, 3 + (430 - z) // 16)) for z in depths]
        if [mc.g(L['wire_shades'] + i) for i in range(n)] != want:
            res.fail('teapot shades', ['shades do not match transformed camera depths'])
        colors = {mc.record(i)['col'] for i in range(mc.g(L['vex_ln']))}
        if len(colors) < 5 or any(c & 15 < 3 or c >> 4 != c & 15 for c in colors):
            res.fail('teapot colors', [f'insufficient depth variation or invalid gray colors: {colors}'])
    mc.call('vex_restore_state')
    if read_vram(mc, 0x1FA00, 32) != palette:
        res.fail('gray palette restore', ['changed palette entries were not restored'])


def check_shaded_pixels(res, face_mode=False):
    """Three independently colored horizontal edges through each clipping path."""
    mc = Machine()
    L = mc.L
    color_map = [0x11 * (15 - i) for i in range(15)] + [0x11]
    shade_pointer = 'vex_mesh_face_shade' if face_mode else 'vex_mesh_shade'
    map_pointer = 'vex_mesh_face_shade_map' if face_mode else 'vex_mesh_shade_map'
    routine = 'vex_draw_mesh_wire_face_shaded' if face_mode else 'vex_draw_mesh_wire_shaded'
    states = [(True, True), (True, False), (False, True),
              (True, None), (None, True), (False, False)]
    for path in ('fast', 'near', 'screen'):
        pts, faces, edges, shades = [], [], [], []
        rows = (-80, -48, -16, 16, 48, 80) if face_mode else (-32, 0, 32)
        for i, row in enumerate(rows):
            a = len(pts)
            if path == 'near':
                pts += [(-16, row // 16, 16), (224, row, 256), (0, row - 32, 256)]
            else:
                extent = 800 if path == 'screen' else 40
                pts += [(-extent, row, 200), (extent, row, 200), (0, row - 40, 200)]
            if face_mode:
                adjacent = []
                for state, shade in zip(states[i], (2, 13)):
                    adjacent.append(255 if state is None else len(faces))
                    if state is not None:
                        faces.append((a, a + 1, a + 2) if state else (a, a + 2, a + 1))
                        shades.append(shade)
                edges.append((a, a + 1, *adjacent))
            else:
                edges.append((a, a + 1, len(faces), 255))
                faces.append((a, a + 1, a + 2))
                shades += ([0, 2, 15], [4, 9, 0], [12, 15, 0])[i]
        front, proj = projected(pts)
        expected = {}
        facing = [facing3d(pts, front, proj, face) for face in faces]
        for a, b, f0, f1 in edges:
            visible = [f for f in (f0, f1) if f != 255 and facing[f]]
            if not visible:
                continue
            ends = edge3d_ends(pts, front, proj, a, b)
            ends = clip(*ends) if ends else None
            if not ends or ends[0][1] != ends[1][1]:
                res.fail(path, ['pixel fixture must produce a horizontal edge'])
                continue
            (x0, y), (x1, _) = ends
            shade = (sum(shades[f] for f in visible) // len(visible) if face_mode else
                     (shades[a] + shades[b]) // 2)
            for x in range(min(x0, x1), max(x0, x1) + 1):
                expected[x, y] = color_map[shade] & 15
        for i, (x, y, z) in enumerate(pts):
            for name, value in (('vex_strip_x', x), ('vex_strip_y', y), ('vex_strip_z', z)):
                mc.m(L[name] + i, value)
                mc.m(L[name + 'h'] + i, value >> 8)
        for address, values in ((FACES, sum((list(f) for f in faces), [])),
                                (EDGES, sum((list(e) for e in edges), [])),
                                (SHADES, shades), (SHADE_MAP, color_map)):
            for i, value in enumerate(values):
                mc.m(address + i, value)
        mc.m(L['vex_mesh_nv'], len(pts))
        mc.m(L['vex_mesh_nf'], len(faces))
        mc.set16('vex_mesh_faces', FACES)
        mc.set16('vex_mesh_edges', EDGES)
        mc.set16('vex_mesh_ne', len(edges))
        mc.set16(shade_pointer, SHADES)
        mc.set16(map_pointer, SHADE_MAP)
        mc.m(SHADES + 255, 250)  # A missing face must never read its shade.
        mc.m(L['vex_erase_mode'], 0)  # REDRAW must erase all colors as black.
        mc.call('vex_begin_frame')
        mc.call(routine)
        pixel = mc.read_rows(0, 240)
        wrong = [(x, y) for y in range(240) for x in range(256)
                 if pixel(x, y) != expected.get((x, y), 0)]
        if wrong:
            res.fail(path, [f'{len(wrong)} pixel mismatches, first {wrong[:3]}'])
        mc.call('vex_end_frame')
        mc.call('vex_flip')
        mc.call('vex_begin_frame')
        mc.call('vex_end_frame')
        mc.call('vex_flip')
        mc.call('vex_begin_frame')
        if mc.nonzero_in_buffer():
            res.fail(path, ['REDRAW left colored edge pixels'])

    mc.set16(shade_pointer, 0)
    for address, values in ((FACES, sum((list(f) for f in faces), [])),
                            (EDGES, sum((list(e) for e in edges), []))):
        for i, value in enumerate(values):
            mc.m(address + i, value)
    mc.m(L['vex_mesh_color'], 0x77)
    mc.call('vex_draw_mesh_wire')
    before = mc.vram_hash(mc.buffer_base(), 150)
    records = [mc.record(i) for i in range(mc.g(L['vex_ln']))]
    mc.call('vex_clear_buffer')
    mc.call('vex_begin_frame')
    mc.call(routine)
    if (mc.vram_hash(mc.buffer_base(), 150) != before or
            [mc.record(i) for i in range(mc.g(L['vex_ln']))] != records):
        res.fail('shade off', ['pixels or line records differ from the original renderer'])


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
    check_shaded_pixels(res)
    check_shaded_pixels(res, face_mode=True)
    check_shaded_demo(res)
    check_lit_demo(res)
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
        shaded = k % 3
        shades = [(i * 7 + k) % 16 for i in range(len(faces) if shaded == 2 else len(pts))]
        color_map = [0x11 * (1 + i % 15) for i in range(16)]
        for address, values in ((SHADES, shades), (SHADE_MAP, color_map)):
            for i, value in enumerate(values):
                mc.m(address + i, value)
        mc.set16('vex_mesh_shade', SHADES if shaded else 0)
        mc.set16('vex_mesh_shade_map', SHADE_MAP)
        mc.set16('vex_mesh_face_shade', SHADES if shaded == 2 else 0)
        mc.set16('vex_mesh_face_shade_map', SHADE_MAP)
        ln0 = mc.g(L['vex_ln'])
        mc.call('vex_draw_mesh_wire_face_shaded' if shaded == 2 else 'vex_draw_mesh_wire_shaded')

        front, proj = projected(pts)
        facing = [facing3d(pts, front, proj, tri) for tri in faces]
        want = []
        for a, b, f0, f1 in edges:
            if facing[f0] or (f1 != 0xFF and facing[f1]):
                ends = edge3d_ends(pts, front, proj, a, b)
                c = clip(*ends) if ends else None
                if c is not None:
                    (x0, y0), (x1, y1) = c
                    if shaded == 2:
                        visible = [f for f in (f0, f1) if f != 255 and facing[f]]
                        edge_color = color_map[sum(shades[f] for f in visible) // len(visible)]
                    else:
                        edge_color = color_map[(shades[a] + shades[b]) // 2] if shaded else color
                    want.append(line_record(x0, y0, x1, y1, mc.g(L['vex_draw_base']), edge_color, L['vex_plot_end']))
        total += len(want)
        crossing += any(front) and not all(front)
        added = mc.g(L['vex_ln']) - ln0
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

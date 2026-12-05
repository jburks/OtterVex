"""Filled-demo ordering, normal lighting and pixels, using generated geometry (no external OBJ)."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import os

from common import (BUILD, H, PROJECT, W, Machine, Result, clipped_triangle_pixels,
                    project, s16, triangle_pixels)
from test_transform import model_matrix, model_transform
from test_indexed import read_vram

sys.path.insert(0, PROJECT)
from tools.obj_to_asm import assembly, convert, face_normals, parse_obj


def run():
    passed = run_variant() & run_variant(indexed=True) & run_variant(indexed=True, clipping=True)
    passed &= run_variant(lit=True) & run_variant(indexed=True, lit=True)
    if os.environ.get("SPUTNIK_CLIP_PRG"):
        prg = os.environ["SPUTNIK_CLIP_PRG"]
        passed &= run_clipping(Machine(prg=prg, sym=prg.replace(".PRG", ".sym")))
    return passed


def run_variant(indexed=False, clipping=False, lit=False):
    width = 17 if lit else 16
    text = "".join(f"v {x} {y} {8 * (y % 3)}\n" for y in range(9) for x in range(width))
    for y in range(8):
        for x in range(width - 1):
            if lit and (x, y) == (15, 7):
                continue
            a = y * width + x + 1
            text += f"usemtl {'red' if x % 2 else 'green'}\nf {a + width} {a + width + 1} {a + 1} {a}\n"
    mesh = convert(parse_obj(text))
    n = len(mesh.triangles)
    cl65 = shutil.which("cl65") or str(Path.home() / "cc65/bin/cl65")
    res = Result("filled spaceship demo" + (" (8bpp materials)" if indexed else ""))
    height = 120 if indexed else H
    libdir = Path(BUILD) / "indexed" if indexed else Path(BUILD)
    with tempfile.TemporaryDirectory(dir=BUILD) as directory:
        path = Path(directory)
        colors = {"red": (1, 0, 0), "green": (0, 1, 0)} if indexed else None
        if indexed and not (lit or clipping):
            colors = {"red": (0.35, 0.08, 0.08), "green": (0.1, 1, 0.1)}
        (path / ("sputnik.inc" if clipping else "spaceship.inc")).write_text(
            assembly(mesh, "ship", normals=True, colors=colors), encoding="ascii")
        prg, sym = path / "SHIPTEST.PRG", path / "SHIPTEST.sym"
        subprocess.run([cl65, "-t", "cx16", "-C", str(Path(PROJECT) / "lib/cx16-ottervex-asm.cfg"),
                        "-u", "__EXEHDR__", "-g",
                        *([] if clipping else ["--asm-define", "WIRE_LIT" if lit else "FILLED"]),
                        "--asm-define", f"VEX_BPP={8 if indexed else 4}",
                        "--asm-include-dir", directory,
                        "--asm-include-dir", str(Path(PROJECT) / "lib/inc"),
                        "--asm-include-dir", str(Path(PROJECT) / "demos/asm"),
                        "--asm-include-dir", str(libdir), "-Ln", str(sym),
                        "-m", str(prg.with_suffix(".map")), "-o", str(prg),
                        str(Path(PROJECT) / "demos/asm" /
                            ("sputnik-clip.s" if clipping else "spaceship.s")),
                        str(libdir / "ottervex.lib")], check=True)
        mc = Machine(prg=str(prg), sym=str(sym))
        if clipping:
            return run_clipping(mc)
        if lit:
            return run_wire_lighting(mc, mesh, indexed)
        labels = mc.L

        def read(name, count):
            return [mc.g(labels[name] + i) for i in range(count)]

        def words(lo, hi, count):
            return [s16(a | b << 8) for a, b in zip(read(lo, count), read(hi, count))]

        keys = [0, 255, 256, 511, 512, 1023, 3071]
        for depths in ([keys[i % len(keys)] for i in range(n)],
                       [((i * 193) ^ ((i % 7) << 8)) % 3072 for i in range(n)]):
            for i, depth in enumerate(depths):
                mc.m(labels["depth_lo"] + i, depth)
                mc.m(labels["depth_hi"] + i, depth >> 8)
                mc.m(labels["face_order"] + i, i)
            mc.call("sort_faces")
            want = sorted(range(n), key=depths.__getitem__)
            got = read("face_order", n)
            if got != want:
                res.fail("radix ordering", [f"got {got}, expected stable ordering {want}"])

        normals = face_normals(mesh)
        for yaw in (0, 37):
            mc.m(labels["phase_hi"], yaw)
            mc.call("vex_begin_frame")
            mc.call("draw_scene")
            mc.call("vex_end_frame")
            matrix = model_matrix(yaw, 14)
            camera = model_transform(matrix, (0, 0, 330), mesh.vertices)
            screen = [project(*p) for p in camera]
            if indexed:
                screen = [(p[0], p[1] - (H - height) // 2) for p in screen]
            depths = [sum(camera[v][2] for v in face) for face in mesh.triangles]
            order = sorted(range(n), key=depths.__getitem__)
            light = model_transform(matrix, (0, 0, 0), normals)
            colors = [8 + (min(127, max(0, -p[2])) >> 4) for p in light]
            if indexed:
                materials = list(dict.fromkeys(mesh.face_materials))
                colors = [(materials.index(mesh.face_materials[i]) + 1) * 8 +
                          (color - 8) for i, color in enumerate(colors)]
            if read("face_order", n) != order:
                res.fail((yaw, "depth ordering"), ["frame did not rebuild camera-depth ordering"])
            if words("vex_strip_z", "vex_strip_zh", len(camera)) != [p[2] for p in camera]:
                res.fail((yaw, "camera depth"), ["normal transform overwrote camera depths"])
            if words("normal_z", "normal_zh", n) != [p[2] for p in light]:
                res.fail((yaw, "normal lighting"), ["rotated normals differ from the transform model"])
            if read("face_colors", n) != [c if indexed else c * 17 for c in colors]:
                res.fail((yaw, "shading"), ["face colors differ from ambient/directional lighting"])
            actual_screen = list(zip(words("vex_vsxl", "vex_vsxh", len(camera)),
                                     words("vex_vsy", "vex_vsyh", len(camera))))
            if actual_screen != [tuple(p) for p in screen]:
                res.fail((yaw, "projection"), ["lighting overwrote projected vertex slots"])
            if indexed:
                check_material_palette(mc, res, yaw)

            pixels = {}
            for i in reversed(order):
                points = [screen[v] for v in mesh.triangles[i]]
                mask = triangle_pixels([p[0] for p in points], [p[1] for p in points]) or set()
                pixels.update((p, colors[i]) for p in mask)
            if indexed:
                data = read_vram(mc, mc.buffer_base(), 320 * height)
                actual = lambda x, y: data[y * 320 + x]
            else:
                actual = mc.read_rows(0, H)
            wrong = []
            for y in range(height):
                for x in range(W):
                    got, want = actual(x, y), pixels.get((x, y), 0)
                    if got != want:
                        wrong.append(((x, y), got, want))
            if not pixels or wrong:
                res.fail((yaw, "filled pixels"),
                         [f"{len(wrong)} mismatches; first {wrong[:3]}; {len(pixels)} modeled pixels"])
        if indexed:
            saved = bytes(mc.g(labels["vex_video_save_pal"] + i) for i in range(512))
            mc.call("vex_install_irq")
            mc.call("vex_restore_state")
            if read_vram(mc, 0x1FA00, 512) != saved:
                res.fail("filled palette restore", ["material palette change was not restored"])
    return res.report(f"{n} faces, stable 16-bit radix sorting, two shaded frames pixel-exact")


def check_material_palette(mc, res, yaw):
    start, end = mc.L["ship_material_palette"], mc.L["ship_material_palette_end"]
    palette = bytes((min(15, (mc.g(i) >> 4) * 2) << 4) |
                    min(15, (mc.g(i) & 15) * 2) for i in range(start, end))
    if read_vram(mc, 0x1FA00, len(palette)) != palette:
        res.fail((yaw, "filled material intensity"),
                 ["palette differs from doubled, saturated RGB channels"])


def run_wire_lighting(mc, mesh, indexed):
    from common import facing3d, projected
    from test_mesh import face_light_shades

    res = Result("face-lit spaceship" + (" (8bpp)" if indexed else " (4bpp)"))
    L = mc.L
    height, width = (120, 180) if indexed else (H, W)
    stride = 320 if indexed else 160
    normals = face_normals(mesh)
    mc.call("init_wire_shading")
    for yaw in (0, 37):
        mc.m(L["phase_hi"], yaw)
        mc.call("vex_begin_frame")
        mc.call("draw_scene")
        shades = face_light_shades(model_matrix(yaw, 14), normals)
        if [mc.g(L["wire_face_shades"] + i) for i in range(len(mesh.triangles))] != shades:
            res.fail((yaw, "254 face shades"), ["face intensities differ from object-space light model"])
        camera = model_transform(model_matrix(yaw, 14), (0, 0, 330), mesh.vertices)
        actual_camera = [tuple(s16(mc.g(L[name] + i) | mc.g(L[name + "h"] + i) << 8)
                               for name in ("vex_strip_x", "vex_strip_y", "vex_strip_z"))
                         for i in range(len(camera))]
        if actual_camera != camera:
            res.fail((yaw, "camera vertices"), ["face lighting overwrote camera vertices"])
        front, projected_screen = projected(camera)
        facing = [facing3d(camera, front, projected_screen, face) for face in mesh.triangles]
        screen = [(p[0] - (W - width) // 2, p[1] - (H - height) // 2) for p in projected_screen]
        actual = read_vram(mc, mc.buffer_base(), stride * (height + (1 if indexed else 0)))
        mc.call("vex_clear_buffer")
        mc.call("vex_begin_frame")
        mc.call("vex_mult_begin")
        for a, b, f0, f1 in mesh.edges:
            visible = [f for f in (f0, f1) if f != 255 and facing[f]]
            if not visible:
                continue
            shade = sum(shades[f] for f in visible) // len(visible)
            mc.m(L["vex_lcolor"], shade if indexed else shade * 17)
            for i, (x, y) in enumerate((screen[a], screen[b])):
                mc.m(L["vex_vsxl"] + i, x)
                mc.m(L["vex_vsxh"] + i, x >> 8)
                mc.m(L["vex_vsy"] + i, y)
                mc.m(L["vex_vsyh"] + i, y >> 8)
            mc.call("vex_clip_line", x=1, y=0)
        mc.call("vex_lines_flush")
        expected = read_vram(mc, mc.buffer_base(), len(actual))
        wrong = [i for i, (a, b) in enumerate(zip(actual, expected)) if a != b]
        if not any(actual) or wrong:
            res.fail((yaw, "face-lit pixels"), [f"{len(wrong)} byte mismatches, first {wrong[:3]}"])
    return res.report("254 faces, object-space light, two pixel-exact frames and guard row")


def run_clipping(mc):
    """Exercise the actual VSYNC path and compare the linked model's clipped, shaded pixels."""
    labels = mc.L
    res = Result("filled target-clipping demo")
    nv = (labels["ship_faces"] - labels["ship_src"]) // 6
    nf = (labels["ship_edges"] - labels["ship_faces"]) // 3

    def read(name, count):
        return [mc.g(labels[name] + i) for i in range(count)]

    def vectors(name, count):
        data = read(name, 6 * count)
        return [tuple(s16(data[(2 * axis) * count + i] |
                          data[(2 * axis + 1) * count + i] << 8)
                      for axis in range(3)) for i in range(count)]

    vertices, normals = vectors("ship_src", nv), vectors("ship_normals", nf)
    face_data = read("ship_faces", 3 * nf)
    faces = [tuple(face_data[i:i + 3]) for i in range(0, 3 * nf, 3)]
    materials = read("ship_face_material", nf)
    offsets = [(0, 0), (-384, 0), (0, 0), (384, 0), (0, 0),
               (0, -256), (0, 0), (0, 256), (0, 0)]
    steps = [(-6, 0), (6, 0), (6, 0), (-6, 0),
             (0, -4), (0, 4), (0, 4), (0, -4)]
    partial, outside, borders, bases = set(), set(), set(), set()
    # Include departure, fully outside, return and center in every excursion.
    samples = {0, 512} | {leg * 64 + tick for leg in range(8) for tick in (16, 32, 64)}
    for time in range(513):
        leg, tick = divmod(time % 512, 64)
        tx, ty = (offsets[leg][i] + steps[leg][i] * tick for i in range(2))
        actual = tuple(s16(mc.g(labels[name]) | mc.g(labels[name] + 1) << 8)
                       for name in ("clip_x", "clip_y"))
        if actual != (tx, ty) or read("clip_leg", 1)[0] != leg or read("clip_tick", 1)[0] != tick:
            res.fail(time, [f"path {actual} != {(tx, ty)} or leg/tick wrong"])
        if time in samples:
            yaw = ((time * 0xB6) & 65535) >> 8
            matrix = model_matrix(yaw, 14)
            camera = model_transform(matrix, (tx, ty, 330), vertices)
            screen = [(p[0], p[1] - 60) for p in (project(*v) for v in camera)]
            light = model_transform(matrix, (0, 0, 0), normals)
            colors = [materials[i] + (min(127, max(0, -v[2])) >> 4)
                      for i, v in enumerate(light)]
            order = sorted(range(nf), key=lambda i: sum(camera[v][2] for v in faces[i]))
            want = bytearray(320 * 121)
            for i in reversed(order):
                points = [screen[v] for v in faces[i]]
                mask = clipped_triangle_pixels([p[0] for p in points],
                                               [p[1] for p in points], W, 120)
                for x, y in mask:
                    want[y * 320 + x] = colors[i]
                    if x == 0:
                        borders.add("left")
                    if x == W - 1:
                        borders.add("right")
                    if y == 0:
                        borders.add("top")
                    if y == 119:
                        borders.add("bottom")
            mc.call("vex_begin_frame")
            mc.call("draw_scene")
            mc.call("vex_end_frame")
            bases.add(mc.buffer_base())
            got = read_vram(mc, mc.buffer_base(), len(want))
            actual_screen = [(s16(mc.g(labels["vex_vsxl"] + i) | mc.g(labels["vex_vsxh"] + i) << 8),
                              s16(mc.g(labels["vex_vsy"] + i) | mc.g(labels["vex_vsyh"] + i) << 8))
                             for i in range(nv)]
            if actual_screen != screen or not all(32 <= v[2] < 1024 for v in camera):
                res.fail(time, ["transformed/projected vertices differ or unsafe camera depth"])
            depths = [s16(mc.g(labels["vex_strip_z"] + i) |
                          mc.g(labels["vex_strip_zh"] + i) << 8) for i in range(nv)]
            if depths != [v[2] for v in camera]:
                res.fail(time, ["normal lighting overwrote camera depths"])
            if read("face_order", nf) != order or read("face_colors", nf) != colors:
                res.fail(time, ["painter ordering or material/normal lighting differs"])
            if got != want:
                wrong = [i for i, (a, b) in enumerate(zip(got, want)) if a != b]
                res.fail(time, [f"{len(wrong)} pixel mismatches including row margins/guard; first {wrong[:3]}"])
            edge = ("left", "right", "top", "bottom")[leg // 2]
            off = any(x < 0 or x >= W or y < 0 or y >= 120 for x, y in screen)
            if any(want) and off:
                partial.add(edge)
            if not any(want) and off:
                outside.add(edge)
            if time % 128 == 0 and not any(want):
                res.fail(time, ["center/reentry frame is empty"])
            mc.call("vex_flip")
        if time < 512:
            mc.m(labels["elapsed"], 1)
            mc.call("animate")
    edges = {"left", "right", "top", "bottom"}
    if partial != edges or outside != edges or borders != edges or len(bases) != 2:
        res.fail("coverage", [f"partial={partial}, outside={outside}, borders={borders}, buffers={bases}"])
    # Elapsed VSYNCs must be consumed even across segment/cycle boundaries.
    for count in (63, 2, 127, 255, 65):
        mc.m(labels["elapsed"], count)
        mc.call("animate")
    if read("clip_leg", 1) != [0] or read("clip_tick", 1) != [0] or read("clip_x", 4) != [0] * 4:
        res.fail("batched elapsed", ["one 512-VSYNC cycle did not return to origin"])
    return res.report(f"{nv} vertices/{nf} faces, 512-VSYNC path, {len(samples)} pixel-exact frames, both buffers/guard")

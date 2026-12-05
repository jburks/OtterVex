"""Filled-demo ordering, normal lighting and pixels, using generated geometry (no external OBJ)."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from common import BUILD, H, PROJECT, W, Machine, Result, project, s16, triangle_pixels
from test_transform import model_matrix, model_transform

sys.path.insert(0, PROJECT)
from tools.obj_to_asm import assembly, convert, face_normals, parse_obj


def run():
    text = "".join(f"v {x} {y} {8 * (y % 3)}\n" for y in range(9) for x in range(16))
    for y in range(8):
        for x in range(15):
            a = y * 16 + x + 1
            text += f"f {a + 16} {a + 17} {a + 1} {a}\n"
    mesh = convert(parse_obj(text))
    n = len(mesh.triangles)
    cl65 = shutil.which("cl65") or str(Path.home() / "cc65/bin/cl65")
    res = Result("filled spaceship demo")
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory)
        (path / "spaceship.inc").write_text(assembly(mesh, "ship", normals=True), encoding="ascii")
        prg, sym = path / "SHIPTEST.PRG", path / "SHIPTEST.sym"
        subprocess.run([cl65, "-t", "cx16", "-C", str(Path(PROJECT) / "lib/cx16-ottervex-asm.cfg"),
                        "-u", "__EXEHDR__", "-g", "--asm-define", "FILLED",
                        "--asm-include-dir", directory,
                        "--asm-include-dir", str(Path(PROJECT) / "lib/inc"),
                        "--asm-include-dir", str(Path(PROJECT) / "demos/asm"),
                        "--asm-include-dir", BUILD, "-Ln", str(sym),
                        "-m", str(prg.with_suffix(".map")), "-o", str(prg),
                        str(Path(PROJECT) / "demos/asm/spaceship.s"),
                        str(Path(BUILD) / "ottervex.lib")], check=True)
        mc = Machine(prg=str(prg), sym=str(sym))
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
            depths = [sum(camera[v][2] for v in face) for face in mesh.triangles]
            order = sorted(range(n), key=depths.__getitem__)
            light = model_transform(matrix, (0, 0, 0), normals)
            colors = [8 + (min(127, max(0, -p[2])) >> 4) for p in light]
            if read("face_order", n) != order:
                res.fail((yaw, "depth ordering"), ["frame did not rebuild camera-depth ordering"])
            if words("vex_strip_z", "vex_strip_zh", len(camera)) != [p[2] for p in camera]:
                res.fail((yaw, "camera depth"), ["normal transform overwrote camera depths"])
            if words("normal_z", "normal_zh", n) != [p[2] for p in light]:
                res.fail((yaw, "normal lighting"), ["rotated normals differ from the transform model"])
            if read("face_colors", n) != [c * 17 for c in colors]:
                res.fail((yaw, "shading"), ["face colors differ from ambient/directional lighting"])
            actual_screen = list(zip(words("vex_vsxl", "vex_vsxh", len(camera)),
                                     words("vex_vsy", "vex_vsyh", len(camera))))
            if actual_screen != [tuple(p) for p in screen]:
                res.fail((yaw, "projection"), ["lighting overwrote projected vertex slots"])

            pixels = {}
            for i in reversed(order):
                points = [screen[v] for v in mesh.triangles[i]]
                mask = triangle_pixels([p[0] for p in points], [p[1] for p in points]) or set()
                pixels.update((p, colors[i]) for p in mask)
            actual = mc.read_rows(0, H)
            wrong = []
            for y in range(H):
                for x in range(W):
                    got, want = actual(x, y), pixels.get((x, y), 0)
                    if got != want:
                        wrong.append(((x, y), got, want))
            if not pixels or wrong:
                res.fail((yaw, "filled pixels"),
                         [f"{len(wrong)} mismatches; first {wrong[:3]}; {len(pixels)} modeled pixels"])
    return res.report(f"{n} faces, stable 16-bit radix sorting, two shaded frames pixel-exact")

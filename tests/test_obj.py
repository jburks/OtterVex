"""Host-side OBJ conversion tests; also runnable without the emulator."""
import math
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

PROJECT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PROJECT))
from tools.obj_to_asm import ObjError, assembly, convert, face_normals, parse_axes, parse_obj, triangulate

SQUARE = "v 0 0 0\nv 2 0 0\nv 2 2 0\nv 0 2 0\nf 1 2 3 4\n"


class ObjTests(unittest.TestCase):
    def test_face_references_and_unused_vertices(self):
        text = SQUARE[:SQUARE.index("f ")] + (
            "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\n"
            "usemtl bronze\nf -4/1/1 -3/2/1 \\\n-2/3/1 -1/4/1 # quad\n"
            "v 999 999 999\n")
        obj = parse_obj(text)
        self.assertEqual(obj.faces[0].indices, [0, 1, 2, 3])
        mesh = convert(obj, radius=14)
        self.assertEqual(len(mesh.vertices), 4)
        self.assertEqual(mesh.vertices[0], (-10, 10, 0))
        self.assertEqual(mesh.materials, ["bronze"])
        self.assertEqual(len(mesh.triangles), 2)
        for form in ("1 2 3", "1/1 2/2 3/3", "1//1 2//1 3//1"):
            with self.subTest(form=form):
                self.assertEqual(parse_obj(SQUARE[:SQUARE.index("f ")] + f"f {form}\n")
                                 .faces[0].indices, [0, 1, 2])
        forward = parse_obj("f 1 2 3\nv 0 0 0\nv 2 0 0\nv 0 2 0\n")
        self.assertEqual(forward.faces[0].indices, [0, 1, 2])

    def test_concave_triangulation_and_winding(self):
        vertices = [(0., 0., 0.), (4., 0., 0.), (4., 4., 0.),
                    (2., 1., 0.), (0., 4., 0.)]
        for order in (list(range(5)), list(reversed(range(5)))):
            triangles = triangulate(vertices, order)
            self.assertEqual(len(triangles), 3)
            areas = []
            for a, b, c in triangles:
                p, q, r = vertices[a], vertices[b], vertices[c]
                areas.append((q[0] - p[0]) * (r[1] - p[1]) -
                             (q[1] - p[1]) * (r[0] - p[0]))
                cx, cy = (p[0] + q[0] + r[0]) / 3, (p[1] + q[1] + r[1]) / 3
                # The notch is bounded by y=4-1.5*x and y=1.5*x-2.
                self.assertLessEqual(cy, 4 - 1.5 * cx if cx <= 2 else 1.5 * cx - 2)
            self.assertTrue(all(a > 0 for a in areas) if order[0] == 0 else all(a < 0 for a in areas))
            self.assertEqual(abs(sum(areas)), 20)

    def test_axes_and_edge_adjacency(self):
        mesh = convert(parse_obj(SQUARE), radius=14)
        self.assertEqual(len(mesh.edges), 5)
        self.assertEqual(sum(e[3] == 0xFF for e in mesh.edges), 4)
        internal = [e for e in mesh.edges if e[3] != 0xFF]
        self.assertEqual(set(internal[0][2:]), {0, 1})
        for a, b, c in mesh.triangles:
            p, q, r = mesh.vertices[a], mesh.vertices[b], mesh.vertices[c]
            self.assertGreater((q[0] - p[0]) * (r[1] - p[1]) -
                               (q[1] - p[1]) * (r[0] - p[0]), 0)
        swapped = convert(parse_obj(SQUARE), radius=14, axes=parse_axes("z,y,x"))
        self.assertEqual(swapped.vertices[0], (0, -10, -10))
        with self.assertRaises(ObjError):
            parse_axes("x,x,z")

    def test_invalid_input_has_context(self):
        for text in ("v nan 0 0\nf 1 2 3", SQUARE.replace("f 1", "f 0"),
                     SQUARE.replace("f 1", "f -9"), SQUARE.replace("f 1", "f 9"),
                     SQUARE.replace("f 1", "f bad"), SQUARE.replace("f 1", "f 1/2/3/4"),
                     "l 1 2\n", SQUARE + "f 1 2 \\", "v 1 2 3 2\n"):
            with self.subTest(text=text), self.assertRaisesRegex(ObjError, "fixture.obj:"):
                parse_obj(text, "fixture.obj")
        bowtie = "v 0 0 0\nv 2 2 0\nv 0 2 0\nv 2 0 0\nf 1 2 3 4\n"
        with self.assertRaisesRegex(ObjError, "self-intersecting"):
            convert(parse_obj(bowtie))

    def test_face_normals_follow_transformed_winding(self):
        mesh = convert(parse_obj(SQUARE), radius=14)
        self.assertEqual(face_normals(mesh), [(0, 0, 127), (0, 0, 127)])
        mesh = convert(parse_obj(SQUARE), radius=14, axes=parse_axes("z,y,-x"))
        self.assertEqual(face_normals(mesh), [(127, 0, 0), (127, 0, 0)])
        diagonal = parse_obj("v 0 0 0\nv 1 1 0\nv 0 0 1\nf 1 2 3\n")
        self.assertEqual(face_normals(convert(diagonal)), [(90, 90, 0)])

    def test_topology_and_rounding_errors(self):
        vertices = "v 0 0 0\nv 2 0 0\nv 0 2 0\nv 0 0 2\nv 0 -2 0\n"
        with self.assertRaisesRegex(ObjError, "inconsistent winding"):
            convert(parse_obj(vertices + "f 1 2 3\nf 1 2 4\n"))
        with self.assertRaisesRegex(ObjError, "more than two faces"):
            convert(parse_obj(vertices + "f 1 2 3\nf 2 1 4\nf 1 2 5\n"))
        skinny = parse_obj("v 0 0 0\nv 100 0 0\nv 100 .1 0\nf 1 2 3\n")
        with self.assertRaisesRegex(ObjError, "larger --radius"):
            convert(skinny)
        self.assertEqual(len(convert(skinny, radius=1000).triangles), 1)

    def test_engine_limits(self):
        for n in (248, 249):
            text = "".join(f"v {math.cos(i * 2 * math.pi / n)} "
                           f"{math.sin(i * 2 * math.pi / n)} 0\n" for i in range(n))
            obj = parse_obj(text + "f " + " ".join(str(i + 1) for i in range(n)))
            if n == 248:
                self.assertEqual(len(convert(obj, radius=10000).vertices), 248)
            else:
                with self.assertRaisesRegex(ObjError, "248-vertex limit"):
                    convert(obj)
        text = "".join(f"v {x} {y} 0\n" for y in range(9) for x in range(17))
        for y in range(8):
            for x in range(16):
                if (x, y) != (15, 7):
                    a = y * 17 + x + 1
                    text += f"f {a} {a + 1} {a + 18} {a + 17}\n"
        self.assertEqual(len(convert(parse_obj(text)).triangles), 254)
        with self.assertRaisesRegex(ObjError, "254-face limit"):
            convert(parse_obj(text + "f 135 136 153\n"))

    def test_cli_failure_preserves_output(self):
        with tempfile.TemporaryDirectory() as d:
            source, output = Path(d) / "bad.obj", Path(d) / "mesh.inc"
            source.write_text(SQUARE.replace("f 1", "f 0"))
            output.write_text("keep me")
            result = subprocess.run([sys.executable, str(PROJECT / "tools/obj_to_asm.py"),
                                     str(source), str(output)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn("indices cannot be zero", result.stderr)
            self.assertEqual(output.read_text(), "keep me")

    def test_assembly_binary_layout(self):
        ca65 = shutil.which("ca65") or str(Path.home() / "cc65/bin/ca65")
        ld65 = shutil.which("ld65") or str(Path.home() / "cc65/bin/ld65")
        if not Path(ca65).is_file() or not Path(ld65).is_file():
            self.skipTest("ca65 and ld65 are needed for binary-layout validation")
        mesh = convert(parse_obj(SQUARE), radius=14)
        with tempfile.TemporaryDirectory() as d:
            source, obj, binary = (Path(d) / name for name in ("mesh.s", "mesh.o", "mesh.bin"))
            expected = bytearray()
            for axis in range(3):
                words = [struct.pack("<h", v[axis]) for v in mesh.vertices]
                expected.extend(w[0] for w in words)
                expected.extend(w[1] for w in words)
            expected.extend(i for tri in mesh.triangles for i in tri)
            expected.extend(i for edge in mesh.edges for i in edge)
            for normals in (False, True):
                with self.subTest(normals=normals):
                    source.write_text(assembly(mesh, "ship", normals=normals), encoding="ascii")
                    subprocess.run([ca65, "-o", str(obj), str(source)], check=True, capture_output=True)
                    subprocess.run([ld65, "-t", "none", "-o", str(binary), str(obj)],
                                   check=True, capture_output=True)
                    extra = bytearray()
                    if normals:
                        for axis in range(3):
                            words = [struct.pack("<h", v[axis]) for v in face_normals(mesh)]
                            extra.extend(w[0] for w in words)
                            extra.extend(w[1] for w in words)
                    self.assertEqual(binary.read_bytes(), bytes(expected + extra))
                    self.assertIn("SHIP_NVERT = 4", source.read_text())


def run():
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(ObjTests)
    return unittest.TextTestRunner().run(suite).wasSuccessful()


if __name__ == "__main__":
    unittest.main()

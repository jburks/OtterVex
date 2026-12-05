#!/usr/bin/env python3
"""Convert polygon OBJ geometry into ca65 mesh data for OtterVeX."""
from __future__ import annotations

import argparse
from dataclasses import dataclass, field
import math
from pathlib import Path
import re
import sys
from typing import List, Optional, Tuple

Vertex = Tuple[float, float, float]
IntVertex = Tuple[int, int, int]
Triangle = Tuple[int, int, int]
Edge = Tuple[int, int, int, int]
Axes = Tuple[Tuple[int, int], ...]
EPS = 1e-10


class ObjError(ValueError):
    pass


@dataclass
class Face:
    indices: List[int]
    line: int
    material: Optional[str]
    uv_indices: List[Optional[int]] = field(default_factory=list)


@dataclass
class Obj:
    vertices: List[Vertex]
    faces: List[Face]
    source: str
    libraries: List[str] = field(default_factory=list)
    uvs: List[Tuple[float, float]] = field(default_factory=list)


@dataclass
class Mesh:
    vertices: List[IntVertex]
    triangles: List[Triangle]
    edges: List[Edge]
    materials: List[str]
    polygons: int
    face_materials: List[Optional[str]] = field(default_factory=list)


def parse_mtl(text: str, source: str = "<MTL>", *, textures: Optional[dict] = None) -> dict:
    """Read diffuse RGB colors; other lighting and texture records are ignored."""
    colors = {}
    material = None
    for number, raw in enumerate(text.splitlines(), 1):
        fields = raw.partition("#")[0].split()
        if not fields:
            continue
        if fields[0] == "newmtl":
            if len(fields) < 2:
                raise ObjError(f"{source}:{number}: newmtl needs a name")
            material = " ".join(fields[1:])
            colors[material] = (0.8, 0.8, 0.8)
        elif fields[0] == "Kd":
            try:
                color = tuple(float(v) for v in fields[1:])
            except ValueError as exc:
                raise ObjError(f"{source}:{number}: invalid Kd") from exc
            if material is None or len(color) != 3 or any(
                    not math.isfinite(v) or not 0 <= v <= 1 for v in color):
                raise ObjError(f"{source}:{number}: Kd requires a material and three RGB values in 0..1")
            colors[material] = color
        elif fields[0] == "map_Kd" and textures is not None:
            if material is None or len(fields) < 2 or fields[1].startswith("-"):
                raise ObjError(f"{source}:{number}: map_Kd needs a material and a plain filename (no options)")
            textures[material] = Path(source).parent / " ".join(fields[1:])
    return colors


def parse_obj(text: str, source: str = "<OBJ>") -> Obj:
    vertices: List[Vertex] = []
    faces: List[Face] = []
    material = None
    libraries = []
    uvs = []
    pending = ""
    first_line = 0

    def fail(line: int, message: str) -> ObjError:
        return ObjError(f"{source}:{line}: {message}")

    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.partition("#")[0].rstrip()
        if not pending:
            first_line = number
        if line.endswith("\\"):
            pending += line[:-1] + " "
            continue
        fields = (pending + line).split()
        pending = ""
        if not fields:
            continue
        kind, values = fields[0], fields[1:]
        if kind in ("v", "vt", "vn"):
            allowed = {"v": (3, 4), "vt": (1, 2, 3), "vn": (3,)}[kind]
            if len(values) not in allowed:
                raise fail(first_line, f"invalid {kind} coordinate count")
            try:
                coords = [float(v) for v in values]
            except ValueError as exc:
                raise fail(first_line, f"invalid {kind} coordinates") from exc
            if not all(math.isfinite(v) for v in coords):
                raise fail(first_line, "coordinates must be finite")
            if kind == "v":
                if len(coords) == 4 and coords[3] != 1:
                    raise fail(first_line, "weighted vertices (w != 1) are not supported")
                vertices.append((coords[0], coords[1], coords[2]))
            elif kind == "vt":
                uvs.append((coords[0], coords[1] if len(coords) > 1 else 0.0))
        elif kind == "f":
            indices = []
            uv_indices = []
            for value in values:
                parts = value.split("/")
                if not 1 <= len(parts) <= 3 or not parts[0]:
                    raise fail(first_line, f"invalid face reference {value!r}")
                try:
                    refs = [int(p) for p in parts if p]
                except ValueError as exc:
                    raise fail(first_line, f"invalid face reference {value!r}") from exc
                if any(i == 0 for i in refs):
                    raise fail(first_line, "OBJ indices cannot be zero")
                index = refs[0]
                resolved = index - 1 if index > 0 else len(vertices) + index
                if resolved < 0:
                    raise fail(first_line, f"vertex index {index} is out of range")
                indices.append(resolved)
                uv = int(parts[1]) if len(parts) > 1 and parts[1] else None
                uv_indices.append(uv - 1 if uv is not None and uv > 0 else
                                  len(uvs) + uv if uv is not None else None)
            if len(indices) > 3 and indices[-1] == indices[0]:
                indices.pop()
                uv_indices.pop()
            if len(indices) < 3 or len(set(indices)) != len(indices):
                raise fail(first_line, "a face needs at least three distinct vertices")
            faces.append(Face(indices, first_line, material, uv_indices))
        elif kind == "usemtl":
            if not values:
                raise fail(first_line, "usemtl needs a material name")
            material = " ".join(values)
        elif kind == "mtllib":
            if not values:
                raise fail(first_line, "mtllib needs a filename")
            libraries.extend(values)
        elif kind not in ("o", "g", "s"):
            raise fail(first_line, f"unsupported OBJ record {kind!r}; polygon geometry only")
    if pending:
        raise fail(first_line, "unterminated line continuation")
    if not faces:
        raise ObjError(f"{source}: no polygon faces")
    for face in faces:
        if any(i >= len(vertices) for i in face.indices):
            raise fail(face.line, "vertex index is out of range")
    return Obj(vertices, faces, source, libraries, uvs)


def bake_texture_colors(obj: Obj, mesh: Mesh, colors: dict, textures: dict,
                        budget: int = 31) -> dict:
    """Sample triangle UV centroids, then share at most budget flat shade ramps."""
    if not 1 <= budget <= 31:
        raise ObjError("texture color budget must be in 1..31")
    try:
        from PIL import Image
    except ImportError as exc:
        raise ObjError("--texture-colors requires a working Pillow installation") from exc
    if not textures:
        raise ObjError("--texture-colors requires at least one map_Kd texture")
    missing = [name for name in mesh.materials if name not in colors]
    if missing:
        raise ObjError(f"undefined material(s): {', '.join(missing)}")
    images = {}
    samples = []
    for face in obj.faces:
        image = None
        if face.material in textures:
            path = textures[face.material]
            if path not in images:
                with Image.open(path) as source:
                    images[path] = source.convert("RGB")
            image = images[path]
            if (len(face.uv_indices) != len(face.indices) or
                    any(i is None or not 0 <= i < len(obj.uvs) for i in face.uv_indices)):
                raise ObjError(f"{obj.source}:{face.line}: texture colors require valid UV references")
        for tri in triangulate(obj.vertices, face.indices):
            if image is None:
                rgb = tuple(round(v * 255) for v in colors.get(face.material, (0.8, 0.8, 0.8)))
            else:
                uv = [obj.uvs[face.uv_indices[face.indices.index(i)]] for i in tri]
                u, v = (sum(p[k] for p in uv) / 3 for k in range(2))
                # OBJ's V axis points up; clamp UVs to the texture's border.
                x = min(image.width - 1, max(0, int(u * image.width)))
                y = min(image.height - 1, max(0, int((1 - v) * image.height)))
                rgb = image.getpixel((x, y))
            samples.append(rgb)
    strip = Image.new("RGB", (len(samples), 1))
    strip.putdata(samples)
    quantized = strip.quantize(colors=budget, method=0, dither=0).convert("RGB")
    palette = {}
    assignments = []
    for rgb in quantized.getdata():
        name = "texture_" + "_".join(map(str, rgb))
        palette[name] = tuple(v / 255 for v in rgb)
        assignments.append(name)
    mesh.face_materials = assignments
    mesh.materials = list(palette)
    return palette


def cross2(a: Tuple[float, float], b: Tuple[float, float],
           c: Tuple[float, float]) -> float:
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def segments_intersect(a: Tuple[float, float], b: Tuple[float, float],
                       c: Tuple[float, float], d: Tuple[float, float]) -> bool:
    ab_c, ab_d = cross2(a, b, c), cross2(a, b, d)
    cd_a, cd_b = cross2(c, d, a), cross2(c, d, b)
    if ((ab_c > EPS and ab_d < -EPS) or (ab_c < -EPS and ab_d > EPS)) and (
            (cd_a > EPS and cd_b < -EPS) or (cd_a < -EPS and cd_b > EPS)):
        return True
    for p, q, r, area in ((a, b, c, ab_c), (a, b, d, ab_d),
                           (c, d, a, cd_a), (c, d, b, cd_b)):
        if abs(area) <= EPS and all(min(p[k], q[k]) - EPS <= r[k] <= max(p[k], q[k]) + EPS
                                    for k in range(2)):
            return True
    return False


def triangulate(vertices: List[Vertex], indices: List[int]) -> List[Triangle]:
    points = [vertices[i] for i in indices]
    if len(set(points)) != len(points):
        raise ObjError("polygon repeats a vertex position")
    origin = points[0]
    extent = max(abs(p[k] - origin[k]) for p in points for k in range(3))
    if not math.isfinite(extent) or extent == 0:
        raise ObjError("degenerate polygon or unsupported coordinate range")
    local = [tuple((p[k] - origin[k]) / extent for k in range(3)) for p in points]
    normal = [
        sum((p[(k + 1) % 3] - q[(k + 1) % 3]) *
            (p[(k + 2) % 3] + q[(k + 2) % 3])
            for p, q in zip(local, local[1:] + local[:1]))
        for k in range(3)
    ]
    axis = max(range(3), key=lambda k: abs(normal[k]))
    if abs(normal[axis]) <= EPS:
        raise ObjError("degenerate or self-intersecting polygon")
    axes = [k for k in range(3) if k != axis]
    projected = [(p[axes[0]], p[axes[1]]) for p in local]
    n = len(projected)
    for i in range(n):
        for j in range(i + 1, n):
            if j == i + 1 or (i == 0 and j == n - 1):
                continue
            if segments_intersect(projected[i], projected[(i + 1) % n],
                                  projected[j], projected[(j + 1) % n]):
                raise ObjError("polygon is self-intersecting in its dominant-axis projection")
    area = sum(p[0] * q[1] - q[0] * p[1]
               for p, q in zip(projected, projected[1:] + projected[:1]))
    sign = 1 if area > 0 else -1
    remaining = list(range(n))
    triangles = []
    while len(remaining) > 3:
        for i, b in enumerate(remaining):
            a, c = remaining[i - 1], remaining[(i + 1) % len(remaining)]
            pa, pb, pc = projected[a], projected[b], projected[c]
            if sign * cross2(pa, pb, pc) <= EPS:
                continue
            if any(all(sign * v >= -EPS for v in (
                    cross2(pa, pb, projected[j]), cross2(pb, pc, projected[j]),
                    cross2(pc, pa, projected[j])))
                   for j in remaining if j not in (a, b, c)):
                continue
            triangles.append((indices[a], indices[b], indices[c]))
            del remaining[i]
            break
        else:
            raise ObjError("cannot triangulate polygon without degenerate triangles")
    a, b, c = remaining
    if sign * cross2(projected[a], projected[b], projected[c]) <= EPS:
        raise ObjError("polygon has a degenerate final triangle")
    triangles.append((indices[a], indices[b], indices[c]))
    return triangles


def parse_axes(value: str) -> Axes:
    parts = value.split(",")
    if len(parts) != 3 or any(not re.fullmatch(r"-?[xyz]", p) for p in parts):
        raise ObjError("axes must be three signed axes, for example x,-y,z")
    axes = tuple(("xyz".index(p[-1]), -1 if p.startswith("-") else 1) for p in parts)
    if len({axis for axis, _ in axes}) != 3:
        raise ObjError("axes must use x, y and z exactly once")
    return axes


def convert(obj: Obj, radius: int = 100, axes: Axes = ((0, 1), (1, -1), (2, 1)),
            *, feature_edges: Optional[float] = None) -> Mesh:
    if not 1 <= radius <= 32767:
        raise ObjError("radius must be in 1..32767")
    if (len(axes) != 3 or {axis for axis, _ in axes} != {0, 1, 2} or
            any(sign not in (-1, 1) for _, sign in axes)):
        raise ObjError("axes must be a signed permutation of x, y and z")
    used = sorted({i for face in obj.faces for i in face.indices})
    if len(used) > 248:
        raise ObjError(f"{obj.source}: {len(used)} referenced vertices exceed the 248-vertex limit")
    positions = [obj.vertices[i] for i in used]
    centre = tuple(min(p[k] for p in positions) / 2 + max(p[k] for p in positions) / 2
                   for k in range(3))
    distance = max(math.dist(p, centre) for p in positions)
    if not math.isfinite(distance) or distance == 0:
        raise ObjError(f"{obj.source}: degenerate mesh or unsupported coordinate range")
    vertices = [tuple(round((p[k] - centre[k]) / distance * radius) * sign
                      for k, sign in axes) for p in positions]
    remap = {old: new for new, old in enumerate(used)}
    inversions = sum(axes[i][0] > axes[j][0] for i in range(3) for j in range(i + 1, 3))
    determinant = (-1 if inversions % 2 else 1) * math.prod(sign for _, sign in axes)
    triangles: List[Triangle] = []
    face_materials = []
    lines = []
    for face in obj.faces:
        try:
            raw = triangulate(obj.vertices, face.indices)
        except ObjError as exc:
            raise ObjError(f"{obj.source}:{face.line}: {exc}") from exc
        for tri in raw:
            a, b, c = (remap[i] for i in tri)
            if determinant < 0:
                b, c = c, b
            p, q, r = vertices[a], vertices[b], vertices[c]
            u = tuple(q[k] - p[k] for k in range(3))
            v = tuple(r[k] - p[k] for k in range(3))
            if all(u[(k + 1) % 3] * v[(k + 2) % 3] == u[(k + 2) % 3] * v[(k + 1) % 3]
                   for k in range(3)):
                raise ObjError(f"{obj.source}:{face.line}: triangle collapses after integer rounding; "
                               "use a larger --radius")
            triangles.append((a, b, c))
            face_materials.append(face.material)
            lines.append(face.line)
    if len(triangles) > 254:
        raise ObjError(f"{obj.source}: {len(triangles)} triangles exceed the 254-face limit")
    edges: List[Edge] = []
    lookup = {}
    for f, tri in enumerate(triangles):
        for a, b in ((tri[0], tri[1]), (tri[1], tri[2]), (tri[2], tri[0])):
            key = (min(a, b), max(a, b))
            if key not in lookup:
                lookup[key] = len(edges)
                edges.append((a, b, f, 0xFF))
            else:
                i = lookup[key]
                ea, eb, first, second = edges[i]
                if second != 0xFF:
                    raise ObjError(f"{obj.source}:{lines[f]}: edge {key} has more than two faces")
                if (ea, eb) != (b, a):
                    raise ObjError(f"{obj.source}:{lines[f]}: inconsistent winding across edge {key}")
                edges[i] = (ea, eb, first, f)
    materials = list(dict.fromkeys(face.material for face in obj.faces if face.material is not None))
    mesh = Mesh(vertices, triangles, edges, materials, len(obj.faces), face_materials)
    if feature_edges is not None:
        if not math.isfinite(feature_edges) or not 0 <= feature_edges < 180:
            raise ObjError("feature edge angle must be finite and in 0..180 (exclusive)")
        normals = triangle_normals(mesh)
        threshold = math.cos(math.radians(feature_edges))
        mesh.edges = [
            e for e in edges if e[3] == 0xFF or
            sum(a * b for a, b in zip(normals[e[2]], normals[e[3]])) < threshold - EPS
        ]
    return mesh


def triangle_normals(mesh: Mesh) -> List[Vertex]:
    normals: List[Vertex] = []
    for a, b, c in mesh.triangles:
        p, q, r = mesh.vertices[a], mesh.vertices[b], mesh.vertices[c]
        ux, uy, uz = (q[k] - p[k] for k in range(3))
        vx, vy, vz = (r[k] - p[k] for k in range(3))
        n = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
        length = math.sqrt(sum(value * value for value in n))
        if length == 0:
            raise ObjError("cannot compute a normal for a degenerate triangle")
        normals.append(tuple(value / length for value in n))
    return normals


def face_normals(mesh: Mesh) -> List[IntVertex]:
    return [tuple(round(value * 127) for value in n) for n in triangle_normals(mesh)]


def assembly(mesh: Mesh, prefix: str = "obj", *, normals: bool = False,
             colors: Optional[dict] = None) -> str:
    if not re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]*", prefix):
        raise ObjError("prefix must be an ASCII assembly identifier")
    const = prefix.upper()
    out = ["; Generated by tools/obj_to_asm.py; " +
           ("geometry and flat material colors; no runtime textures." if colors is not None
            else "geometry only, no material colors or textures."),
           f"; {mesh.polygons} polygons: {len(mesh.vertices)} vertices, "
           f"{len(mesh.triangles)} triangles, {len(mesh.edges)} edges.",
           f"; {'Materials' if colors is not None else 'Ignored materials'}: "
           f"{', '.join(ascii(m) for m in mesh.materials) or '(none)'}.",
           f"{const}_NVERT = {len(mesh.vertices)}",
           f"{const}_NFACE = {len(mesh.triangles)}",
           f"{const}_NEDGE = {len(mesh.edges)}"]

    def emit_vectors(label: str, vertices: List[IntVertex]) -> None:
        out.append(f"{label}:")
        for axis in range(3):
            values = [v[axis] for v in vertices]
            for directive in (".lobytes", ".hibytes"):
                for i in range(0, len(values), 16):
                    out.append(f"        {directive} " + ", ".join(str(v) for v in values[i:i + 16]))

    emit_vectors(f"{prefix}_src", mesh.vertices)
    out.append(f"{prefix}_faces:")
    for i in range(0, len(mesh.triangles), 6):
        out.append("        .byte " + ",  ".join(",".join(map(str, t)) for t in mesh.triangles[i:i + 6]))
    out.append(f"{prefix}_edges:")
    for i in range(0, len(mesh.edges), 6):
        out.append("        .byte " + ",  ".join(f"{a},{b},${f0:02X},${f1:02X}"
                                               for a, b, f0, f1 in mesh.edges[i:i + 6]))
    if normals:
        emit_vectors(f"{prefix}_normals", face_normals(mesh))
    if colors is not None:
        missing = [name for name in mesh.materials if name not in colors]
        if missing:
            raise ObjError(f"undefined material(s): {', '.join(missing)}")
        materials = list(dict.fromkeys(mesh.face_materials))
        if len(materials) > 31:
            raise ObjError("8bpp lighting palette supports at most 31 materials (8 shades each)")
        out.append(f"{const}_NMATERIAL = {len(materials)}")
        out.append(f"{prefix}_face_material:")
        bases = [(materials.index(name) + 1) * 8 for name in mesh.face_materials]
        for i in range(0, len(bases), 16):
            out.append("        .byte " + ",".join(map(str, bases[i:i + 16])))
        out.append(f"{prefix}_material_palette:")
        out.append("        .byte " + ",".join("0" for _ in range(16)))
        for name in materials:
            rgb = colors[name] if name is not None else (0.8, 0.8, 0.8)
            for shade in range(8):
                r, g, b = (round(v * 15 * (0.5 + shade / 14)) for v in rgb)
                out.append(f"        .byte ${g * 16 + b:02X},${r:02X}")
        out.append(f"{prefix}_material_palette_end:")
    return "\n".join(out) + "\n"


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="polygon OBJ file")
    parser.add_argument("output", type=Path, help="ca65 assembly include")
    parser.add_argument("--prefix", default="obj", help="label prefix (default obj)")
    parser.add_argument("--radius", type=int, default=100, help="bounding radius in engine units (default 100)")
    parser.add_argument("--axes", default="x,-y,z", help="output axes (default x,-y,z, matching gen_teapot.py)")
    parser.add_argument("--normals", action="store_true", help="emit per-triangle unit normals for flat lighting")
    parser.add_argument("--feature-edges", type=float, metavar="DEGREES",
                        help="omit shared edges at or below this dihedral angle (0 <= angle < 180)")
    parser.add_argument("--materials", action="store_true", help="load mtllib diffuse colors and emit 8bpp shaded palette")
    parser.add_argument("--texture-colors", action="store_true",
                        help="sample map_Kd UV centroids into flat material colors (implies --materials)")
    parser.add_argument("--texture-color-budget", type=int, default=31,
                        help="maximum flat texture colors, 1..31 (default 31)")
    args = parser.parse_args(argv)
    try:
        if args.input.resolve() == args.output.resolve():
            raise ObjError("input and output must be different files")
        obj = parse_obj(args.input.read_text(encoding="utf-8-sig"), str(args.input))
        mesh = convert(obj, args.radius, parse_axes(args.axes), feature_edges=args.feature_edges)
        colors = None
        if args.materials or args.texture_colors:
            colors = {}
            textures = {}
            for library in obj.libraries:
                path = args.input.parent / library
                colors.update(parse_mtl(path.read_text(encoding="utf-8-sig"), str(path),
                                        textures=textures if args.texture_colors else None))
            if args.texture_colors:
                colors = bake_texture_colors(obj, mesh, colors, textures, args.texture_color_budget)
        text = (f"; Input: {ascii(args.input.name)}; radius={args.radius}; axes={args.axes}; "
                f"normals={args.normals}\n" + assembly(mesh, args.prefix, normals=args.normals, colors=colors))
        args.output.write_text(text, encoding="ascii")
    except (ObjError, OSError, UnicodeError) as exc:
        print(f"obj_to_asm: {exc}", file=sys.stderr)
        return 1
    print(f"{args.output}: {len(mesh.vertices)} vertices, {len(mesh.triangles)} triangles, "
          f"{len(mesh.edges)} edges ({sum(e[3] == 0xFF for e in mesh.edges)} boundary edges)")
    if mesh.materials and not (args.materials or args.texture_colors):
        print(f"obj_to_asm: geometry only; {len(mesh.materials)} materials ignored", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())

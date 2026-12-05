#!/usr/bin/env python3
"""Convert polygon OBJ geometry into ca65 mesh data for OtterVeX."""
from __future__ import annotations

import argparse
from dataclasses import dataclass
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


@dataclass
class Obj:
    vertices: List[Vertex]
    faces: List[Face]
    source: str


@dataclass
class Mesh:
    vertices: List[IntVertex]
    triangles: List[Triangle]
    edges: List[Edge]
    materials: List[str]
    polygons: int


def parse_obj(text: str, source: str = "<OBJ>") -> Obj:
    vertices: List[Vertex] = []
    faces: List[Face] = []
    material = None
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
        elif kind == "f":
            indices = []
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
            if len(indices) > 3 and indices[-1] == indices[0]:
                indices.pop()
            if len(indices) < 3 or len(set(indices)) != len(indices):
                raise fail(first_line, "a face needs at least three distinct vertices")
            faces.append(Face(indices, first_line, material))
        elif kind == "usemtl":
            if not values:
                raise fail(first_line, "usemtl needs a material name")
            material = " ".join(values)
        elif kind not in ("mtllib", "o", "g", "s"):
            raise fail(first_line, f"unsupported OBJ record {kind!r}; polygon geometry only")
    if pending:
        raise fail(first_line, "unterminated line continuation")
    if not faces:
        raise ObjError(f"{source}: no polygon faces")
    for face in faces:
        if any(i >= len(vertices) for i in face.indices):
            raise fail(face.line, "vertex index is out of range")
    return Obj(vertices, faces, source)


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


def convert(obj: Obj, radius: int = 100, axes: Axes = ((0, 1), (1, -1), (2, 1))) -> Mesh:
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
    return Mesh(vertices, triangles, edges, materials, len(obj.faces))


def face_normals(mesh: Mesh) -> List[IntVertex]:
    normals: List[IntVertex] = []
    for a, b, c in mesh.triangles:
        p, q, r = mesh.vertices[a], mesh.vertices[b], mesh.vertices[c]
        ux, uy, uz = (q[k] - p[k] for k in range(3))
        vx, vy, vz = (r[k] - p[k] for k in range(3))
        n = (uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
        length = math.sqrt(sum(value * value for value in n))
        if length == 0:
            raise ObjError("cannot compute a normal for a degenerate triangle")
        normals.append((round(n[0] * 127 / length), round(n[1] * 127 / length),
                        round(n[2] * 127 / length)))
    return normals


def assembly(mesh: Mesh, prefix: str = "obj", *, normals: bool = False) -> str:
    if not re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]*", prefix):
        raise ObjError("prefix must be an ASCII assembly identifier")
    const = prefix.upper()
    out = ["; Generated by tools/obj_to_asm.py; geometry only, no material colors or textures.",
           f"; {mesh.polygons} polygons: {len(mesh.vertices)} vertices, "
           f"{len(mesh.triangles)} triangles, {len(mesh.edges)} edges.",
           f"; Ignored materials: {', '.join(ascii(m) for m in mesh.materials) or '(none)'}.",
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
    return "\n".join(out) + "\n"


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path, help="polygon OBJ file")
    parser.add_argument("output", type=Path, help="ca65 assembly include")
    parser.add_argument("--prefix", default="obj", help="label prefix (default obj)")
    parser.add_argument("--radius", type=int, default=100, help="bounding radius in engine units (default 100)")
    parser.add_argument("--axes", default="x,-y,z", help="output axes (default x,-y,z, matching gen_teapot.py)")
    parser.add_argument("--normals", action="store_true", help="emit per-triangle unit normals for flat lighting")
    args = parser.parse_args(argv)
    try:
        if args.input.resolve() == args.output.resolve():
            raise ObjError("input and output must be different files")
        obj = parse_obj(args.input.read_text(encoding="utf-8-sig"), str(args.input))
        mesh = convert(obj, args.radius, parse_axes(args.axes))
        text = (f"; Input: {ascii(args.input.name)}; radius={args.radius}; axes={args.axes}; "
                f"normals={args.normals}\n" + assembly(mesh, args.prefix, normals=args.normals))
        args.output.write_text(text, encoding="ascii")
    except (ObjError, OSError, UnicodeError) as exc:
        print(f"obj_to_asm: {exc}", file=sys.stderr)
        return 1
    print(f"{args.output}: {len(mesh.vertices)} vertices, {len(mesh.triangles)} triangles, "
          f"{len(mesh.edges)} edges ({sum(e[3] == 0xFF for e in mesh.edges)} boundary edges)")
    if mesh.materials:
        print(f"obj_to_asm: geometry only; {len(mesh.materials)} materials ignored", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())

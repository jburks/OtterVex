"""8bpp bitmap pixels, erase/flip and full palette/window restoration."""
from pathlib import Path
import subprocess

from common import BUILD, COPY, COPYBUF, PAGES, PROJECT, Machine, Result, triangle_pixels


def read_vram(mc, address, size):
    data = bytearray()
    mc.m(COPY + 6, COPYBUF >> 8)
    for offset in range(0, size, 4096):
        count = min(4096, size - offset)
        mc._vram_ptr(address + offset)
        mc.m(PAGES, (count + 255) // 256)
        mc.call(COPY)
        data.extend(mc.g(COPYBUF + i) for i in range(count))
    return data


def run():
    subprocess.run(["make", "BUILD=build/indexed", "VEX_DEFINES=BPP=8",
                    "build/indexed/INDEXEDTEST.PRG"], cwd=PROJECT, check=True,
                   stdout=subprocess.DEVNULL)
    prg = str(Path(BUILD) / "indexed/INDEXEDTEST.PRG")
    mc = Machine(prg=prg, sym=prg.replace(".PRG", ".sym"), init=False)
    res = Result("8bpp indexed bitmap")
    before = bytes((i * 37 + 11) & 255 for i in range(512))
    mc._vram_ptr(0x1FA00)
    for b in before:
        mc.m(0x9F23, b)
    mc.m(0x9F25, 2)
    mc.m(0x9F2B, 7)
    mc.m(0x9F2C, 229)
    mc.call("vex_save_state")
    mc.call("vex_init_video")
    mc.m(0x9F25, 0)
    if mc.g(0x9F2D) != 7:
        res.fail("bitmap mode", ["layer 0 is not an 8bpp bitmap"])
    mc.m(0x9F25, 2)
    if (mc.g(0x9F2B), mc.g(0x9F2C)) != (60, 180):
        res.fail("vertical window", ["120 rows are not centered"])
    bases = []
    for color in (0x83, 0xE7):
        mc.call("vex_begin_frame")
        bases.append(mc.buffer_base())
        xs, ys = [3, 19, 70], [5, 109, 21]
        mc.set_triangle(xs, ys, color)
        mc.call("vex_draw_triangle")
        mc.call("vex_end_frame")
        pixels = triangle_pixels(xs, ys) or set()
        if not pixels:
            res.fail("triangle fixture", ["the test must exercise a visible front face"])
        data = read_vram(mc, mc.buffer_base(), 38400)
        wrong = [(x, y) for y in range(120) for x in range(180)
                 if data[y * 320 + x] != (color if (x, y) in pixels else 0)]
        if wrong:
            res.fail("triangle pixels", [f"{len(wrong)} mismatches; first {wrong[:3]}"])
        mc.call("vex_flip")
    if bases != [0xA000, 0]:
        res.fail("double buffer", [str(bases)])
    mc.call("vex_begin_frame")
    mc.set16("vex_lx0", 3)
    mc.set16("vex_lx1", 117)
    mc.m(mc.L["vex_ly0"], 50)
    mc.m(mc.L["vex_ly1"], 50)
    mc.m(mc.L["vex_lcolor"], 0xB2)
    mc.call("vex_draw_line")
    mc.call("vex_lines_flush")
    data = read_vram(mc, mc.buffer_base(), 38400)
    if any(data[y * 320 + x] != (0xB2 if y == 50 and 3 <= x <= 117 else 0)
           for y in range(120) for x in range(180)):
        res.fail("line and full erase", ["byte-per-pixel line or buffer reuse failed"])
    # The shade map contains actual 8bpp colors, not duplicated nibbles.
    from test_mesh import FACES, EDGES, SHADES, SHADE_MAP
    mc.call("vex_begin_frame")
    for i, (x, y) in enumerate(((-40, 0), (40, 0), (0, -40))):
        for name, value in (("vex_strip_x", x), ("vex_strip_y", y), ("vex_strip_z", 200)):
            mc.m(mc.L[name] + i, value)
            mc.m(mc.L[name + "h"] + i, value >> 8)
    for address, values in ((FACES, [0, 1, 2]), (EDGES, [0, 1, 0, 255]),
                            (SHADES, [2, 9, 0]), (SHADE_MAP, [0x80 + i for i in range(16)])):
        for i, value in enumerate(values):
            mc.m(address + i, value)
    for name, value in (("vex_mesh_faces", FACES), ("vex_mesh_edges", EDGES),
                        ("vex_mesh_ne", 1), ("vex_mesh_shade", SHADES),
                        ("vex_mesh_shade_map", SHADE_MAP)):
        mc.set16(name, value)
    mc.m(mc.L["vex_mesh_nv"], 3)
    mc.m(mc.L["vex_mesh_nf"], 1)
    mc.call("vex_draw_mesh_wire_shaded")
    data = read_vram(mc, mc.buffer_base(), 38400)
    if any(data[y * 320 + x] != (0x85 if y == 60 and 50 <= x <= 130 else 0)
           for y in range(120) for x in range(180)):
        res.fail("8bpp mesh shades", ["shade averaging or indexed line color failed"])
    for triangles, adjacent, color in (
            ([0, 1, 2, 0, 1, 2], [0, 1], 0x87),
            ([0, 1, 2, 0, 2, 1], [0, 1], 0x82),
            ([0, 2, 1, 0, 1, 2], [0, 1], 0x8D),
            ([0, 1, 2, 0, 2, 1], [0, 255], 0x82),
            ([0, 2, 1, 0, 1, 2], [255, 1], 0x8D)):
        mc.call("vex_begin_frame")
        for address, values in ((FACES, triangles), (EDGES, [0, 1, *adjacent]),
                                (SHADES, [2, 13]), (SHADE_MAP, [0x80 + i for i in range(16)])):
            for i, value in enumerate(values):
                mc.m(address + i, value)
        mc.m(SHADES + 255, 250)
        mc.m(mc.L["vex_mesh_nf"], 2)
        mc.set16("vex_mesh_face_shade", SHADES)
        mc.set16("vex_mesh_face_shade_map", SHADE_MAP)
        mc.call("vex_draw_mesh_wire_face_shaded")
        data = read_vram(mc, mc.buffer_base(), 38400)
        if any(data[y * 320 + x] != (color if y == 60 and 50 <= x <= 130 else 0)
               for y in range(120) for x in range(180)):
            res.fail("8bpp face shades", ["averaging, silhouette or boundary color failed"])
    mc.call("vex_begin_frame")
    mc.set16("vex_lx0", 3)
    mc.set16("vex_lx1", 117)
    mc.m(mc.L["vex_ly0"], 50)
    mc.m(mc.L["vex_ly1"], 50)
    mc.m(mc.L["vex_lcolor"], 0xB2)
    mc.call("vex_draw_line")
    mc.call("vex_lines_flush")
    mc.m(mc.L["vex_erase_mode"], 2)
    for name, value in (("vex_dirty_x0", 3), ("vex_dirty_x1", 117),
                        ("vex_dirty_y0", 50), ("vex_dirty_y1", 50)):
        mc.m(mc.L[name], value)
    mc.call("vex_end_frame")
    mc.call("vex_flip")
    mc.call("vex_begin_frame")
    mc.call("vex_end_frame")
    mc.call("vex_flip")
    mc.call("vex_begin_frame")
    if any(read_vram(mc, mc.buffer_base() + 50 * 320, 180)):
        res.fail("rectangle erase", ["8bpp rectangle groups must clear four pixels each"])
    if any(read_vram(mc, mc.buffer_base() + 120 * 320, 320)):
        res.fail("guard row", ["nonzero data after the reduced-height bitmap"])
    mc.call("vex_install_irq")
    mc.call("vex_restore_state")
    if read_vram(mc, 0x1FA00, 512) != before:
        res.fail("palette restore", ["all 256 palette entries must be restored"])
    mc.m(0x9F25, 2)
    if (mc.g(0x9F2B), mc.g(0x9F2C)) != (7, 229):
        res.fail("window restore", ["vertical limits were not restored"])
    return res.report("8bpp triangles/lines, two buffers, palette and vertical limits")

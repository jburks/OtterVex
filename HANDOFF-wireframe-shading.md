# Handoff: shaded wireframe meshes (intensity-only, one hue per mesh)

Written 2026-12-05 for the agent that implements this. Context: the wireframe renderer
(`vex_draw_mesh_wire`, `lib/src/mesh.inc`) draws every edge in one color (`vex_mesh_color`), so the
teapot and spaceship wireframes look flat. This file records the design decision and the recommended work.

## Decision (user, 2026-12-05)

- **One hue per mesh; only intensity varies.** Per-edge hue changes are not wanted.
- **The initial demo uses white/gray.** The 12-bit palette gives about 16 intensity levels for each of
  white, red, green, blue, yellow, magenta and cyan (R,G,B each 0..15 along the hue's diagonal, e.g. red = `(n,0,0)`).
  Other hues come later; design for a selectable hue but implement and demo gray first.
- **The core stays a renderer.** The library routine consumes caller-supplied shade data and knows nothing
  about lights, normals or materials. How shades are computed is policy that lives in the demo or a
  higher-level layer (see the CHECKPOINT.md backlog item "Lighting and shading in a higher-level 3D rendering API").
- Edge ownership: an edge belongs to two faces with different normals, so do not shade by a single face's
  ownership. The two ideas the user raised (edge midpoint depth; averaged edge normal) were assessed as below.

## Assessment of the options

1. **Per-edge color already works at the line level.** `vex_line_core` copies `vex_lcolor` into each line record's
   `col` field (`lib/src/line.inc`, `vex_line_lr<o>_col`), and the plotter draws each record in its own color
   (REDRAW erase replays in color 0). `vex_draw_mesh_wire` sets `vex_lcolor` once, before the edge loop
   (`mesh.inc`, `sta vex_lcolor`). Storing a new value before each `vex_line_core` / `vex_near_edge3` call
   should work, but **this is unverified in the mesh loop: write a test first**. Color is per line, not per pixel.
2. **Depth cue (edge midpoint distance): recommended first.** Cheap and needs no normals, so the teapot
   works as it is. Do not compute a per-edge midpoint. Compute one shade per *vertex* from its camera-space z
   (already in `vex_strip_z/zh` after `vex_transform`), then use the mean of the two endpoint shades for the edge.
   Map depth relative to the model's center depth and radius, not raw z: the spaceship spans only about
   z = 330 +/- 100, so a fixed 0..1023 mapping would use two or three levels.
3. **Averaged edge normal: do not store or rotate edge normals.** Shading is linear in the normal, so
   `(n0 + n1)/2 . L` equals `(I0 + I1)/2`: average the two faces' *intensities*. Rotating one normal per edge
   (~380 cycles x ~350 edges) is too expensive. Compute one intensity per face (rotate the light into object space once
   per frame, then one 3-term dot product per face, ~125-150 cycles on the VERA multiply-accumulate; about 30-35k for
   the teapot's 218 faces). **Silhouette rule:** where one face is back-facing, use only the front face's intensity
   (otherwise every outline dims). Boundary edges (`f1 = $FF`) use their one face.
4. **Feature-edge filtering in the converter: free at runtime, do it regardless.** The spaceship draws every quad
   diagonal added by triangulation (389 edges, many coplanar). Optionally drop edges whose two faces are
   coplanar within a tolerance (keep boundary edges). It reduces clutter and edge count, so it also speeds up rendering.
   Faces must stay (culling and lighting use them). Do not enable it by default for curved meshes like the teapot,
   where a dihedral threshold would drop most edges.
5. **Static per-face or per-edge colors from the asset: not now.** Materials stay on the backlog.

## Recommended implementation order

1. **Test per-edge color.** A host/emulator test that draws a small mesh with distinct colors per edge and checks
   each line's pixels (use the existing mesh test patterns in `tests/test_mesh.py`). Cover the all-front fast path,
   the near-plane cut path (`vex_near_edge3`) and the screen-clipped path (`vex_clip_line`).
2. **Add a shade hook to the mesh routine without changing today's behavior.** New optional input, e.g.
   `vex_mesh_shade` (a pointer; 0 = off, which must leave current programs byte-for-byte unchanged in output and
   not cost more than a few cycles). Suggested contract: a per-vertex array of shade indices `0..15`
   (same indexing as the vertex arrays), plus a 16-byte color map from shade index to the byte stored in `vex_lcolor`.
   The edge color = map[(shade[a] + shade[b]) >> 1]. In 4bpp `vex_lcolor` holds the index in both nibbles
   (`$77`), so the map does the nibble duplication and the averaging is done on the small index, not on the
   duplicated byte. Estimated cost is about 25 cycles per edge (roughly 9k for 350 edges): measure it.
   Put the shaded variant in its own module/object (follow `lib/src/vex.inc`'s module rules, `vex_globals.inc`
   `.global`s, `ottervex.inc` exports) so programs that do not use it do not link it.
   For the face-intensity variant add a per-face shade array and the silhouette rule above (the mesh loop already
   indexes `vex_mesh_mface` per edge face, so a parallel per-face shade table fits that pattern).
3. **Shade helpers outside the core renderer** (demo code or a separate optional module): `depth -> shade`
   per vertex, and later `face intensity`. Keep them out of `vex_draw_mesh_wire` and out of `vex_draw_triangle`.
4. **Palette.** The default 4bpp palette (`vex_video_palette` in `lib/src/video.inc`) is the tunnel gradient plus a few colors,
   so a shaded demo must program its own. Write it once after `vex_init_video` (not every frame; the filled spaceship's
   `set_shades` rewrites it each frame, which is wasteful). Index 0 is black and is the erase color, so no
   edge may use it. In 4bpp one hue ramp can use at most 15 visible levels, and the darkest 2-3 are nearly invisible on
   the black background, so plan on about 12 usable levels. Keep palette indices monotonic in intensity
   so averaging indices averages intensity. Palette bytes are `$GB, $0R`. Judge ramp brightness by viewing the
   GIF (VERA's DAC is linear, so low levels look very dark; consider a mild gamma). Blue is perceptually the darkest hue.
   Check whether `vex_save_state` / `vex_restore_state` cover every palette entry the demo changes
   (it saves 32 bytes, i.e. entries 0-15; the optional 8bpp mode needs checking separately).
5. **Converter:** add `--feature-edges DEGREES` (or similar) to `tools/obj_to_asm.py` (also consider `tools/`
   or `demos/asm/gen_teapot.py` for the teapot). Update `docs/obj-converter.md` and `tests/test_obj.py`.
6. **Demos:** a depth-cued gray teapot (`demos/asm/teapot.s`, behind an assemble-time define so the original stays
   as is) and a gray spaceship wireframe (`demos/asm/spaceship.s`). Phase 1 is depth cue only; face-intensity shading is phase 2.
   Add Makefile targets in the existing `run-/bench-/gif-` pattern.
7. **Docs:** README demo table, `docs/reference.md` (new inputs), `docs/performance.md` (measured costs),
   CHECKPOINT.md (add what was done; move the backlog item accordingly).

## Confirmed decision: both faces front-facing

When both faces of an edge are front-facing, the edge uses the **average** of their intensities (user confirmed
2026-12-05). The silhouette rule still applies: with one back-facing face, use only the front face's intensity.

## Constraints and pitfalls

- Use `../x16-emu-stable` through `X16EMU_DIR`; never `../x16-emulator`. **Never use `-warp`** for GIFs, screenshots
  or pixel checks. Build with `PATH="$HOME/cc65/bin:$PATH"`; the Makefile is `.NOTPARALLEL` and must stay serial.
- GIFs: use the `record_gif` macro and `tools/retime_gif.py`. Report FPS as `drawn frames / VSYNCs * 59.5238095`,
  not from GIF picture counts. The teapot is already near its budget (~29.6 fps, ~260k cycles), so report the
  measured frame-rate change.
- The repo has the 8bpp option (`BPP`), so the `vex_lcolor` byte layout differs there (check `lib/src/vex_config.inc`).
  Make the 4bpp path work first, and state clearly whether 8bpp is supported.
- Tests: add focused tests (pixel-exact per-edge colors; shade hook off = unchanged output; shaded model),
  then `make test TESTS='<names>'`. The full suite is long (~8+ minutes); run it before declaring the library
  change done. `make all` must still build with no external OBJ files.
- The worktree may contain other uncommitted work (Sputnik, 8bpp, `bitmagic/`, emulator notes). Do not revert or
  commit what you did not change. Do not commit unless asked.

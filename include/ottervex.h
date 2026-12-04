/* OtterVeX: vector and triangle drawing for the Commander X16 / OtterX (cc65).
 *
 * Link build/ottervex.lib with the linker configuration lib/c/cx16-ottervex.cfg,
 * and put the build directory (ottervex_config.h) on the include path:
 *
 *     cl65 -t cx16 -C lib/c/cx16-ottervex.cfg -I include -I build prog.c ottervex.lib
 *
 * A frame:
 *
 *     vex_init();
 *     for (;;) {
 *         vex_begin_frame();          erase what was drawn in this buffer
 *         ... draw ...
 *         vex_end_frame();
 *         elapsed = vex_wait_vsync(); wait for VSYNC and show the frame
 *     }
 *     vex_shutdown();
 *
 * Colours are palette indices in both nibbles (0xDD is colour 13). The screen is
 * VEX_SCREEN_W x VEX_SCREEN_H pixels, origin top left. Do not use conio, printf or
 * other KERNAL screen output between vex_begin_frame and vex_end_frame.
 */
#ifndef OTTERVEX_H
#define OTTERVEX_H

#include "ottervex_config.h"

/* --- Setup and frames --------------------------------------------------------- */

/* Errors returned by vex_set_vram, vex_init, vex_target_sprite and vex_sprite_set (0 = done) */
#define VEX_ERR_ALIGN   1               /* an address is not aligned as required */
#define VEX_ERR_RANGE   2               /* a region runs past VEX_VRAM_LIMIT (or beyond VRAM) */
#define VEX_ERR_OVERLAP 3               /* two regions overlap */
#define VEX_ERR_SIZE    4               /* a sprite size other than 32 or 64 */
#define VEX_BUF_SIZE    38400UL         /* bytes in a screen buffer */
#define VEX_VRAM_LIMIT  0x1F9C0UL       /* VERA's registers in VRAM start here */

/* The VRAM layout, before vex_init: the two screen buffers (2 KB aligned, VEX_BUF_SIZE
 * bytes each) and the multiplier scratch (256-byte aligned, 4 bytes), all ending at or
 * below VEX_VRAM_LIMIT and not overlapping. Defaults 0x00000, 0x0A000, 0x13600. Returns 0,
 * or a VEX_ERR_* code (the layout is then unchanged). */
unsigned char __fastcall__ vex_set_vram(unsigned long buf0, unsigned long buf1,
                                        unsigned long scratch);
unsigned char vex_init(void);           /* video, palette, VSYNC counter; call first.
                                           0, or a VEX_ERR_* code (the layout is unusable) */
void vex_shutdown(void);                /* restore the video state; call last */
void vex_begin_frame(void);             /* erase the last frame drawn in this buffer */
void vex_end_frame(void);               /* finish this frame's drawing */
unsigned char vex_wait_vsync(void);     /* sleep until VSYNC, show the frame drawn;
                                           returns the VSYNCs since the last call */
void vex_flip(void);                    /* show the frame drawn, without waiting */
void __fastcall__ vex_set_erase_mode(unsigned char mode);  /* VEX_ERASE_FILL (the
                                           default), VEX_ERASE_REDRAW, VEX_ERASE_RECT or
                                           VEX_ERASE_AUTO (clears only what the library saw
                                           drawn); any time, from the next vex_begin_frame */

/* With VEX_ERASE_RECT, vex_begin_frame clears only the rectangle that this buffer's
 * last frame said it drew in, instead of the whole window (about 32,000 cycles). Say what
 * the current frame draws in, any time before vex_end_frame: x0, y0 to x1, y1 inclusive,
 * in window pixels (x1 and y1 beyond the window are clamped; an empty rectangle clears
 * nothing). Everything drawn must lie inside it. Horizontally the clear runs from the
 * start of the 8-pixel group holding x0 to the end of the one holding x1. A frame that
 * does not say draws in the whole window (and clears all of it next time). */
void __fastcall__ vex_set_dirty_rect(unsigned char x0, unsigned char y0,
                                     unsigned char x1, unsigned char y1);

/* --- Lines -------------------------------------------------------------------- */

/* Both ends must be on the screen (or the sprite, when drawing into one). */
void __fastcall__ vex_line(int x0, unsigned char y0, int x1, unsigned char y1,
                           unsigned char color);

/* --- Triangles ---------------------------------------------------------------- */

/* Counter-clockwise on screen is front-facing; others draw nothing. */

/* Filled. All three vertices must be on the screen. */
void __fastcall__ vex_triangle(unsigned char x0, unsigned char y0,
                               unsigned char x1, unsigned char y1,
                               unsigned char x2, unsigned char y2,
                               unsigned char color);

/* Outline, clipped; vertices within +/-1023. */
void __fastcall__ vex_triangle_wire(int x0, int y0, int x1, int y1,
                                    int x2, int y2, unsigned char color);

/* --- Shapes (lists of vectors) -------------------------------------------------- */

/* Declare a shape with nv vertices and a path of np ops:
 *
 *     static const VEX_SHAPE(4, 8) box = {
 *         4, 60,                                  vertices, bounding radius
 *         { -40,-40,  40,-40,  40,40,  -40,40 },  x, y of each vertex
 *         { VEX_MOVE(0), 1, 2, 3, 0, VEX_MOVE(2), 0, VEX_END }   path
 *     };
 *
 * Vertex coordinates are within -127..127 (127 = 127 pixels at scale 127). The
 * bounding radius must be at least the largest distance of a vertex from the
 * origin, or the shape can be culled while still visible. The path starts with a
 * move; VEX_MOVE(i) moves to vertex i, a plain i draws a line to it. At most
 * VEX_MAX_SHAPE_VERTS vertices. The path length np includes VEX_END.
 */
#define VEX_SHAPE(nv, np) struct { unsigned char n, r; int v[2 * (nv)]; \
                                   unsigned char path[np]; }
#define VEX_MOVE(i) (0x80 | (i))
#define VEX_END 0xFF

/* Draw a shape centred at (x, y) (which may be off screen), rotated by angle (256 =
 * a full turn) and scaled (127 = 1.0), clipped. */
void __fastcall__ vex_shape(const void *shape, int x, int y, unsigned char angle,
                            unsigned char scale, unsigned char color);

/* --- Triangle strips ---------------------------------------------------------- */

/* Strips, 3D strips and meshes take their vertices from these arrays, one entry per
 * vertex (VEX_MAX_VERTS in all; strips use at most VEX_MAX_STRIP). Set a vertex with
 * vex_vertex2 or vex_vertex3, or write the low and high bytes yourself. Negative or
 * large coordinates need the high bytes (xh, yh, zh) as well as the low bytes.
 */
extern unsigned char vex_strip_x[], vex_strip_xh[];
extern unsigned char vex_strip_y[], vex_strip_yh[];
extern unsigned char vex_strip_z[], vex_strip_zh[];

void __fastcall__ vex_vertex2(unsigned char i, int x, int y);
void __fastcall__ vex_vertex3(unsigned char i, int x, int y, int z);

/* Triangle i of a strip is vertices i, i+1, i+2; odd triangles swap the first two,
 * so a strip whose first triangle is counter-clockwise on screen is front-facing
 * throughout. n vertices, at least 3. */

/* Filled; each drawn triangle's vertices must be on the screen. */
void __fastcall__ vex_strip(unsigned char n, unsigned char color);
/* Wireframe of the front-facing triangles, each edge once, clipped (+/-1023). */
void __fastcall__ vex_strip_wire(unsigned char n, unsigned char color);

/* --- 3D wireframes -------------------------------------------------------------- */

/* Vertices are in camera space: z is the depth ahead of the camera, x and y within
 * +/-1023, VEX_Z_NEAR <= z < VEX_PROJ_SIZE for anything visible (vertices behind the
 * near plane are cut). Perspective wireframe of a strip (vertices in vex_strip_*): */
void __fastcall__ vex_strip3d_wire(unsigned char n, unsigned char color);

/* A whole indexed mesh in one pass: vertices projected once, faces culled once,
 * each edge drawn once if either adjacent face faces front. The vertices are in
 * vex_strip_x/y/z. faces: 3 vertex indices per face, counter-clockwise seen from
 * outside; edges: 4 bytes each, a, b, f0, f1 (vertex indices, and the faces on the
 * two sides, or 0xFF for none). List each edge once. */
struct vex_mesh {
    unsigned char nv;                   /* vertices, at most VEX_MAX_VERTS */
    unsigned char nf;                   /* faces, at most VEX_MAX_FACES */
    unsigned int ne;                    /* edges */
    const unsigned char *faces;
    const unsigned char *edges;
};
void __fastcall__ vex_mesh_wire(const struct vex_mesh *mesh, unsigned char color);

/* --- Transforming vertices ------------------------------------------------------ */

/* Rotate, scale and move a whole list of vertices with the VERA multiplier (about 380
 * cycles per vertex, against about 1,150 for the same rotation done in C or with
 * vex_smul7): out = (M v) >> 8 + t for every vertex v = (x, y, z), rounded down. M is a
 * 3x3 matrix in 8.8 fixed point (256 is 1.0), row-major in vex_xf_m: x' = m[0] x +
 * m[1] y + m[2] z, y' = m[3..5], z' = m[6..8]. The results must fit 16 bits. */
extern int vex_xf_m[9];

/* Set the matrix to yaw (about the vertical axis) then pitch (256 = a full turn):
 *   x1 = x cos a + z sin a, z1 = z cos a - x sin a,
 *   y2 = y cos b - z1 sin b, z2 = y sin b + z1 cos b. */
void __fastcall__ vex_rotate(unsigned char yaw, unsigned char pitch);

/* The translation added to every transformed vertex. */
void __fastcall__ vex_translate(int x, int y, int z);

/* Transform n vertices (1 to VEX_MAX_VERTS). The source is six arrays of n bytes one
 * after the other: x low, x high, y low, y high, z low, z high (16-bit signed). vex_transform
 * writes vex_strip_x ... vex_strip_zh, ready for vex_strip3d_wire or vex_mesh_wire;
 * vex_transform_to writes six arrays of n bytes whose addresses are in dst, in the same order. */
void __fastcall__ vex_transform(const unsigned char *src, unsigned char n);

void __fastcall__ vex_transform_to(const unsigned char *src, unsigned char n,
                                   unsigned char *const dst[6]);

/* --- Drawing into sprites ------------------------------------------------------- */

/* Draw into a 4bpp sprite image of 32x32 or 64x64 pixels at VRAM address addr (32-byte
 * aligned: VERA shows sprite images only from 32-byte boundaries) instead of the screen: coordinates are 0..size-1, everything clips to the
 * sprite, and colour 0 is transparent. Sprite drawing is plotted at once and is not
 * erased by vex_begin_frame, so call vex_clear_target before redrawing. The screen's
 * own drawing is not disturbed, so this can be done at any point of a frame. Showing
 * the sprite (attributes, tearing) is up to the program. Returns 0, or a VEX_ERR_* code
 * (the target is then unchanged): the image must be 32-byte aligned, size 32 or 64, end
 * at or below VEX_VRAM_LIMIT and not overlap the screen buffers or the scratch. */
unsigned char __fastcall__ vex_target_sprite(unsigned long addr, unsigned char size);
void vex_target_screen(void);           /* back to the screen (the default) */
void vex_clear_target(void);            /* blank the sprite, or the screen's window */

/* Show sprite n (1-127; sprite 0 is the KERNAL's mouse pointer) with its image at
 * VRAM address `image` (as given to vex_target_sprite; 32-byte aligned), 32 or 64 pixels
 * square, top
 * left at (x, y) in screen coordinates, in front of both layers, palette offset 0.
 * Turns sprites on. Call it just after vex_wait_vsync, so that the sprite changes
 * between frames: drawing into one image while showing another and switching with
 * this avoids tearing. VERA's FX mode is turned off here (the library turns it on
 * again for each frame); if you write VRAM yourself, do the same. Returns 0, or (showing
 * nothing) VEX_ERR_ALIGN, VEX_ERR_RANGE (beyond 17 bits) or VEX_ERR_SIZE. */
unsigned char __fastcall__ vex_sprite_set(unsigned char n, unsigned long image,
                                 unsigned char size, int x, int y);
void __fastcall__ vex_sprite_hide(unsigned char n);

/* --- Arithmetic and tables ------------------------------------------------------ */

/* (a * b) >> 7, signed: scaling by a factor where 127 is 1.0. */
signed char __fastcall__ vex_smul7(signed char a, signed char b);

/* 127 * sin(2 pi a / 256) for a = 0..255; cosine is vex_sintab[(a + 64) & 255]. */
extern const signed char vex_sintab[256];

/* The VSYNC counter, incremented by the interrupt (wraps at 256). */
extern volatile unsigned char vex_frames;
#pragma zpsym ("vex_frames")        /* (it is in the zero page) */

#endif

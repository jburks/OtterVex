/* Wireframe icosahedron in C: a regular icosahedron (12 vertices, 20 faces) tumbling in
 * 3D, on a path that swoops in close beside the camera, so that its near part crosses
 * the near plane. The same as demos/asm/icosa.s: each frame vex_transform rotates the vertices
 * about the vertical axis (yaw) and then the horizontal one (pitch) and places them in
 * front of the camera, and they are drawn as five triangle strips (vex_strip3d_wire does the
 * perspective, back-face culling and clipping). The faces are counter-clockwise as seen
 * from outside, so for a convex solid, culling hides exactly the far side.
 * Press any key to exit. */
#include "demo.h"

#define NVERT 12
#define NSTRIP 5
#define STRIPLEN 6

/* Circumradius 80: vertex 0 = top, 1-5 = upper ring (angles 0, 72, 144...), 6-10 =
 * lower ring (36, 108, 180...), 11 = bottom. x right, y down, z into the screen. */
static const signed char vx[NVERT] = {   0,  72,  22, -58, -58,  22,  58, -22, -72, -22,  58,   0 };
static const signed char vy[NVERT] = { -80, -36, -36, -36, -36, -36,  36,  36,  36,  36,  36,  80 };
static const signed char vz[NVERT] = {   0,   0,  68,  42, -42, -68,  42,  68,   0, -68, -42,   0 };

/* Phase accumulators (yaw, pitch, path), 256 per turn in the high byte, and their
 * rates per VSYNC. */
static unsigned int acc[3];
static const unsigned int rate[3] = { 0x0123, 0x00B7, 0x0071 };

/* The vertices as vex_transform wants them: six arrays, x, y, z, low bytes then high
 * bytes (built once from the tables above), and the six arrays it writes: the vertices
 * in camera space. */
static unsigned char src[6 * NVERT];
static unsigned char camx[NVERT], camxh[NVERT], camy[NVERT], camyh[NVERT], camz[NVERT], camzh[NVERT];
static unsigned char *const dst[6] = { camx, camxh, camy, camyh, camz, camzh };

#define SIN(a) vex_sintab[(unsigned char)(a)]
#define COS(a) vex_sintab[(unsigned char)((a) + 64)]

static void animate(unsigned char elapsed)
{
    unsigned char i;
    while (elapsed--) {
        for (i = 0; i < 3; ++i) {
            acc[i] += rate[i];
        }
    }
}

static void draw_scene(void)
{
    unsigned char yaw = acc[0] >> 8, pitch = acc[1] >> 8, path = acc[2] >> 8;
    signed char cp = COS(path);
    int dist, xoff;
    unsigned char s, i;

    vex_set_erase_mode(VEX_ERASE_AUTO);             /* clear only what was drawn (tracked) */

    /* The path: dist = 262 + 168 cos p, xoff = 30 - 30 cos p, so the solid is centred
     * when far and passes 60 to the side when closest. */
    dist = 262 + 2 * (int)vex_smul7(cp, 84);
    xoff = (signed char)(30 - vex_smul7(cp, 30));

    /* Rotate every vertex (yaw, then pitch) and place it in camera space, with the
     * VERA multiplier: camera = rotated + (xoff, 0, dist). */
    vex_rotate(yaw, pitch);
    vex_translate(xoff, 0, dist);
    vex_transform_to(src, NVERT, dst);

    /* Strip s, top to bottom: top, upper[s], upper[s+1], lower[s], lower[s+1], bottom -
     * its top cap, upper belt, lower belt and bottom cap faces. */
    for (s = 0; s < NSTRIP; ++s) {
        unsigned char n = (s + 1) % 5;
        unsigned char v[STRIPLEN];
        v[0] = 0;
        v[1] = 1 + s;
        v[2] = 1 + n;
        v[3] = 6 + s;
        v[4] = 6 + n;
        v[5] = 11;
        for (i = 0; i < STRIPLEN; ++i) {
            vex_vertex3(i, camx[v[i]] | camxh[v[i]] << 8, camy[v[i]] | camyh[v[i]] << 8,
                        camz[v[i]] | camzh[v[i]] << 8);
        }
        vex_strip3d_wire(STRIPLEN, 0x77);
    }
}

int main(void)
{
    unsigned char elapsed;

    unsigned char k;

    for (k = 0; k < NVERT; ++k) {                   /* the source arrays: 16-bit values */
        src[k] = vx[k];
        src[NVERT + k] = vx[k] < 0 ? 0xFF : 0;
        src[2 * NVERT + k] = vy[k];
        src[3 * NVERT + k] = vy[k] < 0 ? 0xFF : 0;
        src[4 * NVERT + k] = vz[k];
        src[5 * NVERT + k] = vz[k] < 0 ? 0xFF : 0;
    }
    vex_init();
    DEMO_RESTART();
    do {
        vex_begin_frame();
        draw_scene();
        vex_end_frame();
        DEMO_SAMPLE();
        elapsed = DEMO_WAIT();
        DEMO_RESTART();
        DEMO_COUNT(elapsed);
        animate(elapsed);
    } while (!DEMO_DONE());
    vex_shutdown();
    demo_report();
    return 0;
}

/* Wireframe icosahedron in C: a regular icosahedron (12 vertices, 20 faces) tumbling in
 * 3D, on a path that swoops in close beside the camera, so that its near part crosses
 * the near plane. The same arithmetic as demos/asm/icosa.s: each frame the vertices are
 * rotated about the vertical axis (yaw) and then the horizontal one (pitch), placed in
 * front of the camera, and drawn as five triangle strips (vex_strip3d_wire does the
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

static int camx[NVERT], camy[NVERT], camz[NVERT];   /* vertices in camera space */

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
    signed char sa = SIN(yaw), ca = COS(yaw), sb = SIN(pitch), cb = COS(pitch);
    signed char cp = COS(path);
    signed char t1, x1, z1, y2, z2;
    int dist, xoff;
    unsigned char k, s, i;

    /* The path: dist = 262 + 168 cos p, xoff = 30 - 30 cos p, so the solid is centred
     * when far and passes 60 to the side when closest. */
    dist = 262 + 2 * (int)vex_smul7(cp, 84);
    xoff = (signed char)(30 - vex_smul7(cp, 30));

    /* Rotate each vertex and place it in camera space:
     *   yaw:   x1 = x cos a + z sin a,    z1 = z cos a - x sin a
     *   pitch: y2 = y cos b - z1 sin b,   z2 = y sin b + z1 cos b
     *   camera = (x1 + xoff, y2, z2 + dist) */
    for (k = 0; k < NVERT; ++k) {
        t1 = vex_smul7(vx[k], ca);
        x1 = vex_smul7(vz[k], sa) + t1;
        t1 = vex_smul7(vz[k], ca);
        z1 = t1 - vex_smul7(vx[k], sa);
        t1 = vex_smul7(vy[k], cb);
        y2 = t1 - vex_smul7(z1, sb);
        t1 = vex_smul7(vy[k], sb);
        z2 = vex_smul7(z1, cb) + t1;
        camx[k] = x1 + xoff;
        camy[k] = y2;
        camz[k] = z2 + dist;
    }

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
            vex_vertex3(i, camx[v[i]], camy[v[i]], camz[v[i]]);
        }
        vex_strip3d_wire(STRIPLEN, 0x77);
    }
}

int main(void)
{
    unsigned char elapsed;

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

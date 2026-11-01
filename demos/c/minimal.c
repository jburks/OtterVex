/* The minimal program in C: one of each basic primitive. A line, a filled triangle,
 * a wireframe triangle, and a spinning 2D shape. The same scene as demos/asm/minimal.s.
 * Press any key to exit. */
#include "demo.h"

static const VEX_SHAPE(4, 8) box = {
    4, 60,                                      /* vertices, bounding radius (>= 40 * sqrt 2) */
    { -40, -40,  40, -40,  40, 40,  -40, 40 },
    { VEX_MOVE(0), 1, 2, 3, 0,                  /* a square ... */
      VEX_MOVE(2), 0, VEX_END }                 /* ... and its diagonal */
};

int main(void)
{
    unsigned char angle = 0;                    /* 256 = a full turn */
    unsigned char elapsed;

    vex_init();
    DEMO_RESTART();
    do {
        vex_begin_frame();

        vex_line(10, 10, 170, 40, 0xDD);                    /* white */
        vex_triangle(90, 60, 50, 110, 130, 110, 0x99);      /* red, filled */
        vex_triangle_wire(90, 120, 50, 170, 130, 170, 0xAA);/* green, outline */
        vex_shape(&box, 90, 190, angle, 127, 0xCC);         /* orange; scale 127 = 1.0 */

        vex_end_frame();
        DEMO_SAMPLE();
        elapsed = DEMO_WAIT();                  /* VSYNCs since the last frame */
        DEMO_RESTART();
        DEMO_COUNT(elapsed);
        angle += 2 * elapsed;
    } while (!DEMO_DONE());
    vex_shutdown();
    demo_report();
    return 0;
}

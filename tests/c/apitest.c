/* C API test program: draws one scenario per call of main(), chosen by the test
 * harness through `scenario`, so the harness can compare each against the assembly
 * library driven directly (tests/test_c_api.py). `results` holds values the harness
 * checks that are not pixels. Not a demo. */
#include "ctest_data.h"

unsigned char scenario = 255;               /* (initialised data: start-up does not clear it) */
signed char results[8];
int wide[4];                                    /* vex_smul7 results widened to int */
static unsigned char inited;

#define SPR64 0x14000UL
#define SPR32 0x15000UL

static void strip_2d(const int *p, unsigned char n)
{
    unsigned char i;
    for (i = 0; i < n; ++i) {
        vex_vertex2(i, p[2 * i], p[2 * i + 1]);
    }
}

static void strip_3d_pts(const int *p, unsigned char n)
{
    unsigned char i;
    for (i = 0; i < n; ++i) {
        vex_vertex3(i, p[3 * i], p[3 * i + 1], p[3 * i + 2]);
    }
}

static const struct vex_mesh cube = { CUBE_NV, CUBE_NF, CUBE_NE, cube_faces, cube_edges };

static void draw(void)
{
    switch (scenario) {
    case 0:                                     /* lines */
        vex_line(0, 0, 179, 239, 0xDD);
        vex_line(179, 0, 0, 239, 0x99);
        vex_line(10, 120, 170, 120, 0xAA);
        vex_line(90, 5, 90, 235, 0xBB);
        vex_line(5, 5, 5, 5, 0xCC);
        vex_line(100, 30, 20, 31, 0x77);
        break;
    case 1:                                     /* filled triangles */
        vex_triangle(90, 20, 20, 110, 160, 100, 0x99);
        vex_triangle(30, 130, 30, 230, 150, 200, 0xAA);
        vex_triangle(100, 140, 170, 140, 140, 190, 0xCC);   /* clockwise: nothing */
        break;
    case 2:                                     /* wireframe triangles */
        vex_triangle_wire(90, 20, 20, 110, 160, 100, 0x99);
        vex_triangle_wire(-50, 120, 90, 300, 250, 100, 0xAA);
        vex_triangle_wire(100, 140, 170, 140, 140, 190, 0xCC);
        break;
    case 3:                                     /* shapes */
        vex_shape(&box, 90, 120, 37, 100, 0xDD);
        vex_shape(&arrow, 10, 10, 200, 127, 0xAA);
        vex_shape(&box, -300, 50, 0, 127, 0xCC);
        vex_shape(&arrow, 150, 200, 0, 60, 0x99);
        break;
    case 4:                                     /* filled strip */
        strip_2d(strip_filled, STRIP_FILLED_N);
        vex_strip(STRIP_FILLED_N, 0xBB);
        break;
    case 5:                                     /* wireframe strip */
        strip_2d(strip_wire, STRIP_WIRE_N);
        vex_strip_wire(STRIP_WIRE_N, 0xDD);
        break;
    case 6:                                     /* 3D strip */
        strip_3d_pts(strip_3d, STRIP_3D_N);
        vex_strip3d_wire(STRIP_3D_N, 0xEE);
        break;
    case 7:                                     /* mesh */
        strip_3d_pts(cube_v, CUBE_NV);
        vex_mesh_wire(&cube, 0xDD);
        break;
    case 8:                                     /* sprites, and the screen around them */
        vex_line(0, 0, 100, 100, 0x55);
        vex_target_sprite(SPR64, 64);
        vex_clear_target();
        vex_shape(&box, 32, 32, 20, 70, 0xCC);
        vex_triangle(5, 5, 5, 58, 40, 30, 0x99);
        vex_line(0, 0, 63, 0, 0xEE);
        vex_target_sprite(SPR32, 32);
        vex_clear_target();
        vex_triangle(16, 2, 2, 29, 29, 29, 0xAA);
        vex_shape(&arrow, 16, 16, 64, 40, 0xDD);
        vex_target_screen();
        vex_line(179, 0, 100, 100, 0x66);
        break;
    case 9:                                     /* redraw erase mode: a frame to erase */
        vex_set_erase_mode(VEX_ERASE_REDRAW);
        vex_line(0, 0, 179, 100, 0xDD);
        vex_triangle(90, 20, 20, 110, 160, 100, 0x99);
        break;
    case 10:                                    /* ... and the next frame erases it */
        vex_line(0, 239, 179, 150, 0xAA);
        break;
    case 11:                                    /* back to fill erase mode */
        vex_set_erase_mode(VEX_ERASE_FILL);
        vex_line(0, 100, 179, 100, 0xDD);
        break;
    case 12:                                    /* arithmetic: results[] */
        results[0] = vex_smul7(127, 127);
        results[1] = vex_smul7(-100, 100);
        results[2] = vex_smul7(50, -127);
        results[3] = vex_smul7(-128, -128);
        results[4] = vex_sintab[0];
        results[5] = vex_sintab[64];
        results[6] = vex_sintab[192];
        results[7] = vex_sintab[37];
        wide[0] = vex_smul7(-100, 100);
        wide[1] = vex_smul7(127, 127);
        wide[2] = 2 * (int)vex_smul7(50, -127);
        wide[3] = vex_sintab[192];
        break;
    }
}

int main(void)
{
    if (!inited) {
        vex_init();
        inited = 1;
    }
    vex_begin_frame();
    draw();
    vex_end_frame();
    vex_flip();
    if (scenario == 255) {
        vex_shutdown();                         /* the IRQ handler must not outlive crt0's exit */
    }
    return 0;
}

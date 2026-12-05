/* C API test program: draws one scenario per call of main(), chosen by the test
 * harness through `scenario`, so the harness can compare each against the assembly
 * library driven directly (tests/test_c_api.py). `results` holds values the harness
 * checks that are not pixels. Not a demo. */
#include "ctest_data.h"

unsigned char scenario = 255;               /* (initialised data: start-up does not clear it) */
signed char results[8];
int wide[4];                                    /* vex_smul7 results widened to int */
unsigned char errs[14];                         /* scenario 19: the checking wrappers' results */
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

/* The cube's vertices about its centre, as vex_transform wants them (six arrays) */
static unsigned char src[6 * CUBE_NV];
static unsigned char dx[CUBE_NV], dxh[CUBE_NV], dy[CUBE_NV], dyh[CUBE_NV], dz[CUBE_NV], dzh[CUBE_NV];
static unsigned char *const dst[6] = { dx, dxh, dy, dyh, dz, dzh };
int matrix[9];                                  /* vex_xf_m after vex_rotate */

static void cube_source(void)
{
    unsigned char k;
    int x, y, z;
    for (k = 0; k < CUBE_NV; ++k) {
        x = cube_v[3 * k];
        y = cube_v[3 * k + 1];
        z = cube_v[3 * k + 2] - 420;
        src[k] = x;
        src[CUBE_NV + k] = x >> 8;
        src[2 * CUBE_NV + k] = y;
        src[3 * CUBE_NV + k] = y >> 8;
        src[4 * CUBE_NV + k] = z;
        src[5 * CUBE_NV + k] = z >> 8;
    }
}

static const struct vex_mesh cube = { CUBE_NV, CUBE_NF, CUBE_NE, cube_faces, cube_edges };

static void draw(void)
{
    unsigned char k;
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
        vex_triangle(-50, -20, 30, 280, 300, 40, 0x55);
        vex_triangle(300, 40, 30, 280, -50, -20, 0xEE);   /* reversed: nothing */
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
    case 13:                                    /* transform into the strip arrays, then a mesh */
        cube_source();
        vex_rotate(20, 9);
        vex_translate(10, -5, 420);
        vex_transform(src, CUBE_NV);
        vex_mesh_wire(&cube, 0xDD);
        break;
    case 14:                                    /* transform into other arrays, copied to the mesh */
        cube_source();
        vex_rotate(200, 100);
        for (k = 0; k < 9; ++k) {
            matrix[k] = vex_xf_m[k];
        }
        vex_translate(-20, 8, 400);
        vex_transform_to(src, CUBE_NV, dst);
        for (k = 0; k < CUBE_NV; ++k) {
            vex_vertex3(k, dx[k] | dxh[k] << 8, dy[k] | dyh[k] << 8, dz[k] | dzh[k] << 8);
        }
        vex_mesh_wire(&cube, 0xBB);
        break;
    case 15:                                    /* rectangle erase: this frame's rectangle */
        vex_set_erase_mode(VEX_ERASE_RECT);
        vex_set_dirty_rect(20, 30, 100, 90);
        vex_line(20, 30, 100, 90, 0xDD);
        break;
    case 16:                                    /* ... another, in the other buffer */
        vex_set_dirty_rect(5, 100, 60, 200);
        vex_line(5, 100, 60, 200, 0xAA);
        vex_line(5, 200, 60, 100, 0x99);
        break;
    case 17:                                    /* ... the first buffer erases frame 15's rectangle */
        vex_set_dirty_rect(70, 10, 150, 20);
        vex_line(70, 10, 150, 20, 0xCC);
        break;
    case 18:                                    /* ... and back to filling */
        vex_set_erase_mode(VEX_ERASE_FILL);
        vex_line(0, 239, 100, 0, 0x88);
        break;
    case 19:                                    /* address checks: errs[] (draws nothing) */
        errs[0] = vex_set_vram(0x00100UL, 0x0A000UL, 0x13600UL);      /* refused: the layout stays */
        errs[1] = vex_set_vram(0x00000UL, 0x09000UL, 0x13600UL);
        errs[2] = vex_set_vram(0x00000UL, 0x0A000UL, 0x1FA00UL);
        errs[3] = vex_set_vram(0x1000000UL, 0x0A000UL, 0x13600UL);
        errs[4] = vex_set_vram(0x00000UL, 0x0A000UL, 0x13600UL);      /* (the layout in use) */
        errs[5] = vex_target_sprite(0x14010UL, 32);
        errs[6] = vex_target_sprite(SPR32, 48);
        errs[7] = vex_target_sprite(0x09400UL, 32);
        errs[8] = vex_target_sprite(0x1000000UL | SPR32, 32);
        errs[9] = vex_target_sprite(SPR32, 32);
        vex_target_screen();
        errs[10] = vex_sprite_set(1, 0x14010UL, 32, 0, 0);
        errs[11] = vex_sprite_set(1, SPR32, 40, 0, 0);
        errs[12] = vex_sprite_set(1, 0x20000UL, 32, 0, 0);
        errs[13] = vex_sprite_set(1, SPR32, 32, 0, 0);
        vex_sprite_hide(1);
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
        errs[0] = vex_init();                   /* (0: checked by the harness before scenario 19) */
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

/* Sprite demo in C: drawing into sprite images with the vector library. A rotating
 * box on the screen, and two hardware sprites drawn with the same routines: a 64x64
 * one (border, spinning box, clipped to the sprite) and a 32x32 one (a filled
 * triangle and a smaller spinning box). The sprites drift across the screen in front
 * of it. Each sprite has two images: one is drawn while the other is shown, and the
 * sprite is switched to the new image just after VSYNC, so there is no tearing.
 * The same as demos/asm/sprites.s. Press any key to exit. */
#include "demo.h"

/* Sprite images in VRAM, past the library's scratch area ($13600). Sprite 0 belongs
 * to the KERNAL's mouse pointer, so the sprites here are 1 and 2. */
static const unsigned long image[2][2] = {
    { 0x14000UL, 0x14800UL },                   /* sprite 1: 64x64, two images */
    { 0x15000UL, 0x15200UL },                   /* sprite 2: 32x32, two images */
};

static const VEX_SHAPE(4, 8) box = {
    4, 60,
    { -40, -40,  40, -40,  40, 40,  -40, 40 },
    { VEX_MOVE(0), 1, 2, 3, 0, VEX_MOVE(2), 0, VEX_END }
};

static unsigned char angle, ta, tb;             /* rotation; the sprites' path phases */
static unsigned char shown;                     /* which image of each sprite is shown */

/* Draw a box rotated and scaled, centred at c in the current target. */
static void spinning_box(unsigned char c, unsigned char a, unsigned char scale,
                         unsigned char color)
{
    vex_shape(&box, c, c, a, scale, color);
}

/* The 64x64 sprite: a grey border, and a box that rotates and is clipped at the
 * sprite's edges. Coordinates are in the sprite, 0..63. */
static void draw_sprite_a(void)
{
    vex_target_sprite(image[0][shown ^ 1], 64);  /* draw into the image not shown */
    vex_clear_target();                         /* sprites are not erased by vex_begin_frame */
    vex_line(0, 0, 63, 0, 0xEE);
    vex_line(63, 0, 63, 63, 0xEE);
    vex_line(63, 63, 0, 63, 0xEE);
    vex_line(0, 63, 0, 0, 0xEE);
    spinning_box(32, angle, 70, 0xCC);          /* 0.55: the corners just reach the border */
}

/* The 32x32 sprite: a filled triangle with a small box spinning the other way. */
static void draw_sprite_b(void)
{
    vex_target_sprite(image[1][shown ^ 1], 32);
    vex_clear_target();
    vex_triangle(16, 3, 3, 28, 28, 28, 0x99);
    spinning_box(16, (unsigned char)-angle, 40, 0x88);
}

/* Something on the screen for the sprites to pass over, then both sprites. */
static void draw_scene(void)
{
    vex_shape(&box, VEX_SCREEN_W / 2, VEX_SCREEN_H / 2, angle, 127, 0xCC);
    draw_sprite_a();
    draw_sprite_b();
    vex_target_screen();                        /* back to the screen */
}

/* sin(a) / 2^shift, signed */
static signed char sine(unsigned char a, unsigned char shift)
{
    return vex_sintab[a] >> shift;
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

        angle += 2 * elapsed;
        ta += 2 * elapsed;
        tb += 3 * elapsed;
        shown ^= 1;                             /* the images drawn this frame are shown now */
        vex_sprite_set(1, image[0][shown], 64, 58 + sine(ta, 2), 88 + sine(tb, 1));
        vex_sprite_set(2, image[1][shown], 32,
                       74 + sine((unsigned char)(tb + 64), 1), 104 + sine(ta, 1));
    } while (!DEMO_DONE());
    vex_shutdown();
    demo_report();
    return 0;
}

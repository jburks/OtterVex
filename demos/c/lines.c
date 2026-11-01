/* Spike: a C program drawing with the OtterVeX library. A fan of lines whose
 * far ends sweep down the screen, redrawn every frame. Press any key to exit.
 *
 * Compile with -DFRAMES=n to draw exactly n frames at a fixed step, print 4242
 * and return. The tests do this, and with -DNOVSYNC (flip without waiting, since the
 * test bench has no VSYNC) compare the result with the assembly library. */
#include <cbm.h>
#include "ottervex.h"

#define LINES 12

int main(void)
{
    unsigned char i, n = 0;
#ifdef FRAMES
    unsigned char frames = 0;
#endif

    vex_init();
    do {
        vex_begin_frame();
        for (i = 0; i < LINES; ++i) {
            vex_line(0, i * 19, 179, (unsigned char)(i * 19 + n) % 240, (i + 1) * 17);
        }
        vex_end_frame();
#ifdef FRAMES
        n += 2;
#ifdef NOVSYNC
        vex_flip();
#else
        vex_wait_vsync();
#endif
    } while (++frames < FRAMES);
#else
        n += 2 * vex_wait_vsync();
    } while (!cbm_k_getin());
#endif
    vex_shutdown();
#ifdef FRAMES
    for (i = 0; "4242"[i]; ++i) {      /* digits: the same in ASCII and PETSCII */
        cbm_k_chrout("4242"[i]);
    }
#endif
    return 0;
}

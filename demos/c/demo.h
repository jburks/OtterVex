/* Frame-loop helpers shared by the C demos, with hooks for the tests and benchmarks.
 *
 *   DEMO_WAIT()  wait for VSYNC, show the frame, return the VSYNCs elapsed
 *   DEMO_DONE()  true when the demo should exit: a key press
 *
 * Build options: -DFRAMES=n runs exactly n frames at one VSYNC each and then prints
 * 4242 (the tests do this); with -DNOVSYNC it flips without waiting for VSYNC (the test
 * bench has none). -DBENCH runs 600 VSYNCs and prints the frames drawn and the work per
 * frame in CPU cycles, measured from VERA's scan line as in demos/asm/system.inc (see
 * docs/performance.md). Call DEMO_SAMPLE() after vex_end_frame.
 */
#ifndef DEMO_H
#define DEMO_H

#include <cbm.h>
#include <stdio.h>
#include "ottervex.h"

static unsigned int demo_frames, demo_vsyncs;

#ifdef NOVSYNC
#define DEMO_WAIT() (vex_flip(), (unsigned char)1)
#else
#define DEMO_WAIT() vex_wait_vsync()
#endif

#ifdef BENCH
/* Busy time per frame from VERA's scan line: the work starts just after a VSYNC (line
 * 480) and the sample is taken when drawing ends: VSYNCs since the start * 525 +
 * (line - 480) mod 525 lines of 256 cycles. A line of 511 (VERA reads 511 for lines
 * 511-524) is counted as 518. */
#define VERA_IEN (*(volatile unsigned char *)0x9F26)
#define VERA_SCANLINE (*(volatile unsigned char *)0x9F28)

static unsigned char demo_start;                /* vex_frames when the frame's work began */
static unsigned long demo_lines;                /* busy scan lines, all frames */
static unsigned int demo_longest;

static void demo_sample(void)
{
    unsigned char frames, hi, lo;
    unsigned int line, busy;

    do {                                        /* frame count and scan line, consistently */
        frames = vex_frames;
        hi = VERA_IEN & 0x40;
        lo = VERA_SCANLINE;
    } while (hi != (VERA_IEN & 0x40) || frames != vex_frames);
    line = (hi ? 256 : 0) + lo;
    if (line == 511) {
        busy = 38;
    } else if (line >= 480) {
        busy = line - 480;
    } else {
        busy = line + 45;
    }
    busy += 525 * (unsigned char)(frames - demo_start);
    demo_lines += busy;
    if (busy > demo_longest) {
        demo_longest = busy;
    }
}
#define DEMO_SAMPLE() demo_sample()
#define DEMO_RESTART() (demo_start = vex_frames)
#else
#define DEMO_SAMPLE()
#define DEMO_RESTART()
#endif

#if defined(FRAMES)
#define DEMO_DONE() (++demo_frames >= FRAMES)
#elif defined(BENCH)
#define DEMO_DONE() (++demo_frames, demo_vsyncs >= 600)
#else
#define DEMO_DONE() (++demo_frames, cbm_k_getin())
#endif

/* Call with each frame's elapsed VSYNCs (benchmarks count them). */
#define DEMO_COUNT(e) (demo_vsyncs += (e))

/* Call after vex_shutdown. */
static void demo_report(void)
{
#if defined(FRAMES)
    printf("4242");
#elif defined(BENCH)
    printf("frames drawn %u in %u vsyncs, %lu cycles per frame, longest %u lines\n",
           demo_frames, demo_vsyncs, demo_lines * 256 / demo_frames, demo_longest);
#endif
}

#endif

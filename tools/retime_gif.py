#!/usr/bin/env python3
"""Re-time a GIF recorded by the X16 emulator so that it plays back exactly as the emulated
machine showed it.

The emulator's recorder writes one GIF frame per video frame (at VSYNC), every one with a delay
of 2 centiseconds. The X16's VGA frame is 800 x 525 pixel clocks at 25 MHz: 16.8 ms, 59.52 Hz,
so the raw file plays about 16% slow, and a demo drawing at 30 or 20 fps is stored as runs of
2 or 3 identical frames.

This tool:
  1. composites every recorded frame into a whole picture (the recorder stores only the pixels
     that changed since the previous frame);
  2. merges each run of identical consecutive frames into one frame that lasts that many video
     frames - so 30 fps material keeps half the frames, 20 fps a third, and a frame the program
     took longer to draw stays on screen longer, exactly as it did on the machine (the stutter
     is kept);
  3. gives every frame the delay that makes it start and end at the right moment: frame
     boundaries are placed at round(video_frames * 1.68) centiseconds, so the total and every
     frame's start are within half a centisecond of the emulated timing (but see below).

GIF delays are whole centiseconds, and browsers show any delay under 2 cs as 10 cs, so a GIF
cannot show more than 50 pictures a second. A picture that was on screen for a single video frame
(1.68 cs: only in 60 fps material) is stretched to 2 cs if it then ends at most 1.2 cs (under one
video frame) late; otherwise it is dropped and the next picture takes its time. Material at 30 fps
or slower keeps every picture, each starting within half a centisecond of when it was shown; 60 fps
material comes out at 50 fps, every picture within 1.2 cs of its time, and the total is exact.

    python3 retime_gif.py IN.gif OUT.gif
"""
import sys

from PIL import Image, ImageSequence

FRAME_CS = 800 * 525 / 25_000_000 * 100       # one VGA video frame, in centiseconds (1.68)
MIN_CS = 2                                    # the shortest delay browsers honour
MAX_LATE = 1.2                                # how late (cs) a picture may end to reach MIN_CS


def main(src, dst):
    frames = [f.convert('RGB') for f in ImageSequence.Iterator(Image.open(src))]
    # runs of identical pictures: (picture, first video frame, video frames shown)
    runs = []
    for i, f in enumerate(frames):
        data = f.tobytes()
        if runs and runs[-1][3] == data:
            runs[-1][2] += 1
        else:
            runs.append([f, i, 1, data])

    out, durations, dropped = [], [], 0
    start = 0                                  # where the next emitted picture starts (cs)
    for k, (pic, first, count, _) in enumerate(runs):
        ideal = (first + count) * FRAME_CS     # when it should end
        end = max(round(ideal), start + MIN_CS)
        if end - ideal > MAX_LATE and k < len(runs) - 1:
            dropped += 1                       # can't be shown 2 cs without ending too late:
            continue                           # the next picture takes its time
        out.append(Image.frombytes('RGB', pic.size, pic.tobytes()))   # (no recorder frame info)
        durations.append(end - start)
        start = end
    pal = [f.quantize(colors=256, method=0, dither=0) for f in out]
    pal[0].save(dst, save_all=True, append_images=pal[1:], duration=[d * 10 for d in durations],
                loop=0, disposal=1)

    total = sum(durations) / 100
    held = {}
    for _, _, count, _ in runs:
        held[count] = held.get(count, 0) + 1
    shown = ', '.join(f'{n} x {c} video frame{"s" if c > 1 else ""}' for c, n in sorted(held.items()))
    print(f'{src}: {len(frames)} video frames ({len(frames) * FRAME_CS / 100:.2f} s), {len(runs)} pictures ({shown})')
    print(f'  -> {dst}: {len(out)} frames, {total:.2f} s, {len(out) / total:.1f} fps on average'
          + (f'; {dropped} single-frame pictures dropped (a GIF shows at most 50 a second)' if dropped else ''))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])

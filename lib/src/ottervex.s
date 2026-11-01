; OtterVeX: the library as one object, build/ottervex.o in build/ottervex.lib.
;
; The modules share zero-page variables, macros, vertex slots and per-buffer generated
; code, and that sharing is where the speed comes from, so they are assembled together
; as one unit (vex.inc includes them in dependency order). What leaves the object is
; only the public interface listed in exports.inc, each name prefixed vex_; every other
; name is local to the library and cannot collide with a program's. Programs include
; inc/ottervex.inc for the matching declarations.
;
; Settings (override with --asm-define, when building the library):
;   SCREEN_W, SCREEN_H   visible window, default 180 x 240
;   ERASE_MODE           ERASE_FILL (default) or ERASE_REDRAW (= 0)

.include "vera.inc"

.segment "CODE"

.include "vex.inc"
.include "video.inc"
.include "exports.inc"

CL65     ?= cl65
CA65     ?= ca65
LD65     ?= ld65
AR65     ?= ar65
PYTHON   ?= python3
# The emulator's repository folder (program build/x16emu, ROM build/rom.bin, test bench testbench/): the one
# setting for the demos, tests and profilers, exported to them. Override with make X16EMU_DIR=...
X16EMU_DIR ?= ../x16-emu-stable
override X16EMU_DIR := $(abspath $(X16EMU_DIR))
export X16EMU_DIR
X16EMU   ?= $(X16EMU_DIR)/build/x16emu
EMUFLAGS ?= -rom $(X16EMU_DIR)/build/rom.bin -scale 2

# Everything generated (programs, listings, symbols, tables, GIFs) goes here.
BUILD    ?= build

LIB      := lib
DEMOS    := demos

# The library: lib/src (its source, built into build/ottervex.lib with its generated
# tables) and lib/inc (the include files a program needs). Every demo links the library.
# The generated tables: one file per group (lib/src/gen_tables.py), each included by the module that reads it.
TAB_INCS   = $(patsubst %,$(BUILD)/tab_%.inc,mul sine sin16 proj line rows trecip)
LIB_SRC    = $(wildcard $(LIB)/src/*.inc) $(wildcard $(LIB)/inc/*.inc) $(BUILD)/tables_const.inc $(TAB_INCS)
# The library's modules: lib/src/<module>.s, each assembled to its own object, so that the
# linker takes from build/ottervex.lib only the modules a program uses (lib/src/vex.inc).
LIB_MODULES = core vertex stripdata math target clear buffer line plot clip clip_edge triangle tri_clip triangle_wire \
              strip strip_wire strip3d project near mesh mesh_shaded mesh_face_shaded transform shape video sine rows
LIBFILE    = $(BUILD)/ottervex.lib
DEMO_DEPS  = $(LIBFILE) $(wildcard $(LIB)/inc/*.inc) $(DEMOS)/asm/system.inc
SRC        = $(DEMOS)/asm/main.s $(DEMOS)/asm/shapes.inc $(BUILD)/demo_tables.inc $(DEMO_DEPS)
STRIPS_SRC = $(DEMOS)/asm/strips.s $(DEMO_DEPS)
ICOSA_SRC  = $(DEMOS)/asm/icosa.s $(DEMO_DEPS)
MINIMAL_SRC = $(DEMOS)/asm/minimal.s $(DEMO_DEPS)
SPRITES_SRC = $(DEMOS)/asm/sprites.s $(DEMO_DEPS)
TEAPOT_SRC = $(DEMOS)/asm/teapot.s $(BUILD)/teapot.inc $(DEMO_DEPS)
SPACESHIP_SRC = $(DEMOS)/asm/spaceship.s $(BUILD)/spaceship.inc $(DEMO_DEPS)
SPUTNIK_SRC = $(DEMOS)/asm/sputnik.s $(DEMOS)/asm/spaceship.s $(BUILD)/sputnik.inc $(DEMO_DEPS)
SPUTNIK_CLIP_SRC = $(DEMOS)/asm/sputnik-clip.s $(SPUTNIK_SRC)

# Every program also gets a listing (.lst), VICE-format labels (.sym, including
# local labels), a linker map (.map) and cc65 debug info (.dbg: source lines,
# symbols and segments, for source-level debuggers), named after it.
CLFLAGS  = -t cx16 -C $(LIB)/cx16-ottervex-asm.cfg -u __EXEHDR__ -g --asm-include-dir $(LIB)/inc --asm-include-dir $(DEMOS)/asm --asm-include-dir $(BUILD) $(foreach d,$(VEX_DEFINES),--asm-define VEX_$(d))
OUTFILES = -l $(basename $@).lst -Ln $(basename $@).sym -m $(basename $@).map \
           -Wl --dbgfile,$(basename $@).dbg

all: $(BUILD)/ottervex.lib $(BUILD)/LINESC.PRG $(BUILD)/CMINIMAL.PRG $(BUILD)/CSPRITES.PRG $(BUILD)/CICOSA.PRG $(BUILD)/MINIMAL.PRG $(BUILD)/SPRITES.PRG $(BUILD)/VECDEMO.PRG $(BUILD)/STRIPS.PRG $(BUILD)/ICOSA.PRG $(BUILD)/TEAPOT.PRG \
     $(BUILD)/CUBE.PRG $(BUILD)/SPHERE.PRG

$(BUILD):
	mkdir -p $@

# Serial builds only. cl65 writes a source's intermediate object next to the source
# (demos/asm/main.o ...), and several programs are built from one source with different
# defines (BENCH, BENCHREDRAW, GIF, VECDEMO from main.s; the C demos' TEST and BENCH
# builds ...): in parallel they overwrite each other's object and some programs come out
# wrong, without an error. The whole build takes well under a minute serially.
.NOTPARALLEL:

# The library, build/ottervex.lib, for assembly and C programs. It holds one object per
# module of lib/src (build/lib/<module>.o, sharing their labels through the .global
# declarations in lib/src/vex_globals.inc), and the wrappers C calls, one object per group
# (lib/c). The linker takes only the objects a program needs. The library's zero page
# is the EXTZP segment: cx16-asm.cfg, lib/cx16-ottervex-asm.cfg and lib/c/cx16-ottervex.cfg all map it to $A9-$FF.
#
# Build-time settings (SCREEN_W, SCREEN_H, ERASE_MODE) can be given as
# "make VEX_DEFINES='SCREEN_W=160'"; programs then define VEX_SCREEN_W and VEX_SCREEN_H
# the same (a mismatch is a link error), and the C header is generated to match.
VEX_DEFINES ?=

# The settings the library was last built with: rewritten only when VEX_DEFINES changes,
# so that changing them rebuilds the library, its C wrappers and the C header.
DEFINES_STAMP = $(BUILD)/vex_defines.stamp
$(DEFINES_STAMP): FORCE | $(BUILD)
	@echo '$(VEX_DEFINES)' | cmp -s - $@ || echo '$(VEX_DEFINES)' > $@
FORCE:

$(BUILD)/ottervex_config.h: $(LIB)/c/gen_config_h.py $(LIB)/src/vex_config.inc $(BUILD)/tables_const.inc $(DEFINES_STAMP) | $(BUILD)
	$(PYTHON) $< $@ $(LIB)/src/vex_config.inc $(BUILD)/tables_const.inc $(VEX_DEFINES)

LIB_OBJS = $(patsubst %,$(BUILD)/lib/%.o,$(LIB_MODULES))

$(BUILD)/lib: | $(BUILD)
	mkdir -p $@

$(BUILD)/lib/%.o: $(LIB)/src/%.s $(LIB_SRC) $(DEFINES_STAMP) | $(BUILD)/lib
	$(CA65) -t cx16 -g -I $(LIB)/src -I $(LIB)/inc -I $(BUILD) $(foreach d,$(VEX_DEFINES),-D $(d)) -l $(BUILD)/lib/$*.lst -o $@ $<

# The C wrappers: one object per group (lib/c/c_<group>.s, build/c/c_<group>.o), so that a C
# program links only the groups it calls. (The c_ prefix keeps their names apart from the
# engine's modules in the archive.) They include ottervex.inc, whose link-time check compares
# VEX_SCREEN_W and VEX_SCREEN_H with the library's: give them the same settings
# (SCREEN_W=160 -> VEX_SCREEN_W=160).
C_GROUPS = video frame line triangle triangle_wire shape strip strip_wire strip3d vertex mesh \
           transform math sine sprite
C_OBJS   = $(patsubst %,$(BUILD)/c/c_%.o,$(C_GROUPS))

$(BUILD)/c: | $(BUILD)
	mkdir -p $@

$(BUILD)/c/c_%.o: $(LIB)/c/c_%.s $(LIB)/c/c_common.inc $(LIB)/inc/ottervex.inc $(LIB)/inc/vera.inc $(DEFINES_STAMP) | $(BUILD)/c
	$(CA65) -t cx16 -g -I $(LIB)/c -I $(LIB)/inc $(foreach d,$(VEX_DEFINES),-D VEX_$(d)) -l $(BUILD)/c/c_$*.lst -o $@ $<

# Building the library also generates the C header, so that "make build/ottervex.lib"
# is all a C program needs (docs/c-guide.md).
$(BUILD)/ottervex.lib: $(LIB_OBJS) $(C_OBJS) | $(BUILD)/ottervex_config.h
	rm -f $@
	$(AR65) a $@ $(filter %.o,$^)

CCFLAGS = -t cx16 -C $(LIB)/c/cx16-ottervex.cfg -O -I include -I $(BUILD) -g

# C programs: the lines spike (demos/c/lines.c) and the C ports of three demos
# (demos/c/{minimal,sprites,icosa}.c). Each C demo has three builds: the program, a
# TEST build that draws a fixed number of frames without waiting for VSYNC (compared with the assembly
# demo by the tests), and a BENCH build that runs 600 VSYNCs and prints the frame count.
CAPI = include/ottervex.h $(BUILD)/ottervex_config.h $(BUILD)/ottervex.lib

$(BUILD)/LINESC.PRG: $(DEMOS)/c/lines.c $(CAPI) | $(BUILD)
	$(CL65) $(CCFLAGS) -Ln $(basename $@).sym -m $(basename $@).map -o $@ $< $(BUILD)/ottervex.lib

# $(call cdemo,source name,program name,frames in the TEST build)
define cdemo
$(BUILD)/C$(2).PRG: $(DEMOS)/c/$(1).c $(DEMOS)/c/demo.h $$(CAPI) | $(BUILD)
	$$(CL65) $$(CCFLAGS) -I $(DEMOS)/c -Ln $$(basename $$@).sym -m $$(basename $$@).map -o $$@ $$< $(BUILD)/ottervex.lib

$(BUILD)/C$(2)TEST.PRG: $(DEMOS)/c/$(1).c $(DEMOS)/c/demo.h $$(CAPI) Makefile | $(BUILD)
	$$(CL65) $$(CCFLAGS) -I $(DEMOS)/c -DFRAMES=$(3) -DNOVSYNC -Ln $$(basename $$@).sym -m $$(basename $$@).map -o $$@ $$< $(BUILD)/ottervex.lib

$(BUILD)/C$(2)BENCH.PRG: $(DEMOS)/c/$(1).c $(DEMOS)/c/demo.h $$(CAPI) | $(BUILD)
	$$(CL65) $$(CCFLAGS) -I $(DEMOS)/c -DBENCH -Ln $$(basename $$@).sym -m $$(basename $$@).map -o $$@ $$< $(BUILD)/ottervex.lib

run-$(1)-c: $(BUILD)/C$(2).PRG
	$$(X16EMU) $$(EMUFLAGS) -prg $$< -run

bench-$(1)-c: $(BUILD)/C$(2)BENCH.PRG
	$$(X16EMU) $$(EMUFLAGS) -prg $$< -run -echo
endef

$(eval $(call cdemo,minimal,MINIMAL,5))
$(eval $(call cdemo,sprites,SPRITES,40))
$(eval $(call cdemo,icosa,ICOSA,300))

CDEMO_TESTS = $(BUILD)/CMINIMALTEST.PRG $(BUILD)/CSPRITESTEST.PRG $(BUILD)/CICOSATEST.PRG

# The same with a fixed number of frames, for the tests
$(BUILD)/LINESCTEST.PRG: $(DEMOS)/c/lines.c include/ottervex.h $(BUILD)/ottervex_config.h $(BUILD)/ottervex.lib | $(BUILD)
	$(CL65) $(CCFLAGS) -DFRAMES=3 -DNOVSYNC -Ln $(basename $@).sym -m $(basename $@).map -o $@ $< $(BUILD)/ottervex.lib

# 120 frames with the real VSYNC wait; prints 4242 when finished
$(BUILD)/LINESCRUN.PRG: $(DEMOS)/c/lines.c include/ottervex.h $(BUILD)/ottervex_config.h $(BUILD)/ottervex.lib | $(BUILD)
	$(CL65) $(CCFLAGS) -DFRAMES=120 -o $@ $< $(BUILD)/ottervex.lib

# C API test program (scenarios chosen by tests/test_c_api.py)
$(BUILD)/ctest_data.h: tests/ctest_data.py | $(BUILD)
	$(PYTHON) $< $@

$(BUILD)/CAPITEST.PRG: tests/c/apitest.c $(BUILD)/ctest_data.h include/ottervex.h $(BUILD)/ottervex_config.h $(BUILD)/ottervex.lib | $(BUILD)
	$(CL65) $(CCFLAGS) -I tests/c -Ln $(basename $@).sym -m $(basename $@).map -o $@ $< $(BUILD)/ottervex.lib

run-lines-c: $(BUILD)/LINESC.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

# The minimal example from docs/getting-started.md (MINIMALBENCH quits after 10 s)
$(BUILD)/MINIMAL.PRG: $(MINIMAL_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) -o $@ $(DEMOS)/asm/minimal.s $(LIBFILE)

$(BUILD)/MINIMALBENCH.PRG: $(MINIMAL_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/minimal.s $(LIBFILE)

# The sprite demo (SPRITESBENCH quits after 10 s)
$(BUILD)/SPRITES.PRG: $(SPRITES_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) -o $@ $(DEMOS)/asm/sprites.s $(LIBFILE)

$(BUILD)/SPRITESBENCH.PRG: $(SPRITES_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/sprites.s $(LIBFILE)

$(BUILD)/SPRITESGIF.PRG: $(SPRITES_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=480 --asm-define GIFREC -o $@ $(DEMOS)/asm/sprites.s $(LIBFILE)

# The main demo
$(BUILD)/VECDEMO.PRG: $(SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) -o $@ $(DEMOS)/asm/main.s $(LIBFILE)

# The test harness: the same program with every module of the library linked (the tests
# call any library routine in it directly), one forced import per module.
ALL_MODULES_IMPORTS = vex_cfg_screen_w vex_vsxl vex_strip_x vex_smul8 vex_target_sprite vex_clear_buffer vex_begin_frame \
        vex_draw_line vex_plot_run vex_clip_line vex_draw_triangle vex_draw_triangle_wire vex_draw_strip vex_draw_strip_wire \
        vex_draw_strip3d_wire vex_project vex_near_cut vex_draw_mesh_wire vex_draw_mesh_wire_shaded vex_draw_mesh_wire_face_shaded vex_transform vex_draw_shape vex_init_video \
        vex_sintab vex_tab_rowlo
$(BUILD)/VECTEST.PRG: $(SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) $(foreach s,$(ALL_MODULES_IMPORTS),-Wl --force-import,$(s)) \
	    -o $@ $(DEMOS)/asm/main.s $(LIBFILE)

# Same program, but it quits after 10 seconds and prints frame statistics
$(BUILD)/BENCH.PRG: $(SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/main.s $(LIBFILE)

# The same benchmark, erasing by redrawing in black instead of clearing
$(BUILD)/BENCHREDRAW.PRG: $(SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT --asm-define REDRAW -o $@ $(DEMOS)/asm/main.s $(LIBFILE)

# Records 8 seconds of the demo (480 VSYNCs)
$(BUILD)/GIF.PRG: $(SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=480 --asm-define GIFREC -o $@ $(DEMOS)/asm/main.s $(LIBFILE)

# The triangle strip demo
$(BUILD)/STRIPS.PRG: $(STRIPS_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) -o $@ $(DEMOS)/asm/strips.s $(LIBFILE)

$(BUILD)/STRIPSGIF.PRG: $(STRIPS_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=480 --asm-define GIFREC -o $@ $(DEMOS)/asm/strips.s $(LIBFILE)

# Strip demo benchmarks (10 seconds): the whole scene, and the wireframe ring only
$(BUILD)/STRIPSBENCH.PRG: $(STRIPS_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/strips.s $(LIBFILE)

$(BUILD)/RINGBENCH.PRG: $(STRIPS_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT --asm-define NO_RIBBON -o $@ $(DEMOS)/asm/strips.s $(LIBFILE)

# The wireframe icosahedron demo, its benchmark and its recording
$(BUILD)/ICOSA.PRG: $(ICOSA_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) -o $@ $(DEMOS)/asm/icosa.s $(LIBFILE)

$(BUILD)/ICOSABENCH.PRG: $(ICOSA_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/icosa.s $(LIBFILE)

$(BUILD)/ICOSAGIF.PRG: $(ICOSA_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=480 --asm-define GIFREC -o $@ $(DEMOS)/asm/icosa.s $(LIBFILE)

# The wireframe teapot demo, its benchmark and its recording
$(BUILD)/TEAPOT.PRG: $(TEAPOT_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) -o $@ $(DEMOS)/asm/teapot.s $(LIBFILE)

$(BUILD)/TEAPOTBENCH.PRG: $(TEAPOT_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/teapot.s $(LIBFILE)

$(BUILD)/TEAPOTGIF.PRG: $(TEAPOT_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=480 --asm-define GIFREC -o $@ $(DEMOS)/asm/teapot.s $(LIBFILE)

define shaded_demo
$(BUILD)/$(2)$(4).PRG: $$($(2)_SRC) $(DEMOS)/asm/wire_shading.inc $(DEMOS)/asm/wire_lighting.inc Makefile | $(BUILD)
	$$(CL65) $$(CLFLAGS) $$(OUTFILES) --asm-define $(5) --asm-define AUTOEXIT=480 -o $$@ $(DEMOS)/asm/$(1).s $$(LIBFILE)
$(BUILD)/$(2)$(4)BENCH.PRG: $$($(2)_SRC) $(DEMOS)/asm/wire_shading.inc $(DEMOS)/asm/wire_lighting.inc Makefile | $(BUILD)
	$$(CL65) $$(CLFLAGS) $$(OUTFILES) --asm-define $(5) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $$@ $(DEMOS)/asm/$(1).s $$(LIBFILE)
$(BUILD)/$(2)$(4)GIF.PRG: $$($(2)_SRC) $(DEMOS)/asm/wire_shading.inc $(DEMOS)/asm/wire_lighting.inc Makefile | $(BUILD)
	$$(CL65) $$(CLFLAGS) $$(OUTFILES) --asm-define $(5) --asm-define AUTOEXIT=480 --asm-define GIFREC -o $$@ $(DEMOS)/asm/$(1).s $$(LIBFILE)
build-$(1)-$(3): $(BUILD)/$(2)$(4).PRG
run-$(1)-$(3): $(BUILD)/$(2)$(4).PRG
	$$(X16EMU) $$(EMUFLAGS) -prg $$< -run
bench-$(1)-$(3): $(BUILD)/$(2)$(4)BENCH.PRG
	$$(X16EMU) $$(EMUFLAGS) -prg $$< -run -echo
gif-$(1)-$(3): $(BUILD)/$(2)$(4)GIF.PRG
	$$(call record_gif,$$<,$(BUILD)/$(1)-$(3).gif)
.PHONY: build-$(1)-$(3) run-$(1)-$(3) bench-$(1)-$(3) gif-$(1)-$(3)
endef
$(eval $(call shaded_demo,teapot,TEAPOT,shaded,SHADED,WIRE_SHADED))
$(eval $(call shaded_demo,spaceship,SPACESHIP,shaded,SHADED,WIRE_SHADED))
$(eval $(call shaded_demo,teapot,TEAPOT,lit,LIT,WIRE_LIT))
$(eval $(call shaded_demo,spaceship,SPACESHIP,lit,LIT,WIRE_LIT))

$(BUILD)/MESHSHADEDBENCH.PRG: tests/profile/mesh.s $(DEMOS)/asm/wire_shading.inc $(BUILD)/teapot.inc $(DEMO_DEPS) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define WIRE_SHADED -o $@ $< $(LIBFILE)

profile-mesh-shaded: $(BUILD)/MESHSHADEDBENCH.PRG
	$(PYTHON) tests/profile_mesh.py --shaded
.PHONY: profile-mesh-shaded

$(BUILD)/MESHLITBENCH.PRG: tests/profile/mesh.s $(DEMOS)/asm/wire_shading.inc $(DEMOS)/asm/wire_lighting.inc $(BUILD)/teapot.inc $(DEMO_DEPS) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define WIRE_LIT -o $@ $< $(LIBFILE)

profile-mesh-lit: $(BUILD)/MESHLITBENCH.PRG
	$(PYTHON) tests/profile_mesh.py --lit
.PHONY: profile-mesh-lit

# Optional external OBJ model: import it explicitly so ordinary builds need no local asset.
SPACESHIP_OBJ ?=
SPACESHIP_FEATURE_EDGES ?=
ifneq ($(SPACESHIP_OBJ),)
$(BUILD)/spaceship.inc: $(SPACESHIP_OBJ) tools/obj_to_asm.py | $(BUILD)
	$(PYTHON) tools/obj_to_asm.py "$(SPACESHIP_OBJ)" $@ --prefix ship --normals --materials $(if $(SPACESHIP_FEATURE_EDGES),--feature-edges $(SPACESHIP_FEATURE_EDGES))
else
$(BUILD)/spaceship.inc:
	@echo 'Import the model first: python3 tools/obj_to_asm.py path/to/model.obj $@ --prefix ship --normals --materials' >&2
	@exit 1
endif

$(BUILD)/SPACESHIP.PRG: $(SPACESHIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=360 -o $@ $(DEMOS)/asm/spaceship.s $(LIBFILE)

$(BUILD)/SPACESHIPBENCH.PRG: $(SPACESHIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/spaceship.s $(LIBFILE)

$(BUILD)/SPACESHIPGIF.PRG: $(SPACESHIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=360 --asm-define GIFREC -o $@ $(DEMOS)/asm/spaceship.s $(LIBFILE)

$(BUILD)/SPACESHIPFILLED.PRG: $(SPACESHIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define FILLED --asm-define AUTOEXIT=360 -o $@ $(DEMOS)/asm/spaceship.s $(LIBFILE)

$(BUILD)/SPACESHIPFILLEDBENCH.PRG: $(SPACESHIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define FILLED --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/spaceship.s $(LIBFILE)

$(BUILD)/SPACESHIPFILLEDGIF.PRG: $(SPACESHIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define FILLED --asm-define AUTOEXIT=360 --asm-define GIFREC -o $@ $(DEMOS)/asm/spaceship.s $(LIBFILE)

$(BUILD)/SPACESHIPINTERACTIVE.PRG: $(DEMOS)/asm/spaceship-interactive.s $(DEMOS)/asm/spaceship_controls.inc $(SPACESHIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) -o $@ $(DEMOS)/asm/spaceship-interactive.s $(LIBFILE)

build-spaceship-interactive:
	$(MAKE) BUILD=build/indexed VEX_DEFINES='BPP=8' build/indexed/SPACESHIPINTERACTIVE.PRG

run-spaceship-interactive: build-spaceship-interactive
	$(X16EMU) $(EMUFLAGS) -prg build/indexed/SPACESHIPINTERACTIVE.PRG -run

.PHONY: build-spaceship-interactive run-spaceship-interactive

# Like spaceship, Sputnik is an optional external OBJ/MTL, never a bundled asset.
SPUTNIK_OBJ ?=
ifneq ($(SPUTNIK_OBJ),)
$(BUILD)/sputnik.inc: $(SPUTNIK_OBJ) $(wildcard $(dir $(SPUTNIK_OBJ))*.mtl) $(wildcard $(dir $(SPUTNIK_OBJ))*.png) tools/obj_to_asm.py | $(BUILD)
	$(PYTHON) tools/obj_to_asm.py "$(SPUTNIK_OBJ)" $@ --prefix ship --normals --materials --texture-colors
else
$(BUILD)/sputnik.inc:
	@echo "Set SPUTNIK_OBJ=path/to/PUSHILIN_satellite.obj or import $@ with --prefix ship --normals --materials --texture-colors"; exit 1
endif

$(BUILD)/SPUTNIK.PRG: $(SPUTNIK_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=360 -o $@ $(DEMOS)/asm/sputnik.s $(LIBFILE)

$(BUILD)/SPUTNIKBENCH.PRG: $(SPUTNIK_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=600 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/sputnik.s $(LIBFILE)

$(BUILD)/SPUTNIKGIF.PRG: $(SPUTNIK_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=360 --asm-define GIFREC -o $@ $(DEMOS)/asm/sputnik.s $(LIBFILE)

build-sputnik:
	$(MAKE) BUILD=build/sputnik VEX_DEFINES='BPP=8' build/sputnik/SPUTNIK.PRG

run-sputnik: build-sputnik
	$(X16EMU) $(EMUFLAGS) -prg build/sputnik/SPUTNIK.PRG -run

bench-sputnik:
	$(MAKE) BUILD=build/sputnik VEX_DEFINES='BPP=8' build/sputnik/SPUTNIKBENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg build/sputnik/SPUTNIKBENCH.PRG -run -echo

gif-sputnik:
	$(MAKE) BUILD=build/sputnik VEX_DEFINES='BPP=8' build/sputnik/SPUTNIKGIF.PRG
	$(call record_gif,build/sputnik/SPUTNIKGIF.PRG,$(BUILD)/sputnik.gif)

$(BUILD)/SPUTNIKCLIP.PRG: $(SPUTNIK_CLIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=512 -o $@ $(DEMOS)/asm/sputnik-clip.s $(LIBFILE)

$(BUILD)/SPUTNIKCLIPBENCH.PRG: $(SPUTNIK_CLIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=1024 --asm-define SPIN_WAIT -o $@ $(DEMOS)/asm/sputnik-clip.s $(LIBFILE)

$(BUILD)/SPUTNIKCLIPGIF.PRG: $(SPUTNIK_CLIP_SRC) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) --asm-define AUTOEXIT=512 --asm-define GIFREC -o $@ $(DEMOS)/asm/sputnik-clip.s $(LIBFILE)

build-sputnik-clip:
	$(MAKE) BUILD=build/sputnik VEX_DEFINES='BPP=8' build/sputnik/SPUTNIKCLIP.PRG

run-sputnik-clip: build-sputnik-clip
	$(X16EMU) $(EMUFLAGS) -prg build/sputnik/SPUTNIKCLIP.PRG -run

bench-sputnik-clip:
	$(MAKE) BUILD=build/sputnik VEX_DEFINES='BPP=8' build/sputnik/SPUTNIKCLIPBENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg build/sputnik/SPUTNIKCLIPBENCH.PRG -run -echo

gif-sputnik-clip:
	$(MAKE) BUILD=build/sputnik VEX_DEFINES='BPP=8' build/sputnik/SPUTNIKCLIPGIF.PRG
	$(call record_gif,build/sputnik/SPUTNIKCLIPGIF.PRG,$(BUILD)/sputnik-clip.gif)

$(BUILD)/INDEXEDTEST.PRG: tests/indexed.s $(DEMO_DEPS) | $(BUILD)
	$(CL65) $(CLFLAGS) $(OUTFILES) -o $@ $< $(LIBFILE)

# The teapot's strips, tessellated from the original Bezier patches (2 x 2 per
# patch: 129 vertices, 218 faces, 347 edges; 3 x 3 would need more vertex slots)
$(BUILD)/teapot.inc: $(DEMOS)/asm/gen_teapot.py tools/obj_to_asm.py $(DEMOS)/asm/assets/teapot_bezier | $(BUILD)
	cd $(DEMOS)/asm && $(PYTHON) gen_teapot.py ../../$@

# The sprite demos (from mcpTest): a tumbling cube and a bouncing checkerboard sphere, drawn into
# a 64x64 sprite over the full 320x240 display. They link their own library build with a 256x200
# window (build/vex256/) and their own linker configuration (demos/asm/sprite-demo.cfg).
VEX256 = $(BUILD)/vex256/ottervex.lib
SPRITE_CFG = $(DEMOS)/asm/sprite-demo.cfg

$(BUILD)/vex256:
	mkdir -p $@

VEX256_OBJS = $(patsubst %,$(BUILD)/vex256/%.o,$(LIB_MODULES))

$(BUILD)/vex256/%.o: $(LIB)/src/%.s $(LIB_SRC) | $(BUILD)/vex256
	$(CA65) -t cx16 -g -I $(LIB)/src -I $(LIB)/inc -I $(BUILD) -D SCREEN_W=256 -D SCREEN_H=200 -l $(BUILD)/vex256/$*.lst -o $@ $<

$(VEX256): $(VEX256_OBJS)
	rm -f $@
	$(AR65) a $@ $^

$(BUILD)/background.inc: $(DEMOS)/asm/gen_background.py | $(BUILD)
	$(PYTHON) $< $@

# $(call sprite_demo,name): $(BUILD)/<NAME>.PRG from demos/asm/<name>.s
define sprite_demo
	$(CA65) -t cx16 -g -I $(LIB)/inc -I $(BUILD) $(2) -l $(basename $@).lst -o $(basename $@).o $(DEMOS)/asm/$(1).s
	$(LD65) -C $(SPRITE_CFG) -Ln $(basename $@).sym -m $(basename $@).map --dbgfile $(basename $@).dbg -o $@ $(basename $@).o $(VEX256)
endef

$(BUILD)/CUBE.PRG: $(DEMOS)/asm/cube.s $(VEX256) $(SPRITE_CFG) $(wildcard $(LIB)/inc/*.inc) | $(BUILD)
	$(call sprite_demo,cube)

# A 256-wide drawing harness with screen frame/erase routines as well as the cube's filler.
$(BUILD)/VEX256TEST.PRG: $(BUILD)/CUBE.PRG $(VEX256) $(SPRITE_CFG)
	$(LD65) -C $(SPRITE_CFG) --force-import vex_begin_frame -Ln $(basename $@).sym \
	    -m $(basename $@).map -o $@ $(BUILD)/CUBE.o $(VEX256)

$(BUILD)/SPHERE.PRG: $(DEMOS)/asm/sphere.s $(BUILD)/background.inc $(VEX256) $(SPRITE_CFG) $(wildcard $(LIB)/inc/*.inc) | $(BUILD)
	$(call sprite_demo,sphere)

run-cube: $(BUILD)/CUBE.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

run-sphere: $(BUILD)/SPHERE.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

# The transform profiling harness (tests/profile_transform.py loads it over MCP)
$(BUILD)/XFORMBENCH.PRG: tests/profile/xform.s $(BUILD)/teapot.inc $(DEMO_DEPS) | $(BUILD)
	$(CL65) $(CLFLAGS) -Ln $(basename $@).sym -m $(basename $@).map -o $@ tests/profile/xform.s $(LIBFILE)

# The mesh-phase profiling harness (tests/profile_mesh.py)
$(BUILD)/MESHBENCH.PRG: tests/profile/mesh.s $(BUILD)/teapot.inc $(DEMO_DEPS) | $(BUILD)
	$(CL65) $(CLFLAGS) -Ln $(basename $@).sym -m $(basename $@).map -o $@ tests/profile/mesh.s $(LIBFILE)

# The library's tables, and the main demo's own
$(BUILD)/tables_const.inc: $(LIB)/src/gen_tables.py | $(BUILD)
	$(PYTHON) $< $@

# (the generator writes the table groups along with tables_const.inc)
$(TAB_INCS): $(BUILD)/tables_const.inc ;

$(BUILD)/demo_tables.inc: $(DEMOS)/asm/gen_demo_tables.py | $(BUILD)
	$(PYTHON) $< $@

# Test helper routines (VRAM read-back), loaded at $9400 by the tests
$(BUILD)/helpers.bin: tests/helpers.s | $(BUILD)
	$(CA65) -o $(BUILD)/helpers.o $<
	$(LD65) -t none -o $@ $(BUILD)/helpers.o

# Cycle-exact profile of the vertex transform (old software transform against vex_transform), over MCP
profile-xform: $(BUILD)/XFORMBENCH.PRG
	$(PYTHON) tests/profile_transform.py

profile-mesh: $(BUILD)/MESHBENCH.PRG
	$(PYTHON) tests/profile_mesh.py

profile-sprites: $(BUILD)/CUBE.PRG $(BUILD)/SPHERE.PRG
	$(PYTHON) tests/profile_sprites.py

profile-erase: $(BUILD)/MESHBENCH.PRG
	$(PYTHON) tests/profile_erase.py

run-minimal: $(BUILD)/MINIMAL.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

run-sprites: $(BUILD)/SPRITES.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

run: $(BUILD)/VECDEMO.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

run-strips: $(BUILD)/STRIPS.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

run-icosa: $(BUILD)/ICOSA.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

run-teapot: $(BUILD)/TEAPOT.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

run-spaceship: $(BUILD)/SPACESHIP.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run

run-spaceship-filled:
	$(MAKE) BUILD=build/indexed VEX_DEFINES='BPP=8' build/indexed/SPACESHIPFILLED.PRG
	$(X16EMU) $(EMUFLAGS) -prg build/indexed/SPACESHIPFILLED.PRG -run

bench: $(BUILD)/BENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run -echo

bench-redraw: $(BUILD)/BENCHREDRAW.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run -echo

bench-strips: $(BUILD)/STRIPSBENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run -echo

bench-ring: $(BUILD)/RINGBENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run -echo

bench-icosa: $(BUILD)/ICOSABENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run -echo

bench-teapot: $(BUILD)/TEAPOTBENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run -echo

bench-spaceship: $(BUILD)/SPACESHIPBENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg $< -run -echo

bench-spaceship-filled:
	$(MAKE) BUILD=build/indexed VEX_DEFINES='BPP=8' build/indexed/SPACESHIPFILLEDBENCH.PRG
	$(X16EMU) $(EMUFLAGS) -prg build/indexed/SPACESHIPFILLEDBENCH.PRG -run -echo

# Recordings go to build/<demo>.gif (vecdemo, strips, sprites, icosa, teapot, sphere). They run at
# normal speed (in -warp mode the emulator renders only one frame in 64, which leaves gaps in the
# recording), windowless. The emulator stays open after the program ends, so close it (SIGTERM,
# which finishes writing the GIF) once the program prints its report. The emulator's raw recording
# (<demo>-raw.gif: every video frame, each with a 2 cs delay) plays slow; tools/retime_gif.py makes
# <demo>.gif from it: identical consecutive frames merged into one, each picture shown as long as
# the machine showed it (59.52 Hz video frames), stutter included.
gif: $(BUILD)/GIF.PRG
	$(call record_gif,$<,$(BUILD)/vecdemo.gif)

gif-strips: $(BUILD)/STRIPSGIF.PRG
	$(call record_gif,$<,$(BUILD)/strips.gif)

gif-sprites: $(BUILD)/SPRITESGIF.PRG
	$(call record_gif,$<,$(BUILD)/sprites.gif)

gif-icosa: $(BUILD)/ICOSAGIF.PRG
	$(call record_gif,$<,$(BUILD)/icosa.gif)

# One horizontal round trip of the sphere, recorded over MCP and re-timed to real speed
gif-sphere: $(BUILD)/SPHERE.PRG
	$(PYTHON) tools/record_sphere_gif.py $(BUILD)/sphere.gif

gif-teapot: $(BUILD)/TEAPOTGIF.PRG
	$(call record_gif,$<,$(BUILD)/teapot.gif)

gif-spaceship: $(BUILD)/SPACESHIPGIF.PRG
	$(call record_gif,$<,$(BUILD)/spaceship.gif)

gif-spaceship-filled:
	$(MAKE) BUILD=build/indexed VEX_DEFINES='BPP=8' build/indexed/SPACESHIPFILLEDGIF.PRG
	$(call record_gif,build/indexed/SPACESHIPFILLEDGIF.PRG,$(BUILD)/spaceship-filled.gif)

# record_gif program, gif-file
define record_gif
	rm -f $(2) $(basename $(2))-raw.gif
	$(X16EMU) $(EMUFLAGS) -nowindow -echo -prg $(1) -run -gif $(basename $(2))-raw.gif,wait > $(BUILD)/gif.log 2>&1 & \
	pid=$$!; \
	while kill -0 $$pid 2> /dev/null && ! grep -qa VSYNCS $(BUILD)/gif.log; do sleep 1; done; \
	kill -TERM $$pid 2> /dev/null; wait $$pid; \
	grep -a VSYNCS $(BUILD)/gif.log; rm -f $(BUILD)/gif.log
	$(PYTHON) tools/retime_gif.py $(basename $(2))-raw.gif $(2)
endef

# Runs the test suite in the emulator's testbench mode (headless). TESTS selects
# suites by name, e.g. "make test TESTS=clip" or "make test TESTS='shapes wire'".
test: $(BUILD)/VECDEMO.PRG $(BUILD)/VECTEST.PRG $(BUILD)/CUBE.PRG $(BUILD)/VEX256TEST.PRG $(BUILD)/SPHERE.PRG $(BUILD)/helpers.bin $(BUILD)/LINESCTEST.PRG $(BUILD)/LINESCRUN.PRG $(BUILD)/CAPITEST.PRG $(CDEMO_TESTS)
	cd tests && $(PYTHON) run_tests.py $(TESTS)

clean:
	rm -rf $(BUILD) tests/__pycache__

.PHONY: build-sputnik-clip run-sputnik-clip bench-sputnik-clip gif-sputnik-clip
.PHONY: all build-sputnik run-sputnik bench-sputnik gif-sputnik run-cube run-sphere run-minimal-c run-sprites-c run-icosa-c bench-minimal-c bench-sprites-c bench-icosa-c run-lines-c run-minimal run-sprites run run-strips run-icosa run-teapot bench bench-redraw bench-strips bench-ring \
        bench-icosa bench-teapot run-spaceship bench-spaceship gif-spaceship run-spaceship-filled bench-spaceship-filled gif-spaceship-filled profile-xform profile-mesh profile-erase profile-sprites gif gif-sprites gif-strips gif-icosa gif-teapot gif-sphere test clean FORCE

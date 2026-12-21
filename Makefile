# Last Ditch development build. GNU Make 4.3 or newer is required.
.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

BUILD_DIR ?= build
PKG_CONFIG ?= pkg-config
PLATFORM ?= $(shell uname -s)

# The minimum SDL versions are the ones Debian 13 (trixie) ships. Newer
# SDL 3 releases stay compatible with them.
SDL_PACKAGES := sdl3-image sdl3-ttf sdl3
SDL_REQUIREMENTS := sdl3 >= 3.2.10, sdl3-ttf >= 3.2.2, sdl3-image >= 3.2.4

SDL_CPPFLAGS := $(shell $(PKG_CONFIG) --cflags $(SDL_PACKAGES) 2>/dev/null)
SDL_LDLIBS := $(shell $(PKG_CONFIG) --libs $(SDL_PACKAGES) 2>/dev/null)

WARNINGS := -Wall			\
	-Wextra					\
	-Wno-missing-braces		\
	-Wstrict-prototypes		\
	-Wold-style-definition	\
	-Wmissing-prototypes	\
	-Wvla

CFLAGS ?= -g

# The simulation must come out the same in every build: a debug build and an
# optimised one, and so a game saved by one and loaded by the other. The compiler
# may not fuse a multiply and an add into one rounding where the source has two,
# nor loosen floating point in any other way.
DETERMINISM_FLAGS := -ffp-contract=off -fno-fast-math

# Flags of the optimised build that `make release` makes in $(BUILD_DIR)/release.
RELEASE_CFLAGS := -O2 -g

SIMULATION_SOURCES := src/core/table.c	\
	src/core/memory.c					\
	src/core/log.c						\
	src/core/random.c					\
	src/core/snapshot.c					\
	src/core/color.c					\
	src/core/geometry/scalar.c			\
	src/core/geometry/vector.c			\
	src/core/geometry/quaternion.c		\
	src/core/geometry/orientation.c		\
	src/core/geometry/matrix.c			\
	src/core/geometry/bounds.c			\
	src/core/geometry/interpolation.c	\
	src/core/geometry/ray.c				\
	src/app/nation.c					\
	src/app/block.c						\
	src/app/direction.c					\
	src/app/area.c						\
	src/app/message.c					\
	src/app/dialog.c					\
	src/app/ladder.c					\
	src/app/blueprint.c					\
	src/app/design.c					\
	src/app/actor.c						\
	src/app/actor_grid.c				\
	src/app/world.c						\
	src/app/population.c				\
	src/app/held_block.c				\
	src/app/item.c						\
	src/app/rule.c						\
	src/app/survival.c					\
	src/app/life.c						\
	src/app/need.c						\
	src/app/trade.c						\
	src/app/construction.c				\
	src/app/judge.c						\
	src/app/scavenge.c					\
	src/app/raider.c					\
	src/app/combat.c					\
	src/app/task.c						\
	src/app/physics.c					\
	src/app/navigation.c				\
	src/app/action.c					\
	src/app/culture.c				\
	src/platform/platform.c				\
	src/app/control.c					\
	src/app/interact.c					\
	src/app/menu.c						\
	src/app/save.c						\
	src/app/title.c						\
	src/app/editor.c				\
	src/app/screen.c					\
	src/app/debug.c						\
	src/app/mesh.c						\
	src/app/skyline.c					\
	src/app/clock.c						\
	src/app/calendar.c					\
	src/app/fast_forward.c				\
	src/app/headless.c

GAME_SOURCES := src/app/render.c	\
	src/app/app.c					\
	src/lastditch.c

TEST_SOURCES := tests/test_main.c	\
	tests/test_core.c				\
	tests/test_tables.c				\
	tests/test_world.c				\
	tests/test_simulation.c			\
	tests/test_navigation.c			\
	tests/test_ruling.c				\
	tests/test_life.c				\
	tests/test_construction.c		\
	tests/test_combat.c				\
	tests/test_presentation.c

# The asset generator, which writes the generated models, textures and voxel
# designs into assets/. It is built and run only by `make assets`.
TOOL_SOURCES := tools/asset_tool.c	\
	tools/tool.c					\
	tools/image.c					\
	tools/box_model.c				\
	tools/actor_model.c				\
	tools/tile_pattern.c			\
	tools/recolor.c					\
	tools/model_data.c				\
	tools/texture_data.c

COMMON_OBJECTS := $(addprefix $(BUILD_DIR)/obj/,$(SIMULATION_SOURCES:.c=.o))
GAME_OBJECTS := $(addprefix $(BUILD_DIR)/obj/,$(GAME_SOURCES:.c=.o)) $(COMMON_OBJECTS)
TEST_OBJECTS := $(addprefix $(BUILD_DIR)/obj/,$(TEST_SOURCES:.c=.o)) $(COMMON_OBJECTS)
TOOL_OBJECTS := $(addprefix $(BUILD_DIR)/obj/,$(TOOL_SOURCES:.c=.o))

GAME := $(BUILD_DIR)/lastditch$(EXE_SUFFIX)
TEST := $(BUILD_DIR)/lastditch_tests$(EXE_SUFFIX)
ASSET_TOOL := $(BUILD_DIR)/lastditch_assets$(EXE_SUFFIX)

SHADER_SOURCE_DIR := assets/shaders
SHADER_OUTPUT_DIR := $(BUILD_DIR)/$(SHADER_SOURCE_DIR)/compiled

VERTEX_SHADERS := $(wildcard $(SHADER_SOURCE_DIR)/*.vert.hlsl)
FRAGMENT_SHADERS := $(wildcard $(SHADER_SOURCE_DIR)/*.frag.hlsl)

RUNTIME_FILES := $(shell find assets data -path assets/shaders/compiled -prune -o -type f -print)
STAGED_FILES := $(addprefix $(BUILD_DIR)/,$(RUNTIME_FILES))
BUILD_RULES := Makefile make/spirv.mk

ifeq ($(PLATFORM),Linux)
BUILD_RULES += make/linux.mk
include make/linux.mk
else ifeq ($(PLATFORM),Darwin)
BUILD_RULES += make/macos.mk
include make/macos.mk
else
$(error Make build supports Linux and macOS; detected $(PLATFORM))
endif

include make/spirv.mk

COMPILE_FLAGS = $(CPPFLAGS) $(SDL_CPPFLAGS) -Isrc -Itests -Idata $(CFLAGS) $(DETERMINISM_FLAGS) -std=c99 $(WARNINGS)

# clangd reads compile_commands.json for each file's flags. Make writes it
# from the source lists, so it covers every file without a rebuild.
COMPILE_DATABASE := compile_commands.json
COMPILE_DATABASE_SOURCES := $(sort $(SIMULATION_SOURCES) $(GAME_SOURCES) $(TEST_SOURCES) $(TOOL_SOURCES))
comma := ,
empty :=
space := $(empty) $(empty)
compile_database_arguments = $(subst "$(space)","$(comma)$(space)",$(patsubst %,"%",$(CC) $(COMPILE_FLAGS) -c $(1)))
compile_database_entry = {"directory": "$(CURDIR)", "file": "$(CURDIR)/$(1)", "arguments": [$(call compile_database_arguments,$(1))]}

.PHONY: all build run shaders check assets release release-check headless check-sdl compile-database
all: $(GAME) $(COMPILE_DATABASE)

build: all

run: all
	$(GAME)

shaders: $(SHADER_OUTPUTS)

# The optimised game, in $(BUILD_DIR)/release, for playing and for long fast forward runs.
release:
	$(MAKE) BUILD_DIR="$(BUILD_DIR)/release" CFLAGS="$(RELEASE_CFLAGS)" all

# The tests, against the optimised build.
release-check:
	$(MAKE) BUILD_DIR="$(BUILD_DIR)/release" CFLAGS="$(RELEASE_CFLAGS)" check

# A headless run of the optimised game: the simulation alone, with no window, for
# balancing. Options go in HEADLESS, as in make headless HEADLESS="--years 1".
headless: release
	"$(BUILD_DIR)/release/lastditch$(EXE_SUFFIX)" --headless $(HEADLESS)

check: $(TEST) $(COMPILE_DATABASE)
	$(TEST) "$(CURDIR)/assets"

# Writes every generated asset into assets/ from the tables in tools/.
assets: $(ASSET_TOOL)
	$(ASSET_TOOL) "$(CURDIR)/assets"

compile-database: $(COMPILE_DATABASE)

$(COMPILE_DATABASE): $(BUILD_RULES)
	$(file >$@,[)
	$(foreach source,$(COMPILE_DATABASE_SOURCES),$(file >>$@,  $(call compile_database_entry,$(source))$(if $(filter-out $(source),$(lastword $(COMPILE_DATABASE_SOURCES))),$(comma))))
	$(file >>$@,])
	@echo "Wrote $@ ($(words $(COMPILE_DATABASE_SOURCES)) files)"

check-sdl:
	@$(PKG_CONFIG) --print-errors --exists '$(SDL_REQUIREMENTS)' || { \
	    echo "SDL development packages are required. See docs/build.md." >&2; exit 1; }

$(BUILD_DIR)/obj/%.o: %.c $(BUILD_RULES) | check-sdl
	@mkdir -p "$(@D)"
	$(CC) $(COMPILE_FLAGS) -MMD -MP -c "$<" -o "$@"

$(GAME): $(GAME_OBJECTS) | $(STAGED_FILES) shaders
	$(CC) $(LDFLAGS) -o "$@" $^ $(SDL_LDLIBS) $(PLATFORM_LDLIBS) $(LDLIBS)

$(TEST): $(TEST_OBJECTS)
	$(CC) $(LDFLAGS) -o "$@" $^ $(SDL_LDLIBS) $(PLATFORM_LDLIBS) $(LDLIBS)

$(ASSET_TOOL): $(TOOL_OBJECTS)
	$(CC) $(LDFLAGS) -o "$@" $^ $(SDL_LDLIBS) $(PLATFORM_LDLIBS) $(LDLIBS)

$(STAGED_FILES): $(BUILD_DIR)/%: %
	@mkdir -p "$(@D)"
	cp "$<" "$@"

-include $(sort $(GAME_OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d) $(TOOL_OBJECTS:.o=.d))

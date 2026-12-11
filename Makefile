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

SIMULATION_SOURCES := src/core/table.c	\
	src/core/memory.c					\
	src/core/log.c						\
	src/core/random.c					\
	src/core/color.c					\
	src/core/geometry/scalar.c			\
	src/core/geometry/vector.c			\
	src/core/geometry/quaternion.c		\
	src/core/geometry/orientation.c		\
	src/core/geometry/matrix.c			\
	src/core/geometry/bounds.c			\
	src/core/geometry/interpolation.c	\
	src/core/geometry/ray.c				\
	src/app/data/actor_reference.c		\
	src/app/data/block_reference.c		\
	src/app/data/direction.c			\
	src/app/data/cell.c					\
	src/app/data/area.c					\
	src/app/data/path.c					\
	src/app/data/task.c					\
	src/app/data/item.c					\
	src/app/data/need.c					\
	src/app/data/ship.c					\
	src/app/data/message.c				\
	src/app/data/dialog.c				\
	src/app/data/ladder.c				\
	src/app/data/blueprint.c			\
	src/app/data/construction.c		\
	src/app/data/design.c			\
	src/app/data/nation.c				\
	src/app/data/actor.c				\
	src/app/data/station.c				\
	src/app/world.c						\
	src/app/population.c				\
	src/app/held_block.c				\
	src/app/item.c						\
	src/app/rule.c						\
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
	src/app/editor.c				\
	src/app/screen.c					\
	src/app/debug.c						\
	src/app/mesh.c						\
	src/app/skyline.c					\
	src/app/clock.c						\
	src/app/calendar.c					\
	src/app/fast_forward.c

GAME_SOURCES := src/app/render.c	\
	src/app/app.c					\
	src/lastditch.c

TEST_SOURCES := tests/test_main.c	\
	tests/test_core.c				\
	tests/test_data.c				\
	tests/test_world.c				\
	tests/test_simulation.c			\
	tests/test_navigation.c			\
	tests/test_ruling.c				\
	tests/test_construction.c		\
	tests/test_combat.c				\
	tests/test_presentation.c

COMMON_OBJECTS := $(addprefix $(BUILD_DIR)/obj/,$(SIMULATION_SOURCES:.c=.o))
GAME_OBJECTS := $(addprefix $(BUILD_DIR)/obj/,$(GAME_SOURCES:.c=.o)) $(COMMON_OBJECTS)
TEST_OBJECTS := $(addprefix $(BUILD_DIR)/obj/,$(TEST_SOURCES:.c=.o)) $(COMMON_OBJECTS)

GAME := $(BUILD_DIR)/lastditch$(EXE_SUFFIX)
TEST := $(BUILD_DIR)/lastditch_tests$(EXE_SUFFIX)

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

COMPILE_FLAGS = $(CPPFLAGS) $(SDL_CPPFLAGS) -Isrc -Itests -Idata $(CFLAGS) -std=c99 $(WARNINGS)

# clangd reads compile_commands.json for each file's flags. Make writes it
# from the source lists, so it covers every file without a rebuild.
COMPILE_DATABASE := compile_commands.json
COMPILE_DATABASE_SOURCES := $(sort $(SIMULATION_SOURCES) $(GAME_SOURCES) $(TEST_SOURCES))
comma := ,
empty :=
space := $(empty) $(empty)
compile_database_arguments = $(subst "$(space)","$(comma)$(space)",$(patsubst %,"%",$(CC) $(COMPILE_FLAGS) -c $(1)))
compile_database_entry = {"directory": "$(CURDIR)", "file": "$(CURDIR)/$(1)", "arguments": [$(call compile_database_arguments,$(1))]}

.PHONY: all build run shaders check check-sdl compile-database
all: $(GAME) $(COMPILE_DATABASE)

build: all

run: all
	$(GAME)

shaders: $(SHADER_OUTPUTS)

check: $(TEST) $(COMPILE_DATABASE)
	$(TEST) "$(CURDIR)/assets"

compile-database: $(COMPILE_DATABASE)

$(COMPILE_DATABASE): $(BUILD_RULES)
	$(file >$@,[)
	$(foreach source,$(COMPILE_DATABASE_SOURCES),$(file >>$@,  $(call compile_database_entry,$(source))$(if $(filter-out $(source),$(lastword $(COMPILE_DATABASE_SOURCES))),$(comma))))
	$(file >>$@,])
	@echo "Wrote $@ ($(words $(COMPILE_DATABASE_SOURCES)) files)"

check-sdl:
	@$(PKG_CONFIG) --print-errors --exists '$(SDL_REQUIREMENTS)' || { \
	    echo "SDL development packages are required. See build.md." >&2; exit 1; }

$(BUILD_DIR)/obj/%.o: %.c $(BUILD_RULES) | check-sdl
	@mkdir -p "$(@D)"
	$(CC) $(COMPILE_FLAGS) -MMD -MP -c "$<" -o "$@"

$(GAME): $(GAME_OBJECTS) | $(STAGED_FILES) shaders
	$(CC) $(LDFLAGS) -o "$@" $^ $(SDL_LDLIBS) $(PLATFORM_LDLIBS) $(LDLIBS)

$(TEST): $(TEST_OBJECTS)
	$(CC) $(LDFLAGS) -o "$@" $^ $(SDL_LDLIBS) $(PLATFORM_LDLIBS) $(LDLIBS)

$(STAGED_FILES): $(BUILD_DIR)/%: %
	@mkdir -p "$(@D)"
	cp "$<" "$@"

-include $(sort $(GAME_OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d))

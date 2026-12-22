# Building Last Ditch

## Debian development with GNU Make

Install the compiler, SDL development libraries and the shader compiler, then build, test and run:

- `sudo apt install build-essential pkgconf libsdl3-dev libsdl3-ttf-dev libsdl3-image-dev glslang-tools`
- `make -j build`
- `make check`
- `./build/lastditch`

The Make build uses GNU Make 4.3 or newer. It links against the installed SDL3, SDL3_ttf and
SDL3_image. The minimum versions are the ones Debian 13 ships: SDL3 3.2.10, SDL3_ttf 3.2.2 and
SDL3_image 3.2.4. Newer SDL 3 releases also work. It compiles the C files separately in C99 mode
and puts the game, assets, data and Vulkan shaders in `build/`. The default target updates runtime
files independently of linking.

Use `make shaders` to compile just the SPIR-V shaders.

## macOS development with GNU Make

Install Apple's Command Line Tools and the Homebrew dependencies, then build and run on the Mac:

- `xcode-select --install`
- `brew install make pkgconf sdl3 sdl3_ttf sdl3_image glslang spirv-cross`
- `gmake -j build`
- `gmake check`
- `./build/lastditch`

Run the first command only if the Command Line Tools are missing. Homebrew installs GNU Make as
`gmake`. Apple's own `make` is version 3.81, which builds the game and the tests but never writes
`compile_commands.json`, so clangd reports false errors on every file. To make plain `make` the GNU
one, put `/opt/homebrew/opt/make/libexec/gnubin` at the front of `PATH`. Run `gmake` again after
adding a source file, so that clangd learns its flags.

The build detects macOS automatically and produces a native executable for the installed
toolchain. It converts the HLSL shaders to Metal Shading Language and stages them with the assets
and data under `build/`. Use `gmake shaders` to generate just the Metal shaders.

Use a distinct `BUILD_DIR` when switching platforms, toolchains or build flags.

## Debug and optimised builds

`make -j build` and `make check` build without optimisation, for debugging. `make release` builds
the optimised game in `build/release/`, and `make release-check` runs the tests against it. Both
builds compile with `DETERMINISM_FLAGS`, which keep the compiler from fusing a multiply and an add
into one rounding or loosening floating point in any other way, so the two builds play the same
game to the bit and load each other's saved games.

## Generated assets

Some models, textures and voxel designs under `assets/` are generated, and the generated files are
checked in. The generator is a C program built from `tools/` with the same compiler and SDL
libraries as the game. It is driven by arrays of records: `tools/model_data.c` holds every model built
from boxes, and `tools/texture_data.c` holds the insignia and the raiders' recolored look. After
changing them, regenerate and commit the results:

- `make assets` writes every generated asset into `assets/`.
- `./build/lastditch_assets assets hoverbike` writes only the named ones. The names are those of
  the entries.

## Reference data

The C preprocessor reads three plain-text files in `data/`. Entry order defines the numeric IDs and
must stay stable for existing entries.

- `nation_types.def`: entries are `NATION(ID, name, texture, DIRECTION)`, where the direction is the
  side of the tower the nation belongs to.
- `face_types.def`: entries are `FACE(ID, texture)`.
- `block_types.def`: entries are `BLOCK(ID, name, FACE)` for a single texture, or
  `BLOCK_FACES(ID, name, EAST, WEST, NORTH, SOUTH, UP, DOWN)` for six textures.

IDs and face references use uppercase identifiers. Names and texture filenames use lowercase names
without extensions. Add a 64x64 PNG under `assets/textures/block/` for each new face texture, then
rebuild.

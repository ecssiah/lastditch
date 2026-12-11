# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Last Ditch is a C99 simulation game, built on SDL3, in which four judges rule four tribes on top of a tower. The player is the Lion judge. `README.md` describes the game as it currently plays and is kept up to date with every feature. `docs/data_model.md` lists every table and system.

## Commands

- `make -j` builds the game, `./build/lastditch` runs it, and `make check` builds and runs the tests. `make shaders` compiles only the shaders.
- The Makefile needs GNU Make 4.3+. On macOS that is Homebrew's `gmake`; see `build.md`. Under Apple's `/usr/bin/make` (3.81) the game and tests still build, but `compile_commands.json` is never written, because `$(file ...)` needs Make 4. clangd then reports false "file not found / unknown type `s32`" errors on every file. Trust the compiler output, not those diagnostics.
- `make check` always runs every suite in `TEST_SUITE_TABLE` (`tests/test_main.c`). There is no flag for a single suite or test. To focus on one, temporarily comment out the others in `TEST_SUITE_TABLE` or in a suite's `*_run` function. A full run takes a minute or two. Its only argument is the asset directory.
- The asset generators are `python3 tools/head_items.py`, `tools/combat_items.py`, `tools/ships.py` (the trading ship and the hoverbike) and `tools/insignia.py`. They use only the standard library and run from the repo root, writing models (`assets/model/*.obj`), textures and voxel designs.

## Project rules

- **No end-of-line comments.** Every comment goes on the line above the code it describes.
- **Allocate up front.** Memory is allocated in one large block up front and handed out in chunks, never during play:
  - Each database takes one `MemoryArena` (`src/core/memory.h`) at init. `World` takes `WORLD_MEMORY_BYTES`, `Population` takes `POPULATION_MEMORY_BYTES` and the renderer takes `RENDER_MEMORY_BYTES`.
  - Every table is set up from its database's arena by a `*_table_init(table, arena, capacity)` with a fixed capacity (`Constants: memory` in `constants.h`) and never grows. There are no `*_free` functions; the arena is released whole.
  - Inserts call `table_require_room`, which logs and exits on a full table. Growth that play can reach must ask first and back off, as `population_has_room_for_actor` does for raider arrivals and debug spawns.
  - Short-lived rows go in fixed pools inside their database (`ProjectileTable`, `HoverbikeTable`).
  - GPU buffers refilled each frame are created once at their largest. Meshes are refilled in place through one upload transfer buffer.
  - `test_simulation_memory` fails if minutes of play leave more heap blocks in use. A new table needs its `*_init` call in `world_init_tables`, `population_init_tables` or `render_init_staging`, and its bytes must fit the arena: each init logs `used of capacity` MB.
  - Tests set up standalone tables from `test_get_arena()`, and bare worlds or populations with `world_init_tables` / `population_init_tables`.
- **The player gets no behind-the-scenes information.** Everything the player learns comes from in-game sources. Menus never show the state of other tribes or of the raiders. An agent may report something to the player only if it observed it directly. Debug mode (`DEBUG_TOOLS_ENABLED`) is the only exception.
- **Documentation standard.** `docs/documentation_standard.md` is followed in every C file, and new code matches it:
  - Every type, table, constant group and function has a block with fixed fields; a function's block includes `Reads:`/`Writes:`, which say what data it touches.
  - A function declared in a header is documented once, at its prototype, and its definition carries `// Documented in <header>.`
  - Return types go on their own line.
  - Every struct member, enumerator and `#define` gets a comment on the line above, and column comments use the `[PK]`, `[FK -> Table.column]` and `[derived]` tags.
  - Prose is plain and descriptive, in the same voice as the existing comments and README.
- When a feature changes, update `README.md` (player-facing) and `docs/data_model.md` (tables and systems) in the same change.

## Architecture

**Layers.**
- `src/core` knows nothing of the game: tables, random streams, geometry, logging.
- `src/app` is the game.
- `src/platform` is the SDL boundary.
- The reference tables in `data/*.def` (nations, faces, blocks) are pulled in through the C preprocessor. Row order defines the IDs, so existing rows must not be reordered.

**Two databases of column-oriented tables.**
- `World` (`src/app/world.h`): cells, areas, links, ladders, breaches.
- `Population` (`src/app/population.h`): actors, tasks, paths, inventory, equipment, needs, ships, structures, projectiles, hoverbikes, and per-nation columns.
- A table is a struct of column arrays. Rows are only ever appended, and they are looked up by binary search on surrogate keys issued by a `Sequence` in increasing order, so rows are never deleted. Dead actors, for example, keep their rows (`ActorTable.condition`).
- Any table keyed by `actor_id` (tasks, paths, inventory, equipment, needs) gets a row when the actor is added.

**Simulation.**
- `action_update` runs the `WORK_TABLE` schedule (`src/app/action.c`) once per fixed 30 Hz step. The order of its rows is the order of the systems within a step: judges, clock, ships, raiders, needs, tasks, navigation, following, orientation, physics, combat.
- Rendering (`render.c`) and the HUD (`screen.c`) only read the databases.
- Agents work through a task list (`TaskTable`). When the list is empty, a raider plans for itself (`raider_plan`), and a tribe's agent first loots any body in view and otherwise asks its nation's rule for a plan (`RULE_TABLE[rule].plan`). This is in `task_step_agent` in `src/app/task.c`.
- The simulation is deterministic. Each concern draws from its own `Random` stream: `WORLD_SEED`, `POPULATION_SEED`, `WORK_SEED`, `BREACH_SEED` and `HOSTILE_SEED` in `constants.h`. A new draw on an existing stream changes everything after it. To add randomness to world generation without disturbing the rest, give it its own seed, as `world_construct_breaches` does.

**Naming.** The hostile, unaffiliated faction is the raiders (`raider.c`, `ACTOR_TYPE_RAIDER`, `RAIDER_*`). "Scavenge" is only the tribes' own gathering of server blocks: the Scavenge rule and `scavenge.c`. Fighting, shields, looting and fleeing are in `combat.c`.

## Things to register by hand

Nothing is discovered automatically:

- **New `.c` file:** add it to the Makefile source lists. Simulation code goes in `SIMULATION_SOURCES`; renderer and app-only code in `GAME_SOURCES`; tests in `TEST_SOURCES`.
- **New test suite:** add a row to `TEST_SUITE_TABLE`, bump `TEST_SUITE_COUNT` and declare it in `tests/test.h`.
- **New system:** add a row to `WORK_TABLE` and bump `WORK_COUNT`.
- **New task:** add a `TaskType` and a row in `TASK_TABLE` in the same order.
- **New actor column:** add it in `actor_table_reserve`, `actor_table_insert` and `actor_table_free`. Other tables follow the same pattern.
- **New item type:** it goes before `ITEM_TYPE_JUDGE_CROWN`, which must stay last. It needs entries in every item reference table, an `assets/model/<name>.obj` and an `assets/textures/item/<name>.png`. The presentation tests check both assets.

## Things that commonly break tests

- **Snapshot values.** Some tests pin exact values on purpose. When a change legitimately alters them, update them deliberately:
  - `TEST_WORLD_BLOCK_HASH` and `TEST_WORLD_MASK_HASH` (`tests/test_world.c`), after any change to world generation;
  - `TEST_MESH_VERTEX_COUNT` (`tests/test_presentation.c`);
  - the spawn table in `tests/test_simulation.c`;
  - HUD panel counts, which include `SCREEN_CROSSHAIR_PANEL_COUNT` during play.
- **Raiders.** They are placed on the first simulation step and fight any tribe's agent on their floor. A test about some other system sets `population.raiders_are_enabled = 0` after `population_init`.
- **Actors of no nation.** Raiders have `nation_type == NATION_TYPE_NONE` (equal to `NATION_TYPE_COUNT`). Never index a per-nation array with an actor's nation unless the actor is a tribe's agent or judge.

## Debug mode

`~` enters debug mode and `Enter` opens its command line (`src/app/debug.c`). The commands are `set <option> 0|1`, `list`, `time <share>` and `spawn ...`. `spawn` places a block, a station, an agent, a raider or a raider's hoverbike where the crosshair points. Spawned units hold their ground unless `free` is given. A command that must touch the world leaves a request in `Debug` (`time_request`, `spawn_request`), and `app.c` applies it after reading input.

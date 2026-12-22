# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Last Ditch is a tribal simulation in which four judges rule their tribes on top of a tower. It is written in C99, and its only dependencies are the SDL libraries: SDL3, SDL3_ttf and SDL3_image today. Everything in the project, the game, the tests and every tool and asset generator, is C built by the Makefile.

`README.md` describes the game as it currently plays and is kept up to date with every feature. `docs/data_model.md` lists every struct and system.

The documentation, all in `docs/` except the README:
- `docs/build.md`: building, the platforms, generated assets and the reference data.
- `docs/data_model.md`: every struct and system.
- `docs/documentation_standard.md`: source files hold no comments; what is documented, and where.
- `docs/style_guide.md`: how C code is laid out and named.
- `docs/behavior.md`: how a tribe is meant to behave on its own, and where that stands.
- `docs/design.md`: the game's overview and its intentions.

## Commands

- `make -j` builds the game, `./build/lastditch` runs it, and `make check` builds and runs the tests. `make shaders` compiles only the shaders. These are debug builds, at `-O0`. `make release` builds the optimised game (`-O2`) in `build/release/` (run `./build/release/lastditch`), about three to four times faster, and `make release-check` runs the tests against it in seconds.
- Every build compiles with `DETERMINISM_FLAGS` (`-ffp-contract=off -fno-fast-math`), so the debug and optimised builds play the same game to the bit and share save files. Never add a flag that loosens floating point (`-ffast-math`, `-Ofast`, contraction).
- The Makefile needs GNU Make 4.3+. On macOS that is Homebrew's `gmake`; see `docs/build.md`. Under Apple's `/usr/bin/make` (3.81) the game and tests still build, but `compile_commands.json` is never written, because `$(file ...)` needs Make 4. clangd then reports false "file not found / unknown type `s32`" errors on every file. Trust the compiler output, not those diagnostics.
- `make check` always runs every suite in `TEST_SUITE_RECORD` (`tests/test_main.c`). There is no flag for a single suite or test. To focus on one, temporarily comment out the others in `TEST_SUITE_RECORD` or in a suite's `*_run` function. A full run takes a minute or two. Its only argument is the asset directory.
- A check inside a loop never counts once per pass. Put `TEST_TALLY_BEGIN()` before the outermost loop and `TEST_TALLY_END()` after it (`tests/test.h`): every check in between, those of helpers it calls included, is gathered and asserted once, and a failure reports how many failed and the first. A `return` out of the middle of a tallied loop fails the suite.
- `make headless HEADLESS="..."` builds the optimised game and runs the simulation headless; see Headless runs below.
- Scripts of your own in the scratchpad run with `python3 -P`, so that a file named like a module (`glob.py`) is not imported in its place.
- `make assets` builds and runs the asset generator. Its workflow, and how to add a generated asset, is in `tools/CLAUDE.md`.

## Headless runs

`./build/release/lastditch --headless [options]` (or `make headless HEADLESS="[options]"`, which builds the release first) runs the whole simulation with no window, renderer or assets, at about 3000x real time: six game months in about 35 seconds, a year in about 70 seconds, four years in five to six minutes (give the command a long timeout). It prints a report every `--report-days` (default 7) and a final one for the whole run: for each tribe its classes, agents, children, births, newcomers, deaths by fighting and by old age, couples, stability, devotion, money, food, water, food and water made, hungry agents, stacks, projects, homes and beds, and the raiders in the tower and killed.

Options: `--days N`, `--months N`, `--years N` (they add up; six months if none), `--report-days N`, `--nation bear|eagle|lion|wolf|none` (the player's tribe; `none` is the default), `--no-raiders`.

### When to use it

`make check` tells whether the code is right; a headless run tells whether the game plays right. Run one whenever a change could move how the game plays out over game time, and whenever the user asks how tribes fare or something seems off in play:
- any change to combat, raiders, needs, trade, scavenging, building, life (births, ageing, deaths), laws, or a constant they read;
- before answering a balancing question, so that the answer rests on numbers, not on reading code;
- before and after a change, to show what it did. The simulation is deterministic, so two runs of the same code and options give the same report, and any difference between a run before a change and one after it is the change's doing.

Run at least six months (`--months 6`), a year for anything slow such as births and ageing, and with `--report-days 28` or more when only the trend matters. Give the user the figures that matter, from both runs when comparing.

### Never write a one-off harness for this

If a question needs something the report does not show (shots fired, flights, where agents die, anything new worth watching), add it to `HeadlessReport` and `headless_write_report` in `src/app/headless.c`, so that it is there for the next time. A temporary diagnostic print is fine for chasing one bug, but take it out after.

The headless run is a permanent feature: it will run the player's ruling schematic before the game starts. Its report shows every tribe's hidden figures, which is right for balancing; whatever a player is shown of such a run must keep to the rule that the player gets no behind-the-scenes information. It must keep working, so it needs nothing but the simulation (no SDL video, renderer or assets), and `test_simulation_headless` checks it. `headless_run` leaves the world and population as they end, for the caller to inspect, play on from or take down with `population_quit` and `world_quit`.

## Project rules

- C and SDL are the only dependencies. Nothing added to the project may bring in another language, runtime or library: no Python, no shell or other scripting tools, no third-party C libraries. The one exception is another official SDL extension library (such as SDL3_mixer or SDL3_net) when a feature needs it; add it to `SDL_PACKAGES` and `SDL_REQUIREMENTS` in the Makefile and to the install lines in `build.md`. A tool or generator that will stay in the repository is written in C, following the rules below, listed in the Makefile and built and run by it, as `tools/` and `make assets` are. Python and other scripts are fine for your own temporary work (checking output, comparing files, one-off edits) as long as they stay in the scratchpad and nothing in the project depends on them.
- Keep documentation plain. Every documentation file is markdown (`.md`) and uses only headings, simple lists, plain paragraphs and single backticks around a code snippet or name. No tables, fenced code blocks, bold or italics, links, quotes or HTML. Write what a table would hold as a list, and an example as list items with one snippet each.
- Follow `docs/style_guide.md` for layout: lines of at most 100 characters, long expressions and conditions wrapped in parentheses one operand to a line, and the naming rules. New and changed code follows it; old code is reformatted only when its function is next changed.
- No comments. Source files, `.def` files, shaders and build files hold none: no file banners, no comments on functions, types, struct members or constants, none inside functions. Add a comment only when one is explicitly requested. See `docs/documentation_standard.md`.
- Allocate up front. Memory is allocated in one large block up front and handed out in chunks, never during play:
  - `World`, `Population` and the renderer each take one `MemoryArena` (`src/core/memory.h`) at init: `WORLD_MEMORY_BYTES`, `POPULATION_MEMORY_BYTES` and `RENDER_MEMORY_BYTES`.
  - Every list is set up from its owner's arena by a `*_list_init(list, arena, capacity)` with a fixed capacity (the capacities in `constants.h`) and never grows. There are no `*_free` functions; the arena is released whole.
  - Adding calls `memory_require_room`, which logs and exits on a full list. Growth that play can reach must ask first and back off, as `population_has_room_for_actor` does for raider arrivals and debug spawns.
  - Short-lived things go in fixed pools inside the struct that owns them (`Population.projectile`, `Population.shuttle`).
  - Saved games are snapshots of `World` and `Population` (`src/core/snapshot.h`, `src/app/save.h`): the struct as it is and the arena as far as it is used, read back into lists freshly set up. So neither may hold a pointer except into its own arena, and its lists must be set up in the same order and at the same capacities every time. Bump `SAVE_FORMAT_VERSION` whenever the layout of `World`, `Population`, `Culture` or `Action` changes, or of a struct they hold, such as `Agent`; the size check alone misses a reordering.
  - GPU buffers refilled each frame are created once at their largest. Meshes are refilled in place through one upload transfer buffer.
  - `test_simulation_memory` fails if minutes of play leave more heap blocks in use. A new list needs its `*_init` call in `world_init_lists`, `population_init_lists` or `render_init_staging`, and its bytes must fit the arena: each init logs `used of capacity` MB.
  - Tests set up standalone lists from `test_get_arena()`, and bare worlds or populations with `world_init_lists` / `population_init_lists`.

- Search near, never everywhere. Nothing in the simulation finds what is near a place by scanning a whole list. Partition the space and look only at the part around the place: `ladder_list_find_at` / `ladder_list_find_touching` follow the ladders' cell columns, `actor_grid_find` lists the agents of the squares about a rectangle of a floor (`Population.actor_grid`, rebuilt as the task and combat systems begin), `structure_grid_find` the tribes' projects near a rectangle (`Population.structure_grid`, added to as each project starts), `world_find_area` and `area_floor_index_find_overlapping` the areas at a cell or over a rectangle, and `area_link_index_get_indices` the links of one area. A new kind of search gets an index of its own, returns its results in ascending order, and picks among equals by place in the list, so its result does not depend on the index's order. Looping over every agent to update each is fine; looping over a list to find the entries near a place is not.
- Only the player's actor runs physics. Every unit the simulation steers moves over the cells (`AGENT_MOTION_GRID`, `physics_move_on_grid`): along its route, standing on the block under its middle, falling straight down its column. Continuous collision (`AGENT_MOTION_PHYSICS`, the capsule) is for the actor the player drives alone.
- The player gets no behind-the-scenes information. Everything the player learns comes from in-game sources. Menus never show the state of other tribes or of the raiders. An agent may report something to the player only if it observed it directly. Debug mode (`DEBUG_TOOLS_ENABLED`) is the only exception.

- When a feature changes, update `README.md` (player-facing) and `docs/data_model.md` (structs and systems) in the same change.

## Architecture

### Layers

- `src/core` knows nothing of the game: memory arenas, random streams, geometry, logging.
- `src/app` is the game. Every type is declared in the header of the module that owns it, with its functions beside it in the matching `.c`: `Task` in `task.h`, `Path` in `navigation.h`, `Ship` in `trade.h`, the vertex formats in `mesh.h`. There is no separate directory of data structures.
- `src/platform` is the SDL boundary.
- The reference data in `data/*.def` (nations, faces, blocks, each tribe's personal names and surnames) are pulled in through the C preprocessor. Entry order defines the IDs, so existing entries must not be reordered or removed; new entries go at the end. A saved game keeps names and surnames as indexes into `names_<nation>.def` and `surnames_<nation>.def`.

### World and Population

- `World` (`src/app/world.h`): the cells, and the lists of areas, links, ladders and breaches.
- `Population` (`src/app/population.h`): the `AgentList`, ships, structures, projectiles, shuttles, households, each tribe's family tree, the immigrant ships, messages and per-nation values.
- Everything that acts is an `Agent` (`src/app/agent.h`): the tribes' members, the judges, the traders and the raiders, told apart by `Agent.role`. A judge is an agent like any other of its tribe, with the judge role. An agent holds its own needs, items, worn items, task list and route; `agent_has_tasks` and `agent_has_needs` tell which roles use them.
- Each agent has a unique `id`, issued by the list and never reused. The list keeps the agents in id order and finds one by binary search (`agent_list_find`, which returns NULL for an agent that is gone). Systems take an `Agent *`, which stays good until an agent is removed from the list. An id is stored only where one agent refers to another (`target_id`, `FamilyMember.mother_id` and its like, `Ship.trader_id`, `Population.judge_id`).
- An agent leaves only through `population_remove_actor`: a departing raider, one taken by old age, or a body that has decayed. The dead stay in the list (`Agent.condition`) for three months first, so anything that holds an agent id must expect `agent_list_find` to return NULL.
- Areas, links and structures work the same way: a list in id order, found by id, never reused. The derived indexes (`actor_grid`, `structure_grid`, the area floor index, the area link index) are search helpers built over the lists.

### Simulation

- `action_update` runs the `WORK_RECORD` schedule (`src/app/action.c`) once per fixed step, `SIMULATION_STEPS_PER_SECOND` (15) to a second. The order of its entries is the order of the systems within a step: remember, judges, life, clock, messages, ships, raiders, raider stays, needs, tasks, navigation, following, orientation, physics, combat.
- Rendering (`render.c`) and the HUD (`screen.c`) only read `World` and `Population`.
- Agents work through a task list (`Agent.task`). When the list is empty, a raider plans for itself (`raider_plan`), and a tribe's agent first loots any body in view and otherwise decides for itself (`survival_plan` in `src/app/survival.c`): it chooses an `ActivityType` (rest, care, home, produce, trade, salvage, scavenge, worship, build) from its own needs, components, money and provisions and its tribe's stacks, yard and buildings, stores it in `Agent.activity`, and plans the next step of it. This is in `task_step_agent` in `src/app/task.c`.
- The choice is data. `ACTIVITY_RECORD` says when each activity is wanted and how it is planned, and `SURVIVAL_PRIORITY` the order they are considered in. A new behaviour is a new record and a place in that order, never another branch in `survival_choose_activity`. This is where a law is one day to weigh in.
- Laws shape choices; they never give orders. There are no laws yet: every tribe lives by the same baseline, held in constants (`NEED_REST_*`, `SURVIVAL_*`, `CONSTRUCTION_STRUCTURE_LIMIT`, `LIFE_BIRTH_CHANCE_PER_YEAR`, `LIFE_CHILDREN_PER_WOMAN_MAX`). A judge's laws are to change how agents make their own choices, never put agents into a mode. See The legal system below.
- Decide slowly, act every step. Motion and the work of the task in hand run every step; decisions run on slower clocks. A whole system that decides goes in `WORK_RECORD` with a frequency (judges every `JUDGE_DECISION_STEPS`, raider stays every `DECISION_STEPS`) and counts its timers down by the steps it stands for. A decision each actor makes for itself is staggered by actor id so they spread across steps: `population_is_deciding(world->clock.step, actor_id)` for the general `DECISION_STEPS` cadence, or its own interval in the same pattern (`COMBAT_SCAN_STEPS`, `SCAVENGE_SCAN_STEPS`).
- Durations are written in game time and never as raw step counts: `STEPS_FROM_SECONDS(n)` or `STEPS_FROM_MILLISECONDS(n)` for a constant counted in steps, and a rate per second divided by `SIMULATION_STEPS_PER_SECOND` (or times `FIXED_FRAME_TIME_32`) for anything applied per step, so that changing the step rate keeps the game's pace. Tests that let time pass do the same.
- Rendering draws what moves between the last two steps from the `previous_*` members `work_remember` fills (`Render.blend`). Something new that moves on screen needs a previous member filled there, or it is drawn a step behind or jumps.
- The simulation is deterministic. Each concern draws from its own `Random` stream: `WORLD_SEED`, `POPULATION_SEED`, `WORK_SEED`, `BREACH_SEED`, `HOSTILE_SEED`, `LIFE_SEED` (`Population.life_random`, pairing, births and old age) and `IMMIGRANT_SEED` in `constants.h`. A new draw on an existing stream changes everything after it. To add randomness to world generation without disturbing the rest, give it its own seed, as `world_construct_breaches` does. A draw about one actor that must not shift anyone else's (its name, its gender, its starting age) comes from a stream of its own, seeded with a seed of its kind and the actor's id (`population_seed_stream`: `NAME_SEED`, `SURNAME_SEED`, `GENDER_SEED`, `CLASS_SEED`, `LIFE_SEED`).
- Time. The world clock counts steps; `clock_get_world_seconds` turns them into calendar seconds. A day is `DAY_LENGTH_SECONDS` (600) of play, so a calendar second is far shorter than a real one, and a game year (13 months of 28 days and a New Year Month of 1 day, 2 in leap years: 365 days) is about 61 hours of play. Ages, births, old age and the decay of bodies are in calendar time (`LIFE_*`); fighting, walking and work are in real seconds. That gap is still open: births come too slowly to make good any steady loss in a fight (immigration does that for now), and the day length has not been retuned.

### Lives

Every actor has a `gender` and, apart from raiders, a name from its nation's `data/names_<nation>.def` and a `birth_seconds`. `life_update` (`src/app/life.c`, the `life` system) grows children up at `LIFE_ADULT_AGE`, takes the old from `LIFE_OLD_AGE_START`, lets a well woman with a living partner have a child with a chance of `LIFE_BIRTH_CHANCE_PER_YEAR`, up to `LIFE_CHILDREN_PER_WOMAN_MAX` and only while her household has room, and removes bodies `LIFE_BODY_DECAY_SECONDS` (three months) after `death_seconds`. Children are agents (`is_child`) on smaller bodies; they only rest, are fed by their parents, wear nothing and are born into a class, whose hat and arms they take up when grown. The body drawn is `ACTOR_BODY_OF(gender, is_child)`: man, woman, boy or girl.

### Naming

The hostile, unaffiliated faction is the raiders (`raider.c`, `AGENT_ROLE_RAIDER`, `RAIDER_*`). "Scavenge" is only the tribes' own gathering of server blocks: `ACTIVITY_SCAVENGE` and `scavenge.c`. Fighting, shields, looting and fleeing are in `combat.c`.

## How tribes live

The target, and what every change to behaviour is measured against: four tribes that build, gather and go on in a simple, stable way with no one telling them to. Agents keep themselves healthy, adults pair off and have children at a modest rate, and every household builds a home. `docs/behavior.md` holds the design.

There is no legal system. Laws, and the enforcements a judge selects for those who break them, are the intended next layer, to weigh on the choices agents already make; build none of it until asked. Do not leave half of it in place either: no law module, page or per-nation flag until there is a law to use it.

### How it works now

- `src/app/judge.c` holds `judge_get_nation`, `JUDGE_FIRST_SCAVENGE_FLOOR` and `judge_update`, which every `JUDGE_DECISION_STEPS` refreshes the figures agents decide from and moves each nation's stability and devotion. These are measures of a tribe, not laws.
- Stability and devotion are never shown to the player. A well agent of the player's tribe says when its people are restless or its faith fading, and that is all the player learns.
- Every tribe's agent is born into a class (`Agent.class_type`), the one its tribe has fewest of, and keeps it.
- At the start the Eagle scavenges down to floor 8, the Lion and the Wolf to floor 10, and the Bear to floor 13; the player's tribe goes to floor 11 (`SCAVENGE_FLOOR_RANGE`).
- Components, money, food and water belong to each agent. Only the stacks of server blocks are shared. Agents salvage blocks into components, which make food and water at stations or are sold; whole blocks are never sold. Parents feed their children.
- Survival and component yield are kept generous during early development.
- Families (`family_tree.c`): each tribe has one family tree, the only record of who is related to whom, so look relatives up there and never copy them onto `Agent`. Surnames are held there and pass from father to child (`family_tree_set_parents`, the one place to change when a judge may decide it). Partners keep their own.
- Homes (`home.c`): adults start single; partners are never relations, cousins included; only partners have children. Every adult belongs to a household that builds one apartment, on the roof or as a floor over another household's, and nothing else is built until it has a purpose (`CONSTRUCTION_STRUCTURE_LIMIT` is 0). Keep the two inner rows before a home's door clear: a block there strands those inside. Resting recovers energy on the roof and above it, never below the roof.
- Starting a building re-cuts the floor's areas and links (`world_carve_area`), so routes follow new walls. Blocks placed any other way do not.
- A second ship brings newcomers (`immigration.c`) until a tribe has `IMMIGRATION_MEMBER_MAX` members.

### What goes wrong in a living tribe

- An agent has `INVENTORY_CAPACITY` (4) slots and nothing throws items away. Never have one pick up what it cannot use: full slots jam every later pickup and can hold a station for the whole tribe.
- A station, a furnishing spot or a place in line is used by one agent at a time. Whatever claims one must be freed by death, interruption and a full inventory, or a tribe starves behind it.
- A figure worked out per head (devotion, stacks held in reserve) has to say whether children count. Births change it slowly, so it shows only in runs of years.
- Without immigrants a tribe of 32 grows to about 100 in 50 years and falls back as everyone becomes kin (`test_life_century`).
- Calm short runs hide slow drift. Check births, devotion and homes over four years (`--years 4`).

### The intended shape of a game

The near floors (`RAIDER_NEAR_FLOOR_COUNT`, the eight below the roof) hold one weak raider each, well below the tribes' level, and every judge's starting floor lies among them. The early game is meant to be easy: tribes build stable, fairly advanced settlements, their soldiers win most fights, and each tribe develops the character of the way it is ruled. Serious opposition starts below the near floors, where raiders' numbers and levels climb steeply, and a tribe meets it only as its judge pushes down the tower to advance. Agents are to advance with experience of fighting and building; that is not built yet, and the early game exists to give them a fair chance to gain it.

### Planned, not built

Laws and their enforcement; experience and advancement of agents; judge-level building projects beyond the agents' basic structures; new purposes for building; laws that send a tribe deeper; a ruling schematic the player sets out and has played out by a headless run before the game starts; retuning the length of a day so that generations pass at a pace that fits the fighting.

### Checking a change to how tribes live

Run `make check` (`test_society_tribes_survive` checks that every tribe keeps itself going), then a headless run of at least six months before and after the change, and report how each tribe's agents, children, births, couples, homes, deaths, stability, devotion, money, food, water, hungry agents, stacks and projects moved.

## Things to register by hand

Nothing is discovered automatically:

- New `.c` file: add it to the Makefile source lists. Simulation code goes in `SIMULATION_SOURCES`; renderer and app-only code in `GAME_SOURCES`; tests in `TEST_SOURCES`; the asset generator in `TOOL_SOURCES`.
- New generated asset: see `tools/CLAUDE.md`.
- New test suite: add an entry to `TEST_SUITE_RECORD`, bump `TEST_SUITE_COUNT` and declare it in `tests/test.h`.
- New system: add an entry to `WORK_RECORD` and bump `WORK_COUNT`.
- New task: add a `TaskType` and an entry in `TASK_RECORD` in the same order.
- New agent member: add it to `Agent` in `agent.h`, give it its starting value in `agent_list_add`, document it in `docs/data_model.md`, and bump `SAVE_FORMAT_VERSION`. Other structs follow the same pattern.
- New surname: append `SURNAME("...")` to the end of `data/surnames_<nation>.def`; never reorder or remove an entry.
- New personal name: append `NAME("...", MALE|FEMALE)` to the end of `data/names_<nation>.def`; never reorder or remove an entry, since saves keep names by index.
- New item type: it goes before `ITEM_TYPE_JUDGE_CROWN`, which must stay last. It needs entries in every item reference array, an `assets/model/<name>.obj` and an `assets/textures/item/<name>.png`. The presentation tests check both assets.

## Things that commonly break tests

- Snapshot values. Some tests pin exact values on purpose. When a change legitimately alters them, update them deliberately:
  - `TEST_WORLD_BLOCK_HASH` and `TEST_WORLD_MASK_HASH` (`tests/test_world.c`), after any change to world generation;
  - `TEST_MESH_VERTEX_COUNT` (`tests/test_presentation.c`);
  - the spawn records in `tests/test_simulation.c`;
  - HUD panel counts, which include `SCREEN_CROSSHAIR_PANEL_COUNT` during play.
- The player's tribe. `population_init` leaves `judge_id` empty, as at the start of a session before a tribe is chosen. Tests start from `test_init_population`, which then gives the player the Lion, as a new game as the Lion begins.
- Households and immigrants. A test that wants tribes without households calls `test_leave_homes`, and `test_init_population` turns immigration off (`immigration_is_enabled`).
- Spawn height. A new agent set down on a floor spawns at the height of `nation_get_home` and drops from there. Spawned lower, its body starts inside the floor and falls through the tower.
- Stocked yards. `world_init` stocks every tribe's yard with piles of server blocks (`world_stock_yard`, `YARD_STOCK_*`). A test that watches agents fill an empty yard, or counts exactly what a tribe has to trade, calls `test_clear_yard_stock` after `world_init`.
- Raiders. They are placed on the first simulation step and fight any tribe's agent on their floor. A test about some other system sets `population.raiders_are_enabled = 0` after `population_init`.
- Tribes act on their own. From the first step every tribe's agents scavenge, trade and build as their needs and wealth say. A test about something else, and any test on the shared world from `test_get_world()`, calls `test_keep_tribes_home` so they stay home. A tribe whose stacks run low still scavenges, so a test that runs on for longer also enriches that tribe's platform with `test_enrich_platform`. A test that wants an activity sets up the circumstances that lead to it (empty packs and components for trading, empty stacks for scavenging, a raised `nation_structure_limit` for building), and calls `task_interrupt` to have an agent decide again at once.
- Traders. Each nation's trader is an actor of that nation (`AGENT_ROLE_TRADER`, `Ship.trader_id`), placed after the judges, with items and worn items but no tasks, route or needs (`agent_has_tasks` and `agent_has_needs` are false for it). It is not an agent: anything that counts or rules a tribe's agents tests `AGENT_ROLE_MEMBER`, never just the nation.
- Births and deaths. A test that lets calendar time pass, or that counts a tribe's agents, may see children born and the old or the long dead removed. `test_life.c` sets the time and the ages it needs (`birth_seconds`, `last_birth_seconds`) and uses a hundred years where it needs a chance to be a certainty.
- Shields recharge. A shield left unhit for `SHIELD_RECHARGE_DELAY_STEPS` recharges. A test that drains one and then lets time pass must expect it to fill again, and an armed agent hit below `COMBAT_RETREAT_SHARE` of its charge flees.
- Actors of no nation. Raiders have `nation_type == NATION_TYPE_NONE` (equal to `NATION_TYPE_COUNT`). Never index a per-nation array with an actor's nation unless the actor is a tribe's agent or judge.

## Debug mode

`~` enters debug mode and `Enter` opens its command line (`src/app/debug.c`). The commands are `set <option> 0|1`, `list`, `time <share>` and `spawn ...`. `spawn` places a block, a station, an agent, a raider or a raider's shuttle where the crosshair points. Spawned units hold their ground unless `free` is given. A command that must touch the world leaves a request in `Debug` (`time_request`, `spawn_request`), and `app.c` applies it after reading input.

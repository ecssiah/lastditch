# Data model

Last Ditch keeps its simulation state in plain structs. `World` and `Population` hold all of
it, and each is one struct that holds its parts directly: a few arrays set up once at the
start, and a handful of lists, pools and per-nation arrays inside it. Behaviour lives in
systems: plain functions that take `World` and `Population`, or the agent they work on, and
change them. There are no objects that own both data and behaviour.

This document describes the conventions and then the structs. It is a map; the members and
signatures themselves are in the headers, which hold no comments.

## 1. Concepts and conventions

### Plain structs

Everything is a struct whose members are its fields, and a thing that exists many times is
an array of those structs. An agent is one `Agent` holding everything about it, from its
position and needs to the items it carries, the tasks it has and the route it walks. A
system takes the `Agent` it works on by pointer and reads and writes its members. A
member that is a vector is a `Vec3` or `IVec2` of `core/geometry.h`, indexed by `Axis` where
a pass works one axis at a time (`agent->position.v[AXIS_Z]`).

- Members are named after what they hold, in the singular.
- A member uses the narrowest type that holds its domain: `u8` for flags and for the
  enumerations that are stored small, `s32` for counts and ids, `f32` for amounts.
- A member that refers to another thing holds its id, not a pointer.
- An item is a fat struct: `Item` holds every characteristic any item has, a characteristic
  that means nothing to a type stays zero, and an item is moved whole, by plain copy, from
  the world to an inventory to a slot of the body. A new characteristic is one new member
  of `Item`.
- Structs whose layout is dictated by the GPU (vertex structs) are exactly the layout that
  is uploaded.

### World and Population

`World` (`src/app/world.h`) holds the places: the cells, the areas and the links between
them, the ladders, the breaches, the items lying about and the clock. `Population`
(`src/app/population.h`) holds the people and what they do: the agents, the trading ships,
the projectiles and shuttles, the buildings the nations plan, the message log and the
per-nation figures. A system that touches both takes both.

`World` holds, in brief:

- `cell`: an array of `WORLD_VOLUME_IN_CELLS` `Cell` structs, the voxel grid, always full.
  A `Cell` is a `block_type` and a `direction_mask` that is derived from the blocks around
  it. Faces are not stored per cell: they are `BLOCK_FACE_TYPE[block_type][direction]`.
- `area`, an `AreaList`, and `link`, a `LinkList`: the rectangular areas of each floor
  and the doorways and vertical links between them. Areas of one floor never overlap. Walk
  links join two areas of one floor; vertical links join a floor to the one above it. The
  floor of a link is the floor of its areas, and is not stored twice.
- `area_floor_index`, `area_link_index`, `area_change_set`: the derived indexes over the
  areas and links, and the batch of staged edits, described below.
- `ladder`, a `LadderList`: the ladders of the vertical links. They are models, not part
  of the cells.
- `item`, a `WorldItemList`: the items lying anywhere on a floor, as `WorldItem` structs
  (an `Item`, a real-numbered position and an id). They are not blocks: they are off the
  cell grid, a cell can hold several, and agents walk through them. The list is empty at
  present.
- `breach` and `breach_count`: the gaps broken through the outer walls of every tower
  floor, `BREACHES_PER_FLOOR` to a floor, each a `Breach` of floor, side and the cell just
  inside where a shuttle puts a raider in. Filled once by `world_init` from `BREACH_SEED`.
- `clock`, `random` and `sector_dirty`: the time of day, the stream of world generation and
  a flag for each sector of blocks the renderer must mesh again.

`Population` holds, in brief:

- `agents`, an `AgentList`: every agent. See below.
- `actor_grid` and `structure_grid`: derived indexes for searches near a place.
- `search`: the scratch storage of the route searches (`NavigationSearch`).
- `ship`: one `Ship` for each nation, in `NationType` order: its phase, stock, ticket
  counter, position and the id of the agent who is its trader.
- `message`, a `MessageLog`: a fixed array of `Message` structs, what the game has told the
  player lately, oldest first, each a line of text and an age.
- `dialog`: what an agent last said to the player's judge, while the conversation lasts.
- `projectile` and `shuttle`: fixed pools, described below.
- `structures`, a `StructureList`: the buildings the nations have planned and the slices
  they are made of.
- The per-nation arrays, one entry for each `NationType`, whose names begin `nation_`.
- The random streams `random`, `hostile_random` and `life_random`, the counters
  `combat_step` and `raider_arrival_wait`, and the flags `raiders_are_placed` and
  `raiders_are_enabled`.

The per-nation arrays are indexed by nation type. `nation_scavenge_floor` is the lowest
floor a nation's agents scavenge down to, `nation_structure_limit` the most projects they
put up, `nation_stability` and `nation_devotion`
how settled and how devout it is.
`nation_pile_value` and `nation_held_value` are derived counts of the components it has in
its piles and in its agents' hands, `nation_agent_count` of its living agents, and
`nation_yard_is_full` whether its yard has a spot left. `station_batch` holds the loads in its food and water stations,
`nation_made_count` how much they have made in all, `nation_station_value` is the
component value put into its metalcrafting station while it
is raised, and `nation_insignia_block` and `nation_corner_post_block` the generations of
its insignia and corner post that it sets into what it builds now. See "Survival" and
"Classes, stability and devotion" in section 3.

`Population.raiders_are_placed` is set once the tower's floors have had their first
raiders, and `Population.raiders_are_enabled`, set by `population_init`, lets raiders come
at all; a test about something else, or a headless run given `--no-raiders`, clears it
before the first step.

### Memory is taken once

`World`, `Population` and the renderer each take one block of memory from the system when
they start, a `MemoryArena` (`src/core/memory.h`): `World` takes `WORLD_MEMORY_BYTES` in `world_init`, `Population`
takes `POPULATION_MEMORY_BYTES` in `population_init`, and the renderer takes
`RENDER_MEMORY_BYTES` for its staging lists in `render_init`. Every array and list is set
up from its owner's block once, by its `*_init` function, with room for every entry it
will ever hold: the capacities are constants of `src/app/constants.h`, set
well above what a long game needs (`AGENT_CAPACITY`, `AREA_CAPACITY`, `LINK_CAPACITY`,
`LADDER_CAPACITY`, `STRUCTURE_CAPACITY` and so on). Nothing grows after that and nothing is
freed on its own; the whole block goes back at once when its owner is released.

An add checks its list's room and a full list is a fault of its capacity: it is logged and
the program exits. Where play itself can fill a list, the code asks first and backs off:
raiders stop arriving, and the debug command line stops spawning, once
`population_has_room_for_actor` says the agent list is full. A debug overlay with no room
left leaves route lines out.

Pools of short-lived things, the projectiles and the shuttles, are fixed arrays inside
`Population`, `PROJECTILE_CAPACITY` and `SHUTTLE_CAPACITY` long, each entry with an
`is_active` flag. Firing or sending a shuttle takes a free entry and never allocates. The
messages are a fixed array of `MESSAGE_CAPACITY` too. The renderer's GPU buffers are made
once as well: every buffer a frame refills is made at its largest, and a sector's or a
design's mesh is refilled in place, its buffer made again only when the mesh outgrows it.
The test `test_simulation_memory` plays minutes of every system at work and checks that
the system's heap holds no more blocks at the end than at the start.

Because every list is set up in the same order and at the same capacity, the arenas of
`World` and `Population` are laid out the same way every time: only where they lie in memory
differs. That is what saved games rest on. `snapshot_write` (`src/core/snapshot.h`) writes the
struct as it is and its arena as far as it is used, long runs of one byte as counts.
`snapshot_read` reads it back into one freshly set up with `world_init_lists` or
`population_init_lists`: a word of the struct holding a pointer into the fresh arena, at
the offset the saved word held into the saved one, keeps the fresh pointer; everything
else comes from the file, and the arena keeps its own record. So every pointer `World` or
`Population` holds must point into its own arena; a pointer to anything else would come back stale.
Neither may hold a pointer to a thing that moves: ids, not pointers, are what is
kept. `SAVE_FORMAT_VERSION` (`src/app/save.h`) is bumped whenever the layout of `World`,
`Population`, `Culture` or `Action` changes, since the size check alone misses a
reordering.

### Agents and how they are found

An `Agent` (`src/app/agent.h`) is everything that moves through the world: a tribe's
members, the judges, the traders and the raiders. `AgentList` holds them in one array,
`agent`, with a `count`, a `capacity` and the `next_id` to issue.

- Every agent has an `id`, unique and issued by the list in increasing order, never
  reused. `AGENT_ID_NONE` (-1) means no agent.
- The array is kept in id order: an agent is appended with the next id, so the order is the
  order they were added, and every pass over the list visits agents in the same order on
  every run and every platform.
- `agent_list_find` finds an agent by id with a binary search and returns a pointer, or
  `NULL` when there is none. `agent_list_get_index` gives the place of an agent in the
  array.
- A pointer to an agent is good until some agent is removed. Adding an agent only appends,
  so it moves nobody; `agent_list_remove` closes the gap, so every agent after the removed
  one moves down. A system takes pointers to the agents it works on and uses them within a
  step, and holds on to an id, never a pointer, across anything that can remove an agent
  (`population_remove_actor`, life, raider departures).
- An agent leaves only through `population_remove_actor`: a departing raider, one taken by
  old age, or a body that has decayed. The dead keep their entries for three months first
  (`Agent.condition`), so anything that holds an agent id must expect `agent_list_find` to
  return `NULL`.
- Judges and every other agent are told apart by `Agent.role` (`AgentRole`): the judge
  (`AGENT_ROLE_JUDGE`, which is an agent like any other of its nation, and the one the
  player embodies is `Population.judge_id`), a member of a tribe (`AGENT_ROLE_MEMBER`), a
  trader (`AGENT_ROLE_TRADER`) or a raider (`AGENT_ROLE_RAIDER`, of no nation).
- Not every agent has every part of an `Agent` in use. Every agent has the members, and
  the inventory and equipment, but only some are given needs or tasks, and the others leave
  that part untouched. `agent_has_needs` says whether an agent weakens from hunger, thirst
  and tiredness (the members of a nation's tribe, children included, not judges, traders or raiders) and
  `agent_has_tasks` whether it steers itself through the task list and the route (members
  and raiders, not judges or traders). A system that works on a part tests the matching
  function rather than a role, and anything that counts or rules a tribe's agents tests
  for `AGENT_ROLE_MEMBER`, never just the nation.

An `Agent` carries these parts, each described member by member in `agent.h`:

- Identity and body: `id`, `role`, `nation_type`, `gender`, `is_child`, `name`,
  `birth_seconds`, `last_birth_seconds`, `death_seconds`,
  `condition`, `class_type`, `currency`, `component`, `household_id`, `activity`, `technical_ability`, `strength`.
- Motion: `position`, `position_target`, `rotation_target`, `movement_yaw`, `velocity`,
  `move_speed`, `turn_speed`, `collision_enabled`, `collider_radius`, `motion`,
  `is_grounded`, `is_kinematic`, `climb_direction`, and the `previous_position` and
  `previous_yaw` the renderer draws between steps.
- Holding and carrying: `held_block`, the one block an agent holds, which is a single value
  so it can never hold two; `item_count` and `item`, an array of `INVENTORY_CAPACITY`
  items; and `is_worn` and `worn`, an item for each `EquipmentSlot`.
- Needs: `food`, `water` and `energy`, each from 0.0 to 1.0.
- Tasks and route: `task_count` and `task`, an ordered array of `Task` structs, the first
  being the one in hand; and `path`, a `Path` holding the corridor of links, the waypoints
  and the floor-change and stuck state of the route being walked.
- Fighting and raiders: `level`, `home_floor`, `stay_steps`, `stays_put`, `target_id`,
  `fire_cooldown`, `struck_step`.

A new agent is made by `agent_list_add`, which takes its role, nation, position and heading and
gives every other member its starting value, with a grown member's speeds and collider;
whatever makes some other kind of agent changes what differs. An actor keeps a body: a gender and
`is_child` pick the body drawn, `ACTOR_BODY_OF(gender, is_child)` (man, woman, boy or
girl: `actor_<body>.obj`), and its texture layer (`look * ACTOR_BODY_COUNT + body`).
Everyone of a nation has a name of its gender from its nation's list, drawn by
`population_name_actor` from a stream of its own seeded with `NAME_SEED` and its id, so
naming shifts no other draw; raiders have `ACTOR_NAME_NONE`. The dead keep their entries
for `LIFE_BODY_DECAY_SECONDS` after `death_seconds`: a body lies where it fell, with
everything it had until someone loots it, and then `life_update` removes it.

### What is referred to by id

Where one thing refers to another that can come and go, it holds an id, and resolves it
with the owner's find function each time, never a stored pointer:

- Agents, by `Agent.id`: `Agent.target_id`, `FamilyMember.mother_id`, `father_id` and
  `partner_id`,
  `Projectile.shooter_id`, `Shuttle.passenger_id`, `Ship.trader_id`, `Population.judge_id`
  and `Control.actor_id`, which is `AGENT_ID_NONE` when the camera flies freely or shows the
  view from above the tower.
- Areas and links, by `Area.area_id` and `Link.link_id`: `Link.area_1_id` and `area_2_id`,
  `Border`, `Structure.area_id`, and the corridor of a `Path`, which keeps the ids of the
  links it passes and the areas between them. `area_list_find` and `link_list_find`
  resolve them.
- Structures, by `Structure.id`, found with `structure_list_find`; a `Slice` names its
  `structure`.
- World items, by `WorldItem.item_id`, found with `world_item_list_find`.

Where a thing is only ever looked at in order, or its place is what matters, it is
referred to by its position in its array instead: the breaches by `Shuttle.breach`, the
nations by `NationType`, the cells by `x + y * 256 + z * 65536`, and the entries of an
index by the index of the area, link, agent or structure in its list. An index of that
kind is good only until its list is changed, which is why indexes are rebuilt or are
checked against their list's `revision`.

### Deterministic order

Because the agent, area and link lists are kept in id order, every pass that walks one does
so in the same order on every run and every platform. World generation depends on this: the
random numbers it draws per area, and the ids it issues, follow the order of the scan.

### Searches look near, never everywhere

Nothing that runs in the simulation finds what is near a place by reading a whole list.
Space is partitioned, and a search looks only at the part around the place. These derived
indexes are the search helpers:

- Ladder columns. The ladders are chained by column of cells (`LadderList.column_first`,
  `Ladder.column_next`), so `ladder_list_find_at` and `ladder_list_find_touching` look only
  at the columns under a point or a box, and adding a span only at its own column.
- The actor grid. The agents are sorted by floor and by square of `ACTOR_GRID_SQUARE_CELLS`
  cells into `Population.actor_grid` (`ActorGridIndex`), which `actor_grid_build` rebuilds
  as the task and combat systems begin, in time proportional to the agents. It holds, for
  each square, the index in the agent list of the first agent, chained by index.
  `actor_grid_find` lists the agents of the squares a rectangle of a floor touches, for the
  caller to look at closely: an enemy in firing range, the agents about a projectile's
  flight, a body within sight, an agent next to a block about to be set, and the agent under
  the player's crosshair. Its entries are indexes, so it is stale once an agent moves, is
  added or is removed; where several agents are as near, each search picks by agent index,
  so what it finds does not hang on the order of the squares.
- The area floor index. `AreaFloorIndex` lists, for each floor and for each square of
  `AREA_SQUARE_CELLS` cells of it, the areas that reach into it, so `world_find_area`, which
  the route search and every line of sight sample cell after cell, looks at the few areas of
  one square rather than every area of the floor, and `area_floor_index_find_overlapping`
  lists the areas a rectangle overlaps, as carving a new building's area out of the open
  floor does.
- The area link index. `AreaLinkIndex` groups the links by area, which is the many-to-many
  relation between areas and links: `area_link_index_get_indices` gives the links of one
  area, so a ladder coming up in a column is found among the links of the one area that
  holds its top.
- The structure grid. The tribes' projects are sorted into `Population.structure_grid`
  (`StructureGridIndex`) by floor and by the square of `STRUCTURE_GRID_SQUARE_CELLS` cells
  of their lower corner as each is started, and `structure_grid_find` reaches
  `STRUCTURE_GRID_REACH`, the longest a project can be, back from a rectangle, so planning
  finds the projects it would run into, keeps the gap between buildings, and finds the
  rooms in an agent's sight and the room a hallway would reach, without reading every
  project.

A search through any of them returns entries in ascending order, and its caller picks among
equals by position as a scan of the whole list did. Routes search the area graph, each leg
only around its own areas.

### Indexes are derived and versioned

An index answers one question without a scan. It stores positions in a list, grouped by the
value that is looked up. Indexes are never edited in place by a search: they are rebuilt
from their lists by `*_build` (the structure grid is also added to as each project starts).
`AreaList` and `LinkList` each have a `revision` that every add or removal increments, and
the area indexes remember the revisions they were built from, so an index query asserts
that they still match and a stale index is caught immediately in debug builds. Indexes
are derived data, and so are saved with the rest as they were.

### Change sets batch edits

A pass that decides on edits while scanning the area list must not edit the list under its
own feet. `AreaChangeSet` holds staged inserts, an `AreaList` of their own, and staged
deletes by area id; the pass fills it during the scan and calls `area_change_set_apply`
when the scan is over.

### Reference data holds what is fixed

Data that never changes at run time is a `const` array compiled into the program:

- an array indexed by an enum holds one value for each of the enum's values, one array per
  attribute (`DIRECTION_NORMAL`, `DIRECTION_STRIDE`, `BLOCK_FACE_TYPE`, ...);
- data with many attributes (`AREA_STRUCTURE_RECORD`, `TERRITORY_RECORD`, `WORK_RECORD`, ...)
  is a `const` array of a `Record` struct, one initialiser per entry, because that is the
  readable way to write and review it.

The block, face and nation names, and each nation's personal names with the gender of
each (`NATION_PERSONAL_NAME`, `NATION_PERSONAL_NAME_GENDER`, from `data/names_<nation>.def`),
are defined in `data/*.def` (see build.md); the others are written by hand in the `src/app`
module that uses them, beside the code that reads them. Entry order defines the ids, so
existing entries are never reordered or removed.

Reference data replaces branching code. What a direction's normal is, what gets built for
an area type, which systems run on which step and which key drives which button are all
entries in an array, not `switch` statements.

### Staging buffers

Some renderer buffers exist only to carry data from one step of a pipeline to the next (the
visible faces of the sector being meshed, this frame's text vertices). They are emptied and
refilled each time and keep their storage between uses so that steady-state frames do not
allocate. They are set up once from the renderer's arena by the `*_list_init` functions of
`mesh.h` and by `render_init_staging`, each a list of a fixed capacity, or are fixed arrays
with a count (`screen.h`), and none of them is part of the simulation or of a save.

### Records and state

A `Record` is the entry type of a hand-written reference array. A `State` struct is a
singleton: the composition of a subsystem's data (`World`, `Population`, `Control`,
`Render`, ...).

### Systems

A system is a function that works on `World` and `Population`. The simulation systems share one
signature (`WorkFunction`) and are scheduled by the `WORK_RECORD` array: each entry
names a system, how often it runs and with which phase.

## 2. The structs

This section
says what each struct is for and how it relates to the others.

### World (`World`, `src/app/world.h`)

- `Cell` (`world.h`): a block type and a direction mask. Faces are not stored per cell.
- Floor layout: a floor is `FLOOR_SIZE_Z` (7) cells tall. Local z 0 is its floor layer
  (`world_get_height`), z 1 to `FLOOR_HEIGHT` (5) the open space, and z `FLOOR_CEILING_Z` (6) its
  ceiling layer, under the next floor's layer. `world_construct_ceilings` fills the ceiling layer
  with smooth blocks wherever the next floor has a block above it, so holes for ladders, shafts
  and temple openings carry through. A room's roof and a floor built out over the air are slices
  two cells high that start one cell lower: ceiling block below, floor block above.
- `Area` and `AreaList` (`area.h`): an area is an id, an `AreaType`, a floor number and
  `bounds`, the rectangle it covers. The list is in id order, issues ids from `next_id`, and
  counts `revision` up on every change. Areas of one floor never overlap.
- `Link` and `LinkList` (`area.h`): a link is an id, the ids of the two areas it joins, a
  `LinkType`, an axis and a position. Walk links join two areas of one floor; vertical
  links join a floor to the one above it. The list is kept the same way as the area list.
- `Border` (`area.h`): a shared edge of two areas, an intermediate of link calculation.
- `AreaFloorIndex`, `AreaLinkIndex`, `AreaChangeSet` (`area.h`): see "Searches look near"
  and "Change sets batch edits" above. The two indexes are valid once `world_init` returns.
- `Ladder` and `LadderList` (`ladder.h`): a ladder is a column of cells over a range of
  heights (`x`, `y`, `z_min`, `z_max`), the side it is mounted on and the next ladder of the
  same column. Vertical links that join end to end share one ladder. Ladders are models, not
  part of the cells, so nothing collides with them.
- `Breach` (`world.h`): see above.
- `WorldItem` and `WorldItemList` (`item.h`): see above.

### Population (`Population`, `src/app/population.h`)

- `Agent`, `AgentList` (`agent.h`): see "Agents and how they are found".
- `Item` (`item.h`): one stack of one thing, with a type, a name, a description, an amount
  and a quality between 0.0 and 1.0, a strength, a quantity and a nation (the color of a
  crown's stone). Usable items alike in everything else stack in one inventory entry, with
  a `quantity`; what is worn never stacks.
- `Task` (`task.h`): one task of an agent's list: a type, a phase, a place (`x`, `y`,
  `floor_number`) and a counter. The list is the `Agent.task` array; the first is the one in
  hand. Only agents with `agent_has_tasks` use it, so the task system never sees judges or
  traders.
- `Path` (`navigation.h`): the route of one agent that steers itself: status, stage, goal,
  the corridor of link and area ids, the waypoints consolidated from it (what the agent
  walks and what the overlay draws) and the floor change and stuck state. It is a member
  of `Agent`.
- `NavigationSearch` (`navigation.h`): the scratch state of the route searches (A* states, a
  heap and a grid search), shared by all agents and set up once from the population's arena.
- `Ship` (`trade.h`): the trading ship of one nation, with its trader's agent id.
- `Message` and `MessageLog` (`message.h`): what the game has told the player lately.
- `Projectile` (`combat.h`): one shot in flight, in a pool of `PROJECTILE_CAPACITY`.
  `is_active` says whether a pool entry is in use; firing takes a free one.
- `Shuttle` (`raider.h`): one shuttle carrying a raider to or from a breach, one trip
  each, in a pool of `SHUTTLE_CAPACITY`. `rider_position` is where its rider is drawn, in
  the cabin or walking between it and the breach. Its passenger is an agent id, or none
  while the rider is not an agent.
- `Structure`, `Slice`, `StructureList` (`construction.h`): a structure is one building a
  nation has planned, one to a plot: its nation, its kind, its plot and the bounds of its
  top, its doors, its blocks and the range of slices that make it. A slice is one vertical
  slice of a building, the unit of building work: an agent takes the parts for a whole
  slice (its `height`) and builds it from the bottom up, walls, then a ladder, then the
  floor above (two cells, ceiling then floor), block by block. A column of wall with a window in it is two slices, the
  sill below the window and the head above it; a window covered by a project built against
  its wall is filled in by a slice of that project. A slice showing the insignia takes its
  block when that cell is set, so it keeps that generation. Both arrays are only appended
  to, in the order projects were started, and a structure's slices are the run starting at
  `first_slice`.
- `StructureGridIndex` (`construction.h`) and `ActorGridIndex` (`actor_grid.h`): see
  "Searches look near".
- `Dialog` (`dialog.h`): the last thing an actor said to the player's judge.

`Population.judge_id` and `Control.actor_id` hold agent ids. `Population.judge_id ==
AGENT_ID_NONE` means no game is under way yet, and `Control.actor_id == AGENT_ID_NONE` means
the camera flies freely or shows the view from above the tower.

### Cultures (`Culture`, `src/app/culture.h`)

- `Culture`: the designs each tribe has adopted, one copy per nation, so one tribe's design
  never changes another's. It holds `voxel[slot][nation]` (`VoxelDesign`),
  `pattern[slot][nation]` (`PatternDesign`), `revision[target][nation]`,
  `generation[target][nation]` and `pattern_generation[slot][nation][generation]`. A
  target's slot is in `DESIGN_TARGET_RECORD`. A revision counts up on every adoption, which
  is how the renderer knows to upload a design again. A pattern's generations keep what was
  built with it as it was: adopting writes the generation in use, and
  `culture_begin_generation` starts another. Each generation has its own face and block
  type, so a cell keeps its look just by keeping its block. A design that later needs
  generations of its own gets an archive like `pattern_generation` and its own way of
  showing an old one.
- `VoxelDesign`: a model, one voxel to a pixel of the block grid, in a volume around the
  point it stands on: a color number per voxel (0 empty), `color_count` and `color`.
- `PatternDesign`: one block face, 64 pixels to a side, RGBA, top row first.
- `Editor`: the design editor. It holds the open `target` and `nation_type`, a working copy
  of the design, `revision`, `view_revision`, `is_modified`, the color and its hue,
  saturation and value, swatch, `palette`, tool, camera, hover, buttons, and the history
  (`history_voxel` / `history_pattern`, `history_first`, `history_count`,
  `history_cursor`). It works on a copy, which the tribe takes on only when it is saved. The
  history is a ring of up to `EDITOR_HISTORY_CAPACITY` states of the copy for undo and
  redo; a state is kept when the press that changed the copy is let go, so a stroke is one
  step. The palette is the player's own, starts as `DESIGN_PALETTE`, and is kept in
  `palette.txt` in the player's directory.

### Reference data

Each item is: array, what indexes it, what it holds, where it is defined.

- `FACE_TYPE_NAME`: indexed by `FaceTypeId`; holds name = texture file base name; defined in `data/face_types.def`.
- `BLOCK_TYPE_NAME`: indexed by `BlockTypeId`; holds name; defined in `data/block_types.def`.
- `BLOCK_FACE_TYPE`: indexed by `BlockTypeId`, `Direction`; holds face type shown on each side; defined in `data/block_types.def`.
- `NATION_TYPE_NAME`, `NATION_TEXTURE_NAME`, `NATION_DIRECTION`: indexed by `NationTypeId`; holds name, actor texture, side of the tower: the source of every position in the nation's territory; defined in `data/nation_types.def`.
- `ITEM_TYPE_NAME`, `ITEM_DISPLAY_NAME`, `ITEM_DESCRIPTION`, `ITEM_CATEGORY`, `ITEM_EQUIPMENT_SLOT`: indexed by `ItemType`; holds base name of its model, name and short description of a new item, what it is for and the slot it is worn in; defined in `src/app/item.c`.
- `ITEM_TEXTURE_NAME`: indexed by item texture layer; holds base name of the layer's image; defined in `src/app/item.c`.
- `EQUIPMENT_SLOT_HEIGHT`: indexed by `EquipmentSlot`; holds height of what the slot holds, above the wearer's center; defined in `src/app/item.c`.
- `CLASS_NAME`: indexed by `ClassType`; holds name of each class; defined in `src/app/agent.c`.
- `NATION_SPAWN_ORDER`: not indexed by an enum; holds the order in which nations' agents spawn; defined in `src/app/nation.c`.
- `DIRECTION_NORMAL`, `DIRECTION_OPPOSITE`, `DIRECTION_STRIDE`, `DIRECTION_NAME`: indexed by `Direction`; holds cell offset, opposite direction, cell index stride, name; defined in `src/app/direction.c`.
- `SECTION_RECORD`: indexed by `SectionType`; holds origin, size and area type of the 25 sections of a tower floor; defined in `src/app/blueprint.c`.
- `ELEVATOR_ACCESS_RECORD`: not indexed by an enum; holds column and side of each of the elevator's four access points; defined in `src/app/blueprint.c`.
- `AREA_STRUCTURE_RECORD`: in order of `area_type`, then position; holds block-writing operations that build an area of each type; defined in `src/app/blueprint.c`.
- `TERRITORY_RECORD`: one entry for each `nation_type`; holds blocks of each nation's temple and totems; defined in `src/app/blueprint.c`.
- `PLATFORM_STAMP_RECORD`: not indexed by an enum; holds blocks of a platform, including its starting stock, in the nation's frame; defined in `src/app/blueprint.c`.
- `CONTENT_BLOCK_RECORD`: in order of `content_level`; holds block types of room content per level; defined in `src/app/blueprint.c`.
- `STATION_RECORD`: indexed by `StationType`; holds each station's name and block: the storage, salvage, food, water and metalcrafting stations; defined in `src/app/block.c`.
- `WORK_RECORD`: not indexed by an enum; holds the simulation schedule: frequency, phase, system; defined in `src/app/action.c`.
- `PLATFORM_KEY_BINDING_RECORD`, `PLATFORM_MOUSE_BINDING_RECORD`: one entry for each scancode or mouse button; holds which physical input drives which `ButtonType`; defined in `src/platform/platform.c`.
- `RENDER_PIPELINE_RECORD`: indexed by `RenderPipelineType`; holds shader, primitive type, vertex size, depth/cull/blend, sampler use; defined in `src/app/render.c`.
- `RENDER_VERTEX_ATTRIBUTE_RECORD`: one entry for each `pipeline_type` and `location`; holds vertex shader inputs of each pipeline; defined in `src/app/render.c`.
- `VOXEL_FACE_CORNER`, `VOXEL_TRIANGLE_CORNER`: indexed by `Direction` and vertex; holds cube face corners and triangulation; defined in `src/app/mesh.c`.
- `STRUCTURE_SHAPE_BOUNDARY_COUNT`: indexed by `StructureShape`; holds how a shape selects cells of a region; defined in `src/app/world.c`.
- `DEBUG_OPTION_RECORD`: indexed by `DebugOption`; holds name the command line knows each debug option by, and whether it is on at the start; defined in `src/app/debug.c`.
- `MENU_PAGE_RECORD`: indexed by `MenuPageType`; holds name, tab text and button of each page of the primary menu; defined in `src/app/menu.c`.
- `MENU_BUTTON_RECORD`: not indexed by an enum; holds page, column, slot (a whole row, or half of a pair), text and action of each menu button; defined in `src/app/menu.c`.
- `ACTIVITY_RECORD`: indexed by `ActivityType`; holds the name of each activity an agent sets itself to, what it does to rest, when it is wanted (`is_wanted`) and how it is planned (`plan`); defined in `src/app/survival.c`.
- `SURVIVAL_PRIORITY`: the activities in the order an agent considers them; defined in `src/app/survival.c`.
- `COMPONENT_RECORD`: indexed by `ComponentType`; holds name and value of each component; defined in `src/app/block.c`.
- `PROVISION_RECORD`: indexed by `ProvisionType`; holds the item and station block of food and of water; defined in `src/app/production.c`.
- `SERVER_BLOCK_RECORD`: indexed by server block type; holds gathering cost and the count of each component in each server block; defined in `src/app/block.c`.
- `SHIP_PHASE_STEPS`, `SHIP_PHASE_NAME`: indexed by `ShipPhase`; holds how long each phase of a ship's round lasts and what it is called; defined in `src/app/trade.c`.
- `SHIP_WARNING_RECORD`: one entry for each `steps_before`; holds what the player is told as its ship draws near; defined in `src/app/trade.c`.
- `JUDGE_FIRST_SCAVENGE_FLOOR`: indexed by `NationTypeId`; holds the lowest floor each nation's agents scavenge down to at the start; defined in `src/app/judge.c`.
- `TASK_RECORD`: indexed by `TaskType`; holds name of each kind of task, one step of its work, whether it finishes when the agent is interrupted; defined in `src/app/task.c`.
- `DESIGN_TARGET_RECORD`: indexed by `DesignTarget`; holds kind, slot, worn item, name and purpose of each design a tribe has, the base name of its templates, the name of its save file and what the player is told when it is adopted; defined in `src/app/design.c`.
- `DESIGN_PALETTE`: not indexed by an enum; holds the colors offered to design with; defined in `src/app/design.c`.
- `DESIGN_FACE_SHADE`: indexed by `Direction`; holds brightness of a voxel's face by the way it looks; defined in `src/app/design.c`.
- `DESIGN_HEAD_BOX`: not indexed by an enum; holds the wearer's head as seen from the head slot; defined in `src/app/design.c`.
- `EDITOR_BUTTON_RECORD`: not indexed by an enum; holds text, action, place and kinds of design of each editor button; defined in `src/app/editor.c`.
- `COLOR_*`: each named on its own; holds named colors; defined in `src/core/color.c`.

### Games (`src/app/save.h`, `src/app/title.h`)

Each item is: struct, what it is, its members, notes.

- `SaveHeader`:
  - Kind: Record
  - Members: `magic`, `version`, `nation` [ref -> NationTypeId], `action_size`, `culture_size`, `world_size`, `population_size`, `world_used`, `population_used`, `file_size`, `saved_time`, `date`
  - Notes: The start of a saved game. A file whose magic, `SAVE_FORMAT_VERSION`, sizes or length do not match this build is refused before anything is replaced.
- `SaveList`: a fixed list of `SavedGame` entries, each with `name`, `nation` [ref -> NationTypeId], `saved_time` and `date`; notes: The saved games in the player's `saves/` directory that this build can load, the latest `SAVE_LIST_CAPACITY` first. Filled by `save_list_scan` each time the list is shown.
- `TITLE_ELEMENT_RECORD`:
  - Kind: Reference, one entry for each element of the window
  - Members: `view`, `kind`, `text`, `action`, `index`, `top`, `height`, `column`, `column_count`
  - Notes: The window at the start of a session: New Game, a symbol for each tribe, the line naming the tribe chosen, Load Game and Exit; and a row for each saved game listed, and Back.
- `Title`: kind State; members `is_open`, `is_in_game`, `view`, `tribe`, `save_count`, `hover_element`, `pressed_element`, `action`, `action_index`; notes: The window's state. `is_in_game` is set when the System page opens the list over a game.

### Presentation data

Each item is: data, its contents, its owner.

- `ScreenLabel`: up to `SCREEN_LABEL_CAPACITY`, rebuilt per frame; text, x, y, alignment and size of each HUD label; owner `Screen`.
- `ScreenPanel`: up to `SCREEN_PANEL_CAPACITY`, rebuilt per frame; x, y, width, height, color and corner colors of each solid panel; owner `Screen`.
- `ScreenSymbol`: up to one a nation, rebuilt per frame; x, y, size and nation of each tribe's symbol shown, drawn over the panels with `TextContext.symbol_texture`; owner `Screen`.
- `UiVertexList`: staging; this frame's panel vertices; owner `UiContext`.
- `DebugLineList`: debug line end points in GPU layout, two vertices to a line; owner `Debug`.
- `SectorQuadList`: staging; a `SectorQuad` (local x, y, z, direction, face type) for each visible face of the sector being meshed; owner `VoxelContext`.
- `VoxelVertexList`: staging; packed vertices of the sector being meshed; owner `VoxelContext`.
- `VoxelContext.sector`: a `GpuMesh` (vertex buffer, capacity, vertex count) by sector index; owner `VoxelContext`.
- `VoxelContext.block`: a `GpuMesh` of one cube by block type; owner `VoxelContext`.
- `ModelContext.ladder_buffer`: one cell of ladder, drawn per cell; owner `ModelContext`.
- `ModelContext.ship_buffer`: the trading ship, drawn once per ship in sight; owner `ModelContext`.
- `ModelContext.item_model`: a `GpuMesh` by item type; owner `ModelContext`.
- `ModelContext.model`: an `ActorModel` (texture layer and `GpuMesh`) by look and body; owner `ModelContext`.
- `ModelVertexList`: staging; vertices of the model being loaded; owner `ModelContext`.
- `DesignContext.voxel`: a `GpuMesh` of each nation's crown and class hats, by voxel slot and nation type; owner `DesignContext`.
- `DesignContext.revision`: the culture revision each uploaded design shows, by `DesignTarget` and nation type; owner `DesignContext`.
- `TextContext.cache`: a `TextCache` by label, the SDL_ttf text object and the text it was laid out with; owner `TextContext`.
- `TextVertexList`, `TextIndexList`, `DrawBatchList`: staging; this frame's text geometry and draw calls; owner `TextContext`.
- `Platform.button_current`, `Platform.button_previous`: arrays indexed by `ButtonType`; contents held state this frame and last frame; owner `Platform`.

## 3. Systems and the data they touch

The simulation advances in fixed steps, `SIMULATION_STEPS_PER_SECOND` (15) to a second of
game time, whatever the frame rate, and nothing it does depends on the frame. Every
duration is written in seconds and turned into whole steps by `STEPS_FROM_SECONDS` or
`STEPS_FROM_MILLISECONDS`, integer arithmetic only, and every rate per step is a rate
per second divided by the step rate (gathering work, the route search budget, a
shuttle's turn), so the game runs the same in game time at any step rate. An agent
loses no step between tasks: `task_step_agent` hands a finished task on to the next in
the same step, up to `TASK_ROUNDS_PER_STEP`. The renderer draws actors, ships,
shuttles, their riders and projectiles between the last two steps, by the share of a
step since the last one (`Render.blend`), from the `previous_*` members `work_remember`
keeps; the camera follows the judge the same way and turns with the pointer every
frame. That is drawing only: the simulation never reads it, so it stays deterministic.

Not everything runs at the step rate. What moves is carried out every step: motion,
following routes, turning, projectiles, the shuttles, and the work of the task in
hand. Decisions run on slower clocks. A `WORK_RECORD` entry's frequency runs a whole system
every so many steps: the judges every `JUDGE_DECISION_STEPS`, the raiders' stays every
`DECISION_STEPS`. A decision each actor makes for itself is staggered instead, so that
the actors' decisions spread across the steps: `population_is_deciding` gives each actor
one step in every `DECISION_STEPS`, set by its id, on which a wanderer still on a route
looks again for somewhere better; a fighter looks for an enemy every
`COMBAT_SCAN_STEPS`, and a searcher looks around every `SCAVENGE_SCAN_STEPS`, each
staggered the same way. A slower system counts its timers down by the steps it stands
for, so durations keep their length in game time.

Simulation systems, in the order `WORK_RECORD` runs them within a step:

Each item is: system, when it runs, what it reads, what it writes.

- `work_remember`: runs every step; reads each agent's `position` and `movement_yaw`, each ship's `position` and each shuttle's `position`, `yaw` and `rider_position`; writes the `previous_*` members of the same, which only the renderer reads.
- `work_judges` (`judge_update`):
  - Runs: on the first step, then every `JUDGE_DECISION_STEPS`
  - Reads: each agent's `role`, `nation_type`, `condition`, `held_block`, the stash piles and yards
  - Writes: `nation_pile_value`, `nation_held_value`, `nation_yard_is_full`, `nation_agent_count`, `nation_construction_wait`, stability and devotion
- `work_life` (`life_update`):
  - Runs: every `LIFE_STEPS`
  - Reads: world clock; each agent's `birth_seconds`, `last_birth_seconds`, `death_seconds`, `gender`, `is_child`, `condition`, needs
  - Writes: children grown, children born, the old taken and decayed bodies removed from `Population.agents`, `life_random`, `Population.message`
- `work_clock` (`clock_advance`): runs every step; reads `World.clock`; writes `World.clock.step`.
- `work_messages` (`message_log_update`): runs every step; reads and writes `Population.message`.
- `work_ships` (`trade_update_ships`): runs every step; reads `Population.ship`, `SHIP_PHASE_STEPS`, `SHIP_WARNING_RECORD`; writes `Population.ship`, the traders' positions, `Population.message`.
- `work_raiders` (`raider_update`):
  - Runs: every step
  - Reads: `World.breach`, areas, cell block types, `Population.shuttle`, each agent's `role`, `condition`, `home_floor`
  - Writes: `Population.shuttle`, `Population.raider_arrival_wait`, `Population.hostile_random`; new raiders added to `Population.agents`
- `work_raider_stays` (`raider_update_stays`): runs every `DECISION_STEPS`; reads each agent's `role`, `condition`, `stays_put`, `home_floor`, `target_id`; writes `stay_steps`.
- `work_needs` (`need_update`): runs every step; reads the needs of each agent with `agent_has_needs`, `ACTIVITY_RECORD`, `activity`, `position`; writes the needs and `strength`.
- `work_tasks` (`task_update`):
  - Runs: every step, after building `Population.actor_grid`
  - Reads: the task list and path of each agent with `agent_has_tasks`, the nation arrays of `Population`, items, needs, `Population.ship`, `position`, `held_block`, `technical_ability`, `strength`, `class_type`, the world's areas and cells
  - Writes: tasks, `held_block`, paths, `Population.random`, blocks through `held_block_pick_up` and `held_block_place`, items, needs, `component`, `Population.ship` and `currency` through the salvage, construction, trade and need tasks
- `work_navigate` (`navigation_update`): runs every step; reads world areas, links, cells; each agent's `position`; writes each agent's `path` and `Population.search`.
- `work_follow` (`navigation_follow`): runs every step; reads world areas, links, cells; `position`, `move_speed`, `strength`, `is_grounded`, `path`; writes `path`, `velocity`, `rotation_target`, `is_kinematic`, and `position` during a floor change.
- `work_orient`: runs every step, but for an agent already facing its target; reads `turn_speed`, `rotation_target`, `movement_yaw`; writes `movement_yaw`.
- `work_move` (`physics_update_actor`): runs every step; reads cell block types, `World.ladder`; each agent's `velocity`, `position`, `collider_radius`, `motion`, `collision_enabled`, `climb_direction`; writes `velocity`, `position`, `is_grounded`.
- `work_combat` (`combat_update`):
  - Runs: every step, after building `Population.actor_grid`
  - Reads: cell block types, each agent's worn items, `position`, `movement_yaw`, `collider_radius`, `condition`, `target_id`, `fire_cooldown`, `struck_step`; world clock
  - Writes: `Population.projectile`, worn shields (charge, lost and recharged), `target_id`, `fire_cooldown`, `struck_step`, `rotation_target`, `condition`, `death_seconds` and, for the killed, tasks and path; `Population.hostile_random`

Per-frame systems, in the order `app_update` runs them:

Each item is: system, what it reads, what it writes.

- `platform_begin_frame`: reads SDL events and clock; the binding arrays; writes `Platform`.
- `action_update`: reads `WORK_RECORD`; writes `Action.tick_count`, plus the due systems above.
- `menu_update`: reads `Platform` buttons; `MENU_PAGE_RECORD`; writes `Menu`.
- `app_update`, carrying out `Menu.action`: reads `Menu.action`; writes what the design and fast forward functions write.
- `debug_update_visibility`: reads `Platform` buttons; writes `Debug.is_visible`.
- `control_update`: reads `Platform` buttons and pointer; the possessed agent, found by `Control.actor_id`; writes `Control`; the possessed agent's `velocity`, `rotation_target`, `move_speed`.
- `render_update`:
  - Reads: `Control` camera; the agents' `nation_type`, `position`, `movement_yaw`, `held_block`, `class_type`, items, worn items and needs; `World.item`; `Population.ship`, `Population.message`, the nation arrays of `Population`; paths; `World.sector_dirty`; GPU meshes
  - Writes: `Screen`'s labels, panels and symbols, the route lines of `DebugLineList`, text and panel staging lists, dynamic GPU buffers

World generation (`world_init`) is a pipeline of passes over `World`; each
pass is a function in `src/app/world.c`:

Each item is: pass number, the pass, what it reads, what it writes.

- Pass 1: `world_init_lists`; sets up the cell array, the lists and the indexes from the world's arena, all empty.
- Pass 2: `world_construct_tower_frame` and `world_construct_breaches`; read nothing; write the cells' block types, `World.breach`, `World.random`.
- Pass 3: `world_layout_tower_areas`; reads `SECTION_RECORD`; writes `World.area` (via `AreaChangeSet`), `World.random`.
- Pass 4: `world_layout_roof_areas`; reads nothing; writes `World.area`.
- Pass 5: `world_layout_elevator_areas`; reads the areas; writes `World.area` (via `world_place_area`).
- Pass 6: `world_layout_territory` x 4, which also places the Salvage, Food and Water Stations, and `world_stock_yard` x 4; read `TERRITORY_RECORD`, `NATION_DIRECTION`, `PLATFORM_STAMP_RECORD`; write the areas and block types.
- Pass 7: `area_floor_index_build`; reads the areas; writes `World.area_floor_index`.
- Pass 8: `world_calculate_links`; reads the areas and the floor index; writes `World.link`.
- Pass 9: `world_construct_areas`; reads each area against `AREA_STRUCTURE_RECORD` by area type; writes block types.
- Pass 10: `world_construct_doors`; reads the links and areas; writes block types.
- Pass 11: `world_resolve_links`; reads the areas and block types; writes `World.link`.
- Pass 12: `world_calculate_elevator_links` and `world_calculate_temple_links`; read the areas and the floor index; write `World.link`.
- Pass 13: `world_place_content` x each tower floor: rows of server racks in every room, one random draw for each rack's block type; reads the areas, `CONTENT_BLOCK_RECORD`; writes block types, `World.random`.
- Pass 14: `area_link_index_build`; reads the areas and links; writes `World.area_link_index`.
- Pass 15: `world_calculate_direction_masks`; reads block types and the direction arrays; writes the cells' `direction_mask`.

After `world_init` returns, areas and links are read-only. Blocks change only
through `world_edit_block`, which keeps the direction masks correct and flags the
sectors the renderer must re-mesh.

### Walkability

`world_is_standable` is the single definition of walkable ground: a cell at a
floor's level, inside `world_is_on_tower`, with solid floor below and
`WALK_CLEARANCE_Z` clear cells above. `world_is_on_tower` makes every step off
the tower blocked by definition. It excludes the outer wall line of the tower
floors whatever gaps its panels leave, and it admits the trading platforms on
the roof. The rule lives in these queries, not in the geometry or in physics.

Every link in `World.link` satisfies `world_link_is_walkable`. A link touching a
room needs a shared border of at least `ROOM_LINK_BORDER_MIN` cells, because a
shorter one would open a door into a wall.

Floors are joined only by vertical links, which join a floor directly to the one
above it at one cell column. In the graph such a link is a single step with no way off
it to any other level. In distance it is the `FLOOR_SIZE_Z` (7) cells it really climbs: a
floor change costs and takes the same as walking that many cells, so an agent crosses
each cell at the same speed vertically as horizontally. No link stores a height.
The actor is interpolated between the two levels. The elevator has four access points,
`ELEVATOR_ACCESS_RECORD`: one on each side of the open shaft, one cell into it, each a
quarter turn of the last about the world center. Each has a link for every floor, so every floor
transition has four. They are the only links between the lower floors and between those
floors and the roof. A route takes whichever is cheapest, and an agent changing floors
heads for the rim of the one nearest to it, `world_find_nearest_elevator_access`. Above
the roof, vertical links join the storeys of each temple and those of the buildings nations
put up.

### Ladders

Every vertical link gets a ladder along its whole stretch from `world_add_vertical_link`,
and links that join end to end in a column share one `Ladder` of `World.ladder`. Its
`direction` is the side of the cell it is mounted on, against the rim: the model is built
for the south side and drawn with a quarter turn for the others. A ladder
reaches `WALK_CLEARANCE_Z` cells above its top floor, so that an actor walking in at
that level touches it. Ladders are models, drawn once per cell: they are not in
the cells, so nothing collides with them. `world_is_standable` counts a ladder as
holding an actor at a floor's level, which is what makes the link's column walkable.

An actor whose collider overlaps a ladder has no gravity. It stays at the height it
arrived at and counts as grounded, and it moves vertically only as
`Agent.climb_direction` says: `E` and `Q` set this for the player. Climbing up
stops with its feet level with the top floor. Walking until the collider no longer
overlaps the ladder lets go, and a floor must be under it by then or it falls. An agent
crosses by the floor change described above, and is held the same way on either side of
it. Wandering never chooses a ladder's cell as a goal.

`Agent.motion` says how physics moves an actor. Every unit the simulation steers
moves over the cells, `AGENT_MOTION_GRID`: `physics_move_on_grid` looks only at the column
of cells under the actor's middle and the ladders it touches. It walks along its
velocity, which `navigation_follow` aims at the next waypoint of a route already checked
to keep an agent-sized footprint on walkable cells, and stops short of a column with a
block at the height of its body, which the stuck check then turns into a new route. It
lands on the top of the first block below its feet, which is how it stands, falls
straight down its column when nothing holds it, and is held by a ladder it reaches. One
standing still on a block is not stepped at all, since a step would leave it exactly
as it is, and within a step a ladder is looked for again only when the cells its
collider reaches into change. The
step is cut into sub-steps of at most half a cell either way, horizontal and vertical
together, so nothing is passed over. No unit the simulation steers ever runs continuous
collision. Only the actor the player drives does, `AGENT_MOTION_PHYSICS`, which
`control_drive_actor` gives it and `control_toggle_possession` takes back when the player
lets go. It is a capsule: the points within `collider_radius[x]` of an upright segment,
its ends that radius short of the top and bottom of its height, so its feet are where a
unit's are. `physics_move_capsule` moves it in sub-steps of at most `CAPSULE_STEP_LENGTH`
and `physics_push_capsule` pushes it out of the blocks it reaches into, the deepest first,
taking away only the share of its velocity that heads into each. Climbing up off the
center of the opening in a floor, its rounded top meets the edge of the opening and is
pushed sideways into it. A push at least `CAPSULE_GROUND_NORMAL_Z` upward lands it.

### Nation positions

`NATION_DIRECTION` is core nation data: Bear north, Lion south, Wolf east, Eagle
west. A nation's home, temple, platform and yard stations are never written down. The
functions in `src/app/nation.h` derive them from one layout, rotated around the
world center to face the nation's direction, so they cannot disagree and every nation
is an exact quarter turn of its neighbor. Its stash spots, trader's line and ship's dock
are derived the same way.

### Tasks

Every agent that steers itself has an ordered list of tasks, `Agent.task`. The first is the one it is
doing; `task_update` gives it one step of work each simulation step. A finished task
gives way to the next. A failed one abandons the list. An agent with no tasks decides
for itself what to do next, through `survival_plan` (see "Survival").

`task_interrupt` cuts an agent's list short, so that it decides again; nothing in play calls
it at present. A kind of task with `finishes_when_interrupted` set in `TASK_RECORD`
stays on the list, along with the tasks before it; everything else is dropped. Only
stashing a block, building a slice and fleeing finish. Whatever stays
is finished first, and the agent decides again when the list runs out.

Each activity starts the same way: an agent holding a block plans to put it away, or to
take it to the trader if it is trading. After that, resting has the agent eat or drink
where it stands if it needs to and carries something. Otherwise it plans a walk straight home if the agent is
away, or a leg of wandering if it is within `NATION_WANDER_RADIUS` of home, and a pause.
Wandering looks for where to walk just as a search does, with its shots stopping at that
distance from home. Scavenging plans searching one of the floors from the roof down to
`nation_scavenge_floor`: the one the agent is on if it can, or else the higher of two
drawn, so that agents keep mostly to the shallow floors, where the raiders are fewest and
weakest, and it goes down to it first. The search looks for a server block in the agent's view, and is then
replaced by walking beside the block and gathering it. Gathering adds `technical_ability`,
scaled by `strength`, per step until it reaches `block_get_gather_work`, then picks up the
stack's top block. The list is then empty, so the agent's next plan is to put that block
away.

A search is driven by what the agent sees ahead of it. Its
view reaches `SCAVENGE_SIGHT_RADIUS` cells and `VIEW_HALF_ANGLE` degrees to either side
of its heading, and `scavenge_can_see` is the one test of what lies in it. To choose
where to walk, `scavenge_wander` shoots a fan of `VIEW_SHOT_COUNT` lines of sight across
that view. Each shot runs until it meets anything an agent cannot walk on, and the agent
walks to the far end of a random one of those that got anywhere. If none did, it turns
to face the other way and shoots again. If there is still nowhere to go, the search
becomes `TASK_TYPE_IDLE` for `SEARCH_IDLE_STEPS`: the agent stands still a while and then
decides again. It keeps no memory of where it has been. An idle task started with no
time, for a unit put down to hold its ground, lasts until it is interrupted.

Every yard starts stocked: `world_stock_yard` stacks `YARD_STOCK_PILE_COUNT` piles of
`YARD_STOCK_PILE_HEIGHT` server blocks, the cheapest and the next by turns, on the
first stash spots, so a tribe can build from the start.

Putting a block away means walking along the main path to the middle of the yard behind the temple and then choosing a spot,
looking along `scavenge_get_stash_spot`, backmost row first. The agent joins the
first pile of the same block that it can see and that is below `STASH_HEIGHT_MAX`. If
there is none it starts a pile on the backmost empty spot no other agent has chosen,
so the stash fills from back to front. Spots are one layout rotated to face the
nation's direction, with walkable lanes between them.

### Fighting and raiders

Every fighter wears its gear in `Agent.worn`: a firearm in the hand slot, whose
`strength` is the damage of each shot and `quality` how true it shoots, and a personal
shield at the waist, whose `strength` is the damage it takes fully charged and `amount`
the share of that charge left. `combat_make_firearm` and `combat_make_shield` make both
at a level. Everyone in the tribes wears a shield of `COMBAT_TRIBAL_LEVEL`, and each soldier
is issued a firearm by `population_set_class`.

`combat_update` runs after the actors have moved. First every living actor's shield that
has gone `SHIELD_RECHARGE_DELAY_STEPS` since its last hit (`struck_step`, in
`Population.combat_step`) recharges, from empty to full in `SHIELD_RECHARGE_SECONDS`. An
armed fighter keeps the enemy in
`target_id` while it can shoot at it, and otherwise looks for the nearest one in view
every `COMBAT_SCAN_STEPS`. The raiders are enemies of the tribes' agents, and judges
are not fought. A tribe's agent with no firearm looks out the same way, and when it sees
an enemy, or is hit, or an armed one is hit to below `COMBAT_RETREAT_SHARE` of its
shield's charge, `combat_flee` replaces its tasks with `TASK_TYPE_FLEE` to the rim of
the nearest elevator access on the roof and a pause of `FLEE_REST_STEPS` there. Firing takes a free entry of `Population.projectile`. Each step a projectile
flies on, strikes the first enemy of its shooter whose collider it meets, and stops at a
block or after its range. `combat_strike` takes a hit off the victim's shield; with no
charge left, `combat_kill` marks it dead, notes `death_seconds`, clears its tasks and
route, and lets it fall: no ladder holds the dead, so one killed climbing falls down it.
Bodies keep their place in the agent list until they decay, their tasks are never planned again, and the
systems that look at actors (needs, building, rendering) skip or lay them down.

Any living agent, of a tribe or not, takes from a body what `combat_can_loot` says it
would: a firearm or shield it lacks or one better than its own, which is swapped with
the old one, and whatever usable items (`ITEM_CATEGORY_USABLE`) the body carries that it has room
for. Equipment it cannot wear is left on the body. Hats and crowns stay
on the dead. An agent with no tasks loots the nearest body in view before it decides on
anything else.

`raider_update` places every tower floor's `raider_get_floor_quota` raiders on
the first step, each of the floor's `raider_get_floor_level`. The `RAIDER_NEAR_FLOOR_COUNT`
near floors below the roof hold `RAIDER_FLOOR_QUOTA_BASE` each, of `RAIDER_LEVEL_BASE`,
well below `COMBAT_TRIBAL_LEVEL`; the first floor below them holds raiders of the tribes'
own level, and each further down `RAIDER_LEVELS_PER_DEEP_FLOOR` levels more and one more
raider every `RAIDER_FLOORS_PER_QUOTA` floors. Each is given a stay, `Agent.stay_steps`, and when it runs
out the raider walks to a breach with `TASK_TYPE_DEPART` and sends for a shuttle,
which removes it with `population_remove_actor`: its entry leaves the agent list, so turnover never fills it. `raider_count_on_floor` counts only those
staying, so a floor short of its number, by deaths or by one deciding to leave, gets
up to `RAIDER_ARRIVALS_PER_WAVE` new raiders in the wave of shuttles sent every
`RAIDER_ARRIVAL_STEPS`; a floor over its number sends its surplus away. Each
shuttle flies a route laid out by `raider_get_route`, and never turns: its `yaw`
faces down the street in front of its breach, with the hatch in its left side towards
the tower, all the way. It comes in from `SHUTTLE_STREET_DISTANCE` up the street,
`SHUTTLE_FLIGHT_RISE` above the floor, down the middle of the street to
`SHUTTLE_APPROACH_LENGTH` short of the breach, and from there drifts in on a straight
diagonal to hang `SHUTTLE_STANDOFF` out from the cell inside the breach, slowing
all the way in, with its deck,
`SHUTTLE_DECK_HEIGHT` above its bottom, level with the floor. Like the trader in a
ship's hold, its rider is not an actor while aboard: `raider_place_rider` sets
`rider_position`, standing `SHUTTLE_CABIN_OFFSET` ahead of its center, and while
it hangs walks it between the cabin and the cell inside the breach, after or before
standing in the cabin for `SHUTTLE_HOLD_SHARE` of the hang. A raider leaving is
removed with `population_remove_actor` as the shuttle turns in, if it waits at the
breach, and walks aboard; a new one walks out and is put in the tower with
`raider_spawn` at the end of the hang, or stays aboard if there is no room for
another actor. Then it leaves the same way, going on: out on a diagonal ahead and on
down the street, picking up speed. The renderer draws its rider with the raiders' model
and look, facing the nose, or the cabin as it walks in. A raider makes its own plans:
`raider_plan` goes after its enemy with `TASK_TYPE_ENGAGE`, or loots, or wanders its `home_floor`
and pauses. It never leaves that floor. The raiders' arrivals and every shot draw
from `Population.hostile_random`, apart from the tribes' own stream.

### Survival

Nobody tells an agent what to do. Whenever its list runs out, `survival_plan` has it choose
an `ActivityType` for itself with `survival_choose_activity`, stores it in
`Agent.activity`, and plans the next step of it. The choice looks only at the agent's
own needs and at what its tribe has. It takes the first activity of `SURVIVAL_PRIORITY` whose
`ACTIVITY_RECORD` entry is wanted, and rests when none is:

- Rest when its rest is below `NEED_REST_BELOW`, or below `NEED_REST_UNTIL` while
  it is already resting (fully, in unrest), when it is a child, or when it needs food or water
  that it carries.
- Care, when `need_find_hungry_child` finds a child in its care below `NEED_CONSUME_BELOW` that it
  carries provisions for. A child is in the care of its mother and father; an orphan, of any grown
  agent of its tribe. `need_plan_feed` walks to it, and `TASK_TYPE_FEED`, within `FEED_REACH`,
  moves a ration or water from the adult to the child.
- Trade, when the trader opens within `SURVIVAL_TRADE_LEAD_STEPS` and its components are worth
  `AGENT_COMPONENT_SURPLUS` or more, or it holds fewer rations or water than
  `AGENT_PROVISIONS_WANTED` plus one for each child, the ship has them to sell, and its money and
  components cover the price. The trader buys components only, the lowest first, down to
  `AGENT_COMPONENT_KEEP` in value unless the agent needs the money, pays into `Agent.currency`
  and sells provisions at `TRADE_PRICE_RATION` and `TRADE_PRICE_WATER`.
- Produce (`production.c`) when a batch of its own in a food or water station is ready, or when
  it holds, with what it has in the stations, fewer rations or water than it wants, its
  components are worth `STATION_BATCH_COST` and the station's batch is free.
- A station serves one agent at a time: salvaging, loading, collecting, raising and forming are
  chosen only while no other agent of the tribe has that station's task
  (`task_is_queued_by_other`, `salvage_station_is_taken`).
- Salvage while its components are worth less than `AGENT_COMPONENT_WANTED` and it holds a
  server block or the tribe's stacks do (`salvage.c`): take a block from the platform or a pile
  to the Salvage Station, and after `SALVAGE_STEPS` gain `SALVAGE_YIELD` times each of its
  component counts in `Agent.component`.
- Scavenge while the tribe's piles and its agents' hands hold less than
  `SURVIVAL_RESERVE_PER_AGENT` in value per agent, and there is room in its yard: search the
  floors from the roof down to `nation_scavenge_floor` for server blocks and pile them in
  the yard behind the temple.
- Worship, for a prophet, while the tribe's devotion is below
  `SURVIVAL_DEVOTION_AIM`: walk to a spot in the temple and stand in prayer for `WORSHIP_STEPS`.
- Build, unless the tribe is in unrest, while `construction_nation_has_work`: see what
  the tribe's buildings lack, in vertical slices (`app/construction.h`). A tribe starts no
  more projects than `nation_structure_limit`, set from `CONSTRUCTION_STRUCTURE_LIMIT`. When
  `construction_plan` finds nothing this agent can do now (no free slice, the station in use,
  enough agents already fetching), the agent rests instead of waiting where it stands.
- Rest otherwise.

The tribe's own figures the choice reads, `nation_pile_value`, `nation_held_value`,
`nation_yard_is_full` and `nation_agent_count`, are refreshed by `judge_update` on the first
step and every `JUDGE_DECISION_STEPS` after.

### Life

Every actor has a birth time, `birth_seconds`, in world seconds since the world began; its
age is the whole calendar years since (`LIFE_YEAR_SECONDS`, an ordinary year). At the start
`life_init_age` gives agents ages of 20 to 29, judges 40 to 44 and traders 30 to 45, each
from a stream of the actor's own (`LIFE_SEED`); raiders have no age. `life_update`, the
`life` system, then runs every `LIFE_STEPS` over the world time since:

- A child of `LIFE_ADULT_AGE` grows up: its collider grows from a child's to an agent's,
  its feet where they were, and it puts on the personal shield.
- Old age may take a tribe's agent of `LIFE_OLD_AGE_START` or more: its chance in a year
  is the square of its share of the way to `LIFE_OLD_AGE_END`, where it is certain. It is
  removed with `population_remove_actor`, as one buried.
- A body that has lain `LIFE_BODY_DECAY_SECONDS` (three months) since its `death_seconds`
  has decayed, and is removed with `population_remove_actor`, with whatever it carried.
- A tribe's woman of `LIFE_FERTILE_AGE_MIN` to `LIFE_MOTHER_AGE_MAX`, well (her lowest need
  at `NEED_WEAK_BELOW` or more), whose last child was `LIFE_BIRTH_SPACING_YEARS` or more ago,
  with a man of `LIFE_FERTILE_AGE_MIN` to `LIFE_FATHER_AGE_MAX` in her tribe, may have a
  child by one of them, drawn from `life_random`, while the agent list has room. Her
  chance in a year is `LIFE_BIRTH_CHANCE_PER_YEAR`, and she has no more than
  `LIFE_CHILDREN_PER_WOMAN_MAX` in all, nor any while her household is full. A hungry woman has
  none, so hunger brakes growth.
- A child is born at its tribe's home with `population_spawn_agent`, its gender the one
  its tribe has fewer of, named, its parents set in its tribe's family tree, and made a child by
  `life_make_child`: small (`LIFE_CHILD_RADIUS`, `LIFE_CHILD_HALF_HEIGHT`), wearing
  nothing, though already born into its class. A child has needs but only rests, and is fed by
  its parents; grown, it takes up its
  class's hat and arms.

The player hears of each birth and death in its own tribe, and an agent spoken to gives
its age. Judges and traders age but are not yet taken.

### Classes, stability and devotion

There are no laws yet. Every tribe lives by the same choices above, and `test_society_tribes_survive`
runs a whole game to check that each keeps itself going; a headless run
(`lastditch --headless`) shows how each tribe fares over months.

Every nation has a stability and a devotion, from 0.0 to 1.0, starting at `STABILITY_START`
and `DEVOTION_START`, which `judge_update` moves each look. Devotion gains
`DEVOTION_PER_WORSHIP` per minute in proportion to the share of the nation's grown agents at
worship and loses `DEVOTION_DECAY_RATE` of itself per minute, so it settles where worship makes up the loss. Stability moves
`STABILITY_RATE` of the way per minute toward the stability the nation settles at: one half,
plus `STABILITY_WELLBEING_WEIGHT` for each step of its agents' wellbeing above half (the
average of each agent's lowest need), plus `STABILITY_DEVOTION_WEIGHT` for each step of its
devotion above half. Below `STABILITY_UNREST` a nation
is in unrest: its agents build nothing, and rest until fully rested. The player is never
shown either figure: a well agent of the player's nation says so when its people are
restless (`STABILITY_RESTLESS`) or its faith fading (`DEVOTION_FADING`).

The Salvage Station, `nation_get_salvage_cell`, is one `BLOCK_TYPE_SALVAGE_STATION` placed in the
yard behind each temple. The Metalcrafting Station, `nation_get_metalcrafting_cell`, is raised
there once `METALCRAFTING_STATION_COST` in component value has been put into it. `FORM_SLICE`
turns an agent's components into metal blocks, `ITEM_TYPE_METAL_BLOCK`, `METAL_BLOCKS_PER_VALUE`
for each point of value, which stay in its inventory until built with.
`trade_get_pile_value` counts the
components in a nation's stash piles and on its platform.

`SERVER_BLOCK_RECORD` gives each server block its gathering cost and how many of each of
the eight components it holds, the same for every block of a type. `block_get_value` sums
them by the values of `COMPONENT_RECORD`, and that value is what trade and wealth count.
Salvaging a block yields `SALVAGE_YIELD` of each component it holds. Each item below is a server
block, with its components from 1 to 8 and its value.

- server1: 3, 0, 0, 0, 0, 0, 0, 0, value 3.
- server2: 3, 1, 0, 0, 0, 0, 0, 0, value 5.
- server3: 1, 2, 1, 0, 0, 0, 0, 0, value 8.
- server4: 0, 2, 2, 1, 0, 0, 0, 0, value 14.
- server5: 0, 1, 2, 1, 2, 0, 0, 0, value 22.
- server6: 0, 0, 0, 1, 2, 2, 1, 0, value 34.
- server7: 0, 0, 0, 0, 0, 1, 3, 3, value 60.

The floors just under the roof, 10 to 15, hold server1 to server3, floors 5 to 9 server1 to
server5, and floors 0 to 4 server3 to server7 (`CONTENT_BLOCK_RECORD`).

Each yard has a food and a water station, `nation_get_provision_cell`, described by
`PROVISION_RECORD`. `TASK_TYPE_LOAD_STATION` pays `STATION_BATCH_COST` in components and fills the
station's batch: a `Batch` holds `owner_id`, `amount` and
`ready_step`, and `amount` 0 is a free one. It is ready `STATION_BATCH_STEPS` later, with no system
running it. `TASK_TYPE_COLLECT_BATCH` puts its `STATION_BATCH_YIELD` rations or water in the
owner's inventory. A batch whose owner is dead or gone may be collected by any of the tribe.
`block_get_gather_work` adds a quarter of the cost for each floor below the first, and
deep floors hold costlier types as well, through `CONTENT_BLOCK_RECORD`.

Each agent's `food`, `water` and `energy` are its needs. Food and water always run down.
`ACTIVITY_RECORD[activity].energy_per_step` runs rest down or, while resting on the roof or
above it (a stacked home), back up; below the roof it does not recover. Rest recovers slowly with food or water at nothing. `need_get_strength` turns the lowest need into `Agent.strength`, which scales
walking, climbing and gathering.

Each tribe's agent is born into a class, `Agent.class_type`: warrior, prophet or craftsman,
kept for life. `population_spawn_agent` has `population_assign_class` give it the class the
fewest of its tribe's living agents have, drawing ties from a stream of its own
(`CLASS_SEED`), so the classes stay evenly spread. Judges and raiders have none. Warriors
are issued a firearm and fight, prophets worship when their tribe's devotion
is running low. Every class gathers and trades.

The trader deals with one agent at a time. An agent going to trade takes the next
ticket from `Ship.next_ticket`, and `trade_get_line_place` counts the lower tickets
among the nation's agents currently in line. Nothing stores the line itself, so an agent
that leaves for any reason simply stops counting and those behind move up.
`trade_get_line_spot` places the line straight back from the trader toward the tower, far
enough apart for the blocks agents hold. Only place 0 deals, for `TRADE_DEAL_STEPS`, and
buys up to `AGENT_PROVISIONS_WANTED` plus one per child each of rations and water. An agent with
nothing to sell and nothing it can buy leaves the line.

`Population.ship` has one ship per nation, on a round of `ShipPhase` driven by
`SHIP_PHASE_STEPS`. It restocks on the way in. It flies parallel to the tower edge, down
from one side to a dock just beyond the platform's outer edge, and leaves out the other
side. Models do not collide, and the dock is outside the cell grid. The ship is hollow:
its trader rides standing in the hold and walks out through the door once docked.

The trader, `Ship.trader_id`, is an agent of `AGENT_ROLE_TRADER` and of the nation
the ship serves: one of the nation's broader people. It wears the nation's look, the
personal shield and, as a merchant, the merchant's cap of the nation's design. It is not
one of the agents on the roof: it has no tasks, route or needs (`agent_has_tasks` and `agent_has_needs` are false for it), nothing counts it among
the nation's agents or plans for it, and nothing decides for it. It is kinematic and never
collides: `trade_place_ship` moves it with its ship, and it is drawn with the other
actors. Nothing strikes it in a fight, as nothing strikes a judge.

`judge_update` runs on the first step and every `JUDGE_DECISION_STEPS` after, for every
nation: it refreshes the figures its agents decide from and moves its stability and
devotion. `judge_get_nation` is the player's tribe. `JUDGE_FIRST_SCAVENGE_FLOOR` sets the lowest floor each
nation's agents scavenge down to.

### Messages

`Population.message`, a `MessageLog`, is what the game has told the player lately, oldest
first. Anything in the simulation can call `message_log_send`. `work_messages` ages
each message by the step, and it disappears after `MESSAGE_LIFETIME_STEPS`.
`screen_draw_messages` draws them last, right-aligned at the bottom right, whether or
not the menu is open. A new message starts a line low and scrolls in, pushing the
others up.

`SHIP_WARNING_RECORD` in `trade.c` warns the player of its own nation's ship: 30 and 10
seconds before it docks, and as it docks. The time counts down to docking, so the ship
comes into sight `SHIP_FLIGHT_STEPS` before the last warning.

### Held blocks

`Agent.held_block` is the one block an actor holds, or `BLOCK_TYPE_NONE`. It is
a single value, so an actor can never hold two. A block moves between the world and
an actor's hands only through `held_block_pick_up` and `held_block_place`, which
leave everything unchanged when the move is not possible. `render_draw_held_blocks`
draws it in front of the actor. It has nothing to do with personal possessions,
which are the items below.

### The pixel grid

Blocks are textured at 64 pixels to a cell, `CELL_SIZE_IN_PIXELS`, and drawn with nearest
filtering. Ladder, item, actor, ship and shuttle models are built as if the world had a sub-cell of one
such pixel: their corners and texture coordinates fall on whole pixels, their faces are
axis aligned, and every pixel of surface has exactly one texel, so that all their pixels
render at the size of a block's. A texture may be larger than 64 texels to hold more
faces; only the ratio matters. The ladder and actor models and their textures are
checked-in assets with no generator in the repository. Everything else is written by
the asset generator, `build/lastditch_assets` (`make assets`), from arrays of records in
`tools/`: the head items, the firearm, the shield, the trading ship and the shuttle
are entries of `BOX_MODEL_RECORD` (`tools/model_data.c`), each an array of boxes and
materials from which `box_model_generate` writes the model, a texture painted for it
and, for what a tribe can redesign, its voxel designs; the insignia templates are a
an entry of `TILE_PATTERN_RECORD`, a list of bands painted by `tile_pattern_generate`; and the
raiders' look is an entry of `RECOLOR_RECORD` (`tools/texture_data.c`).
`test_presentation_pixel_grid` holds the models to the grid, and voxel designs are on it
by construction.

The grid describes models, not where they are. Actors walk and items lie at any real
position, with no snapping. Worn equipment is the exception: it shares its wearer's
center and heading and stands `EQUIPMENT_SLOT_HEIGHT`, a whole number of pixels, above
its center, so its pixels stay lined up with the actor's as the actor moves.

### Designs and cultures

A design is something the player makes for their tribe, always for one purpose, named in
`DESIGN_TARGET_RECORD` and shown to the player while they make it: the judge's crown and
the three class hats, each a `VoxelDesign`, and the tribal insignia, a `PatternDesign`. Both are on the pixel grid
above. A voxel is one pixel of the block grid along each axis, and a pattern is one
block face, so a design is made at the size it is seen in the world. The player never
paints the world itself. They make the design as a piece of its own, and the tribe uses
it wherever its purpose calls for it:

- `render_draw_equipment` draws every judge's crown and every agent's class hat from the
  design of the wearer's nation (`design_get_item_target` finds the design of a worn
  item), meshed by `mesh_build_voxel_design`. The items' own models (`judge_crown.obj`,
  `military_cap.obj`, `merchant_cap.obj`, `head_wrap.obj`) are no longer drawn on a
  wearer.
- Every nation has two totems in front of its temple (`nation_get_totem_cell`), each a
  stone shaft under `BLOCK_TYPE_INSIGNIA_<nation>`. That block's four sides show
  `FACE_TYPE_INSIGNIA_<nation>`, whose layer of the block texture array
  `render_update_designs` replaces with the nation's insignia in `Culture.pattern`.

`culture_init` gives every nation the template of every design:
`assets/designs/<item>_<nation>.ldv` for the crown and the three class hats, written by
the asset generator from the same boxes as the items' models, and
`assets/textures/block/insignia_<nation>.png`, written by it from `INSIGNIA_BANDS`. A
voxel design file is text: an `ldv 1` line, a `color`
line per color and a `run` line per run of voxels of one color along X.

The menu's Culture page opens the `Editor` on a copy of the player's nation's design. On
Save, `app_save_design` passes the copy to `culture_adopt`, which counts up the
design's revision so that the renderer uploads it again. It then writes the design to
the player's own directory (`Platform.pref_path`, from `SDL_GetPrefPath`), and
`app_init` adopts it again at the start of the next game. Only the player's tribe takes
on what the player makes: every nation has its own copy of every design, and
`culture_adopt` replaces only the one nation's. The other tribes keep their templates
until they can design for themselves, which will adopt into their own copies the same
way, and the player sees them only by going to look at them.

The editor works on a copy with a history for undo and redo, and paints with the player's
own palette, mixed in its color picker and kept in `palette.txt` beside the saved
designs.

### Items and inventories

An item is a personal possession. Its category says what it is for: a ration, water
and fuel are usable, and what is worn on the head, a judge's crown and the hat of
each agent class, is equipment. Nothing in the game produces or uses
fuel at present. Every item has a name, a
short description, and an amount and a quality that `item_make` holds between
0.0 and 1.0. New items start with both at 1.0. Models of usable items are small enough to pass for things
carried on the person: each fits inside `ITEM_FOOTPRINT_RADIUS` and `ITEM_MODEL_HEIGHT_MAX`.
Every actor can carry `INVENTORY_CAPACITY` items in `Agent.item`, each
taking one entry. Usable items alike in everything else stack in one entry, with a `quantity`; what is worn never stacks. This is entirely
separate from `held_block`: an agent can carry four items and hold a block.

Every actor has a body with `EQUIPMENT_SLOT_COUNT` slots in `Agent.worn`; the only
slot so far is the head. A worn item is in its slot and takes up no inventory entry.
`item_equip` moves equipment from an inventory to its slot, and refuses, changing
nothing, when the item is not equipment or the slot is taken; no system calls it yet, as
everything worn starts on. `equipment_take_off` empties a slot. `render_draw_equipment`
draws what actors wear, except on the actor the camera looks out of. The head slot is at
the actor model's brow, `EQUIPMENT_SLOT_HEIGHT`, and the models and textures of what is
worn there are generated from their entries of `BOX_MODEL_RECORD` in `tools/model_data.c`.

An agent's class shows on its head: `CLASS_HAT` gives a warrior's cap to the
warriors, a head wrap to the prophets and a merchant's cap to the craftsmen, and an
agent with no class wears nothing. Every change of class goes through
`population_set_class`, which swaps the hat with the class.

Every nation has one judge, told apart from its agents by its crown, a golden band about
the brow. `population_init` places every judge at its nation's home, which is never a
stash spot, after the agents. `population_choose_nation` gives the player one of them,
`Population.judge_id` and starts its tribe scavenging
from `ROOF_FLOOR_NUMBER - SCAVENGE_FLOOR_RANGE`. The others stay at their homes and do not walk: like the player's judge, they have no tasks. Crowns never lie in the world: `population_init`
makes one for each judge, its stone in the color of its nation, already on its head. There is
one item type for all of them: `Item.nation_type` sets the color, through
`item_get_texture_layer`.

The Judge page of the menu lists what the player's judge wears, by slot, and what it
carries, by inventory entry. `screen_draw_judge_page` rebuilds the list every frame
from `Agent.worn` and `Agent.item`.

`World.item` holds items lying in the world, at real-numbered positions rather than
cells. Nothing puts any there at present. An item moves from the world to an inventory
only through `item_pick_up`, which also logs what the agent now carries: a topic line
about the agent and an indented line per item. No system calls it yet. Rations and water
reach an agent's inventory from the trader, and each grown agent starts with one of each.

### Starting, saving and loading

A session starts with no game under way. `app_init` generates the world and the
population as `world_init` and `population_init` leave them, no tribe given to the player
and `judge_id` empty, opens the `Title` window and leaves `App.is_evolving` clear, so no
simulation step runs. `control_view_overview` circles the camera above the tower, looking
down across the roof. Choosing a tribe and pressing New Game calls
`population_choose_nation`, adopts the designs the player saved for that tribe in earlier
games, names the game's file from its tribe and the time (`save_make_name`), and starts
time.

`save_write_game` writes a `SaveHeader`, the `Action` and `Culture` structs as they are,
and snapshots of the `World` and the `Population`, beside the file and then over it.
`save_read_stream` checks the header, then quits the `World` and the `Population`, sets their lists up
afresh and reads the snapshots into them, and marks every sector to be meshed again. It
answers `SAVE_READ_DONE`, `SAVE_READ_REFUSED`, when nothing was replaced, or
`SAVE_READ_FAILED`, when a file spoiled past its header has left nothing to go on with, in
which case the application starts the session over. After a load,
`render_reload_designs` uploads every design and every older generation of a pattern
again. The System page's Save Game writes the game in hand to its file, and its Load
Game opens the `Title` window's list over the game, with time standing still, Back
returning to the menu.

### How a route is made

- Corridor. `navigation_run_search` runs A* over directed links, with a
  link's middle as its position. The result says which links the route passes;
  it says nothing yet about where the actor walks.
- Consolidation. `navigation_build_waypoints` turns the corridor into
  waypoints. Doorways, vertical links and the goal are fixed places. Open
  borders are not: from each point the route aims for the farthest gate up to
  the next fixed place that a straight line can reach, so open floor collapses
  into one straight line however many areas it crosses. A detour goes around an
  obstacle only when no straight line reaches even the next gate.
- Following. `navigation_follow` walks those waypoints in order and nothing
  else. The overlay draws the same list.

The overlay's red area and cyan link boxes are built by `debug.c` and kept until the areas or links
change (their `revision`), so a building carved out of the floor shows as soon as it is started.


While `DEBUG_OPTION_INFO` is active, `screen_draw_agent_report` shows the agent
`Debug.inspected_id` names, once `Debug.has_inspected` is set: `app.c` sets both whenever a dialog
is open and debug mode is on, and neither is cleared when the dialog closes, so the report stays
until another agent is talked to or the agent is removed. `report_fill` (`report.c`) writes a
`Report`, two columns of at most `REPORT_LINE_CAPACITY` lines each, from the `Agent` and
`Population`.

The debug command line is table driven (`debug.c`). `DEBUG_COMMAND_RECORD` holds each command's
name, usage, one line of help and the kind of word (`DebugArgument`: another command, on or off,
a block, a station, a nation, a class or `free`, a time of day) at each argument position; the
options in `DEBUG_OPTION_RECORD` are commands too, taking on or off. `debug_get_candidate` lists the
words a kind allows, `debug_match` takes a word that is exact or the only one a typed start fits,
and `debug_run_command` parses with them, after dropping a leading `set` or `spawn`. The same
records give `debug_complete`, which `Tab` calls (a single fit is finished with a space, several are
taken to their shared start and then cycled, with `Debug.is_completing`, `complete_stem`,
`complete_start` and `complete_result` remembering where the cycle began and what it last wrote;
typing ends it), `debug_format_hint`, the usage and choices drawn above the typed line, and
`debug_format_help_line`, the lines of the help panel that `Debug.is_help_open` shows in place of
the agent report. `Debug.reply` is one line.

The admin panel (`admin.c`) is debug-only. `Debug.admin` is an `Admin`: whether it is open, its
page (a tribe, or `ADMIN_PAGE_RAIDERS`), the chosen row, the first row shown, whether the chosen
agent's full report is shown, and a key-repeat timer. `admin_update` reads `Platform` buttons: `I`
opens and closes it, `1` to `5` pick the page, `Up`, `Down`, `PgUp`, `PgDn` and the wheel move the
row, `Enter` toggles the report and `Esc` goes back or closes. It runs only while debug mode is
visible, the command line is not being typed in and no menu or editor is open; `app.c` then keeps
the judge's input and the menu's `Esc` off. `screen_draw_admin` draws it instead of the debug text,
the command line and the crosshair: `admin_format_summary` writes the page's figures,
`admin_format_row` a line for an agent, and the full report is `screen_draw_report`. Rows are found
by scanning the agent list, which is fine for a debug page that a person reads.

### Families and homes

Everyone of a tribe, the judge and the trader included, has a surname, held only in the family tree
(an index into `data/surnames_<nation>.def`, `NATION_SURNAME`). One who arrives without parents in
the tribe is given a surname no one in the tree has had, while any are left. Descent is patrilineal:
`family_tree_set_parents` gives a child its father's surname, or its mother's when no father is
known. Partners keep their own. `population_write_name` writes the name and surname together.

Each tribe has one family tree, `Population.family_tree` (`family_tree.c`), and it is the only
record of who is related to whom: agents hold no family members of their own, and look them up
there by their `id`. A `FamilyTree` keeps a `FamilyMember` for every agent its tribe has ever had,
in id order: `id`, `mother_id`, `father_id`, `partner_id`, `name`, `surname` and `gender`. A member is never
removed, so the tree outlasts the dead. `family_tree_find` finds one, `family_tree_get_relation`
derives what one is to another (`KinRelation`): partner, parent, child, sibling (a shared mother or
father), grandparent, grandchild, parent's sibling, sibling's child or cousin, and
`family_tree_find_relatives` lists everyone of one relation to a member.

Everyone starts single. `home_update_pairs` (`home.c`), run at the start and by `life_update`, has
each single woman of `LIFE_FERTILE_AGE_MIN` or more choose a partner with a chance of
`LIFE_PAIRINGS_PER_YEAR` a year, at random (`life_random`) from the single men of her tribe who are
no relation and within `HOME_PAIR_AGE_GAP_MAX` years. It then gives every adult without one a
household. `Agent.household_id`
says which; a child takes its mother's. A partner moves, with its children, into the other's
household while it holds no more than `HOUSEHOLD_SIZE_MAX`. A couple kept apart by a full household is brought together when there is room, and a child
left with no grown member of its household is taken in by a relative, or else by anyone of its
tribe with room. A `Household` in `Population.household`
holds `nation_type`, `structure_id` and the pantry's `ration_count` and `water_count`; an empty one
is taken over, home and all, by the next founded.

A household's apartment is a new building of `HOME_SIZE`, started by one of its members
(`construction_has_work`). `construction_start_home` first tries, with a chance of
`CONSTRUCTION_HOME_STACK_PERCENT`, to stack it: `construction_try_stacked_home` takes the tribe's
finished homes (`construction_list_home_bases`) from a random one on and tries
`construction_try_upper_room` over each, with the footprint kept the same as the room below, so the
apartment is the floor above another, entered by the ladder inside that room, up to
`CONSTRUCTION_STOREY_MAX` floors. If none can take one, or the chance is not met, it is a new
building on the roof as before. `home_get_cell` gives its slots: 0 the storage block, then a bed for each
member by id order, set along the walls clear of the door and ladder. `TASK_TYPE_FURNISH` pays
`HOME_STORAGE_COST` or `HOME_BED_COST` in components to place one. `TASK_TYPE_PANTRY` leaves what a
member carries beyond what it wants and takes what it is short of. An agent going to rest walks to
its bed for `TASK_TYPE_SLEEP`, where rest returns `BED_REST_SCALE` times as fast.

`CONSTRUCTION_STRUCTURE_LIMIT` is 0: the growth of section 3 runs only for a nation given a higher
`nation_structure_limit`, which nothing in play does yet.

### Immigrants

`Population.immigrant_ship` has an `ImmigrantShip` for each nation: its `phase` (a `ShipPhase`,
only away, arriving, open and leaving), `steps_left`, `passenger_count`, `yaw`, `position` and
`previous_position`. `immigration_update`, part of the `ships` system, sends it in after a random
`IMMIGRANT_AWAY_STEPS_MIN` to `IMMIGRANT_AWAY_STEPS_MAX` (`immigrant_random`), only while the
trading ship is away long enough and the tribe has fewer than `IMMIGRATION_MEMBER_MAX` members. It
docks where the trading ship does and sets down up to `IMMIGRANT_GROUP_MAX` members on the
platform, counted in `nation_joined_count`. `immigration_is_enabled` turns it off.

## 4. How common operations are written

Each item is: operation, its idiom.

- Find an agent by id: `agent = agent_list_find(&population->agents, agent_id);` then test for `NULL`. Use the pointer within the step and keep the id.
- Follow a reference to an area or link: `area = area_list_find(&world->area, link->area_1_id);`
- Scan with a predicate: `for (i = 0; i < list->count; ++i) { if (list->agent[i].role != AGENT_ROLE_MEMBER) continue; ... }`
- Find what is near a place: use the index, not a scan: `actor_grid_find`, `structure_grid_find`, `world_find_area`, `ladder_list_find_at`, `area_link_index_get_indices`.
- Add an agent: call `agent_list_add` and set what differs on the agent it returns, after checking `population_has_room_for_actor` where play can reach it. The new agent is at the end of the list and moves nobody.
- Remove an agent: `population_remove_actor(population, agent_id)`. Agents after it move down one place, so pointers into the list and any actor grid built before are stale.
- Pick from a reference array: loop over it and skip the entries that do not match (see `world_construct_areas`).
- Edit areas while scanning: stage the edits in an `AreaChangeSet` and apply after the scan.
- Add a member to a struct: add it to the struct, give it its starting value where the thing is made (`agent_list_add`, for an agent), document it here and, if it is in `World`, `Population`, `Culture` or `Action`, bump `SAVE_FORMAT_VERSION`. Only the systems that need it change.
- Add a kind of thing that only some agents have: add the members to `Agent`, give it a test like `agent_has_needs` that says who has it, and have the systems that use it ask the test rather than branch on a role.

## 5. Memory

The cell array is by far the largest structure: 16,777,216 cells of two one-byte members,
32 MiB. Every other runtime array is small (about a thousand areas, a few thousand links,
tens of agents). Staging lists and GPU buffers are set up at a fixed capacity and keep that size.

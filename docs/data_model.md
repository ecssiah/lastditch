# Data model

Last Ditch keeps its simulation state the way a database keeps data: in
**tables** made of **columns**, addressed by **keys**, with **indexes** for
the questions that are asked often and **reference tables** for everything
that is fixed at build time. Behaviour lives in **systems**: plain functions
that read some columns and write others. There are no objects that own both
data and behaviour.

This document describes the conventions and then the schema. The schema
tables below are a map; the authoritative description of every table, column
and function is the documentation block next to its declaration (see
[documentation_standard.md](documentation_standard.md)).

## 1. Concepts and conventions

### Tables are column-oriented

A runtime table is a struct that holds a row count and one array per column
(`src/core/table.h` provides the storage primitives):

```c
typedef struct AreaTable
{
    s32 row_count;                      // Number of rows stored.
    s32 row_capacity;                   // Number of rows the columns can hold.
    u32 revision;                       // Incremented by every insert and delete ...
    Sequence id_sequence;               // Issues area_id values.
    s32 *area_id;                       // [PK] Key of the area.
    u8 *area_type;                      // AreaType of the area.
    s32 *floor_number;                  // Floor the area lies on ...
    s32 *bounds_min[AREA_AXIS_COUNT];   // Inclusive lower corner, one column per axis.
    s32 *bounds_max[AREA_AXIS_COUNT];   // Exclusive upper corner, one column per axis.
} AreaTable;
```

Row `r` of the table is the `r`-th element of every column. A system that
needs two attributes touches two arrays and nothing else, which keeps the
data it does not need out of the cache and makes its data dependencies
explicit.

* Columns are named after the attribute, in the singular: `table->floor_number[row]`.
* Columns use the narrowest type that holds their domain (`u8` for
  enumerations and flags; key types such as `BlockType` use a compile-time capacity check).
* Vector attributes are stored as **one column per component**, indexed by
  `Axis`: `actor->position[AXIS_Z][row]`. Systems that work one axis at a
  time (physics, area splitting) then index the axis directly. The one
  exception is `ActorTable.orientation`, a quaternion that is always read
  and written whole and is therefore stored as a single column of
  `Quaternion` values.
* Tables whose row layout is dictated by the GPU (vertex tables) have a
  single column of a `Record` struct in exactly the layout that is uploaded.
* Items are a fat struct: `Item` holds every stat any item has, a stat that means
  nothing to a type stays zero, and `ItemTable` and `InventoryTable` store it as a
  single column. An item is always moved whole, between tables, by plain copy, so
  a new characteristic is one new member of `Item`.

### Memory is taken once

Each database takes one block of memory from the system when it starts, a
`MemoryArena` (`src/core/memory.h`): `World` takes `WORLD_MEMORY_BYTES` in
`world_init`, `Population` takes `POPULATION_MEMORY_BYTES` in `population_init`, and the
renderer takes `RENDER_MEMORY_BYTES` for its staging tables in `render_init`. Every
table is set up from its database's block by its `*_init` function, with room for
every row it will ever hold: the capacities are the `Constants: memory` of
`src/app/data/constants.h`, set well above what a long game needs. No column grows
after that and none is freed on its own; the whole block goes back at once when the
database is released.

An insert checks its table's room with `table_require_room`, and a full table is a
fault of its capacity: it is logged and the program exits. Where play itself can
fill a table, the code asks first and backs off: raiders stop arriving, and the
debug command line stops spawning, once `population_has_room_for_actor` says the
actor table is full. A debug overlay with no room left leaves route lines out.

Pools of short-lived rows, the projectiles and the hoverbikes, are fixed arrays
inside their database. The renderer's GPU buffers are made once too: every buffer a
frame refills is made at its largest, and a sector's or a design's mesh is refilled
in place, its buffer made again only when the mesh outgrows it. The test
`test_simulation_memory` plays minutes of every system at work and checks that the
system's heap holds no more blocks at the end than at the start.

### Keys

| Kind of key | How it works | Examples |
| --- | --- | --- |
| Surrogate key | Issued by the table's `Sequence` (`sequence_next`), strictly increasing, never reused. The table is **clustered** on it: rows are kept sorted by key, so lookup is a binary search (`key_column_find_row`) and a scan visits rows in key order. | `area_id`, `link_id`, `actor_id` |
| Implicit key | The key *is* the row number; no key column is stored. | cell index, sector index, nation type in `ModelGpuTable` |
| Enumerated key | A reference table indexed by an enum. | `Direction`, `BlockTypeId`, `SectionType` |

`TABLE_KEY_NONE` and `TABLE_ROW_NONE` (both -1) mean "no such key" and "no
such row". A **foreign key** is a column that holds keys of another table; it
is tagged `[FK -> Table.column]` in its comment. Foreign keys are resolved
with the target table's `*_find_row` function, never with a stored pointer.

### Deterministic order

Because clustered tables are scanned in key order, every pass that walks a
table does so in the same order on every run and every platform. World
generation depends on this: the random numbers it draws per area, and the
keys it issues, follow the order of the scan.

### Indexes are derived and versioned

An index answers one question without a scan. It stores row numbers grouped
by the value that is looked up (one array of rows plus one array of group
offsets). Indexes are never edited in place: they are rebuilt from their
tables by `*_index_build`, and remember the `revision` of each table they
were built from. Every insert or delete increments the table's `revision`,
and every index query asserts that the revisions still match, so a stale
index is caught immediately in debug builds.

### Change sets batch edits

A pass that decides on edits while scanning a table must not edit the table
under its own feet. `AreaChangeSet` holds staged inserts and staged deletes;
the pass fills it during the scan and calls `area_change_set_apply` when the
scan is over.

### Reference tables hold what is fixed

Data that never changes at run time is a `const` table compiled into the
program:

* tables keyed by an enum store **one `const` array per column**, indexed by
  the key (`DIRECTION_NORMAL`, `DIRECTION_STRIDE`, `BLOCK_FACE_TYPE`, ...);
* tables that are authored as lists of rows (`AREA_STRUCTURE_TABLE`,
  `TERRITORY_TABLE`, `WORK_TABLE`, ...) are `const` arrays of a `Record`
  struct, one initialiser per row, because that is the readable way to write
  and review rows with many attributes.

The block, face and nation tables are defined in `data/*.def` (see
[build.md](build.md)); the others are written by hand in
`src/app/data/*.c`.

Reference tables replace branching code. What a direction's normal is, what
gets built for an area type, which systems run on which step and which key
drives which button are all rows, not `switch` statements.

### Staging tables

Some tables exist only to carry rows from one step of a pipeline to the
next (the visible faces of the sector being meshed, this frame's text
vertices). They are emptied and refilled each time and keep their storage
between uses so that steady-state frames do not allocate.

### Records and state

A `Record` is one row as a value. Records are used to pass a whole row to an
insert function (`AreaRecord`, `ActorRecord`), as the row type of
hand-written reference tables, and for rows in GPU layout. A `State` struct
is a singleton: the composition of a subsystem's tables and scalars
(`World`, `Population`, `Control`, `Render`, ...).

### Systems

A system is a function that transforms tables. Its documentation block lists
the columns it `Reads` and `Writes`. The simulation systems share one
signature (`WorkFunction`) and are scheduled by the `WORK_TABLE` reference
table: each row names a system, how often it runs and with which phase.

## 2. Schema

### World database (`World`, `src/app/world.h`)

| Table | Kind | Key | Columns | Notes |
| --- | --- | --- | --- | --- |
| `CellTable` | Table | cell index (implicit; `x + y * 256 + z * 65536`) | `block_type` [FK → block types], `direction_mask` [derived] | Always `WORLD_VOLUME_IN_CELLS` rows. Faces are not stored per cell: they are the join `BLOCK_FACE_TYPE[block_type][direction]`. |
| `AreaTable` | Table | `area_id` (surrogate, clustered) | `area_type`, `floor_number`, `bounds_min[x,y]`, `bounds_max[x,y]` | Areas of one floor never overlap. |
| `LinkTable` | Table | `link_id` (surrogate, clustered) | `area_1_id` [FK → area], `area_2_id` [FK → area], `link_type`, `axis`, `position[x,y]` | Walk links join two areas of one floor; vertical links join a floor to the one above it. The floor of a link is the floor of its areas; it is not stored twice. |
| `AreaFloorIndex` | Index | `floor_number` | area rows grouped by floor | "Which areas lie on floor F?" |
| `AreaLinkIndex` | Index | area row | link rows grouped by area | "Which links touch area A?" — the many-to-many relation between areas and links. |
| `AreaChangeSet` | Table (staging) | `area_id` | staged inserts, staged deletes | Used by the layout passes. |
| `LadderTable` | Table | row | `x`, `y`, `z_min`, `z_max`, `direction` [FK → direction] | The ladders of the vertical links. Models, not part of `CellTable`. |
| `BreachTable` | Table | row, `BREACHES_PER_FLOOR` to a floor from the bottom | `floor_number`, `direction` [FK → direction], `x`, `y` | The gaps broken through the outer walls of every tower floor, each in its own side, and the cell just inside each where a hoverbike puts a raider in. Fixed capacity, filled once by `world_init` from `BREACH_SEED`. |
| `ItemTable` | Table | `item_id` (surrogate, clustered) | `item`, `position[x,y,z]` | Items lying anywhere on a floor. They are not blocks: they are off the cell grid, a cell can hold several, and agents walk through them. Empty at present. |

```
 BLOCK_TYPE_NAME ──< CellTable.block_type              AreaTable ──< LinkTable.area_1_id
 BLOCK_FACE_TYPE[block][direction] ──> FACE_TYPE_NAME   AreaTable ──< LinkTable.area_2_id
                                                        AreaTable.floor_number ──> AreaFloorIndex
                                                        (AreaTable, LinkTable)  ──> AreaLinkIndex
```

### Population database (`Population`, `src/app/population.h`)

| Table | Kind | Key | Columns | Notes |
| --- | --- | --- | --- | --- |
| `ActorTable` | Table | `actor_id` (surrogate, clustered, append-only) | `actor_type`, `nation_type` [FK → nation], `move_speed`, `turn_speed`, `position[x,y,z]`, `position_target[x,y,z]`, `orientation`, `rotation_target[x,y,z]`, `movement_yaw`, `velocity[x,y,z]`, `collision_enabled`, `collider_radius[x,y,z]`, `is_grounded` [derived], `is_kinematic`, `held_block` [FK → block types], `technical_ability`, `specialization`, `strength` [derived], `climb_direction`, `condition`, `level`, `home_floor`, `target_id` [FK → actor], `fire_cooldown`, `stays_put` | Everything that moves: judges, the tribes' agents and the raiders, whose `nation_type` is `NATION_TYPE_NONE`. An actor holds at most one block, drawn in front of it. The dead keep their rows: a body lies where it fell, with everything it had until someone loots it. |
| `TaskTable` | Table | `actor_id` [FK → actor] | `task_count`; per task: `type`, `phase`, `x`, `y`, `floor_number`, `counter` | The ordered tasks of each actor that steers itself. Membership replaces a type test: judges have no row, so the task system never sees them. |
| `InventoryTable` | Table | `actor_id` [FK → actor] | `item_count`; `INVENTORY_CAPACITY` entries of `item` per row | What each actor carries, in the order it was picked up. Items alike in everything else stack in one entry, with a `quantity`. Every actor has a row, the judges too. |
| `EquipmentTable` | Table | `actor_id` [FK → actor] | `EQUIPMENT_SLOT_COUNT` entries of `is_worn` and `item` per row | What each actor wears, by slot. Every actor has a row, the judges too. |
| `MessageTable` | Table | row number, oldest first | `text`, `age` | What the game has told the player lately. Fixed capacity, and never allocates. |
| `NeedTable` | Table | `actor_id` [FK → actor] | `food`, `water`, `energy` | How fed, watered and rested each agent is. Judges have no row and never weaken. |
| `StructureTable` | Table | `structure_id` (surrogate, clustered, append-only) | `nation_type` [FK → nation], `first_slice`, `slice_count`, `is_complete`, `top_min_x`, `top_min_y`, `top_max_x`, `top_max_y`, `has_upper_room`, `upper_min_x`, `upper_min_y`, `upper_max_x`, `upper_max_y` | The buildings each nation has planned, one to a plot. |
| `StructureSliceTable` | Table | row number, grouped by building | `structure` [FK → structure], `kind`, `x`, `y`, `z_min`, `height`, `stand_floor`, `stage`, `base_block` [FK → block types], `block_type` [FK → block types], `insignia_z`, `insignia_block` [FK → block types], `ladder_direction` [FK → direction], `is_post`, `window_part`, `is_built` | The vertical slices of each building, the unit of building work: an agent takes the parts for a whole slice (its `height`) and builds it from the bottom up. Walls, then a ladder, then the floor above, block by block. A column of wall with a window in it is two slices, the sill below the window and the head above it; a window covered by a project built against its wall is filled in by a slice of that project. A slice showing the insignia takes its block when that cell is set, so it keeps that generation. |
| `ShipTable` | Table | row number, the nation served | `phase`, `steps_left`, `ration_stock`, `water_stock`, `next_ticket`, `yaw`, `position[x,y,z]`, `trader_position[x,y,z]` | The trading ship of each nation and its trader. |
| `ProjectileTable` | Table | slot, free while `is_active` is zero | `is_active`, `shooter_id` [FK → actor], `damage`, `steps_left`, `position[x,y,z]`, `velocity[x,y,z]` | The projectiles in flight. A fixed pool of `PROJECTILE_CAPACITY`: firing takes a free slot and never allocates. |
| `HoverbikeTable` | Table | slot, free while `is_active` is zero | `is_active`, `phase`, `steps_left`, `breach` [FK → breach], `passenger_id` [FK → actor], `has_rider`, `street_side`, `yaw`, `position[x,y,z]` | The hoverbikes the raiders ride to and from the breaches, one trip each: a new raider rides one in, or one comes empty for a raider leaving. A fixed pool of `HOVERBIKE_CAPACITY`. |
| `PathTable` | Table | `actor_id` [FK → actor] | status, stage, goal, corridor of links, waypoints, floor change and progress state | One route per actor that steers itself. The waypoints are consolidated from the corridor; they are what the actor walks and what the overlay draws. |

`Population.nation_rule` holds the rule each nation is under, keyed by nation
type. A judge rules only its own nation. `nation_scavenge_floor` is the parameter of
the Scavenge rule, `nation_rations` and `nation_water` are what is in the nation's
storage block, and `nation_components` is its unspent credit with its trader.
`nation_pile_value` is a derived count of the components it has in blocks,
`nation_judge_is_ai` says whether its judge decides for itself, and `judge_rule_steps`
and `judge_shift_wealth` are that judge's memory. See "Ruling" in section 3.

`Population.judge_id` and `Control.actor_id` are foreign keys into
`ActorTable`; `Control.actor_id == TABLE_KEY_NONE` means the camera flies
freely.

### Cultures (`Culture`, `src/app/culture.h`)

| State | Kind | Key | Columns | Notes |
| --- | --- | --- | --- | --- |
| `Culture` | State | – | `voxel[slot][nation]` (`VoxelDesign`), `pattern[slot][nation]` (`PatternDesign`), `revision[target][nation]`, `generation[target][nation]`, `pattern_generation[slot][nation][generation]` | The designs each tribe has adopted, one copy per nation, so one tribe's design never changes another's. A target's slot is in `DESIGN_TARGET_TABLE`. A revision counts up on every adoption, which is how the renderer knows to upload a design again. A pattern's generations keep what was built with it as it was: adopting writes the generation in use, and `culture_begin_generation` starts another. Each generation has its own face and block type, so a cell keeps its look just by keeping its block. A design that later needs generations of its own gets an archive like `pattern_generation` and its own way of showing an old one. |
| `VoxelDesign` | Record | voxel coordinate, implicit | `voxel` (color number per voxel, 0 empty), `color_count`, `color` | A model, one voxel to a pixel of the block grid, in a volume around the point it stands on. |
| `PatternDesign` | Record | pixel coordinate, implicit | `pixel` (RGBA, top row first) | One block face, 64 pixels to a side. |
| `Editor` | State | – | the open `target` and `nation_type`, a working copy of the design, `revision`, `view_revision`, `is_modified`, color and its hue, saturation and value, swatch, `palette`, tool, camera, hover, buttons, and the history: `history_voxel` / `history_pattern`, `history_first`, `history_count`, `history_cursor` | The design editor. It works on a copy, which the tribe takes on only when it is saved. The history is a ring of up to `EDITOR_HISTORY_CAPACITY` states of the copy for undo and redo; a state is kept when the press that changed the copy is let go, so a stroke is one step. The palette is the player's own, starts as `DESIGN_PALETTE`, and is kept in `palette.txt` in the player's directory. |

### Reference tables

| Table | Key | Contents | Defined in |
| --- | --- | --- | --- |
| `FACE_TYPE_NAME` | `FaceTypeId` | name = texture file base name | defined in `data/face_types.def` |
| `BLOCK_TYPE_NAME` | `BlockTypeId` | name | defined in `data/block_types.def` |
| `BLOCK_FACE_TYPE` | (`BlockTypeId`, `Direction`) | face type shown on each side | defined in `data/block_types.def` |
| `NATION_TYPE_NAME`, `NATION_TEXTURE_NAME`, `NATION_DIRECTION` | `NationTypeId` | name, actor texture, side of the tower: the source of every position in the nation's territory | defined in `data/nation_types.def` |
| `ITEM_TYPE_NAME`, `ITEM_DISPLAY_NAME`, `ITEM_DESCRIPTION`, `ITEM_CATEGORY`, `ITEM_EQUIPMENT_SLOT` | `ItemType` | base name of its model, name and short description of a new item, what it is for and the slot it is worn in | `src/app/data/item.c` |
| `ITEM_TEXTURE_NAME` | item texture layer | base name of the layer's image | `src/app/data/item.c` |
| `EQUIPMENT_SLOT_HEIGHT` | `EquipmentSlot` | height of what the slot holds, above the wearer's center | `src/app/data/item.c` |
| `SPECIALIZATION_NAME` | `SpecializationType` | name of each specialization | `src/app/data/actor.c` |
| `NATION_SPAWN_ORDER` | row | the order in which nations' agents spawn | `src/app/data/nation.c` |
| `DIRECTION_NORMAL`, `DIRECTION_OPPOSITE`, `DIRECTION_STRIDE`, `DIRECTION_NAME` | `Direction` | cell offset, opposite direction, cell index stride, name | `src/app/data/direction.c` |
| `SECTION_TABLE` | `SectionType` | origin, size and area type of the 25 sections of a tower floor | `src/app/data/blueprint.c` |
| `ELEVATOR_ACCESS_TABLE` | row | column and side of each of the elevator's four access points | `src/app/data/blueprint.c` |
| `AREA_STRUCTURE_TABLE` | (`area_type`, position) | block-writing operations that build an area of each type | `src/app/data/blueprint.c` |
| `TERRITORY_TABLE` | `nation_type` | blocks of each nation's temple and totems | `src/app/data/blueprint.c` |
| `PLATFORM_STAMP_TABLE` | row | blocks of a platform, including its starting stock, in the nation's frame | `src/app/data/blueprint.c` |
| `TEST_BLOCK_TABLE` | coordinate | the sample blocks on the roof | `src/app/data/blueprint.c` |
| `CONTENT_BLOCK_TABLE` | (`content_level`, `block_type`) | block types of room content per level | `src/app/data/blueprint.c` |
| `STATION_TABLE` | `StationType` | each station's name and block: the storage block and the plating station | `src/app/data/station.c` |
| `WORK_TABLE` | row | the simulation schedule: frequency, phase, system | `src/app/action.c` |
| `PLATFORM_KEY_BINDING_TABLE`, `PLATFORM_MOUSE_BINDING_TABLE` | scancode / mouse button | which physical input drives which `ButtonType` | `src/platform/platform.c` |
| `RENDER_PIPELINE_TABLE` | `RenderPipelineType` | shader, primitive type, vertex size, depth/cull/blend, sampler use | `src/app/render.c` |
| `RENDER_VERTEX_ATTRIBUTE_TABLE` | (`pipeline_type`, `location`) | vertex shader inputs of each pipeline | `src/app/render.c` |
| `VOXEL_VERTEX_TABLE`, `VOXEL_VERTEX_INDEX_TABLE` | `Direction` / vertex | cube face corners and triangulation | `src/app/mesh.c` |
| `STRUCTURE_SHAPE_BOUNDARY_COUNT` | `StructureShape` | how a shape selects cells of a region | `src/app/world.c` |
| `DEBUG_FLOOR_TABLE` | floor | floors shown by the debug overlay | `src/app/debug.c` |
| `MENU_PAGE_TABLE` | `MenuPageType` | name, tab text and button of each page of the primary menu | `src/app/menu.c` |
| `MENU_BUTTON_TABLE` | row | page, column, slot, text and action of each menu button | `src/app/menu.c` |
| `RULE_TABLE` | `RuleType` | name of each rule, the tasks an agent with none takes up under it, and what it does to rest | `src/app/rule.c` |
| `SERVER_BLOCK_TABLE` | block type | gathering cost and components of each server block | `src/app/data/block_reference.c` |
| `SHIP_PHASE_STEPS`, `SHIP_PHASE_NAME` | `ShipPhase` | how long each phase of a ship's round lasts and what it is called | `src/app/data/ship.c` |
| `SHIP_WARNING_TABLE` | `steps_before` | what the player is told as its ship draws near | `src/app/trade.c` |
| `JUDGE_TEMPERAMENT_TABLE` | `NationTypeId` | how each nation's judge rules when the player does not embody it, and the split of agents each nation starts with | `src/app/judge.c` |
| `TASK_TABLE` | `TaskType` | name of each kind of task, one step of its work, whether it finishes when a new rule is given | `src/app/task.c` |
| `DESIGN_TARGET_TABLE` | `DesignTarget` | kind, slot, worn item, name and purpose of each design a tribe has, the base name of its templates, the name of its save file and what the player is told when it is adopted | `src/app/data/design.c` |
| `DESIGN_PALETTE` | row | the colors offered to design with | `src/app/data/design.c` |
| `DESIGN_FACE_SHADE` | `Direction` | brightness of a voxel's face by the way it looks | `src/app/data/design.c` |
| `DESIGN_HEAD_BOX` | row | the wearer's head as seen from the head slot | `src/app/data/design.c` |
| `EDITOR_BUTTON_TABLE` | row | text, action, place and kinds of design of each editor button | `src/app/editor.c` |
| `COLOR_*` | name | named colors | `src/core/color.c` |

### Presentation tables

| Table | Kind | Key | Contents | Owner |
| --- | --- | --- | --- | --- |
| `ScreenLabelTable` | Table (rebuilt per frame) | row | text, x, y and alignment of each HUD label | `Screen` |
| `ScreenPanelTable` | Table (rebuilt per frame) | row | x, y, width, height, color of each solid panel | `Screen` |
| `UiVertexTable` | Staging | row | this frame's panel vertices | `UiContext` |
| `DebugVertexTable` | Table | row (two rows per line) | debug line end points in GPU layout | `Debug` |
| `SectorQuadTable` | Staging | (local x, y, z, direction) | visible faces of the sector being meshed | `VoxelContext` |
| `VoxelVertexTable` | Staging | row | packed vertices of the sector being meshed | `VoxelContext` |
| `BlockGpuTable` | Table | block type (implicit) | one uploaded cube and its vertex count per block type | `VoxelContext` |
| `ModelContext.ladder_buffer` | State | – | one cell of ladder, drawn per cell | `ModelContext` |
| `ModelContext.ship_buffer` | State | – | the trading ship, drawn once per ship in sight | `ModelContext` |
| `ItemModelGpuTable` | Table | item type (implicit) | vertex buffer, vertex count per item type | `ModelContext` |
| `ModelVertexTable` | Staging | row | vertices of the model being loaded | `ModelContext` |
| `SectorGpuTable` | Table | sector index (implicit) | vertex buffer and vertex count per sector | `VoxelContext` |
| `ModelGpuTable` | Table | nation type (implicit) | texture layer, vertex buffer, vertex count per nation | `ModelContext` |
| `DesignGpuTable` | Table | (voxel slot, nation type) (implicit) | vertex buffer, vertex count of each nation's crown and class hats | `DesignContext` |
| `DesignContext.revision` | State columns | (`DesignTarget`, nation type) | the culture revision each uploaded design shows | `DesignContext` |
| `TextCacheTable` | Table | label row (implicit) | SDL_ttf text object and the text it was laid out with | `TextContext` |
| `TextVertexTable`, `TextIndexTable`, `DrawBatchTable` | Staging | row | this frame's text geometry and draw calls | `TextContext` |
| `Platform.button_current`, `Platform.button_previous` | State columns | `ButtonType` | held state this frame and last frame | `Platform` |

## 3. Systems and the data they touch

Simulation systems, in the order `WORK_TABLE` runs them within a step:

| System | Runs | Reads | Writes |
| --- | --- | --- | --- |
| `work_judges` (`judge_update`) | every `JUDGE_DECISION_STEPS` | `NeedTable`, `ShipTable`, the nation columns of `Population`, the stash piles | `nation_pile_value`, `judge_rule_steps`, `judge_shift_wealth`; see `rule_set_nation_rule` |
| `work_messages` (`message_table_update`) | every step | `MessageTable` | `MessageTable` |
| `work_ships` (`trade_update_ships`) | every step | `ShipTable`, `SHIP_PHASE_STEPS`, `SHIP_WARNING_TABLE` | `ShipTable`, `MessageTable` |
| `work_raiders` (`raider_update`) | every step | `BreachTable`, `AreaTable`, `CellTable.block_type`, `HoverbikeTable`, actor `actor_type`, `condition`, `home_floor` | `HoverbikeTable`, `Population.raider_arrival_wait`, `Population.hostile_random`; new raiders in `ActorTable`, `TaskTable`, `PathTable`, `InventoryTable`, `EquipmentTable` |
| `work_needs` (`need_update`) | every step | `NeedTable`, `Population.nation_rule`, `RULE_TABLE`, actor `position`, `specialization` | `NeedTable`, actor `strength` |
| `work_tasks` (`task_update`) | every step | `TaskTable`, `Population.nation_rule`, `PathTable`, `InventoryTable`, `NeedTable`, `ShipTable`, actor `position`, `held_block`, `technical_ability`, `strength`, `specialization`, the world's areas and cells | `TaskTable`, actor `held_block`, `PathTable`, `Population.random`, blocks through `held_block_pick_up` and `held_block_place`, `InventoryTable`, `NeedTable`, `ShipTable` and the nation stores through the trade and need tasks |
| `work_navigate` (`navigation_update`) | every step | world areas, links, cells; actor `position`; `PathTable` | `PathTable`, `NavigationSearch` |
| `work_follow` (`navigation_follow`) | every step | world areas, links, cells; actor `position`, `move_speed`, `strength`, `is_grounded`; `PathTable` | `PathTable`; actor `velocity`, `rotation_target[z]`, `is_kinematic`, and `position` during a floor change |
| `work_orient` | every step | actor `turn_speed`, `rotation_target`, `movement_yaw`, `orientation` | actor `movement_yaw`, `orientation` |
| `work_move` (`physics_update_actor`) | every step | `CellTable.block_type`, `LadderTable`; actor `velocity`, `position`, `collider_radius`, `collision_enabled`, `climb_direction` | actor `velocity`, `position`, `is_grounded` |
| `work_combat` (`combat_update`) | every step | `CellTable.block_type`, `EquipmentTable`, actor `position`, `movement_yaw`, `collider_radius`, `condition`, `target_id`, `fire_cooldown` | `ProjectileTable`, `EquipmentTable` (shield charge), actor `target_id`, `fire_cooldown`, `rotation_target`, `condition` and, for the killed, `TaskTable` and `PathTable`; `Population.hostile_random` |

Per-frame systems, in the order `app_update` runs them:

| System | Reads | Writes |
| --- | --- | --- |
| `platform_begin_frame` | SDL events and clock; the binding tables | `Platform` |
| `action_update` | `WORK_TABLE` | `Action.tick_count`, plus the due systems above |
| `menu_update` | `Platform` buttons; `MENU_PAGE_TABLE` | `Menu` |
| `app_update`, carrying out `Menu.action` | `Menu.action` | what the rule functions write: `nation_rule`, `nation_scavenge_floor`, actor `specialization`, `TaskTable` |
| `debug_update_visibility` | `Platform` buttons | `Debug.is_visible` |
| `control_update` | `Platform` buttons and pointer; the possessed actor's row | `Control`; the possessed actor's `velocity`, `rotation_target`, `move_speed` |
| `render_update` | `Control` camera; actor `nation_type`, `position`, `movement_yaw`, `held_block`, `specialization`; `ItemTable`; `InventoryTable`; `EquipmentTable`; `NeedTable`; `ShipTable`; `MessageTable`; the nation columns of `Population`; `PathTable`; `World.sector_dirty`; GPU tables | `ScreenLabelTable`, `ScreenPanelTable`, `DebugVertexTable` route rows, text and panel staging tables, dynamic GPU buffers |

World generation (`world_init`) is a pipeline of passes over the world
database; each pass is a function in `src/app/world.c`:

| # | Pass | Reads | Writes |
| --- | --- | --- | --- |
| 1 | `cell_table_init` | – | `CellTable` (all empty) |
| 2 | `world_construct_tower_frame` | – | `CellTable.block_type`, `World.random` |
| 3 | `world_layout_tower_areas` | `SECTION_TABLE` | `AreaTable` (via `AreaChangeSet`), `World.random` |
| 4 | `world_layout_roof_areas` | – | `AreaTable` |
| 5 | `world_layout_elevator_areas` | `AreaTable` | `AreaTable` (via `world_place_area`) |
| 6 | `world_place_test_blocks` | `TEST_BLOCK_TABLE` | `CellTable.block_type` |
| 7 | `world_layout_territory` × 4, which also places the storage block | `TERRITORY_TABLE`, `NATION_DIRECTION`, `PLATFORM_STAMP_TABLE` | `AreaTable`, `CellTable.block_type` |
| 8 | `area_floor_index_build` | `AreaTable` | `AreaFloorIndex` |
| 9 | `world_calculate_links` | `AreaTable`, `AreaFloorIndex` | `LinkTable` |
| 10 | `world_construct_areas` | `AreaTable` ⋈ `AREA_STRUCTURE_TABLE` on area type | `CellTable.block_type` |
| 11 | `world_construct_doors` | `LinkTable` ⋈ `AreaTable` | `CellTable.block_type` |
| 12 | `world_resolve_links` | `AreaTable`, `CellTable.block_type` | `LinkTable` |
| 13 | `world_calculate_elevator_links` | `AreaTable`, `AreaFloorIndex` | `LinkTable` |
| 14 | `world_place_content` × 6 | `AreaTable`, `CONTENT_BLOCK_TABLE` | `CellTable.block_type`, `World.random` |
| 15 | `area_link_index_build` | `AreaTable`, `LinkTable` | `AreaLinkIndex` |
| 16 | `world_calculate_direction_masks` | `CellTable.block_type`, direction tables | `CellTable.direction_mask` |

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

Every row of `LinkTable` satisfies `world_link_is_walkable`. A link touching a
room needs a shared border of at least `ROOM_LINK_BORDER_MIN` cells, because a
shorter one would open a door into a wall.

Floors are joined only by vertical links, which join a floor directly to the one
above it at one cell column. In the graph such a link is a single step with no way off
it to any other level. In distance it is the `FLOOR_SIZE_Z` cells it really climbs: a
floor change costs and takes the same as walking that many cells, so an agent crosses
each cell at the same speed vertically as horizontally. No link stores a height.
The actor is interpolated between the two levels. The elevator has four access points,
`ELEVATOR_ACCESS_TABLE`: one on each side of the open shaft, one cell into it, each a
quarter turn of the last about the world center. Each has a link for every floor, so every floor
transition has four. They are the only links between the lower floors and between those
floors and the roof. A route takes whichever is cheapest, and an agent changing floors
heads for the rim of the one nearest to it, `world_find_nearest_elevator_access`. Above
the roof, vertical links join the storeys of each temple and those of the buildings nations
put up.

### Ladders

Every vertical link gets a ladder along its whole stretch from `world_add_vertical_link`,
and links that join end to end in a column share one row of `LadderTable`. Its
`direction` is the side of the cell it is mounted on, against the rim: the model is built
for the south side and drawn with a quarter turn for the others. A ladder
reaches `WALK_CLEARANCE_Z` cells above its top floor, so that an actor walking in at
that level touches it. Ladders are models, drawn once per cell: they are not in
`CellTable`, so nothing collides with them. `world_is_standable` counts a ladder as
holding an actor at a floor's level, which is what makes the link's column walkable.

An actor whose collider overlaps a ladder has no gravity. It stays at the height it
arrived at and counts as grounded, and it moves vertically only as
`ActorTable.climb_direction` says: `E` and `Q` set this for the player. Climbing up
stops with its feet level with the top floor. Walking until the collider no longer
overlaps the ladder lets go, and a floor must be under it by then or it falls. An agent
crosses by the floor change described above, and is held the same way on either side of
it. Wandering never chooses a ladder's cell as a goal.

### Nation positions

`NATION_DIRECTION` is core nation data: Bear north, Lion south, Wolf east, Eagle
west. A nation's home, temple, platform and storage block are never written down. The
functions in `src/app/data/nation.h` derive them from one layout, rotated around the
world center to face the nation's direction, so they cannot disagree and every nation
is an exact quarter turn of its neighbor. Its stash spots, trader's line and ship's dock
are derived the same way.

### Tasks and rules

Every agent has an ordered list of tasks in `TaskTable`. The first is the one it is
doing; `task_update` gives it one step of work each simulation step. A finished task
gives way to the next. A failed one abandons the list. An agent with no tasks asks
its nation's rule for more, through `RULE_TABLE[rule].plan`.

Giving a new rule calls `task_interrupt` for each of the nation's agents. A kind of
task with `finishes_when_interrupted` set in `TASK_TABLE` stays on the list, along
with the tasks before it; everything else is dropped. Only stashing a block and storing
provisions finish. Whatever stays is finished first, and the new rule's tasks follow when the
list runs out. Rules never need to know what an agent was doing.

Every rule starts the same way: an agent holding a block plans to put it away, or to take
it to the trader if it is an economic agent under Trade, and one carrying provisions takes
them to the storage block. After that, Rest plans a visit to the storage block if the agent
wants something the store has. Otherwise it plans a walk straight home if the agent is
away, or a leg of wandering if it is within `NATION_WANDER_RADIUS` of home, and a pause.
Wandering looks for where to walk just as a search does, with its shots stopping at that
distance from home. Scavenge plans searching one of the floors from the roof down to
`nation_scavenge_floor`: the one the agent is on if it can, or else a random one that it
goes down to first. The search looks for a server block in the agent's view, and is then
replaced by walking beside the block and gathering it. Gathering adds `technical_ability`,
scaled by `strength`, per step until it reaches `block_get_gather_work`, then picks up the
stack's top block. The list is then empty, so the rule's next plan is to put that block
away.

A search is driven by what the agent sees ahead of it. Its
view reaches `SCAVENGE_SIGHT_RADIUS` cells and `VIEW_HALF_ANGLE` degrees to either side
of its heading, and `scavenge_can_see` is the one test of what lies in it. To choose
where to walk, `scavenge_wander` shoots a fan of `VIEW_SHOT_COUNT` lines of sight across
that view. Each shot runs until it meets anything an agent cannot walk on, and the agent
walks to the far end of a random one of those that got anywhere. If none did, it turns
to face the other way and shoots again. If there is still nowhere to go, the search
becomes `TASK_TYPE_IDLE`: the agent stands still until a new rule is given. It keeps no
memory of where it has been.

Putting a block away means walking along the main path to the middle of the yard behind the temple and then choosing a spot,
looking along `scavenge_get_stash_spot`, backmost row first. The agent joins the
first pile of the same block that it can see and that is below `STASH_HEIGHT_MAX`. If
there is none it starts a pile on the backmost empty spot no other agent has chosen,
so the stash fills from back to front. Spots are one layout rotated to face the
nation's direction, with walkable lanes between them.

### Fighting and raiders

Every fighter wears its gear in `EquipmentTable`: a firearm in the hand slot, whose
`strength` is the damage of each shot and `quality` how true it shoots, and a personal
shield at the waist, whose `strength` is the damage it takes fully charged and `amount`
the share of that charge left. `combat_make_firearm` and `combat_make_shield` make both
at a level. Everyone in the tribes wears a shield of `COMBAT_TRIBAL_LEVEL`, and each soldier
is issued a firearm by `population_set_specialization`.

`combat_update` runs after the actors have moved. An armed fighter keeps the enemy in
`target_id` while it can shoot at it, and otherwise looks for the nearest one in view
every `COMBAT_SCAN_STEPS`. The raiders are enemies of the tribes' agents, and judges
are not fought. A tribe's agent with no firearm looks out the same way, and when it sees
an enemy, or is hit, `combat_flee` replaces its tasks with `TASK_TYPE_FLEE` to the rim of
the nearest elevator access on the roof and a pause of `FLEE_REST_STEPS` there. Firing takes a free slot of `ProjectileTable`. Each step a projectile
flies on, strikes the first enemy of its shooter whose collider it meets, and stops at a
block or after its range. `combat_strike` takes a hit off the victim's shield; with no
charge left, `combat_kill` marks it dead, clears its tasks and route, and lets it fall.
Bodies keep their rows, their tasks are never planned again, and the systems that
look at actors (needs, building, rendering) skip or lay them down.

Any living agent, of a tribe or not, takes from a body what `combat_can_loot` says it
would: a firearm or shield it lacks or one better than its own, which is swapped with
the old one, and whatever the body carries that it has room for. Hats and crowns stay
on the dead. An agent with no tasks loots the nearest body in view before it asks its
rule, or its own plan, for anything else.

`raider_update` places every tower floor's `raider_get_floor_quota` raiders on
the first step, each of the floor's `raider_get_floor_level`: more, and of a higher
level, the deeper the floor. Each is given a stay, `actor.stay_steps`, and when it runs
out the raider walks to a breach with `TASK_TYPE_DEPART` and sends for a hoverbike,
which removes it with `population_remove_actor`: its rows leave every table keyed by
actor_id, so turnover never fills them. `raider_count_on_floor` counts only those
staying, so a floor short of its number, by deaths or by one deciding to leave, gets
up to `RAIDER_ARRIVALS_PER_WAVE` new raiders in the wave of hoverbikes sent every
`RAIDER_ARRIVAL_STEPS`; a floor over its number sends its surplus away. Each
hoverbike flies a route laid out by `raider_get_route`: in from `HOVERBIKE_STREET_DISTANCE`
down the street in front of its breach, `HOVERBIKE_FLIGHT_RISE` above the floor,
round a turn of `HOVERBIKE_TURN_RADIUS` and in to hang `HOVERBIKE_STANDOFF` off the
wall. Its rider gets out into the tower or the one leaving gets in, and it backs out
and flies off down the street, either way, `street_side` being drawn again from
`hostile_random`. Its `yaw` turns towards the way it flies, or towards the tower while
it hangs and backs out, by at most `HOVERBIKE_TURN_DEGREES` a step. It is an enclosed
craft, so the renderer draws no rider. A raider answers to no rule: `raider_plan`
goes after its enemy with `TASK_TYPE_ENGAGE`, or loots, or wanders its `home_floor`
and pauses. It never leaves that floor. The raiders' arrivals and every shot draw
from `Population.hostile_random`, apart from the tribes' own stream.

### Ruling

A judge chooses among four rules for its nation, with one parameter:

- **Scavenge** sends agents to floors from the roof down to `nation_scavenge_floor`,
  to recover server blocks and pile them in the yard behind the temple. Raising that floor interrupts
  agents working below it, through `rule_set_nation_scavenge_floor`.
- **Trade** has economic agents carry blocks to the trader on the platform, from the two
  stacks that stand there at the start and then from the piles. The trader credits their
  components to `nation_components` and sells provisions at `TRADE_PRICE_RATION` and
  `TRADE_PRICE_WATER`. Agents carry what they buy to the storage block. Other agents rest.
- **Rest** has agents wander near home, recover, and consume from the storage block when
  food or water is below `NEED_CONSUME_BELOW`.

- **Develop** has every agent see to what its nation's buildings lack, in vertical slices:
  see `app/construction.h`.

The storage block, `nation_get_storage_cell`, is one `BLOCK_TYPE_STORAGE` in the yard behind each temple.
Its contents are the counts `nation_rations` and `nation_water`, which start at
`NATION_RATIONS_START` and `NATION_WATER_START`. `trade_get_pile_value` counts the
components in a nation's stash piles and on its platform.

`SERVER_BLOCK_TABLE` gives each server block its gathering cost and its components.
`block_get_gather_work` adds a quarter of the cost for each floor below the first, and
deep floors hold costlier types as well, through `CONTENT_BLOCK_TABLE`.

`NeedTable` holds each agent's food, water and rest. Food and water always run down.
`RuleRecord.energy_per_step` runs rest down or, on the roof only, back up. Rest recovers
slowly with food or water at nothing, under Rest and for non-economic agents under Trade
alike. `need_get_strength` turns the lowest need into `ActorTable.strength`, which scales
walking, climbing and gathering.

Each agent has an `ActorTable.specialization`: military, religious or economic, or none
until its judge gives it one. Each nation starts with the split in
`JUDGE_TEMPERAMENT_TABLE`, which other judges keep throughout. The player changes theirs from the Rule page through
`rule_add_specialization` and `rule_remove_specialization`, moving one agent at a time
through unassigned. Only economic agents trade: `rule_plan_trade` sends the others to
rest, and `need_update` lets them recover as if they were under Rest. Specializations do
nothing else yet.

The trader deals with one agent at a time. An agent going to trade takes the next
ticket from `ShipTable.next_ticket`, and `trade_get_line_place` counts the lower tickets
among the nation's agents currently in line. Nothing stores the line itself, so an agent
called away by a new rule simply stops counting and those behind move up.
`trade_get_line_spot` places the line straight back from the trader toward the tower, far
enough apart for the blocks agents hold. Only place 0 deals, for `TRADE_DEAL_STEPS`, and
buys up to `INVENTORY_CAPACITY` provisions. The line waits while the trader is sold out.

`ShipTable` has one ship per nation, on a round of `ShipPhase` driven by
`SHIP_PHASE_STEPS`. It restocks on the way in. It flies parallel to the tower edge, down
from one side to a dock just beyond the platform's outer edge, and leaves out the other
side. Models do not collide, and the dock is outside the cell grid. The ship is hollow:
its trader rides standing in the hold and walks out through the door once docked. The trader is not an actor: nobody
steers it and it never collides, so the ship system moves it and the renderer draws it
on the actor model with its own texture.

`judge_update` runs every `JUDGE_DECISION_STEPS` for each nation with
`nation_judge_is_ai` set, which is all but the player's. It decides from its nation's
average needs, store, wealth and ship, and acts only through `rule_set_nation_rule` and
`rule_set_nation_scavenge_floor`, the calls the menu makes. A judge calls its agents home
when they are worn out, sends them to trade when the ship is near and the store is short,
keeps them home while they can eat or are not yet rested, and otherwise sends them to
scavenge. A scavenging shift that brings in too little sends the next one a floor deeper.
`JUDGE_TEMPERAMENT_TABLE` is what makes one judge differ from another. The other judges
do not change their split of specializations during play.

### Messages

`MessageTable`, in `Population`, is what the game has told the player lately, oldest
first. Anything in the simulation can call `message_table_send`. `work_messages` ages
each message by the step, and it disappears after `MESSAGE_LIFETIME_STEPS`.
`screen_draw_messages` draws them last, right-aligned at the bottom right, whether or
not the menu is open. A new message starts a line low and scrolls in, pushing the
others up.

`SHIP_WARNING_TABLE` in `trade.c` warns the player of its own nation's ship: 30 and 10
seconds before it docks, and as it docks. The time counts down to docking, so the ship
comes into sight `SHIP_FLIGHT_STEPS` before the last warning.

### Held blocks

`ActorTable.held_block` is the one block an actor holds, or `BLOCK_TYPE_NONE`. It is
a single value, so an actor can never hold two. A block moves between the world and
an actor's hands only through `held_block_pick_up` and `held_block_place`, which
leave everything unchanged when the move is not possible. `render_draw_held_blocks`
draws it in front of the actor. It has nothing to do with personal possessions,
which are the items below.

### The pixel grid

Blocks are textured at 64 pixels to a cell, `CELL_SIZE_IN_PIXELS`, and drawn with nearest
filtering. Ladder, item, actor, ship and hoverbike models are built as if the world had a sub-cell of one
such pixel: their corners and texture coordinates fall on whole pixels, their faces are
axis aligned, and every pixel of surface has exactly one texel, so that all their pixels
render at the size of a block's. A texture may be larger than 64 texels to hold more
faces; only the ratio matters. The ladder and actor models and their textures are
checked-in assets with no generator in the repository; the head items are written by
`tools/head_items.py`, the firearm, shield and raiders' look by
`tools/combat_items.py`, the trading ship and the hoverbike by `tools/ships.py`, each a
shaped model of its own with a texture painted for it, and the insignia templates by
`tools/insignia.py`.
`test_presentation_pixel_grid` holds the models to the grid, and voxel designs are on it
by construction.

The grid describes models, not where they are. Actors walk and items lie at any real
position, with no snapping. Worn equipment is the exception: it shares its wearer's
center and heading and stands `EQUIPMENT_SLOT_HEIGHT`, a whole number of pixels, above
its center, so its pixels stay lined up with the actor's as the actor moves.

### Designs and cultures

A design is something the player makes for their tribe, always for one purpose, named in
`DESIGN_TARGET_TABLE` and shown to the player while they make it: the judge's crown and
the three class hats, each a `VoxelDesign`, and the tribal insignia, a `PatternDesign`. Both are on the pixel grid
above. A voxel is one pixel of the block grid along each axis, and a pattern is one
block face, so a design is made at the size it is seen in the world. The player never
paints the world itself. They make the design as a piece of its own, and the tribe uses
it wherever its purpose calls for it:

* `render_draw_equipment` draws every judge's crown and every agent's class hat from the
  design of the *wearer's* nation (`design_get_item_target` finds the design of a worn
  item), meshed by `mesh_build_voxel_design`. The items' own models (`judge_crown.obj`,
  `military_cap.obj`, `merchant_cap.obj`, `head_wrap.obj`) are no longer drawn on a
  wearer.
* Every nation has two totems in front of its temple (`nation_get_totem_cell`), each a
  stone shaft under `BLOCK_TYPE_INSIGNIA_<nation>`. That block's four sides show
  `FACE_TYPE_INSIGNIA_<nation>`, whose layer of the block texture array
  `render_update_designs` replaces with the nation's insignia in `Culture.pattern`.

`culture_init` gives every nation the template of every design:
`assets/designs/<item>_<nation>.ldv` for the crown and the three class hats, written by
`tools/head_items.py` from the same boxes as the items' models, and `assets/textures/block/insignia_<nation>.png`,
written by `tools/insignia.py`. A voxel design file is text: an `ldv 1` line, a `color`
line per color and a `run` line per run of voxels of one color along X.

The menu's Design page opens the `Editor` on a copy of the player's nation's design. On
**Save**, `app_save_design` passes the copy to `culture_adopt`, which counts up the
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
Every actor can carry `INVENTORY_CAPACITY` items in `InventoryTable`, each
taking one entry. Usable items alike in everything else stack in one entry, with a `quantity`; what is worn never stacks. This is entirely
separate from `held_block`: an agent can carry four items and hold a block.

Every actor has a body with `EQUIPMENT_SLOT_COUNT` slots in `EquipmentTable`; the only
slot so far is the head. A worn item is in its slot and takes up no inventory entry.
`item_equip` moves equipment from an inventory to its slot, and refuses, changing
nothing, when the item is not equipment or the slot is taken; no system calls it yet, as
everything worn starts on. `equipment_table_take_off` empties a slot. `render_draw_equipment`
draws what actors wear, except on the actor the camera looks out of. The head slot is at
the actor model's brow, `EQUIPMENT_SLOT_HEIGHT`, and the models and textures of what is
worn there are generated by `tools/head_items.py`.

An agent's class shows on its head: `SPECIALIZATION_HAT` gives a military cap to the
military, a head wrap to the religious and a merchant's cap to the economic, and an
unassigned agent wears nothing. Every change of class goes through
`population_set_specialization`, which swaps the hat with the class.

Every nation has one judge, told apart from its agents by its crown, a golden band about
the brow. The player embodies
the Lion judge, `Population.judge_id`. The others stand at their nations' homes, which
are never stash spots. They rule from there through `judge_update` and do not walk:
like the player's judge, they have no task row. Crowns never lie in the world: `population_init`
makes one for each judge, its stone in the color of its nation, already on its head. There is
one item type for all of them: `Item.nation_type` sets the color, through
`item_get_texture_layer`.

The Judge page of the menu lists what the player's judge wears, by slot, and what it
carries, by inventory entry. `screen_draw_judge_page` rebuilds the list every frame
from `EquipmentTable` and `InventoryTable`.

`ItemTable` holds items lying in the world, at real-numbered positions rather than
cells. Nothing puts any there at present. An item moves from the world to an inventory
only through `item_pick_up`, which also logs what the agent now carries: a topic line
about the agent and an indented line per item. No system calls it yet. Rations and water
reach an agent's inventory from the trader.

### How a route is made

1. **Corridor.** `navigation_run_search` runs A* over directed links, with a
   link's middle as its position. The result says which links the route passes;
   it says nothing yet about where the actor walks.
2. **Consolidation.** `navigation_build_waypoints` turns the corridor into
   waypoints. Doorways, vertical links and the goal are fixed places. Open
   borders are not: from each point the route aims for the farthest gate up to
   the next fixed place that a straight line can reach, so open floor collapses
   into one straight line however many areas it crosses. A detour goes around an
   obstacle only when no straight line reaches even the next gate.
3. **Following.** `navigation_follow` walks those waypoints in order and nothing
   else. The overlay draws the same list.

## 4. How common operations are written

| Operation | Idiom |
| --- | --- |
| Look a row up by key | `row = area_table_find_row(&world->area, area_id);` then index the columns with `row`. |
| Follow a foreign key (join) | `area_row = area_table_find_row(area, link->area_1_id[link_row]);` |
| Scan with a predicate | `for (row = 0; row < table->row_count; ++row) { if (table->floor_number[row] != floor_number) continue; ... }` |
| Query through an index | `rows = area_floor_index_get_rows(&world->area_floor_index, &world->area, floor_number, &count);` |
| Join with a reference table | Loop over the reference table and skip rows whose key column does not match (see `world_construct_areas`). |
| Insert | Fill a `Record`, take a key from the table's `Sequence`, call `*_table_insert`. |
| Edit while scanning | Stage the edits in an `AreaChangeSet`, apply after the scan. |
| Add an attribute | Add a column to the table struct, to its `reserve`, `insert` and `free` functions, and to the `Record`; only the systems that need it change. |
| Add a kind of thing that only some rows have | Add a table keyed by the owning row's key (as `NeedTable` does) rather than a flag column and a branch. |

## 5. Memory

The cell table is by far the largest structure: 16,777,216 rows of two
one-byte columns, 32 MiB. Every other runtime table is small (about a
thousand areas, a few thousand links, tens of actors). Staging tables grow to
the largest sector or frame they have seen and then stay that size.

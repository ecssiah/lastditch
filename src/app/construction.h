// ============================================================================
// File:    src/app/construction.h
// Layer:   app
// Purpose: Construction: the projects each nation has planned, the vertical slices
//          each is made of, the structure grid that indexes where they stand by
//          floor and square, and the tasks of building them. A nation first raises
//          a plating station from server blocks. Agents then recover metal plating
//          from server blocks there and grow buildings on its quarter of the roof, a
//          room or a hallway at a time: rooms on to rooms, rooms on rooms' roofs, and
//          hallways between rooms that face each other, each building keeping its
//          distance from the others. They build one vertical slice at a time: an agent
//          gets the parts for a whole slice and then builds it up block by block, so no
//          slice is ever left half done. Nobody tells an agent what to do next: each
//          one looks at what its nation's buildings still lack, and grows them from
//          the rooms it has in sight. A nation starts no more projects than its
//          limit, Population.nation_structure_limit.
// ============================================================================

#ifndef APP_CONSTRUCTION_H
#define APP_CONSTRUCTION_H

#include "app/block.h"
#include "app/constants.h"
#include "app/nation.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/memory.h"
#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Enum:    SliceKind
// Purpose: Domain of StructureSliceTable.kind: what a slice is.
// ----------------------------------------------------------------------------
typedef enum SliceKind
{
    // A column of wall, or what is left of one above a door. It is built from beside it.
    SLICE_KIND_WALL,
    // A ladder up to the next floor, a cell of ladder for each part. It is built from beside
    // it, and when it is done the floor above can be walked to.
    SLICE_KIND_LADDER,
    // One block of floor. It is built from next to it, standing on that floor, or reached
    // across a block already laid.
    SLICE_KIND_FLOOR,
    // A doorway cut into a wall that already stands, a cell at a time from the bottom up.
    // It takes no plating.
    SLICE_KIND_OPENING
} SliceKind;

// ----------------------------------------------------------------------------
// Enum:    WindowPart
// Purpose: Domain of StructureSliceTable.window_part: what a column of wall is to a
//          window in it.
// ----------------------------------------------------------------------------
typedef enum WindowPart
{
    // Plain wall, or a door's: no window in it.
    WINDOW_PART_NONE,
    // The wall below a window, from the floor up to it.
    WINDOW_PART_SILL,
    // The wall above a window, from it up to the floor above.
    WINDOW_PART_HEAD,
    // A window of another project filled in, where a room or hallway built against its
    // wall covers it.
    WINDOW_PART_INFILL
} WindowPart;

// ----------------------------------------------------------------------------
// Enum:    StructureKind
// Purpose: Domain of StructureTable.kind: what a project builds.
// ----------------------------------------------------------------------------
typedef enum StructureKind
{
    // A walled room on a floor, with a door out, a ladder up and a roof that can be
    // walked on once its ladder is in. It stands on the roof of the tower, or on the
    // roofs of rooms below it, reaching a little past their edges.
    STRUCTURE_KIND_ROOM,
    // A walled corridor across the gap between two rooms of one floor, through doorways
    // cut into both. On the roof of the tower it extends a building; higher up it is a
    // skywalk, on a floor of its own across the air.
    STRUCTURE_KIND_HALLWAY
} StructureKind;

// ----------------------------------------------------------------------------
// Constants: structure doors
// Purpose:   How many doors a project's row keeps.
// ----------------------------------------------------------------------------
// Doors a project opens into the world: a room's door out and its door into the room
// it was built on to, or a hallway's two ends.
#define STRUCTURE_DOOR_COUNT 2

// ----------------------------------------------------------------------------
// Table:    StructureTable
// Purpose:  One row per project a nation has planned: a room or a hallway. The
//           projects joined by doors, ladders and hallways make up one building,
//           its cluster; different buildings keep a gap between them, as the
//           crowns of trees do.
// Key:      structure_id, a surrogate key issued by id_sequence
// Order:    clustered on structure_id, ascending; rows are only ever appended
// Lifetime: starts empty, with room for STRUCTURE_CAPACITY rows set up by
//           structure_table_init from the population's arena, which releases it; a
//           row is added when a nation starts a project
// ----------------------------------------------------------------------------
typedef struct StructureTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // Issues structure_id values.
    Sequence id_sequence;

    // [PK] Key of the project.
    s32 *structure_id;

    // [FK -> NationTypeId] Nation building it.
    u8 *nation_type;

    // [FK -> StructureSliceTable row] First slice of the project.
    s32 *first_slice;

    // Number of slices in the project.
    s32 *slice_count;

    // Non-zero once every slice has been built.
    u8 *is_complete;

    // StructureKind of the project.
    u8 *kind;

    // Building the project belongs to: the lowest structure_id it has been joined to.
    s32 *cluster;

    // Floor the project is walked on.
    s32 *floor_number;

    // Lower corner along X of the project, its walls included.
    s32 *top_min_x;

    // Lower corner along Y of the project.
    s32 *top_min_y;

    // Exclusive upper corner along X of the project.
    s32 *top_max_x;

    // Exclusive upper corner along Y of the project.
    s32 *top_max_y;

    // [FK -> StructureTable row] Room a room was built on to, or the room a hallway
    // starts from; TABLE_ROW_NONE for a room built on its own.
    s32 *parent;

    // [FK -> StructureTable row] Room a hallway reaches; TABLE_ROW_NONE for a room.
    s32 *other;

    // Column of a room's ladder along X; TABLE_ROW_NONE for a hallway.
    s32 *ladder_x;

    // Column of a room's ladder along Y.
    s32 *ladder_y;

    // [FK -> AreaTable.area_id] Area of the room or hallway once it has one, or
    // TABLE_ROW_NONE.
    s32 *area_id;

    // Number of doors kept, up to STRUCTURE_DOOR_COUNT.
    u8 *door_count;

    // Lower cell across the border of each door, along X: the position of its link.
    // STRUCTURE_DOOR_COUNT entries per row.
    s32 *door_x;

    // The same along Y.
    s32 *door_y;

    // AXIS_X or AXIS_Y: the axis along which the wall each door is in runs.
    u8 *door_axis;

    // The cell just past each door's wall along X, in the area it opens into.
    s32 *door_far_x;

    // The same along Y.
    s32 *door_far_y;

    // Block of the project's walls.
    BlockType *wall_block;

    // Block of the bottom course of its walls.
    BlockType *base_block;

    // Block of its floors and roof.
    BlockType *floor_block;

    // Non-zero once the project's doors are joined into the world.
    u8 *is_joined;
} StructureTable;

// ----------------------------------------------------------------------------
// Table:    StructureSliceTable
// Purpose:  The vertical slices of every building. A slice of a later stage cannot be
//           started until every slice of the stages before it is built. Its cost in
//           parts is its height.
// Key:      row number
// Order:    grouped by building, in the order of StructureTable; rows are only ever
//           appended
// Lifetime: starts empty, with room for STRUCTURE_SLICE_CAPACITY rows set up by
//           structure_slice_table_init from the population's arena, which releases
//           it; rows are added when a nation starts a building
// ----------------------------------------------------------------------------
typedef struct StructureSliceTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // [FK -> StructureTable row] Building the slice belongs to.
    s32 *structure;

    // SliceKind of the slice.
    u8 *kind;

    // Column along X.
    s32 *x;

    // Column along Y.
    s32 *y;

    // Lowest cell of the slice along Z.
    s32 *z_min;

    // Cells in the slice, which is also the parts it takes.
    s32 *height;

    // Floor an agent stands on to build it.
    s32 *stand_floor;

    // Stage of the building the slice belongs to, from 0.
    u8 *stage;

    // Block of the slice's lowest cell.
    BlockType *base_block;

    // Block of the slice's other cells.
    BlockType *block_type;

    // Cell along Z that shows the nation's insignia, or TABLE_ROW_NONE.
    s32 *insignia_z;

    // Generation of the tribe's design set into it, its insignia or, for a corner post,
    // its corner post; BLOCK_TYPE_NONE until it is set.
    BlockType *insignia_block;

    // Non-zero for a column of wall at the corner of a room, which is built of the
    // tribe's corner post.
    u8 *is_post;

    // [FK -> Direction] Wall of its cell a ladder is mounted on.
    u8 *ladder_direction;

    // WindowPart of a column of wall.
    u8 *window_part;

    // Non-zero once every cell of the slice is built.
    u8 *is_built;
} StructureSliceTable;

// ----------------------------------------------------------------------------
// Function: structure_table_insert
// Purpose:  Appends a room with no slices, doors or ladder, in a cluster of its own on
//           the roof, made of the first metal; the caller sets what it really is.
// Params:   table       - table to insert into
//           nation_type - nation building it
//           first_slice - row at which its slices will start
// Returns:  The row at which the project was stored.
// Reads:    table.id_sequence
// Writes:   table: every column, row_count, id_sequence
// ----------------------------------------------------------------------------
s32 structure_table_insert(StructureTable *table,
                           NationType nation_type,
                           s32 first_slice);

// ----------------------------------------------------------------------------
// Function: structure_table_init
// Purpose:  Sets up an empty structure table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void structure_table_init(StructureTable *table,
                          MemoryArena *arena,
                          s32 capacity);

// ----------------------------------------------------------------------------
// Function: structure_slice_table_insert
// Purpose:  Appends one slice of a building, not yet built and showing no insignia.
// Params:   table       - table to insert into
//           structure   - row of the building
//           kind        - what the slice is
//           cell        - lowest cell of the slice
//           height      - cells in the slice
//           stand_floor - floor an agent stands on to build it
//           stage       - stage of the building the slice belongs to
//           base_block  - block of its lowest cell
//           block_type  - block of its other cells
// Returns:  The row at which the slice was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 structure_slice_table_insert(StructureSliceTable *table,
                                 s32 structure,
                                 SliceKind kind,
                                 IVec3 cell,
                                 s32 height,
                                 s32 stand_floor,
                                 u8 stage,
                                 BlockType base_block,
                                 BlockType block_type);

// ----------------------------------------------------------------------------
// Function: structure_slice_table_init
// Purpose:  Sets up an empty structure slice table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void structure_slice_table_init(StructureSliceTable *table,
                                MemoryArena *arena,
                                s32 capacity);

// ----------------------------------------------------------------------------
// Constants: structure grid
// Purpose:   The squares the projects are sorted into.
// ----------------------------------------------------------------------------
// Cells along each side of a square.
#define STRUCTURE_GRID_SQUARE_CELLS 8
// Squares along each side of a floor.
#define STRUCTURE_GRID_SIDE (WORLD_SIZE_IN_CELLS / STRUCTURE_GRID_SQUARE_CELLS)
// Squares of every floor.
#define STRUCTURE_GRID_SQUARE_COUNT (FLOOR_COUNT * STRUCTURE_GRID_SIDE * STRUCTURE_GRID_SIDE)
// Longest side of any project, walls included, in cells: a project is put in the
// square of its lower corner, so a search reaches this far back from its rectangle.
#define STRUCTURE_GRID_REACH 32

// ----------------------------------------------------------------------------
// Index:    StructureGridIndex
// Purpose:  The projects of each square of each floor, by the square of the lower
//           corner of each, chained from first_row through next_row.
// Key:      square: x / STRUCTURE_GRID_SQUARE_CELLS + y / STRUCTURE_GRID_SQUARE_CELLS *
//           STRUCTURE_GRID_SIDE + floor * STRUCTURE_GRID_SIDE * STRUCTURE_GRID_SIDE
// Order:    each chain in descending structure row
// Lifetime: columns taken by structure_grid_init from the population's arena; a
//           project is added by structure_grid_add as it is started, its bounds set,
//           and they never change
// ----------------------------------------------------------------------------
typedef struct StructureGridIndex
{
    // [derived] Last structure row added to each square, or TABLE_ROW_NONE.
    s32 *first_row;
    // [derived] Structure row added to the same square before it, or TABLE_ROW_NONE;
    // keyed by structure row.
    s32 *next_row;
} StructureGridIndex;

// ----------------------------------------------------------------------------
// Function: structure_grid_init
// Purpose:  Sets up the index, empty, from an arena.
// Params:   index    - index to set up
//           arena    - arena of the population
//           capacity - most projects the structure table holds
// Returns:  nothing
// Reads:    nothing
// Writes:   index; arena.used
// ----------------------------------------------------------------------------
void structure_grid_init(StructureGridIndex *index,
                         MemoryArena *arena,
                         s32 capacity);

// ----------------------------------------------------------------------------
// Function: structure_grid_add
// Purpose:  Puts a project in the square of the lower corner of its bounds. A
//           project longer than STRUCTURE_GRID_REACH is a fault, logged before the
//           game exits.
// Params:   index        - the index
//           row          - row of the project in the structure table
//           bounds       - its bounds, walls included
//           floor_number - its floor
// Returns:  nothing
// Reads:    arguments only
// Writes:   index
// ----------------------------------------------------------------------------
void structure_grid_add(StructureGridIndex *index,
                        s32 row,
                        IBounds2 bounds,
                        s32 floor_number);

// ----------------------------------------------------------------------------
// Function: structure_grid_find
// Purpose:  Lists the projects of one floor that may overlap a rectangle: every one
//           that does, and others near it, for the caller to look at more closely.
// Params:   index        - the index
//           floor_number - the floor
//           bounds       - the rectangle
//           rows         - receives the structure rows, in ascending order, so that
//                          a caller picking among equals picks by row
//           capacity     - room in rows; STRUCTURE_CAPACITY always suffices
// Returns:  The number of rows listed.
// Reads:    index
// Writes:   rows
// ----------------------------------------------------------------------------
s32 structure_grid_find(const StructureGridIndex *index,
                        s32 floor_number,
                        IBounds2 bounds,
                        s32 *rows,
                        s32 capacity);

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: construction_plan
// Purpose:  The next step of building for an agent with no tasks: put to use what it
//           holds, put away its provisions and feed itself, and then do the first
//           thing its nation lacks: a plating station, plating or blocks in the
//           building. It fetches server blocks from the platform or the piles, or
//           scavenges for them if there are none.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  false, adding no tasks, when the nation has nothing left to build and the
//           agent holds nothing.
// Reads:    actor.held_block, population.nation_plating, population.structure,
//           population.structure_slice, world.cell.block_type
// Writes:   population.tasks, population.structure, population.structure_slice,
//           population.random
// ----------------------------------------------------------------------------
int construction_plan(struct World *world,
                      struct Population *population,
                      s32 row,
                      s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_return_load
// Purpose:  Puts the plating an agent carries back with its nation's, when it has to
//           abandon its tasks, so that no plating is ever lost.
// Params:   population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    the agent's tasks, actor.nation_type
// Writes:   population.nation_plating, population.inventory
// ----------------------------------------------------------------------------
void construction_return_load(struct Population *population,
                              s32 row,
                              s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_nation_has_work
// Purpose:  Tests whether a nation has building left to do: a project unfinished, or,
//           while it has fewer projects than its limit, room to grow its buildings,
//           unless it found none the last time it looked and is waiting to look
//           again.
// Params:   population - population database
//           nation     - nation to query
// Returns:  true when it has.
// Reads:    population.structure, population.nation_construction_wait,
//           population.nation_structure_limit
// Writes:   nothing
// ----------------------------------------------------------------------------
int construction_nation_has_work(const struct Population *population,
                                 NationType nation);

// ----------------------------------------------------------------------------
// Function: construction_block_is_built
// Purpose:  Tests whether any building has been built with a block chosen when it was
//           set: a generation of an insignia.
// Params:   population - population database
//           block_type - block to look for
// Returns:  true when a slice has taken the block.
// Reads:    population.structure_slice
// Writes:   nothing
// ----------------------------------------------------------------------------
int construction_block_is_built(const struct Population *population,
                                BlockType block_type);

// ----------------------------------------------------------------------------
// Function: construction_describe_work
// Purpose:  Finds what an agent says of the construction work it is doing.
// Params:   population - population database
//           actor_id   - the agent
// Returns:  What it says, or NULL when it is doing no such work.
// Reads:    population.tasks
// Writes:   nothing
// ----------------------------------------------------------------------------
const char *construction_describe_work(const struct Population *population,
                                       s32 actor_id);

// ----------------------------------------------------------------------------
// Function: construction_update_raise
// Purpose:  One step of working a held server block into the nation's plating
//           station. The station stands once it has taken PLATING_STATION_PARTS blocks.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the block is used or the station already stands, else RUNNING.
// Reads:    actor.held_block, world.cell.block_type
// Writes:   the task's counter, actor.held_block, population.nation_station_parts,
//           world blocks
// ----------------------------------------------------------------------------
TaskStatus construction_update_raise(struct World *world,
                                     struct Population *population,
                                     s32 row,
                                     s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_update_recover
// Purpose:  One step of recovering plating from a held server block at the station.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the block is used, FAILED when there is no station, else RUNNING.
// Reads:    actor.held_block, world.cell.block_type
// Writes:   the task's counter, actor.held_block, population.nation_plating
// ----------------------------------------------------------------------------
TaskStatus construction_update_recover(struct World *world,
                                       struct Population *population,
                                       s32 row,
                                       s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_update_form
// Purpose:  One step of getting the plating for the agent's chosen slice at the station.
//           When it is done the plating is in its inventory, its hands are still free,
//           and the task becomes building the slice.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE when the plating for the whole slice is no longer there, else RUNNING.
// Reads:    population.nation_plating, population.structure_slice, world.cell.block_type
// Writes:   the agent's tasks, population.inventory, population.nation_plating
// ----------------------------------------------------------------------------
TaskStatus construction_update_form(struct World *world,
                                    struct Population *population,
                                    s32 row,
                                    s32 actor_row);

// ----------------------------------------------------------------------------
// Function: construction_update_build
// Purpose:  One step of building a slice: walks to where it can be built, then adds its
//           cells from the bottom up, taking CONSTRUCTION_SET_STEPS over each. This task
//           finishes when the agent is interrupted, so no slice is left half built.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the slice is built, or abandoned before its first cell, else RUNNING.
// Reads:    population.inventory, population.structure_slice,
//           population.nation_insignia_block, world.cell.block_type
// Writes:   the agent's tasks, population.inventory, population.nation_plating,
//           population.structure, population.structure_slice, world blocks, world.ladder;
//           see world_add_floor_above
// ----------------------------------------------------------------------------
TaskStatus construction_update_build(struct World *world,
                                     struct Population *population,
                                     s32 row,
                                     s32 actor_row);

#endif

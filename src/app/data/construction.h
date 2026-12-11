// ============================================================================
// File:    src/app/data/construction.h
// Layer:   app
// Purpose: The construction tables: the projects each nation has planned and the
//          vertical slices each of them is made of. A nation's buildings grow one
//          project at a time, a room or a hallway, each on to what already stands. A
//          slice is the unit of building work: an agent gets the parts for one whole
//          slice and then builds it, from the bottom up, and never leaves one half done.
// ============================================================================

#ifndef APP_DATA_CONSTRUCTION_H
#define APP_DATA_CONSTRUCTION_H

#include "app/data/actor_reference.h"
#include "app/data/block_reference.h"

#include "core/geometry.h"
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

#endif

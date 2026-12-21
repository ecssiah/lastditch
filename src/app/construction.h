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
#include "core/types.h"

// What a slice is. The domain of Slice.kind.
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

// What a column of wall is to a window in it. The domain of Slice.window_part.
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

// What a project builds. The domain of Structure.kind.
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

// How many doors a project's row keeps.
// Doors a project opens into the world: a room's door out and its door into the room
// it was built on to, or a hallway's two ends.
#define STRUCTURE_DOOR_COUNT 2

// One project a nation has planned: a room or a hallway. The projects joined by doors, ladders and
// hallways make up one building, its cluster; different buildings keep a gap between them, as the
// crowns of trees do. A project is added to the StructureList when a nation starts it. Projects are
// never removed, so a project's id is also its place in the list. A reference from one project to
// another is by id.
typedef struct Structure
{
    // Id of the project, which is its place in the list.
    s32 id;

    // [FK -> NationTypeId] Nation building it.
    u8 nation_type;

    // [FK -> StructureList.slice] Place in the slice array of the first slice of the project.
    s32 first_slice;

    // Number of slices in the project.
    s32 slice_count;

    // Non-zero once every slice has been built.
    u8 is_complete;

    // StructureKind of the project.
    u8 kind;

    // Building the project belongs to: the lowest id it has been joined to.
    s32 cluster;

    // Floor the project is walked on.
    s32 floor_number;

    // Lower corner along X of the project, its walls included.
    s32 top_min_x;

    // Lower corner along Y of the project.
    s32 top_min_y;

    // Exclusive upper corner along X of the project.
    s32 top_max_x;

    // Exclusive upper corner along Y of the project.
    s32 top_max_y;

    // [FK -> Structure.id] Room a room was built on to, or the room a hallway starts from; -1 for
    // a room built on its own.
    s32 parent;

    // [FK -> Structure.id] Room a hallway reaches; -1 for a room.
    s32 other;

    // Column of a room's ladder along X; -1 for a hallway.
    s32 ladder_x;

    // Column of a room's ladder along Y.
    s32 ladder_y;

    // [FK -> Area.area_id] Area of the room or hallway once it has one, or -1.
    s32 area_id;

    // Number of doors kept, up to STRUCTURE_DOOR_COUNT.
    u8 door_count;

    // Lower cell across the border of each door, along X: the position of its link.
    s32 door_x[STRUCTURE_DOOR_COUNT];

    // The same along Y.
    s32 door_y[STRUCTURE_DOOR_COUNT];

    // AXIS_X or AXIS_Y: the axis along which the wall each door is in runs.
    u8 door_axis[STRUCTURE_DOOR_COUNT];

    // The cell just past each door's wall along X, in the area it opens into.
    s32 door_far_x[STRUCTURE_DOOR_COUNT];

    // The same along Y.
    s32 door_far_y[STRUCTURE_DOOR_COUNT];

    // Block of the project's walls.
    BlockType wall_block;

    // Block of the bottom course of its walls.
    BlockType base_block;

    // Block of its floors and roof.
    BlockType floor_block;

    // Non-zero once the project's doors are joined into the world.
    u8 is_joined;
} Structure;

// One vertical slice of a building. A slice of a later stage cannot be started until every slice
// of the stages before it is built. Its cost in parts is its height. A slice has no id of its own:
// it is named by its place in StructureList.slice, and the slices are grouped by building.
typedef struct Slice
{
    // [FK -> Structure.id] Building the slice belongs to.
    s32 structure;

    // SliceKind of the slice.
    u8 kind;

    // Column along X.
    s32 x;

    // Column along Y.
    s32 y;

    // Lowest cell of the slice along Z.
    s32 z_min;

    // Cells in the slice, which is also the parts it takes.
    s32 height;

    // Floor an agent stands on to build it.
    s32 stand_floor;

    // Stage of the building the slice belongs to, from 0.
    u8 stage;

    // Block of the slice's lowest cell.
    BlockType base_block;

    // Block of the slice's other cells.
    BlockType block_type;

    // Cell along Z that shows the nation's insignia, or -1.
    s32 insignia_z;

    // Generation of the tribe's design set into it, its insignia or, for a corner post, its
    // corner post; BLOCK_TYPE_NONE until it is set.
    BlockType insignia_block;

    // Non-zero for a column of wall at the corner of a room, which is built of the tribe's corner
    // post.
    u8 is_post;

    // [FK -> Direction] Wall of its cell a ladder is mounted on.
    u8 ladder_direction;

    // WindowPart of a column of wall.
    u8 window_part;

    // Non-zero once every cell of the slice is built.
    u8 is_built;
} Slice;

// Every project the nations have planned, and the slices they are made of. Both arrays are only
// ever appended to, in the order the projects were started, and are taken from the population's
// arena by structure_list_init.
typedef struct StructureList
{
    // The projects, count of them in use.
    Structure *structure;

    // Number of projects.
    s32 count;

    // Number of projects the list can hold.
    s32 capacity;

    // The slices of all projects, slice_count of them in use, grouped by project.
    Slice *slice;

    // Number of slices.
    s32 slice_count;

    // Number of slices the array can hold.
    s32 slice_capacity;
} StructureList;

void structure_list_init(StructureList *list,
                         MemoryArena *arena,
                         s32 capacity,
                         s32 slice_capacity);

Structure *structure_list_add(StructureList *list,
                              NationType nation_type,
                              s32 first_slice);

Structure *structure_list_find(const StructureList *list,
                               s32 id);

Slice *structure_list_add_slice(StructureList *list,
                                s32 structure,
                                SliceKind kind,
                                IVec3 cell,
                                s32 height,
                                s32 stand_floor,
                                u8 stage,
                                BlockType base_block,
                                BlockType block_type);

// The squares the projects are sorted into.
// Cells along each side of a square.
#define STRUCTURE_GRID_SQUARE_CELLS 8
// Squares along each side of a floor.
#define STRUCTURE_GRID_SIDE (WORLD_SIZE_IN_CELLS / STRUCTURE_GRID_SQUARE_CELLS)
// Squares of every floor.
#define STRUCTURE_GRID_SQUARE_COUNT (FLOOR_COUNT * STRUCTURE_GRID_SIDE * STRUCTURE_GRID_SIDE)
// Longest side of any project, walls included, in cells: a project is put in the
// square of its lower corner, so a search reaches this far back from its rectangle.
#define STRUCTURE_GRID_REACH 32

// The projects of each square of each floor, by the square of the lower corner of each, chained
// from first_row through next_row, by project id. The square is x /
// STRUCTURE_GRID_SQUARE_CELLS + y /
// STRUCTURE_GRID_SQUARE_CELLS * STRUCTURE_GRID_SIDE + floor * STRUCTURE_GRID_SIDE *
// STRUCTURE_GRID_SIDE, and each chain runs in descending structure row. A project is added as it is
// started, with its bounds set, and they never change.
typedef struct StructureGridIndex
{
    // [derived] Last structure row added to each square, or INDEX_NONE.
    s32 *first_row;
    // [derived] Structure row added to the same square before it, or INDEX_NONE;
    // keyed by structure row.
    s32 *next_row;
} StructureGridIndex;

void structure_grid_init(StructureGridIndex *index,
                         MemoryArena *arena,
                         s32 capacity);

void structure_grid_add(StructureGridIndex *index,
                        s32 structure_id,
                        IBounds2 bounds,
                        s32 floor_number);

s32 structure_grid_find(const StructureGridIndex *index,
                        const StructureList *list,
                        s32 floor_number,
                        IBounds2 bounds,
                        Structure **found,
                        s32 capacity);

struct Agent;
struct World;
struct Population;

int construction_plan(struct World *world,
                      struct Population *population,
                      struct Agent *agent);

void construction_return_load(struct Population *population,
                              struct Agent *agent);

int construction_nation_has_work(const struct Population *population,
                                 NationType nation);

int construction_block_is_built(const struct Population *population,
                                BlockType block_type);

const char *construction_describe_work(const struct Population *population,
                                       const struct Agent *agent);

TaskStatus construction_update_raise(struct World *world,
                                     struct Population *population,
                                     struct Agent *agent);

TaskStatus construction_update_recover(struct World *world,
                                       struct Population *population,
                                       struct Agent *agent);

TaskStatus construction_update_form(struct World *world,
                                    struct Population *population,
                                    struct Agent *agent);

TaskStatus construction_update_build(struct World *world,
                                     struct Population *population,
                                     struct Agent *agent);

#endif

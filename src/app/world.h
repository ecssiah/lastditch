// ============================================================================
// File:    src/app/world.h
// Layer:   app
// Purpose: The world database (cells, areas, links, ladders and breaches, and their
//          indexes), the coordinate conversions between its key spaces, the queries
//          other systems run against it and the generation passes that fill it.
// ============================================================================

#ifndef APP_WORLD_H
#define APP_WORLD_H

#include "app/area.h"
#include "app/block.h"
#include "app/blueprint.h"
#include "app/clock.h"
#include "app/constants.h"
#include "app/direction.h"
#include "app/item.h"
#include "app/ladder.h"

#include "core/geometry.h"
#include "core/memory.h"
#include "core/random.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: breach capacity
// Purpose:   How many breaches the tower's outer walls have.
// ----------------------------------------------------------------------------
// Breaches in the walls of all the tower's floors.
#define BREACH_CAPACITY (TOWER_FLOOR_COUNT * BREACHES_PER_FLOOR)

// ----------------------------------------------------------------------------
// Table:    BreachTable
// Purpose:  The gaps broken through the outer walls of the tower's floors, where
//           hoverbikes put raiders in. Each is BREACH_WIDTH cells wide and open
//           from the floor up to the beam under the floor above.
// Key:      row number
// Order:    by floor from the bottom, BREACHES_PER_FLOOR to a floor
// Lifetime: filled by world_init; read-only after; never allocated or released
// ----------------------------------------------------------------------------
typedef struct BreachTable
{
    // Number of rows stored.
    s32 row_count;

    // Floor the breach is on.
    s32 floor_number[BREACH_CAPACITY];

    // [FK -> Direction] Way out through the breach: the side of the tower it is in.
    u8 direction[BREACH_CAPACITY];

    // Cell just inside the breach along X, where a raider steps in.
    s32 x[BREACH_CAPACITY];

    // Cell just inside the breach along Y.
    s32 y[BREACH_CAPACITY];
} BreachTable;

// ----------------------------------------------------------------------------
// Table:    CellTable
// Purpose:  What occupies every cell of the world. The faces a cell shows
//           are not stored per cell: they follow from its block type through
//           the BLOCK_FACE_TYPE reference table.
// Key:      cell index, implicit: the row number. The cell at coordinate
//           (x, y, z) is row x + y * WORLD_STRIDE_Y + z * WORLD_STRIDE_Z.
// Order:    by cell index; the table always has WORLD_VOLUME_IN_CELLS rows
// Lifetime: set up by cell_table_init from the world's arena, which releases it;
//           written during world generation, read-only afterwards
// ----------------------------------------------------------------------------
typedef struct CellTable
{
    // [FK -> BLOCK_TYPE_NAME] Block occupying the cell; BLOCK_TYPE_NONE when empty.
    BlockType *block_type;

    // [derived] Direction bits whose neighbouring cell is empty or outside the world.
    u8 *direction_mask;
} CellTable;

// ----------------------------------------------------------------------------
// Function: cell_table_init
// Purpose:  Takes the cell table's columns from an arena, a row for every cell
//           of the world, and makes every cell empty.
// Params:   table - table to initialise
//           arena - arena of the world
// Returns:  nothing
// Reads:    nothing
// Writes:   table, all rows of block_type and direction_mask; arena.used
// ----------------------------------------------------------------------------
void cell_table_init(CellTable *table,
                     MemoryArena *arena);

// ----------------------------------------------------------------------------
// State:   World
// Purpose: The world database: every table and index that describes the
//          static environment, plus the random stream that world generation
//          draws from.
// ----------------------------------------------------------------------------
typedef struct World
{
    // The one block every table of the world takes its storage from.
    MemoryArena memory;

    // Random stream of world generation, seeded with WORLD_SEED.
    Random random;

    // The voxel grid.
    CellTable cell;

    // Rectangular areas of each floor.
    AreaTable area;

    // Doorway positions between adjacent areas.
    LinkTable link;

    // Areas grouped by floor; valid once world_init returns.
    AreaFloorIndex area_floor_index;

    // Links grouped by area; valid once world_init returns.
    AreaLinkIndex area_link_index;

    // Scratch batch used while editing the area table; empty between passes.
    AreaChangeSet area_change_set;

    // Items lying in the world. Nothing puts any there at present.
    ItemTable item;

    // The ladders of the vertical links.
    LadderTable ladder;

    // The breaches in the outer walls of the tower's floors.
    BreachTable breach;

    // The time of day.
    Clock clock;

    // Non-zero for each sector whose blocks changed since the renderer last meshed it.
    u8 sector_dirty[WORLD_AREA_IN_SECTORS];
} World;

// ----------------------------------------------------------------------------
// Function: world_init_tables
// Purpose:  Takes the world's one block of WORLD_MEMORY_BYTES and sets up every
//           table and index of the world from it, empty and with every cell empty,
//           each with the room it will ever need. world_init starts with it; a test
//           that builds its own world calls it alone.
// Params:   world - world to set up; must be zero-initialised
// Returns:  nothing
// Reads:    nothing
// Writes:   world.memory and every table and index of the world
// ----------------------------------------------------------------------------
void world_init_tables(World *world);

// ----------------------------------------------------------------------------
// Function: world_init
// Purpose:  Generates the world: takes one block of WORLD_MEMORY_BYTES for all
//           of its tables, sets each up with the room it will ever need, runs
//           every layout and construction pass in order and builds the indexes.
// Params:   world - world to generate; must be zero-initialised
// Returns:  nothing
// Reads:    the blueprint reference tables, BLOCK_FACE_TYPE
// Writes:   every table and index of world, world.random
// Notes:    Deterministic: the result depends only on WORLD_SEED and the
//           blueprint tables.
// ----------------------------------------------------------------------------
void world_init(World *world);

// ----------------------------------------------------------------------------
// Function: world_quit
// Purpose:  Releases every table and index of the world, returning its block.
// Params:   world - world to release
// Returns:  nothing
// Reads:    world
// Writes:   world
// ----------------------------------------------------------------------------
void world_quit(World *world);

// ----------------------------------------------------------------------------
// Function: world_cell_coordinate_is_valid
// Purpose:  Tests whether a cell coordinate lies inside the world.
// Params:   x - cell coordinate along X
//           y - cell coordinate along Y
//           z - cell coordinate along Z
// Returns:  true when the coordinate addresses a row of the cell table.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_cell_coordinate_is_valid(s32 x,
                                   s32 y,
                                   s32 z);

// ----------------------------------------------------------------------------
// Function: world_sector_coordinate_is_valid
// Purpose:  Tests whether a sector coordinate lies inside the world.
// Params:   x - sector coordinate along X
//           y - sector coordinate along Y
// Returns:  true when the coordinate addresses a sector.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_sector_coordinate_is_valid(s32 x,
                                     s32 y);

// ----------------------------------------------------------------------------
// Function: world_sector_coordinate_to_index
// Purpose:  Converts a sector coordinate to a sector index, the key of the
//           per-sector render tables.
// Params:   sector_coordinate - sector coordinate inside the world
// Returns:  The sector index, 0 <= index < WORLD_AREA_IN_SECTORS.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_sector_coordinate_to_index(IVec2 sector_coordinate);

// ----------------------------------------------------------------------------
// Function: world_sector_index_to_coordinate
// Purpose:  Converts a sector index back to a sector coordinate.
// Params:   sector_index - sector index, 0 <= index < WORLD_AREA_IN_SECTORS
// Returns:  The sector coordinate.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec2 world_sector_index_to_coordinate(s32 sector_index);

// ----------------------------------------------------------------------------
// Function: world_cell_coordinate_to_index
// Purpose:  Converts a cell coordinate to a cell index, the key (and row
//           number) of the cell table.
// Params:   x - cell coordinate along X
//           y - cell coordinate along Y
//           z - cell coordinate along Z
// Returns:  The cell index.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_cell_coordinate_to_index(s32 x,
                                   s32 y,
                                   s32 z);

// ----------------------------------------------------------------------------
// Function: world_cell_index_to_coordinate
// Purpose:  Converts a cell index back to a cell coordinate.
// Params:   cell_index - cell index, 0 <= index < WORLD_VOLUME_IN_CELLS
// Returns:  The cell coordinate.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec3 world_cell_index_to_coordinate(s32 cell_index);

// ----------------------------------------------------------------------------
// Function: world_cell_coordinate_to_sector_coordinate
// Purpose:  Finds the sector that contains a cell column.
// Params:   x - cell coordinate along X
//           y - cell coordinate along Y
// Returns:  The coordinate of the containing sector.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec2 world_cell_coordinate_to_sector_coordinate(s32 x,
                                                 s32 y);

// ----------------------------------------------------------------------------
// Function: world_cell_coordinate_to_sector_index
// Purpose:  Finds the index of the sector that contains a cell column.
// Params:   x - cell coordinate along X
//           y - cell coordinate along Y
// Returns:  The index of the containing sector.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_cell_coordinate_to_sector_index(s32 x,
                                          s32 y);

// ----------------------------------------------------------------------------
// Function: world_cell_coordinate_to_local_coordinate
// Purpose:  Expresses a cell coordinate relative to its sector's origin.
// Params:   x - cell coordinate along X
//           y - cell coordinate along Y
//           z - cell coordinate along Z
// Returns:  The coordinate within the sector; z is unchanged.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec3 world_cell_coordinate_to_local_coordinate(s32 x,
                                                s32 y,
                                                s32 z);

// ----------------------------------------------------------------------------
// Function: world_cell_coordinate_to_local_index
// Purpose:  Computes the index of a cell within its sector.
// Params:   x - cell coordinate along X
//           y - cell coordinate along Y
//           z - cell coordinate along Z
// Returns:  The local index, 0 <= index < SECTOR_VOLUME_IN_CELLS.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_cell_coordinate_to_local_index(s32 x,
                                         s32 y,
                                         s32 z);

// ----------------------------------------------------------------------------
// Function: world_cell_coordinate_to_position
// Purpose:  Converts a cell coordinate to the world-space position of the
//           cell's lower corner.
// Params:   x - cell coordinate along X
//           y - cell coordinate along Y
//           z - cell coordinate along Z
// Returns:  The position of the cell's lower corner.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
Vec3 world_cell_coordinate_to_position(s32 x,
                                       s32 y,
                                       s32 z);

// ----------------------------------------------------------------------------
// Function: world_position_to_cell_coordinate
// Purpose:  Finds the cell that contains a world-space position.
// Params:   x - position along X
//           y - position along Y
//           z - position along Z
// Returns:  The cell coordinate; may lie outside the world.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec3 world_position_to_cell_coordinate(f32 x,
                                        f32 y,
                                        f32 z);

// ----------------------------------------------------------------------------
// Function: world_get_floor
// Purpose:  Finds the floor that contains a height.
// Params:   z - cell coordinate along Z
// Returns:  The floor number.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_get_floor(s32 z);

// ----------------------------------------------------------------------------
// Function: world_get_height
// Purpose:  Finds the height at which a floor starts.
// Params:   floor_number - floor number
// Returns:  The Z coordinate of the floor's lowest layer of cells.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_get_height(s32 floor_number);

// ----------------------------------------------------------------------------
// Function: world_get_content_level
// Purpose:  Determines how valuable the room content at a height is. Lower
//           tower floors hold higher levels; the roof holds none.
// Params:   z - cell coordinate along Z
// Returns:  The content level: 0 for none, otherwise a level that appears
//           in CONTENT_BLOCK_TABLE.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_get_content_level(s32 z);

// ----------------------------------------------------------------------------
// Function: world_face_type_index_from_string
// Purpose:  Looks up a face type by name.
// Params:   face_type_string - name to look up
// Returns:  The face type whose FACE_TYPE_NAME equals the string, or -1.
// Reads:    FACE_TYPE_NAME
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_face_type_index_from_string(const char *face_type_string);

// ----------------------------------------------------------------------------
// Function: world_get_block_type
// Purpose:  Reads the block occupying a cell.
// Params:   world - world to query
//           x     - cell coordinate along X; must be valid
//           y     - cell coordinate along Y; must be valid
//           z     - cell coordinate along Z; must be valid
// Returns:  The block type of the cell.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
BlockType world_get_block_type(const World *world,
                               s32 x,
                               s32 y,
                               s32 z);

// ----------------------------------------------------------------------------
// Function: world_is_solid
// Purpose:  Tests whether a cell holds a block.
// Params:   world - world to query
//           x     - cell coordinate along X
//           y     - cell coordinate along Y
//           z     - cell coordinate along Z
// Returns:  true when the coordinate is inside the world and its cell is
//           not empty.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_is_solid(const World *world,
                   s32 x,
                   s32 y,
                   s32 z);

// ----------------------------------------------------------------------------
// Function: world_cast_ray
// Purpose:  Finds how far a ray runs before it meets a block, walking the cells it
//           passes through one by one.
// Params:   world        - world to look through
//           origin       - start of the ray, in world space
//           direction    - unit vector the ray runs along
//           max_distance - farthest to look, in cells
// Returns:  The distance to the face of the first solid cell the ray enters, 0.0
//           when origin is in a solid cell, or max_distance when it meets none that
//           near.
// Reads:    world.cell.block_type
// Writes:   nothing
// Notes:    Cells outside the world are empty, as for world_is_solid.
// ----------------------------------------------------------------------------
f32 world_cast_ray(const World *world,
                   Vec3 origin,
                   Vec3 direction,
                   f32 max_distance);

// ----------------------------------------------------------------------------
// Function: world_is_clear
// Purpose:  Tests whether the neighbours of a cell in a set of directions
//           are all free of blocks.
// Params:   world          - world to query
//           x              - cell coordinate along X
//           y              - cell coordinate along Y
//           z              - cell coordinate along Z
//           direction_mask - directions to test, one bit per Direction
// Returns:  true when no tested neighbour is solid.
// Reads:    world.cell.block_type, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_is_clear(const World *world,
                   s32 x,
                   s32 y,
                   s32 z,
                   u8 direction_mask);

// ----------------------------------------------------------------------------
// Function: world_is_on_tower
// Purpose:  Tests whether a cell column lies where navigation may go on a
//           floor. This is the rule that makes every step off the tower
//           blocked: on tower floors the outer wall line is excluded, whatever
//           gaps its panels leave, and on the roof the walkable region is the
//           tower's footprint plus the trading platforms.
// Params:   x            - cell coordinate along X
//           y            - cell coordinate along Y
//           floor_number - floor to test
// Returns:  true when the column belongs to the floor's walkable region.
// Reads:    NATION_DIRECTION
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_is_on_tower(s32 x,
                      s32 y,
                      s32 floor_number);

// ----------------------------------------------------------------------------
// Function: world_is_ladder
// Purpose:  Tests whether a cell is part of a ladder.
// Params:   world - world to query
//           x     - cell coordinate along X
//           y     - cell coordinate along Y
//           z     - cell coordinate along Z
// Returns:  true when the cell is part of a ladder.
// Reads:    world.ladder
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_is_ladder(const World *world,
                    s32 x,
                    s32 y,
                    s32 z);

// ----------------------------------------------------------------------------
// Function: world_is_on_crossing
// Purpose:  Tests whether a cell lies where agents cross between two areas of a
//           floor: on the line of a walking link, from the cell before its border
//           to the cell after it, or within NAVIGATION_CROSSING_CLEARANCE of that
//           line along the border. Routes between the two areas pass there, so a
//           block placed there can cut one area off from the other.
// Params:   world        - world to query
//           x            - cell coordinate along X
//           y            - cell coordinate along Y
//           floor_number - floor to test
// Returns:  true when the cell lies on a crossing.
// Reads:    world.link, world.area, world.area_link_index
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_is_on_crossing(const World *world,
                         s32 x,
                         s32 y,
                         s32 floor_number);

// ----------------------------------------------------------------------------
// Function: world_is_standable
// Purpose:  Tests whether an agent can stand in a cell column on a floor's
//           level: the column is on the tower, the floor below it is solid or
//           a ladder holds it there, and the cells above that are clear.
// Params:   world        - world to query
//           x            - cell coordinate along X
//           y            - cell coordinate along Y
//           floor_number - floor to test, 0 <= floor_number < FLOOR_COUNT
// Returns:  true when the cell is walkable.
// Reads:    world.cell.block_type, world.ladder, NATION_DIRECTION
// Writes:   nothing
// Notes:    Agents only ever stand at the level of a floor, so this is the
//           single definition of walkable ground used by every path query.
// ----------------------------------------------------------------------------
int world_is_standable(const World *world,
                       s32 x,
                       s32 y,
                       s32 floor_number);

// ----------------------------------------------------------------------------
// Function: world_crossing_is_walkable
// Purpose:  Tests whether an agent can walk straight across a border at one
//           place: the two cells across the border and the cell beyond each
//           of them must all be standable.
// Params:   world        - world to query
//           x            - lower cell across the border along X
//           y            - lower cell across the border along Y
//           axis         - axis along which the border runs
//           floor_number - floor of the border
// Returns:  true when the crossing can be walked.
// Reads:    world.cell.block_type, NATION_DIRECTION
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_crossing_is_walkable(const World *world,
                               s32 x,
                               s32 y,
                               s32 axis,
                               s32 floor_number);

// ----------------------------------------------------------------------------
// Function: world_find_area
// Purpose:  Finds the area that contains a cell column on a floor.
// Params:   world        - world to query
//           x            - cell coordinate along X
//           y            - cell coordinate along Y
//           floor_number - floor to search
// Returns:  The row of the area, or TABLE_ROW_NONE.
// Reads:    world.area, world.area_floor_index
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_find_area(const World *world,
                    s32 x,
                    s32 y,
                    s32 floor_number);

// ----------------------------------------------------------------------------
// Function: world_add_vertical_link
// Purpose:  Gives the link a ladder along its whole stretch, reaching far enough
//           above the upper floor for an actor walking in there to touch it.
//           Joins a floor directly to the one above it at one cell column.
//           This is how every vertical access point enters the graph.
// Params:   world       - world to edit
//           x           - column of the link along X
//           y           - column of the link along Y
//           lower_floor - the lower of the two floors joined
//           direction   - side of the column the ladder is mounted on
// Returns:  nothing
// Reads:    world.area, world.area_floor_index
// Writes:   world.link, world.ladder
// Notes:    The column must lie in an area on both floors. Invalidates the
//           area link index.
// ----------------------------------------------------------------------------
void world_add_vertical_link(World *world,
                             s32 x,
                             s32 y,
                             s32 lower_floor,
                             u8 direction);

// ----------------------------------------------------------------------------
// Function: world_add_floor_above
// Purpose:  Makes the floor above part of a building walkable in the running world,
//           once a ladder has gone up to it: gives it an area, and joins that to the
//           floor below by the ladder's vertical link. It is joined to the open areas
//           beside it by world_join_neighbors, once there is floor to cross to them.
// Params:   world       - world to edit
//           bounds      - outer edge of the floor above
//           x           - column of the ladder along X, inside bounds
//           y           - column of the ladder along Y, inside bounds
//           lower_floor - floor the ladder starts on
//           direction   - side of its cell the ladder is mounted on
// Returns:  nothing
// Reads:    world.area, world.area_floor_index
// Writes:   world.area, world.area_floor_index, world.link, world.area_link_index,
//           world.ladder
// ----------------------------------------------------------------------------
void world_add_floor_above(World *world,
                           IBounds2 bounds,
                           s32 x,
                           s32 y,
                           s32 lower_floor,
                           u8 direction);

// ----------------------------------------------------------------------------
// Function: world_carve_area
// Purpose:  Gives a room or hallway being built an area of its own in the running
//           world, cut out of the open areas of its floor that it covers. What is
//           left of each of those becomes areas of its own, keeping their links,
//           and is joined to the open areas around it. A ladder that comes up inside
//           the new area comes up into it; it is joined to nothing else: its doors are
//           joined by world_add_door_link.
// Params:   world        - world to edit
//           bounds       - outer edge of the new area
//           floor_number - floor it is on
//           area_type    - type of the new area
// Returns:  The row of the new area.
// Reads:    world.area, world.area_floor_index, world.link, world.area_link_index
// Writes:   world.area, world.area_floor_index, world.link, world.area_link_index
// Notes:    Every area it covers must be open floor, and no walking link of theirs
//           may lie inside bounds.
// ----------------------------------------------------------------------------
s32 world_carve_area(World *world,
                     IBounds2 bounds,
                     s32 floor_number,
                     AreaType area_type);

// ----------------------------------------------------------------------------
// Function: world_add_door_link
// Purpose:  Joins two areas of one floor by a door in the wall between them.
// Params:   world  - world to edit
//           area_1 - row of one area
//           area_2 - row of the other, on the same floor
//           x      - lower cell across the border at the door, along X
//           y      - the same along Y
//           axis   - AXIS_X or AXIS_Y: the axis along which the wall runs
// Returns:  nothing
// Reads:    world.area
// Writes:   world.link, world.area_link_index
// ----------------------------------------------------------------------------
void world_add_door_link(World *world,
                         s32 area_1,
                         s32 area_2,
                         s32 x,
                         s32 y,
                         s32 axis);

// ----------------------------------------------------------------------------
// Function: world_join_neighbors
// Purpose:  Joins an open area to every open area of its floor that it shares a
//           border with and is not yet joined to, by a walking link across the
//           middle of the border.
// Params:   world - world to edit
//           row   - row of the area
// Returns:  nothing
// Reads:    world.area, world.area_floor_index, world.link
// Writes:   world.link, world.area_link_index
// ----------------------------------------------------------------------------
void world_join_neighbors(World *world,
                          s32 row);

// ----------------------------------------------------------------------------
// Function: world_join_areas
// Purpose:  Joins two areas of one floor that share a border by a walking link
//           across the middle of it.
// Params:   world  - world to edit
//           area_1 - row of one area
//           area_2 - row of the other, on the same floor
// Returns:  false, joining nothing, when they share no border.
// Reads:    world.area
// Writes:   world.link, world.area_link_index
// ----------------------------------------------------------------------------
int world_join_areas(World *world,
                     s32 area_1,
                     s32 area_2);

// ----------------------------------------------------------------------------
// Function: world_get_elevator_rim
// Purpose:  Finds the cell of the rim next to an access point of the elevator,
//           where an actor steps on and off its ladder. It is walkable on every
//           floor.
// Params:   access - row of ELEVATOR_ACCESS_TABLE
// Returns:  The column of the cell.
// Reads:    ELEVATOR_ACCESS_TABLE, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec2 world_get_elevator_rim(s32 access);

// ----------------------------------------------------------------------------
// Function: world_find_nearest_elevator_access
// Purpose:  Finds the access point of the elevator nearest to a position.
// Params:   x - position along X
//           y - position along Y
// Returns:  The row of ELEVATOR_ACCESS_TABLE; the first of those equally near.
// Reads:    ELEVATOR_ACCESS_TABLE, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 world_find_nearest_elevator_access(f32 x,
                                       f32 y);

// ----------------------------------------------------------------------------
// Function: world_link_is_walkable
// Purpose:  Tests whether an agent can use a link. A walk link through a room's door
//           must satisfy world_crossing_is_walkable; one across an open border
//           between two open floors needs only the cells either side of the border
//           to be standable; a vertical link's column must be standable on the
//           floors of both its areas.
// Params:   world    - world to query
//           link_row - row of the link, 0 <= link_row < link row count
// Returns:  true when the link can be walked.
// Reads:    world.link, world.area, world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
int world_link_is_walkable(const World *world,
                           s32 link_row);

// ----------------------------------------------------------------------------
// Function: world_set_block
// Purpose:  Writes the block of one cell.
// Params:   world      - world to edit
//           x          - cell coordinate along X; must be valid
//           y          - cell coordinate along Y; must be valid
//           z          - cell coordinate along Z; must be valid
//           block_type - block to store; BLOCK_TYPE_NONE empties the cell
// Returns:  nothing
// Reads:    arguments only
// Writes:   world.cell.block_type
// Notes:    Does not update direction_mask; world generation recomputes all
//           masks in its final pass.
// ----------------------------------------------------------------------------
void world_set_block(World *world,
                     s32 x,
                     s32 y,
                     s32 z,
                     BlockType block_type);

// ----------------------------------------------------------------------------
// Function: world_edit_block
// Purpose:  Changes one block of the running world: writes the block, updates
//           the direction masks it affects and flags the sectors to re-mesh.
//           Everything that changes a block after world_init goes through here.
// Params:   world      - world to edit
//           x          - cell coordinate along X; must be valid
//           y          - cell coordinate along Y; must be valid
//           z          - cell coordinate along Z; must be valid
//           block_type - block to store; BLOCK_TYPE_NONE empties the cell
// Returns:  nothing
// Reads:    world.cell.block_type, DIRECTION_NORMAL
// Writes:   world.cell.block_type, world.cell.direction_mask,
//           world.sector_dirty
// ----------------------------------------------------------------------------
void world_edit_block(World *world,
                      s32 x,
                      s32 y,
                      s32 z,
                      BlockType block_type);

// ----------------------------------------------------------------------------
// Function: world_set_shape
// Purpose:  Writes one block type into the cells of a box-shaped region
//           that a shape selects: all of them, the faces, the edges, or a stepped
//           pyramid standing on its footprint.
// Params:   world      - world to edit
//           shape      - which cells of the region are written
//           origin     - lower corner of the region
//           size       - extent of the region; nothing is written when any
//                        component is not positive
//           block_type - block to store; BLOCK_TYPE_NONE carves
// Returns:  nothing
// Reads:    arguments only
// Writes:   world.cell.block_type
// ----------------------------------------------------------------------------
void world_set_shape(World *world,
                     StructureShape shape,
                     IVec3 origin,
                     IVec3 size,
                     BlockType block_type);

// ----------------------------------------------------------------------------
// Function: world_calculate_border
// Purpose:  Computes the strip of cells along which two areas of one floor
//           touch.
// Params:   area_left  - first area
//           area_right - second area
// Returns:  The border between the areas. Its bounds are empty when the
//           areas do not share an edge of positive length.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
Border world_calculate_border(const AreaRecord *area_left,
                              const AreaRecord *area_right);

// ----------------------------------------------------------------------------
// Function: world_add_link
// Purpose:  Inserts a link after checking its foreign keys: both areas must
//           exist and differ, on the same floor for a walk link and on
//           adjacent floors for a vertical link.
// Params:   world  - world to edit
//           record - values of the link to insert
// Returns:  nothing
// Reads:    world.area
// Writes:   world.link
// ----------------------------------------------------------------------------
void world_add_link(World *world,
                    const LinkRecord *record);

// ----------------------------------------------------------------------------
// Function: world_place_area
// Purpose:  Inserts an area and keeps the floor partitioned: every existing
//           area of the same floor that the new area overlaps is replaced by
//           the pieces of it that remain outside the new area.
// Params:   world  - world to edit
//           record - values of the area to place; its area_id must already
//                    have been issued by world.area.id_sequence
// Returns:  nothing
// Reads:    world.area
// Writes:   world.area, world.area_change_set
// Notes:    The remaining pieces keep the type of the area they came from
//           and receive new keys. Invalidates both area indexes.
// ----------------------------------------------------------------------------
void world_place_area(World *world,
                      const AreaRecord *record);

// ----------------------------------------------------------------------------
// Function: world_place_content
// Purpose:  Fills the rooms of one floor with rows of server racks, as in a data
//           hall: the rows run the long way of each room, ROOM_RACK_AISLE_WIDTH
//           apart, centered in it, and each is broken into racks of
//           ROOM_RACK_LENGTH with a gap of ROOM_RACK_GAP between them to cross from
//           aisle to aisle. Every rack is ROOM_CONTENT_HEIGHT_MAX high and of one
//           block type, drawn from CONTENT_BLOCK_TABLE by the floor's content level,
//           so deeper floors hold better servers. The racks stand at least two cells
//           from the walls, so the lane along each wall stays clear: no rack can
//           block a door or seal off part of a room.
// Params:   world        - world to edit
//           floor_number - floor whose rooms receive content
// Returns:  nothing
// Reads:    world.area, CONTENT_BLOCK_TABLE
// Writes:   world.cell.block_type, world.random
// ----------------------------------------------------------------------------
void world_place_content(World *world,
                         s32 floor_number);

// ----------------------------------------------------------------------------
// Function: world_calculate_direction_masks
// Purpose:  Recomputes the direction_mask column of every cell from the
//           block_type column.
// Params:   world - world to update
// Returns:  nothing
// Reads:    world.cell.block_type, DIRECTION_NORMAL, DIRECTION_STRIDE
// Writes:   world.cell.direction_mask
// ----------------------------------------------------------------------------
void world_calculate_direction_masks(World *world);

#endif

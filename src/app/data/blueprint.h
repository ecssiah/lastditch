// ============================================================================
// File:    src/app/data/blueprint.h
// Layer:   app
// Purpose: Reference tables that describe what world generation builds:
//          the sections of a tower floor, the structure built for each area
//          type, the territory of each nation and the blocks of the test
//          area. World generation is a set of passes that read these tables;
//          changing the world's fixed features means editing rows here, not
//          code in world.c.
// ============================================================================

#ifndef APP_DATA_BLUEPRINT_H
#define APP_DATA_BLUEPRINT_H

#include "app/data/actor_reference.h"
#include "app/data/block_reference.h"

#include "app/data/area.h"
#include "app/data/constants.h"
#include "core/geometry.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: blueprint table sizes
// Purpose:   Row counts of the blueprint reference tables whose size is not
//            given by an enum.
// ----------------------------------------------------------------------------
// Rows of AREA_STRUCTURE_TABLE.
#define AREA_STRUCTURE_COUNT 17
#define TERRITORY_COUNT 4           // Rows of TERRITORY_TABLE.
#define PLATFORM_STAMP_COUNT 4      // Rows of PLATFORM_STAMP_TABLE.
#define TEST_BLOCK_COUNT 9          // Rows of TEST_BLOCK_TABLE.
#define CONTENT_BLOCK_COUNT 13      // Rows of CONTENT_BLOCK_TABLE.

// ----------------------------------------------------------------------------
// Enum:    SectionType
// Purpose: Key of SECTION_TABLE. A tower floor is a 5 x 5 grid of sections:
//          the center, four center halls, four room quadrants and sixteen
//          pieces of the outer hall.
// ----------------------------------------------------------------------------
typedef enum SectionType
{
    SECTION_TYPE_CENTER,            // Middle of the floor, around the elevator.
    SECTION_TYPE_CENTER_HALL_1,     // Center hall, east arm.
    SECTION_TYPE_CENTER_HALL_2,     // Center hall, north arm.
    SECTION_TYPE_CENTER_HALL_3,     // Center hall, west arm.
    SECTION_TYPE_CENTER_HALL_4,     // Center hall, south arm.
    SECTION_TYPE_QUADRANT_1,        // Room quadrant, north-east.
    SECTION_TYPE_QUADRANT_2,        // Room quadrant, north-west.
    SECTION_TYPE_QUADRANT_3,        // Room quadrant, south-west.
    SECTION_TYPE_QUADRANT_4,        // Room quadrant, south-east.
    SECTION_TYPE_EAST_1,            // Outer hall, east side, southern part.
    SECTION_TYPE_EAST_2,            // Outer hall, east side, middle part.
    SECTION_TYPE_EAST_3,            // Outer hall, east side, northern part.
    SECTION_TYPE_NORTH_EAST,        // Outer hall, north-east corner.
    SECTION_TYPE_NORTH_1,           // Outer hall, north side, eastern part.
    SECTION_TYPE_NORTH_2,           // Outer hall, north side, middle part.
    SECTION_TYPE_NORTH_3,           // Outer hall, north side, western part.
    SECTION_TYPE_NORTH_WEST,        // Outer hall, north-west corner.
    SECTION_TYPE_WEST_1,            // Outer hall, west side, northern part.
    SECTION_TYPE_WEST_2,            // Outer hall, west side, middle part.
    SECTION_TYPE_WEST_3,            // Outer hall, west side, southern part.
    SECTION_TYPE_SOUTH_WEST,        // Outer hall, south-west corner.
    SECTION_TYPE_SOUTH_1,           // Outer hall, south side, western part.
    SECTION_TYPE_SOUTH_2,           // Outer hall, south side, middle part.
    SECTION_TYPE_SOUTH_3,           // Outer hall, south side, eastern part.
    SECTION_TYPE_SOUTH_EAST,        // Outer hall, south-east corner.
    SECTION_TYPE_COUNT              // Number of sections.
} SectionType;

// ----------------------------------------------------------------------------
// Enum:    StructureShape
// Purpose: Domain of the shape column of the blueprint tables: which cells
//          of a box-shaped region an operation writes.
// ----------------------------------------------------------------------------
typedef enum StructureShape
{
    STRUCTURE_SHAPE_CUBE,           // Every cell of the region.
    STRUCTURE_SHAPE_BOX,            // The six faces of the region; the interior is left alone.
    // The four upright faces of the region; its top and bottom are left alone.
    STRUCTURE_SHAPE_WALLS,
    STRUCTURE_SHAPE_WIREFRAME,      // The twelve edges of the region.
    STRUCTURE_SHAPE_COUNT           // Number of shapes.
} StructureShape;

// ----------------------------------------------------------------------------
// Record:  SectionRecord
// Purpose: Row type of SECTION_TABLE.
// ----------------------------------------------------------------------------
typedef struct SectionRecord
{
    IVec2 origin;                   // Lower corner of the section, in cells.
    IVec2 size;                     // Extent of the section, in cells.
    AreaType area_type;             // Type of the area laid out for the section.
} SectionRecord;

// ----------------------------------------------------------------------------
// Record:  AreaStructureRecord
// Purpose: Row type of AREA_STRUCTURE_TABLE: one block-writing operation,
//          positioned and sized relative to the area it is applied to. The
//          size of the written region along X is
//          scale_x * (area size along X) + extent_x, and likewise along Y.
// ----------------------------------------------------------------------------
typedef struct AreaStructureRecord
{
    AreaType area_type;             // Area type the operation belongs to.
    StructureShape shape;           // Which cells of the region are written.
    s32 offset_x;                   // Region origin relative to the area's lower corner, along X.
    s32 offset_y;                   // Region origin relative to the area's lower corner, along Y.
    s32 offset_z;                   // Region origin relative to the area's floor height.
    s32 scale_x;                    // 1 to include the area's X size in the region size, else 0.
    s32 scale_y;                    // 1 to include the area's Y size in the region size, else 0.
    s32 extent_x;                   // Constant part of the region size along X.
    s32 extent_y;                   // Constant part of the region size along Y.
    s32 extent_z;                   // Region size along Z.
    BlockType block_type;           // Block written; BLOCK_TYPE_NONE carves.
} AreaStructureRecord;

// ----------------------------------------------------------------------------
// Record:  TerritoryRecord
// Purpose: Row type of TERRITORY_TABLE: which blocks a nation's temple and
//          totems are made of. Where it stands follows from the nation's direction.
// ----------------------------------------------------------------------------
typedef struct TerritoryRecord
{
    NationType nation_type;         // Nation that owns the territory.
    BlockType stone_block_type;     // Block of the temple's floor and ceiling rim.
    BlockType symbol_block_type;    // Block of the temple's four pillars.
    // Block at the top of each totem, which shows the nation's insignia.
    BlockType insignia_block_type;
} TerritoryRecord;

// ----------------------------------------------------------------------------
// Record:  PlatformStampRecord
// Purpose: Row type of PLATFORM_STAMP_TABLE: a solid box of blocks in the frame
//          of a nation's platform: depth runs outward from the tower edge and
//          along runs from the platform's first end, as in
//          nation_get_layout_bounds.
// ----------------------------------------------------------------------------
typedef struct PlatformStampRecord
{
    s32 depth;                      // Start of the box outward from the tower edge.
    s32 along;                      // Start of the box from the platform's first end.
    s32 z;                          // Start of the box above the roof.
    s32 depth_size;                 // Extent of the box in depth.
    s32 along_size;                 // Extent of the box along the platform.
    s32 z_size;                     // Extent of the box in height.
    BlockType block_type;           // Block written; BLOCK_TYPE_NONE carves.
} PlatformStampRecord;

// ----------------------------------------------------------------------------
// Record:  TestBlockRecord
// Purpose: Row type of TEST_BLOCK_TABLE: a single block at a fixed cell.
// ----------------------------------------------------------------------------
typedef struct TestBlockRecord
{
    IVec3 coordinate;               // Cell the block is placed in.
    BlockType block_type;           // Block placed.
} TestBlockRecord;

// ----------------------------------------------------------------------------
// Record:  ContentBlockRecord
// Purpose: Row type of CONTENT_BLOCK_TABLE: one block type that room content
//          of a given content level may be made of.
// ----------------------------------------------------------------------------
typedef struct ContentBlockRecord
{
    s32 content_level;              // Content level the block belongs to; see world_get_content_level.
    BlockType block_type;           // Block that stacks of this level may use.
} ContentBlockRecord;

// ----------------------------------------------------------------------------
// Record:  ElevatorAccessRecord
// Purpose: Row type of ELEVATOR_ACCESS_TABLE.
// ----------------------------------------------------------------------------
typedef struct ElevatorAccessRecord
{
    // Column of the access point along X.
    s32 x;
    // Column of the access point along Y.
    s32 y;
    // [FK -> Direction] Side of the shaft it is on: the wall its ladder is mounted
    // against, and the way to the rim from its column.
    u8 direction;
} ElevatorAccessRecord;

// ----------------------------------------------------------------------------
// Reference: ELEVATOR_ACCESS_TABLE
// Purpose:   The access points of the elevator shaft, one on each side. Each is a
//            quarter turn of the one before about the center of the world, so the
//            shaft looks the same from every side.
// Key:       row number
// Order:     south, east, north, west; the south row is ELEVATOR_LINK_X and
//            ELEVATOR_LINK_Y
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const ElevatorAccessRecord ELEVATOR_ACCESS_TABLE[ELEVATOR_ACCESS_COUNT];

// ----------------------------------------------------------------------------
// Reference: SECTION_TABLE
// Purpose:   Position, size and area type of every section of a tower
//            floor. The room quadrants are the sections of type
//            AREA_TYPE_ROOM; world generation splits those into rooms.
// Key:       SectionType
// Order:     rows in SectionType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const SectionRecord SECTION_TABLE[SECTION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: AREA_STRUCTURE_TABLE
// Purpose:   The blocks built for an area of each type. Building an area is
//            a join: every row whose area_type matches the area is applied,
//            in table order, relative to the area's bounds and floor.
// Key:       (area_type, position of the row within its area type)
// Order:     grouped by area_type; within a group, in application order,
//            which matters because later rows overwrite earlier ones
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const AreaStructureRecord AREA_STRUCTURE_TABLE[AREA_STRUCTURE_COUNT];

// ----------------------------------------------------------------------------
// Reference: TERRITORY_TABLE
// Purpose:   The blocks of each nation's temple on the roof.
// Key:       nation_type
// Order:     the order in which world generation lays the territories out;
//            it determines the area keys they receive
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const TerritoryRecord TERRITORY_TABLE[TERRITORY_COUNT];

// ----------------------------------------------------------------------------
// Reference: PLATFORM_STAMP_TABLE
// Purpose:   The blocks of a trading platform, the same for every nation and
//            rotated to face its direction.
// Key:       row number
// Order:     application order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const PlatformStampRecord PLATFORM_STAMP_TABLE[PLATFORM_STAMP_COUNT];

// ----------------------------------------------------------------------------
// Reference: TEST_BLOCK_TABLE
// Purpose:   Sample blocks placed on the roof: the nation symbol and text
//            blocks and the compass block above the world center.
// Key:       coordinate
// Order:     placement order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const TestBlockRecord TEST_BLOCK_TABLE[TEST_BLOCK_COUNT];

// ----------------------------------------------------------------------------
// Reference: CONTENT_BLOCK_TABLE
// Purpose:   Block types available to room content at each content level.
// Key:       (content_level, block_type)
// Order:     grouped by content_level, ascending
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const ContentBlockRecord CONTENT_BLOCK_TABLE[CONTENT_BLOCK_COUNT];

#endif

#ifndef APP_BLUEPRINT_H
#define APP_BLUEPRINT_H

#include "app/area.h"
#include "app/block.h"
#include "app/constants.h"
#include "app/nation.h"

#include "core/geometry.h"
#include "core/types.h"

#define AREA_STRUCTURE_COUNT 23
#define TERRITORY_COUNT 4
#define PLATFORM_STAMP_COUNT 4
#define CONTENT_BLOCK_COUNT 13

typedef enum SectionType
{
    SECTION_TYPE_CENTER,
    SECTION_TYPE_CENTER_HALL_1,
    SECTION_TYPE_CENTER_HALL_2,
    SECTION_TYPE_CENTER_HALL_3,
    SECTION_TYPE_CENTER_HALL_4,
    SECTION_TYPE_QUADRANT_1,
    SECTION_TYPE_QUADRANT_2,
    SECTION_TYPE_QUADRANT_3,
    SECTION_TYPE_QUADRANT_4,
    SECTION_TYPE_EAST_1,
    SECTION_TYPE_EAST_2,
    SECTION_TYPE_EAST_3,
    SECTION_TYPE_NORTH_EAST,
    SECTION_TYPE_NORTH_1,
    SECTION_TYPE_NORTH_2,
    SECTION_TYPE_NORTH_3,
    SECTION_TYPE_NORTH_WEST,
    SECTION_TYPE_WEST_1,
    SECTION_TYPE_WEST_2,
    SECTION_TYPE_WEST_3,
    SECTION_TYPE_SOUTH_WEST,
    SECTION_TYPE_SOUTH_1,
    SECTION_TYPE_SOUTH_2,
    SECTION_TYPE_SOUTH_3,
    SECTION_TYPE_SOUTH_EAST,
    SECTION_TYPE_COUNT
} SectionType;

typedef enum StructureShape
{
    STRUCTURE_SHAPE_CUBE,
    STRUCTURE_SHAPE_BOX,
    STRUCTURE_SHAPE_WALLS,
    STRUCTURE_SHAPE_WIREFRAME,
    STRUCTURE_SHAPE_PYRAMID,
    STRUCTURE_SHAPE_COUNT
} StructureShape;

typedef struct SectionRecord
{
    IVec2 origin;
    IVec2 size;
    AreaType area_type;
} SectionRecord;

typedef struct AreaStructureRecord
{
    AreaType area_type;
    StructureShape shape;
    s32 offset_x;
    s32 offset_y;
    s32 offset_z;
    s32 scale_x;
    s32 scale_y;
    s32 extent_x;
    s32 extent_y;
    s32 extent_z;
    BlockType block_type;
} AreaStructureRecord;

typedef struct TerritoryRecord
{
    NationType nation_type;
    BlockType stone_block_type;
    BlockType symbol_block_type;
    BlockType insignia_block_type;
} TerritoryRecord;

typedef struct PlatformStampRecord
{
    s32 depth;
    s32 along;
    s32 z;
    s32 depth_size;
    s32 along_size;
    s32 z_size;
    BlockType block_type;
} PlatformStampRecord;

typedef struct ContentBlockRecord
{
    s32 content_level;
    BlockType block_type;
} ContentBlockRecord;

typedef struct ElevatorAccessRecord
{
    s32 x;
    s32 y;
    u8 direction;
} ElevatorAccessRecord;

extern const ElevatorAccessRecord ELEVATOR_ACCESS_RECORD[ELEVATOR_ACCESS_COUNT];

extern const SectionRecord SECTION_RECORD[SECTION_TYPE_COUNT];

extern const AreaStructureRecord AREA_STRUCTURE_RECORD[AREA_STRUCTURE_COUNT];

extern const TerritoryRecord TERRITORY_RECORD[TERRITORY_COUNT];

extern const PlatformStampRecord PLATFORM_STAMP_RECORD[PLATFORM_STAMP_COUNT];

extern const ContentBlockRecord CONTENT_BLOCK_RECORD[CONTENT_BLOCK_COUNT];

#endif

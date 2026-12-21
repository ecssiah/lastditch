// ============================================================================
// File:    src/app/blueprint.c
// Layer:   app
// Purpose: Rows of the world generation reference tables declared in
//          app/blueprint.h.
// ============================================================================

#include "app/blueprint.h"

#include "app/direction.h"

// Coordinates of the lines that divide a tower floor into its five bands, and short names for the
// three band widths, so that the rows of SECTION_TABLE read as grid positions.
// Start of the first outer hall band.
#define BAND_0 TOWER_BORDER
// Start of the first quadrant band.
#define BAND_1 (BAND_0 + TOWER_OUTER_HALL_SIZE)
// Start of the center hall band.
#define BAND_2 (BAND_1 + TOWER_QUADRANT_SIZE)
// Start of the second quadrant band.
#define BAND_3 (BAND_2 + TOWER_CENTER_HALL_SIZE)
// Start of the second outer hall band.
#define BAND_4 (BAND_3 + TOWER_QUADRANT_SIZE)
// Width of an outer hall band.
#define OUTER TOWER_OUTER_HALL_SIZE
// Width of a quadrant band.
#define QUAD TOWER_QUADRANT_SIZE
// Width of the center hall band.
#define HALL TOWER_CENTER_HALL_SIZE

// Position, size and area type of every section of a tower floor, in SectionType order. The room
// quadrants are the sections of type AREA_TYPE_ROOM; world generation splits those into rooms.
const SectionRecord SECTION_TABLE[SECTION_TYPE_COUNT] =
{
    // origin                size              area type               section
    // CENTER
    { { BAND_2, BAND_2 }, { HALL,  HALL  }, AREA_TYPE_FREE },
    // CENTER_HALL_1
    { { BAND_3, BAND_2 }, { QUAD,  HALL  }, AREA_TYPE_FREE },
    // CENTER_HALL_2
    { { BAND_2, BAND_3 }, { HALL,  QUAD  }, AREA_TYPE_FREE },
    // CENTER_HALL_3
    { { BAND_1, BAND_2 }, { QUAD,  HALL  }, AREA_TYPE_FREE },
    // CENTER_HALL_4
    { { BAND_2, BAND_1 }, { HALL,  QUAD  }, AREA_TYPE_FREE },
    // QUADRANT_1
    { { BAND_3, BAND_3 }, { QUAD,  QUAD  }, AREA_TYPE_ROOM },
    // QUADRANT_2
    { { BAND_1, BAND_3 }, { QUAD,  QUAD  }, AREA_TYPE_ROOM },
    // QUADRANT_3
    { { BAND_1, BAND_1 }, { QUAD,  QUAD  }, AREA_TYPE_ROOM },
    // QUADRANT_4
    { { BAND_3, BAND_1 }, { QUAD,  QUAD  }, AREA_TYPE_ROOM },
    // EAST_1
    { { BAND_4, BAND_1 }, { OUTER, QUAD  }, AREA_TYPE_FREE },
    // EAST_2
    { { BAND_4, BAND_2 }, { OUTER, HALL  }, AREA_TYPE_FREE },
    // EAST_3
    { { BAND_4, BAND_3 }, { OUTER, QUAD  }, AREA_TYPE_FREE },
    // NORTH_EAST
    { { BAND_4, BAND_4 }, { OUTER, OUTER }, AREA_TYPE_FREE },
    // NORTH_1
    { { BAND_3, BAND_4 }, { QUAD,  OUTER }, AREA_TYPE_FREE },
    // NORTH_2
    { { BAND_2, BAND_4 }, { HALL,  OUTER }, AREA_TYPE_FREE },
    // NORTH_3
    { { BAND_1, BAND_4 }, { QUAD,  OUTER }, AREA_TYPE_FREE },
    // NORTH_WEST
    { { BAND_0, BAND_4 }, { OUTER, OUTER }, AREA_TYPE_FREE },
    // WEST_1
    { { BAND_0, BAND_3 }, { OUTER, QUAD  }, AREA_TYPE_FREE },
    // WEST_2
    { { BAND_0, BAND_2 }, { OUTER, HALL  }, AREA_TYPE_FREE },
    // WEST_3
    { { BAND_0, BAND_1 }, { OUTER, QUAD  }, AREA_TYPE_FREE },
    // SOUTH_WEST
    { { BAND_0, BAND_0 }, { OUTER, OUTER }, AREA_TYPE_FREE },
    // SOUTH_1
    { { BAND_1, BAND_0 }, { QUAD,  OUTER }, AREA_TYPE_FREE },
    // SOUTH_2
    { { BAND_2, BAND_0 }, { HALL,  OUTER }, AREA_TYPE_FREE },
    // SOUTH_3
    { { BAND_3, BAND_0 }, { QUAD,  OUTER }, AREA_TYPE_FREE },
    // SOUTH_EAST
    { { BAND_4, BAND_0 }, { OUTER, OUTER }, AREA_TYPE_FREE }
};

// Short names used only to keep the rows of AREA_STRUCTURE_TABLE aligned and readable.
// Solid region.
#define CUBE STRUCTURE_SHAPE_CUBE
// Shell of the region.
#define BOX STRUCTURE_SHAPE_BOX
// Upright faces of the region.
#define WALLS STRUCTURE_SHAPE_WALLS
// Stepped shell narrowing to a flat top.
#define PYRAMID STRUCTURE_SHAPE_PYRAMID
// Offset of the slab above a floor.
#define CAP_Z FLOOR_SIZE_Z
// Height of an elevator door opening.
#define SHAFT_Z (FLOOR_HEIGHT - 1)
// Edge length of the square of compass blocks in each side of the elevator's cap.
#define COMPASS_SIZE 2
// Column of the first compass block along a side of the elevator's cap, so that the
// square stands in its middle.
#define COMPASS_ALONG ((ELEVATOR_SIZE - COMPASS_SIZE) / 2)
// Layers of the pyramid on the elevator's cap: it steps in from the elevator's edge to a
// small square top, four cells across.
#define PYRAMID_LAYERS ((ELEVATOR_SIZE - 4) / 2 + 1)

// The access points of the elevator shaft, one on each side, in the order south, east, north, west.
// Each is a quarter turn of the one before about the center of the world, so the shaft looks the
// same from every side. The south row is ELEVATOR_LINK_X and ELEVATOR_LINK_Y.
const ElevatorAccessRecord ELEVATOR_ACCESS_TABLE[ELEVATOR_ACCESS_COUNT] =
{
    { ELEVATOR_LINK_X,        ELEVATOR_LINK_Y,        DIRECTION_SOUTH },
    { ELEVATOR_SHAFT_MAX,     WORLD_CENTER_S32,       DIRECTION_EAST },
    { WORLD_CENTER_S32 - 1,   ELEVATOR_SHAFT_MAX,     DIRECTION_NORTH },
    { ELEVATOR_SHAFT_MIN,     WORLD_CENTER_S32 - 1,   DIRECTION_WEST }
};

// The blocks built for an area of each type. Building an area is a join: every row whose area_type
// matches the area is applied, in table order, relative to the area's bounds and floor. Rows are
// grouped by area_type and, within a group, in application order, which matters because later rows
// overwrite earlier ones.
const AreaStructureRecord AREA_STRUCTURE_TABLE[AREA_STRUCTURE_COUNT] =
{
    // area type                shape  offset x, y, z      scale   extent x, y, z   block
    // A room is walls and a floor. Its ceiling is the floor of whatever lies above it.
    { AREA_TYPE_ROOM,           WALLS, 0,  0, 1,           1, 1,   0,  0, FLOOR_HEIGHT,
        BLOCK_TYPE_SMOOTH4 },
    { AREA_TYPE_ROOM,           BOX,   0,  0, 0,           1, 1,   0,  0, 1,
        BLOCK_TYPE_SMOOTH3 },

    // Elevator segments are metal walls and a floor with a door opening on each side.
    // The base floor is whole; every floor above it is cut through to the shaft below,
    // and the top segment on the roof has a ceiling of its own.
    { AREA_TYPE_ELEVATOR_TOP,   WALLS, 0,  0, 1,           1, 1,   0,  0, FLOOR_HEIGHT,
        BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_TOP,   BOX,   0,  0, 0,           1, 1,   0,  0, 1,
        BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_TOP,   BOX,   0,  0, CAP_Z,       1, 1,   0,  0, 1,
        BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_TOP,   WALLS,   3,  0, 1,           1, 1,  -6,  0, SHAFT_Z,
        BLOCK_TYPE_NONE },
    { AREA_TYPE_ELEVATOR_TOP,   WALLS,   0,  3, 1,           1, 1,   0, -6, SHAFT_Z,
        BLOCK_TYPE_NONE },
    { AREA_TYPE_ELEVATOR_TOP,   BOX,   3,  3, 0,           1, 1,  -6, -6, 1,
        BLOCK_TYPE_NONE },
    // Above it stands a cap with no way in: a band of wall as tall as a square of
    // compass blocks set into the middle of each side, showing outward which way it
    // faces, and over it a pyramid stepping in to a small square top.
    { AREA_TYPE_ELEVATOR_TOP,   WALLS,   0, 0, CAP_Z + 1,                1, 1, 0, 0,
        COMPASS_SIZE,   BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_TOP,   PYRAMID, 0, 0, CAP_Z + 1 + COMPASS_SIZE, 1, 1, 0, 0,
        PYRAMID_LAYERS, BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_TOP,   CUBE,    COMPASS_ALONG, 0, CAP_Z + 1,                 0, 0,
        COMPASS_SIZE, 1, COMPASS_SIZE, BLOCK_TYPE_COMPASS },
    { AREA_TYPE_ELEVATOR_TOP,   CUBE,    ELEVATOR_SIZE - 1, COMPASS_ALONG, CAP_Z + 1, 0, 0, 1,
        COMPASS_SIZE, COMPASS_SIZE, BLOCK_TYPE_COMPASS },
    { AREA_TYPE_ELEVATOR_TOP,   CUBE,    COMPASS_ALONG, ELEVATOR_SIZE - 1, CAP_Z + 1, 0, 0,
        COMPASS_SIZE, 1, COMPASS_SIZE, BLOCK_TYPE_COMPASS },
    { AREA_TYPE_ELEVATOR_TOP,   CUBE,    0, COMPASS_ALONG, CAP_Z + 1,                 0, 0, 1,
        COMPASS_SIZE, COMPASS_SIZE, BLOCK_TYPE_COMPASS },

    { AREA_TYPE_ELEVATOR_MID,   WALLS, 0,  0, 1,           1, 1,   0,  0, FLOOR_HEIGHT,
        BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_MID,   BOX,   0,  0, 0,           1, 1,   0,  0, 1,
        BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_MID,   WALLS,   3,  0, 1,           1, 1,  -6,  0, SHAFT_Z,
        BLOCK_TYPE_NONE },
    { AREA_TYPE_ELEVATOR_MID,   WALLS,   0,  3, 1,           1, 1,   0, -6, SHAFT_Z,
        BLOCK_TYPE_NONE },
    { AREA_TYPE_ELEVATOR_MID,   BOX,   3,  3, 0,           1, 1,  -6, -6, 1,
        BLOCK_TYPE_NONE },

    { AREA_TYPE_ELEVATOR_BASE,  WALLS, 0,  0, 1,           1, 1,   0,  0, FLOOR_HEIGHT,
        BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_BASE,  BOX,   0,  0, 0,           1, 1,   0,  0, 1,
        BLOCK_TYPE_METAL2 },
    { AREA_TYPE_ELEVATOR_BASE,  WALLS,   3,  0, 1,           1, 1,  -6,  0, SHAFT_Z,
        BLOCK_TYPE_NONE },
    { AREA_TYPE_ELEVATOR_BASE,  WALLS,   0,  3, 1,           1, 1,   0, -6, SHAFT_Z,
        BLOCK_TYPE_NONE }
};

// The blocks of each nation's temple on the roof. Rows are in the order in which world generation
// lays the territories out, which determines the area keys they receive.
const TerritoryRecord TERRITORY_TABLE[TERRITORY_COUNT] =
{
    { NATION_TYPE_EAGLE, BLOCK_TYPE_STONE_EAGLE, BLOCK_TYPE_SYMBOL_EAGLE,
        BLOCK_TYPE_INSIGNIA_EAGLE },
    { NATION_TYPE_WOLF,  BLOCK_TYPE_STONE_WOLF,  BLOCK_TYPE_SYMBOL_WOLF,
        BLOCK_TYPE_INSIGNIA_WOLF },
    { NATION_TYPE_BEAR,  BLOCK_TYPE_STONE_BEAR,  BLOCK_TYPE_SYMBOL_BEAR,
        BLOCK_TYPE_INSIGNIA_BEAR },
    { NATION_TYPE_LION,  BLOCK_TYPE_STONE_LION,  BLOCK_TYPE_SYMBOL_LION,  BLOCK_TYPE_INSIGNIA_LION }
};

// The blocks of a trading platform, the same for every nation and rotated to face its direction.
// Rows are in application order.
const PlatformStampRecord PLATFORM_STAMP_TABLE[PLATFORM_STAMP_COUNT] =
{
    // depth, along, z     depth size, along size, z size            block
    // A floor slab, a gap cut into the roof's rim where the platform meets it
    // (depth -1), and two stacks of server blocks: the stock the nation can trade
    // from the moment its first ship docks.
    {  0, 0, 0,   PLATFORM_SIZE_Y,     PLATFORM_SIZE_X, 1,   BLOCK_TYPE_SMOOTH2 },
    { -1, 0, 1,   PLATFORM_SIZE_Y + 1, PLATFORM_SIZE_X, 1,   BLOCK_TYPE_NONE },
    {  2, 2, 1,   2,                   2,               2,   BLOCK_TYPE_SERVER1 },
    {  6, 2, 1,   2,                   2,               2,   BLOCK_TYPE_SERVER2 }
};

// Block types available to room content at each content level. Rows are grouped by content_level,
// ascending.
const ContentBlockRecord CONTENT_BLOCK_TABLE[CONTENT_BLOCK_COUNT] =
{
    { 1, BLOCK_TYPE_SERVER1 },
    { 1, BLOCK_TYPE_SERVER2 },
    { 1, BLOCK_TYPE_SERVER3 },

    { 2, BLOCK_TYPE_SERVER1 },
    { 2, BLOCK_TYPE_SERVER2 },
    { 2, BLOCK_TYPE_SERVER3 },
    { 2, BLOCK_TYPE_SERVER4 },
    { 2, BLOCK_TYPE_SERVER5 },

    { 3, BLOCK_TYPE_SERVER3 },
    { 3, BLOCK_TYPE_SERVER4 },
    { 3, BLOCK_TYPE_SERVER5 },
    { 3, BLOCK_TYPE_SERVER6 },
    { 3, BLOCK_TYPE_SERVER7 }
};

// The shorthands above are private to this file. In a unity build every
// source file shares one translation unit, so they are removed again here.
#undef BAND_0
#undef BAND_1
#undef BAND_2
#undef BAND_3
#undef BAND_4
#undef OUTER
#undef QUAD
#undef HALL
#undef CUBE
#undef BOX
#undef WALLS
#undef CAP_Z
#undef SHAFT_Z

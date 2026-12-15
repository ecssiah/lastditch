// ============================================================================
// File:    src/app/block.h
// Layer:   app
// Purpose: Face type and block type reference tables, what each server block is
//          worth, and the stations: the blocks agents work with rather than build
//          with, for storing provisions or for crafting. For now a station is only its
//          block; what each one does is still tied to the place a nation has it.
// ============================================================================

#ifndef APP_BLOCK_H
#define APP_BLOCK_H

#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: block geometry
// Purpose:   Shape of the block reference tables.
// ----------------------------------------------------------------------------
// Faces of a block, one per Direction.
#define BLOCK_FACE_COUNT 6

// ----------------------------------------------------------------------------
// Enum:    FaceTypeId
// Purpose: Keys of the face type reference table. A face type is the
//          appearance of one side of a block and names its texture.
// ----------------------------------------------------------------------------
typedef enum FaceTypeId
{
#define FACE(id, name) FACE_TYPE_ ## id,
#include "face_types.def"
#undef FACE
    // Number of face types.
    FACE_TYPE_COUNT
} FaceTypeId;

// ----------------------------------------------------------------------------
// Type:    FaceType
// Purpose: Storage type of a FaceTypeId in tables.
// ----------------------------------------------------------------------------
typedef u8 FaceType;
typedef char FaceTypeCapacityCheck[FACE_TYPE_COUNT <= 256 ? 1 : -1];

// ----------------------------------------------------------------------------
// Enum:    BlockTypeId
// Purpose: Keys of the block type reference table. A block type is what
//          a cell of the world can be filled with.
// ----------------------------------------------------------------------------
typedef enum BlockTypeId
{
#define BLOCK(id, name, face) BLOCK_TYPE_ ## id,
#define BLOCK_FACES(id, name, east, west, north, south, up, down) BLOCK_TYPE_ ## id,
#include "block_types.def"
#undef BLOCK
#undef BLOCK_FACES
    // Number of block types.
    BLOCK_TYPE_COUNT
} BlockTypeId;

// ----------------------------------------------------------------------------
// Type:    BlockType
// Purpose: Storage type of a BlockTypeId in tables.
// ----------------------------------------------------------------------------
typedef u8 BlockType;
typedef char BlockTypeCapacityCheck[BLOCK_TYPE_COUNT <= 256 ? 1 : -1];

// ----------------------------------------------------------------------------
// Reference: FACE_TYPE_NAME
// Purpose:   Name of each face type; also the base name of its texture
//            file under assets/textures/block.
// Key:       FaceTypeId
// Order:     rows in FaceTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const FACE_TYPE_NAME[FACE_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: BLOCK_TYPE_NAME
// Purpose:   Name of each block type.
// Key:       BlockTypeId
// Order:     rows in BlockTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const BLOCK_TYPE_NAME[BLOCK_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: BLOCK_FACE_TYPE
// Purpose:   Face type shown on each side of each block type. This is
//            the join between a cell's block type and what is drawn.
// Key:       BlockTypeId, then Direction
// Order:     rows in BlockTypeId order; columns in Direction order
//            (east, west, north, south, up, down)
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const FaceType BLOCK_FACE_TYPE[BLOCK_TYPE_COUNT][BLOCK_FACE_COUNT];

// ----------------------------------------------------------------------------
// Constants: server blocks
// Purpose:   Row count of SERVER_BLOCK_TABLE.
// ----------------------------------------------------------------------------
// One row per server block type, SERVER1 to SERVER7.
#define SERVER_BLOCK_COUNT 7

// ----------------------------------------------------------------------------
// Record:  ServerBlockRecord
// Purpose: Row type of SERVER_BLOCK_TABLE.
// ----------------------------------------------------------------------------
typedef struct ServerBlockRecord
{
    // Gathering work the block takes on the floor just below the roof.
    s32 gather_cost;
    // Server components that can be recovered from the block and traded.
    s32 components;
} ServerBlockRecord;

// ----------------------------------------------------------------------------
// Reference: SERVER_BLOCK_TABLE
// Purpose:   What each server block is worth and how hard it is to recover.
// Key:       block type minus BLOCK_TYPE_SERVER1
// Order:     SERVER1 to SERVER7, cheapest first; the deeper a floor, the higher
//            the types its rooms hold
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const ServerBlockRecord SERVER_BLOCK_TABLE[SERVER_BLOCK_COUNT];

// ----------------------------------------------------------------------------
// Function: block_get_gather_cost
// Purpose:  Finds how much gathering work a block takes on the floor just below
//           the roof.
// Params:   block_type - block to query
// Returns:  The cost, or 0 for a block that cannot be gathered.
// Reads:    SERVER_BLOCK_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 block_get_gather_cost(BlockType block_type);

// ----------------------------------------------------------------------------
// Function: block_get_gather_work
// Purpose:  Finds how much gathering work a block takes where it stands. It grows evenly
//           with depth, to GATHER_DEPTH_QUARTERS more quarters of the cost it has just
//           below the roof at the bottom of the tower, on top of the costlier types that
//           deep floors hold.
// Params:   block_type   - block to query
//           floor_number - floor the block stands on
// Returns:  The work, or 0 for a block that cannot be gathered.
// Reads:    SERVER_BLOCK_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 block_get_gather_work(BlockType block_type,
                          s32 floor_number);

// ----------------------------------------------------------------------------
// Function: block_get_components
// Purpose:  Finds how many server components can be recovered from a block.
// Params:   block_type - block to query
// Returns:  The components, or 0 for a block that holds none.
// Reads:    SERVER_BLOCK_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 block_get_components(BlockType block_type);

// ----------------------------------------------------------------------------
// Enum:    StationType
// Purpose: Key of STATION_TABLE: the kinds of station.
// ----------------------------------------------------------------------------
typedef enum StationType
{
    // The block a nation's rations and water are kept in.
    STATION_TYPE_STORAGE,
    // The block a nation recovers metal plating at and forms the parts of its
    // buildings.
    STATION_TYPE_PLATING,
    // Number of kinds of station.
    STATION_TYPE_COUNT
} StationType;

// ----------------------------------------------------------------------------
// Record:  StationRecord
// Purpose: Row type of STATION_TABLE.
// ----------------------------------------------------------------------------
typedef struct StationRecord
{
    // Name the station is known by, as typed in the debug command line.
    const char *name;
    // Block the station is.
    BlockType block_type;
} StationRecord;

// ----------------------------------------------------------------------------
// Reference: STATION_TABLE
// Purpose:   What is fixed about each kind of station.
// Key:       StationType
// Order:     rows in StationType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const StationRecord STATION_TABLE[STATION_TYPE_COUNT];

#endif

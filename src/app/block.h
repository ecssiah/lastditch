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

// Faces of a block, one per Direction.
#define BLOCK_FACE_COUNT 6

// Keys of the face type reference table. A face type is the appearance of one side of a block and
// names its texture.
typedef enum FaceTypeId
{
#define FACE(id, name) FACE_TYPE_ ## id,
#include "face_types.def"
#undef FACE
    // Number of face types.
    FACE_TYPE_COUNT
} FaceTypeId;

// Storage type of a FaceTypeId in tables.
typedef u8 FaceType;
typedef char FaceTypeCapacityCheck[FACE_TYPE_COUNT <= 256 ? 1 : -1];

// Keys of the block type reference table. A block type is what a cell of the world can be filled
// with.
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

// Storage type of a BlockTypeId in tables.
typedef u8 BlockType;
typedef char BlockTypeCapacityCheck[BLOCK_TYPE_COUNT <= 256 ? 1 : -1];

extern const char *const FACE_TYPE_NAME[FACE_TYPE_COUNT];

extern const char *const BLOCK_TYPE_NAME[BLOCK_TYPE_COUNT];

extern const FaceType BLOCK_FACE_TYPE[BLOCK_TYPE_COUNT][BLOCK_FACE_COUNT];

// One row per server block type, SERVER1 to SERVER7.
#define SERVER_BLOCK_COUNT 7

// Row type of SERVER_BLOCK_TABLE.
typedef struct ServerBlockRecord
{
    // Gathering work the block takes on the floor just below the roof.
    s32 gather_cost;
    // Server components that can be recovered from the block and traded.
    s32 components;
} ServerBlockRecord;

extern const ServerBlockRecord SERVER_BLOCK_TABLE[SERVER_BLOCK_COUNT];

s32 block_get_gather_cost(BlockType block_type);

s32 block_get_gather_work(BlockType block_type,
                          s32 floor_number);

s32 block_get_components(BlockType block_type);

// Key of STATION_TABLE: the kinds of station.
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

// Row type of STATION_TABLE.
typedef struct StationRecord
{
    // Name the station is known by, as typed in the debug command line.
    const char *name;
    // Block the station is.
    BlockType block_type;
} StationRecord;

extern const StationRecord STATION_TABLE[STATION_TYPE_COUNT];

#endif

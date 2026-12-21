// ============================================================================
// File:    src/app/block.c
// Layer:   app
// Purpose: Face names and the six faces of each block type.
// ============================================================================

#include "app/block.h"

#include "app/constants.h"

const char *const FACE_TYPE_NAME[FACE_TYPE_COUNT] =
{
#define FACE(id, name) #name,
#include "face_types.def"
#undef FACE
};

const char *const BLOCK_TYPE_NAME[BLOCK_TYPE_COUNT] =
{
#define BLOCK(id, name, face) #name,
#define BLOCK_FACES(id, name, east, west, north, south, up, down) #name,
#include "block_types.def"
#undef BLOCK_FACES
#undef BLOCK
};

const FaceType BLOCK_FACE_TYPE[BLOCK_TYPE_COUNT][BLOCK_FACE_COUNT] =
{
#define BLOCK(id, name, face) BLOCK_FACES(id, name, face, face, face, face, face, face)
#define BLOCK_FACES(id, name, east, west, north, south, up, down) \
    {FACE_TYPE_ ## east, FACE_TYPE_ ## west, FACE_TYPE_ ## north, \
     FACE_TYPE_ ## south, FACE_TYPE_ ## up, FACE_TYPE_ ## down},
#include "block_types.def"
#undef BLOCK_FACES
#undef BLOCK
};

const ServerBlockRecord SERVER_BLOCK_TABLE[SERVER_BLOCK_COUNT] =
{
    // gather cost, components
    { 450,  3 },
    { 600,  5 },
    { 750,  8 },
    { 900,  14 },
    { 1200, 22 },
    { 1500, 34 },
    { 1800, 60 }
};

// ----------------------------------------------------------------------------
// Function: block_is_server
// Purpose:  Tests whether a block is a server block.
// Params:   block_type - block to query
// Returns:  true when SERVER_BLOCK_TABLE has a row for the block.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
block_is_server(const BlockType block_type)
{
    return block_type >= BLOCK_TYPE_SERVER1 && block_type <= BLOCK_TYPE_SERVER7;
}

// Documented in src/app/block.h.
s32
block_get_gather_cost(const BlockType block_type)
{
    return (
        block_is_server(block_type)
            ? SERVER_BLOCK_TABLE[block_type - BLOCK_TYPE_SERVER1].gather_cost
            : 0
    );
}

// Documented in src/app/block.h.
s32
block_get_gather_work(const BlockType block_type,
                      const s32 floor_number)
{
    const s32 depth = ROOF_FLOOR_NUMBER - floor_number;
    const s32 scale = (TOWER_FLOOR_COUNT - 1) * 4;

    return (
        block_get_gather_cost(block_type) *
        (scale + (depth - 1) * GATHER_DEPTH_QUARTERS) /
        scale
    );
}

// Documented in src/app/block.h.
s32
block_get_components(const BlockType block_type)
{
    return (
        block_is_server(block_type)
            ? SERVER_BLOCK_TABLE[block_type - BLOCK_TYPE_SERVER1].components
            : 0
    );
}

const StationRecord STATION_TABLE[STATION_TYPE_COUNT] =
{
    // name       block
    { "storage", BLOCK_TYPE_STORAGE },
    { "plating", BLOCK_TYPE_PLATING_STATION }
};

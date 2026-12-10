// ============================================================================
// File:    src/app/skyline.c
// Layer:   app
// Purpose: Implementation of the skyline declared in app/skyline.h.
// ============================================================================

#include "app/skyline.h"

#include <assert.h>

#include "app/data/constants.h"

// ----------------------------------------------------------------------------
// Record:  SkylineTowerRecord
// Purpose: Row type of SKYLINE_TOWER_TABLE: one tower around the tower.
// ----------------------------------------------------------------------------
typedef struct SkylineTowerRecord
{
    // Column of the grid along X: -1 to the west of the tower, 0 level with it, 1 to
    // the east.
    s32 column;
    // Row of the grid along Y: -1 to the south of the tower, 0 level with it, 1 to
    // the north.
    s32 row;
    // Z of the top of the tower.
    s32 top_z;
    // Color of the tower's facade, before shading.
    Color tone;
} SkylineTowerRecord;

// ----------------------------------------------------------------------------
// Reference: SKYLINE_TOWER_TABLE
// Purpose:   The towers around the tower. All of them rise hundreds of cells
//            above the roof, each to a height of its own, so that the roof
//            sits deep among them. All are a sleek, near-black steel, each a
//            shade apart from the next.
// Key:       row number
// Order:     by grid row, then column
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const SkylineTowerRecord SKYLINE_TOWER_TABLE[SKYLINE_TOWER_COUNT] =
{
    // column row  top_z  tone
    { -1, -1, 640, { 0.130f, 0.138f, 0.150f, 1.0f } },
    {  0, -1, 560, { 0.142f, 0.144f, 0.150f, 1.0f } },
    {  1, -1, 720, { 0.124f, 0.132f, 0.146f, 1.0f } },
    { -1,  0, 600, { 0.138f, 0.142f, 0.152f, 1.0f } },
    {  1,  0, 520, { 0.140f, 0.140f, 0.146f, 1.0f } },
    { -1,  1, 760, { 0.120f, 0.128f, 0.140f, 1.0f } },
    {  0,  1, 580, { 0.134f, 0.140f, 0.152f, 1.0f } },
    {  1,  1, 680, { 0.144f, 0.142f, 0.148f, 1.0f } }
};

// ----------------------------------------------------------------------------
// Reference: SKYLINE_BASE_TONE
// Purpose:   Color of the base of the tower, below its lowest floor.
// Key:       the constant's name
// Order:     not applicable; a single row
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const Color SKYLINE_BASE_TONE = { 0.120f, 0.126f, 0.136f, 1.0f };

// ----------------------------------------------------------------------------
// Function: skyline_get_band
// Purpose:  Finds the span along X or Y of one column or row of the grid.
// Params:   band - -1, 0 or 1: the band before the tower, level with it or after it
//           min  - receives the start of the span
//           max  - receives the end of the span
// Returns:  nothing
// Reads:    arguments only
// Writes:   min, max
// ----------------------------------------------------------------------------
static void
skyline_get_band(const s32 band,
                 f32 *min,
                 f32 *max)
{
    const f32 inner = (f32)(TOWER_SIZE / 2);
    const f32 outer = inner + (f32)SKYLINE_STREET_WIDTH;

    if (band == 0)
    {
        *min = WORLD_CENTER_F32 - inner;
        *max = WORLD_CENTER_F32 + inner;
    }
    else if (band > 0)
    {
        *min = WORLD_CENTER_F32 + outer;
        *max = WORLD_CENTER_F32 + outer + (f32)SKYLINE_BLOCK_DEPTH;
    }
    else
    {
        *min = WORLD_CENTER_F32 - outer - (f32)SKYLINE_BLOCK_DEPTH;
        *max = WORLD_CENTER_F32 - outer;
    }
}

// Documented in src/app/skyline.h.
void
skyline_get_box(const s32 box,
                Vec3 *min,
                Vec3 *max,
                Color *tone)
{
    assert(box >= 0 && box < SKYLINE_BOX_COUNT);

    s32 column = 0;
    s32 row = 0;
    s32 top_z = 0;

    *tone = SKYLINE_BASE_TONE;

    if (box < SKYLINE_TOWER_COUNT)
    {
        const SkylineTowerRecord *tower = &SKYLINE_TOWER_TABLE[box];

        column = tower->column;
        row = tower->row;
        top_z = tower->top_z;
        *tone = tower->tone;
    }

    skyline_get_band(column, &min->x, &max->x);
    skyline_get_band(row, &min->y, &max->y);

    min->z = (f32)SKYLINE_BOTTOM_Z;
    max->z = (f32)top_z;
}

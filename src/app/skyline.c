#include "app/skyline.h"

#include <assert.h>

#include "app/constants.h"

typedef struct SkylineTowerRecord
{
    s32 column;
    s32 row;
    s32 top_z;
    Color tone;
} SkylineTowerRecord;

static const SkylineTowerRecord SKYLINE_TOWER_RECORD[SKYLINE_TOWER_COUNT] =
{
    { -1, -1, 640, { 0.130f, 0.138f, 0.150f, 1.0f } },
    {  0, -1, 560, { 0.142f, 0.144f, 0.150f, 1.0f } },
    {  1, -1, 720, { 0.124f, 0.132f, 0.146f, 1.0f } },
    { -1,  0, 600, { 0.138f, 0.142f, 0.152f, 1.0f } },
    {  1,  0, 520, { 0.140f, 0.140f, 0.146f, 1.0f } },
    { -1,  1, 760, { 0.120f, 0.128f, 0.140f, 1.0f } },
    {  0,  1, 580, { 0.134f, 0.140f, 0.152f, 1.0f } },
    {  1,  1, 680, { 0.144f, 0.142f, 0.148f, 1.0f } }
};

static const Color SKYLINE_BASE_TONE = { 0.120f, 0.126f, 0.136f, 1.0f };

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
        const SkylineTowerRecord *tower = &SKYLINE_TOWER_RECORD[box];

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

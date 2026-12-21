// ============================================================================
// File:    src/app/actor_grid.c
// Layer:   app
// Purpose: Implementation of the actor grid declared in app/actor_grid.h.
// ============================================================================

#include "app/actor_grid.h"

#include "core/geometry.h"
#include "core/table.h"

// ----------------------------------------------------------------------------
// Function: actor_grid_get_side_square
// Purpose:  Finds which square along one side of a floor a coordinate falls in.
// Params:   value - the coordinate, in cells
// Returns:  The square, from 0 to ACTOR_GRID_SIDE - 1.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
actor_grid_get_side_square(const f32 value)
{
    return s32_max(
        0,
        s32_min((s32)f32_floor(value) / ACTOR_GRID_SQUARE_CELLS, ACTOR_GRID_SIDE - 1)
    );
}

// ----------------------------------------------------------------------------
// Function: actor_grid_get_floor
// Purpose:  Finds the floor of the index a height falls on: the floor it is on,
//           held to the floors there are.
// Params:   z - the height, in cells
// Returns:  The floor, from 0 to FLOOR_COUNT - 1.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
actor_grid_get_floor(const f32 z)
{
    return s32_max(0, s32_min((s32)f32_floor(z) / FLOOR_SIZE_Z, FLOOR_COUNT - 1));
}

// Documented in src/app/actor_grid.h.
void
actor_grid_init(ActorGridIndex *index,
                MemoryArena *arena,
                const s32 capacity)
{
    index->row_count = 0;
    index->first_row = (s32 *)column_reserve(arena, sizeof(s32), ACTOR_GRID_SQUARE_COUNT);
    index->next_row = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    index->square = (s32 *)column_reserve(arena, sizeof(s32), capacity);

    for (s32 square = 0; square < ACTOR_GRID_SQUARE_COUNT; ++square)
    {
        index->first_row[square] = TABLE_ROW_NONE;
    }
}

// Documented in src/app/actor_grid.h.
void
actor_grid_build(ActorGridIndex *index,
                 const ActorTable *actor)
{
    for (s32 row = 0; row < index->row_count; ++row)
    {
        index->first_row[index->square[row]] = TABLE_ROW_NONE;
    }

    // From the last row back, so that each chain runs in ascending order.
    for (s32 row = actor->row_count - 1; row >= 0; --row)
    {
        const s32 square =
            actor_grid_get_side_square(actor->position[AXIS_X][row]) +
            actor_grid_get_side_square(actor->position[AXIS_Y][row]) * ACTOR_GRID_SIDE +
            actor_grid_get_floor(actor->position[AXIS_Z][row]) * ACTOR_GRID_SIDE * ACTOR_GRID_SIDE;

        index->square[row] = square;
        index->next_row[row] = index->first_row[square];
        index->first_row[square] = row;
    }

    index->row_count = actor->row_count;
}

// Documented in src/app/actor_grid.h.
s32
actor_grid_find(const ActorGridIndex *index,
                const s32 floor_number,
                const f32 x_min,
                const f32 y_min,
                const f32 x_max,
                const f32 y_max,
                s32 *rows,
                const s32 capacity)
{
    const s32 floor = s32_max(0, s32_min(floor_number, FLOOR_COUNT - 1));
    const s32 square_x_min = actor_grid_get_side_square(x_min);
    const s32 square_x_max = actor_grid_get_side_square(x_max);
    const s32 square_y_min = actor_grid_get_side_square(y_min);
    const s32 square_y_max = actor_grid_get_side_square(y_max);
    s32 count = 0;

    for (s32 square_y = square_y_min; square_y <= square_y_max; ++square_y)
    {
        for (s32 square_x = square_x_min; square_x <= square_x_max; ++square_x)
        {
            const s32 square = (
                square_x +
                square_y * ACTOR_GRID_SIDE +
                floor * ACTOR_GRID_SIDE * ACTOR_GRID_SIDE
            );

            for (
                s32 row = index->first_row[square];
                row != TABLE_ROW_NONE;
                row = index->next_row[row]
            )
            {
                table_require_room("actor grid search", count + 1, capacity);

                rows[count++] = row;
            }
        }
    }

    return count;
}

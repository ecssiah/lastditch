// ============================================================================
// File:    src/app/data/ship.c
// Layer:   app
// Purpose: Storage and reference rows of the ship table declared in
//          app/data/ship.h.
// ============================================================================

#include "app/data/ship.h"

#include <string.h>

#include "app/data/constants.h"

const s32 SHIP_PHASE_STEPS[SHIP_PHASE_COUNT] =
{
    SHIP_AWAY_STEPS,
    SHIP_FLIGHT_STEPS,
    SHIP_TRADER_WALK_STEPS,
    SHIP_OPEN_STEPS,
    SHIP_TRADER_WALK_STEPS,
    SHIP_FLIGHT_STEPS
};

const char *const SHIP_PHASE_NAME[SHIP_PHASE_COUNT] =
{
    "away",
    "arriving",
    "docked",
    "open for trade",
    "closing",
    "leaving"
};

// Documented in src/app/data/ship.h.
void
ship_table_init(ShipTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->phase = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->steps_left = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->ration_stock = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->water_stock = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->next_ticket = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->yaw = (f32 *)column_reserve(arena, sizeof(f32), capacity);

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        table->position[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
        table->trader_position[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    }


    table->row_capacity = capacity;
}

// Documented in src/app/data/ship.h.
s32
ship_table_insert(ShipTable *table,
                  const s32 steps_left,
                  const f32 yaw)
{
    const s32 row = table->row_count;

    table_require_room("ship", row + 1, table->row_capacity);

    table->phase[row] = (u8)SHIP_PHASE_AWAY;
    table->steps_left[row] = steps_left;
    table->ration_stock[row] = 0;
    table->water_stock[row] = 0;
    table->next_ticket[row] = 0;
    table->yaw[row] = yaw;

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        table->position[axis][row] = 0.0f;
        table->trader_position[axis][row] = 0.0f;
    }

    table->row_count = row + 1;

    return row;
}


// ============================================================================
// File:    src/app/actor_grid.c
// Layer:   app
// Purpose: Implementation of the actor grid declared in app/actor_grid.h.
// ============================================================================

#include "app/actor_grid.h"

#include "core/geometry.h"

// Finds which square along one side of a floor a coordinate falls in.
static s32
actor_grid_get_side_square(const f32 value)
{
    return s32_max(
        0,
        s32_min((s32)f32_floor(value) / ACTOR_GRID_SQUARE_CELLS, ACTOR_GRID_SIDE - 1)
    );
}

// Finds the floor of the index a height falls on: the floor it is on, held to the floors there are.
static s32
actor_grid_get_floor(const f32 z)
{
    return s32_max(0, s32_min((s32)f32_floor(z) / FLOOR_SIZE_Z, FLOOR_COUNT - 1));
}

// Sets up the index, empty, from an arena.
void
actor_grid_init(ActorGridIndex *index,
                MemoryArena *arena,
                const s32 capacity)
{
    index->agent_count = 0;
    index->first_index = (s32 *)memory_arena_push(arena, sizeof(s32), ACTOR_GRID_SQUARE_COUNT);
    index->next_index = (s32 *)memory_arena_push(arena, sizeof(s32), capacity);
    index->square = (s32 *)memory_arena_push(arena, sizeof(s32), capacity);

    for (s32 square = 0; square < ACTOR_GRID_SQUARE_COUNT; ++square)
    {
        index->first_index[square] = INDEX_NONE;
    }
}

// Sorts every agent into the square it stands in, emptying first only the squares the last build
// used.
void
actor_grid_build(ActorGridIndex *index,
                 const AgentList *agents)
{
    for (s32 i = 0; i < index->agent_count; ++i)
    {
        index->first_index[index->square[i]] = INDEX_NONE;
    }

    // From the last agent back, so that each chain runs in ascending order.
    for (s32 i = agents->count - 1; i >= 0; --i)
    {
        const Agent *agent = &agents->agent[i];
        const s32 square =
            actor_grid_get_side_square(agent->position.x) +
            actor_grid_get_side_square(agent->position.y) * ACTOR_GRID_SIDE +
            actor_grid_get_floor(agent->position.z) * ACTOR_GRID_SIDE * ACTOR_GRID_SIDE;

        index->square[i] = square;
        index->next_index[i] = index->first_index[square];
        index->first_index[square] = i;
    }

    index->agent_count = agents->count;
}

// Lists the agents of the squares of a floor that a rectangle of the floor touches: every agent
// within it, and others near it, for the caller to look at more closely.
s32
actor_grid_find(const ActorGridIndex *index,
                AgentList *agents,
                const s32 floor_number,
                const f32 x_min,
                const f32 y_min,
                const f32 x_max,
                const f32 y_max,
                Agent **found,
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
                s32 i = index->first_index[square];
                i != INDEX_NONE;
                i = index->next_index[i]
            )
            {
                memory_require_room("actor grid search", count + 1, capacity);

                found[count++] = &agents->agent[i];
            }
        }
    }

    return count;
}

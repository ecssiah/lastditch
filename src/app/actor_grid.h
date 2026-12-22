#ifndef APP_ACTOR_GRID_H
#define APP_ACTOR_GRID_H

#include "app/agent.h"
#include "app/constants.h"

#include "core/memory.h"
#include "core/types.h"

#define ACTOR_GRID_SQUARE_CELLS 8
#define ACTOR_GRID_SIDE (WORLD_SIZE_IN_CELLS / ACTOR_GRID_SQUARE_CELLS)
#define ACTOR_GRID_SQUARE_COUNT (FLOOR_COUNT * ACTOR_GRID_SIDE * ACTOR_GRID_SIDE)

typedef struct ActorGridIndex
{
    s32 agent_count;
    s32 *first_index;
    s32 *next_index;
    s32 *square;
} ActorGridIndex;

void actor_grid_init(ActorGridIndex *index,
                     MemoryArena *arena,
                     s32 capacity);

void actor_grid_build(ActorGridIndex *index,
                      const AgentList *agents);

s32 actor_grid_find(const ActorGridIndex *index,
                    AgentList *agents,
                    s32 floor_number,
                    f32 x_min,
                    f32 y_min,
                    f32 x_max,
                    f32 y_max,
                    Agent **found,
                    s32 capacity);

#endif

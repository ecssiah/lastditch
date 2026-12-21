// ============================================================================
// File:    src/app/actor_grid.h
// Layer:   app
// Purpose: The actor grid: an index of where the agents are, by floor and by square
//          of cells, so that a search for the agents near a place looks only at the
//          squares around it and never at the whole agent list.
// ============================================================================

#ifndef APP_ACTOR_GRID_H
#define APP_ACTOR_GRID_H

#include "app/agent.h"
#include "app/constants.h"

#include "core/memory.h"
#include "core/types.h"

// The squares the agents are sorted into.
// Cells along each side of a square.
#define ACTOR_GRID_SQUARE_CELLS 8
// Squares along each side of a floor.
#define ACTOR_GRID_SIDE (WORLD_SIZE_IN_CELLS / ACTOR_GRID_SQUARE_CELLS)
// Squares of every floor.
#define ACTOR_GRID_SQUARE_COUNT (FLOOR_COUNT * ACTOR_GRID_SIDE * ACTOR_GRID_SIDE)

// The agents of each square of each floor, chained from first_index through next_index, by their
// place in the agent list. An agent below the first floor or above the last is put on the nearest,
// so a search filters what it finds by where each agent really is. It is derived from the agent
// list by actor_grid_build, and is stale once an agent moves, is added or is removed.
typedef struct ActorGridIndex
{
    // Number of agents the last build indexed.
    s32 agent_count;
    // [derived] Index in the agent list of the first agent of each square, or INDEX_NONE.
    s32 *first_index;
    // [derived] Index of the next agent of the same square, or INDEX_NONE; keyed by index.
    s32 *next_index;
    // [derived] Square each agent was put in; keyed by index.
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

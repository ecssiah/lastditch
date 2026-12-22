#ifndef APP_HELD_BLOCK_H
#define APP_HELD_BLOCK_H

#include "app/agent.h"
#include "app/actor_grid.h"

#include "core/geometry.h"
#include "core/types.h"

struct World;

int held_block_pick_up(struct World *world,
                       Agent *agent,
                       s32 x,
                       s32 y,
                       s32 z);

int held_block_place(struct World *world,
                     AgentList *agents,
                     const ActorGridIndex *grid,
                     Agent *agent,
                     s32 x,
                     s32 y,
                     s32 z);

int held_block_cell_is_occupied(AgentList *agents,
                                const ActorGridIndex *grid,
                                s32 x,
                                s32 y,
                                s32 z);

Vec3 held_block_get_center(const Agent *agent);

#endif

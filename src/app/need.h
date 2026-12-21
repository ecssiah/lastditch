// ============================================================================
// File:    src/app/need.h
// Layer:   app
// Purpose: The needs of agents: how fed, watered and rested each agent
//          is, and how those needs change over time. Food and water run down always,
//          rest runs down or recovers with what an agent is doing, and low needs weaken
//          it. Resting agents consume rations from their nation's store.
// ============================================================================

#ifndef APP_NEED_H
#define APP_NEED_H

#include "app/task.h"

#include "core/types.h"

f32 need_get_strength(f32 food,
                      f32 water,
                      f32 energy);

struct Agent;
struct World;
struct Population;

void need_update(struct Population *population);

int need_append_consume_tasks(const struct World *world,
                              struct Population *population,
                              struct Agent *agent);

TaskStatus need_update_consume(struct World *world,
                               struct Population *population,
                               struct Agent *agent);

#endif

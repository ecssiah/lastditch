#ifndef APP_PHYSICS_H
#define APP_PHYSICS_H

#include "app/agent.h"
#include "app/world.h"
#include "core/types.h"

void physics_update_actor(const World *world,
                          Agent *agent);

#endif

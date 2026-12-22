#ifndef APP_INTERACT_H
#define APP_INTERACT_H

#include "app/control.h"
#include "app/population.h"
#include "app/world.h"
#include "core/geometry.h"
#include "core/types.h"
#include "platform/platform.h"

const char *interact_describe_needs(f32 food,
                                    f32 water,
                                    f32 energy);

Agent *interact_find_target(const World *world,
                            Population *population,
                            Vec3 eye,
                            Vec3 forward);

void interact_update(const World *world,
                     Population *population,
                     const Control *control,
                     const Platform *platform,
                     int input_enabled);

#endif

#ifndef APP_IMMIGRATION_H
#define APP_IMMIGRATION_H

#include "core/geometry.h"
#include "core/types.h"

struct World;
struct Population;

typedef struct ImmigrantShip
{
    u8 phase;
    s32 steps_left;
    s32 passenger_count;
    f32 yaw;
    Vec3 position;
    Vec3 previous_position;
} ImmigrantShip;

void immigration_init_ships(struct Population *population);

void immigration_update(struct World *world,
                        struct Population *population);

#endif

#ifndef APP_CONTROL_H
#define APP_CONTROL_H

#include "app/population.h"

#include "core/geometry.h"
#include "core/types.h"

#include "platform/platform.h"

typedef struct Inputs
{
    Vec3 move;
    Vec2 rotate;
    f32 jump;
} Inputs;

typedef struct Control
{
    s32 actor_id;
    Inputs input;
    Vec3 position;
    Vec3 rotation;
    Quaternion orientation;
    Mat4 view_matrix;
    Mat4 projection_matrix;
} Control;

void control_view_overview(Control *control,
                           const Platform *platform,
                           f64 seconds);

void control_init(Control *control,
                  const Population *population);

void control_update(Control *control,
                    const Platform *platform,
                    Population *population,
                    int input_enabled,
                    int is_flying,
                    f32 blend);

#endif

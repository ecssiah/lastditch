// ============================================================================
// File:    src/app/control.h
// Layer:   app
// Purpose: The player's control of the simulation: decoding input into the player's
//          intent for one frame, steering either the possessed actor or the free
//          camera, and deriving the camera matrices used for rendering.
// ============================================================================

#ifndef APP_CONTROL_H
#define APP_CONTROL_H

#include "app/population.h"

#include "core/geometry.h"
#include "core/types.h"

#include "platform/platform.h"

// What the player asked for during one frame, independent of the keys and buttons that were used to
// ask for it.
typedef struct Inputs
{
    // Requested motion: x strafes right, y moves forward, z moves up; x and y are normalized
    // together.
    Vec3 move;
    // Pointer motion since the last frame: x turns, y pitches.
    Vec2 rotate;
    // 1 on the frame a jump was requested, else 0.
    f32 jump;
} Inputs;

// The player's view into the world. When actor_id refers to an actor, the player drives that actor
// and the camera follows its eyes; when it is AGENT_ID_NONE the camera flies freely.
typedef struct Control
{
    // [FK -> Agent.id] Possessed actor, or AGENT_ID_NONE for the free camera.
    s32 actor_id;

    // Intent decoded from this frame's input.
    Inputs input;

    // Camera position in world space.
    Vec3 position;

    // Camera Euler rotation in degrees: x pitch, y roll, z yaw.
    Vec3 rotation;

    // Camera orientation.
    Quaternion orientation;

    // World-to-view transform of the camera.
    Mat4 view_matrix;

    // View-to-clip transform of the camera.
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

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

// ----------------------------------------------------------------------------
// Value:   Inputs
// Purpose: What the player asked for during one frame, independent of the
//          keys and buttons that were used to ask for it.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// State:   Control
// Purpose: The player's view into the world. When actor_id refers to an
//          actor, the player drives that actor and the camera follows its
//          eyes; when it is TABLE_KEY_NONE the camera flies freely.
// ----------------------------------------------------------------------------
typedef struct Control
{
    // [FK -> ActorTable.actor_id] Possessed actor, or TABLE_KEY_NONE for the free camera.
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

// ----------------------------------------------------------------------------
// Function: control_view_overview
// Purpose:  Places the camera above the tower, looking down across the roof at its
//           middle from the edge of the city, on a slow circle about it: the view
//           while no game is under way. It holds no actor.
// Params:   control  - control state
//           platform - source of the aspect ratio
//           seconds  - how long the view has been shown, which sets where on its
//                      circle the camera is
// Returns:  nothing
// Reads:    platform.aspect_ratio
// Writes:   control: actor_id, position, rotation, orientation, projection_matrix,
//           view_matrix
// ----------------------------------------------------------------------------
void control_view_overview(Control *control,
                           const Platform *platform,
                           f64 seconds);

// ----------------------------------------------------------------------------
// Function: control_init
// Purpose:  Resets the camera and takes possession of the judge.
// Params:   control    - control state to initialise
//           population - population that holds the judge
// Returns:  nothing
// Reads:    population.judge_id
// Writes:   control
// ----------------------------------------------------------------------------
void control_init(Control *control,
                  const Population *population);

// ----------------------------------------------------------------------------
// Function: control_update
// Purpose:  Runs one frame of player control: lets go of the judge for the
//           free camera or takes it back as is_flying says, decodes input,
//           steers the possessed actor or the free camera and recomputes the
//           camera matrices.
// Params:   control       - control state
//           platform      - source of button and pointer input
//           population    - population that holds the possessed actor
//           input_enabled - false while the menu holds the player's input: the
//                           player steers nothing, but the camera still
//                           follows the possessed actor
//           is_flying     - true for the free camera, a debug tool that goes with
//                           the debug view; ignored without DEBUG_TOOLS_ENABLED
//           blend         - share of a simulation step since the last one, 0 to 1:
//                           the camera follows the possessed actor as it is drawn
// Returns:  nothing
// Reads:    platform: buttons, pointer deltas, aspect_ratio; the possessed
//           actor's movement_yaw, move_speed, is_grounded, position,
//           previous_position, rotation_target
// Writes:   control; the possessed actor's velocity, rotation_target and
//           move_speed
// ----------------------------------------------------------------------------
void control_update(Control *control,
                    const Platform *platform,
                    Population *population,
                    int input_enabled,
                    int is_flying,
                    f32 blend);

#endif

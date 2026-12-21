// ============================================================================
// File:    src/app/control.c
// Layer:   app
// Purpose: Implementation of player control declared in app/control.h.
// ============================================================================

#include "app/control.h"

#include <assert.h>
#include <math.h>
#include <string.h>

#include "app/constants.h"
#include "core/log.h"

// ----------------------------------------------------------------------------
// Constants: camera projection
// Purpose:   Parameters of the perspective projection.
// ----------------------------------------------------------------------------
// Vertical field of view, in degrees.
#define CONTROL_FIELD_OF_VIEW 60.0f
// Distance of the near clipping plane.
#define CONTROL_NEAR_PLANE 0.1f
// Distance of the far clipping plane: past the farthest corner of the skyline, which
// is long lost in the haze by then.
#define CONTROL_FAR_PLANE 2000.0f
// Height of an actor's eyes above its collider center.
#define CONTROL_EYE_HEIGHT 0.7f

// ----------------------------------------------------------------------------
// Constants: overview
// Purpose:   The view from above the tower while no game is under way.
// ----------------------------------------------------------------------------
// Distance of the camera from the middle of the roof, across it, in cells.
#define CONTROL_OVERVIEW_DISTANCE 150.0f
// Height of the camera above the roof, in cells.
#define CONTROL_OVERVIEW_HEIGHT 90.0f
// Speed of the camera's circle about the tower, in degrees per second.
#define CONTROL_OVERVIEW_TURN_SPEED 3.0f

// ----------------------------------------------------------------------------
// Function: control_gather_inputs
// Purpose:  Decodes this frame's button and pointer state into intent.
// Params:   control       - control state
//           platform      - source of button and pointer input
//           input_enabled - false to decode no intent at all
// Returns:  nothing
// Reads:    platform: buttons, pointer deltas
// Writes:   control.input
// ----------------------------------------------------------------------------
static void
control_gather_inputs(Control *control,
                      const Platform *platform,
                      const int input_enabled)
{
    Inputs *input = &control->input;

    input->move = vec3_make(0.0f, 0.0f, 0.0f);
    input->rotate = vec2_make(0.0f, 0.0f);
    input->jump = 0.0f;

    if (!input_enabled)
    {
        return;
    }

    if (platform_button_is_down(platform, BUTTON_TYPE_A))
    {
        input->move.x -= 1.0f;
    }

    if (platform_button_is_down(platform, BUTTON_TYPE_D))
    {
        input->move.x += 1.0f;
    }

    if (platform_button_is_down(platform, BUTTON_TYPE_W))
    {
        input->move.y += 1.0f;
    }

    if (platform_button_is_down(platform, BUTTON_TYPE_S))
    {
        input->move.y -= 1.0f;
    }

    // Horizontal motion is normalized before the vertical component is
    // added, so moving diagonally is no faster than moving straight.
    input->move = vec3_normalize(input->move);

    if (platform_button_is_down(platform, BUTTON_TYPE_E))
    {
        input->move.z += 1.0f;
    }

    if (platform_button_is_down(platform, BUTTON_TYPE_Q))
    {
        input->move.z -= 1.0f;
    }

    if (fabs(platform->pointer_delta_x) > EPSILON || fabs(platform->pointer_delta_y) > EPSILON)
    {
        input->rotate.x = (f32)platform->pointer_delta_x;
        input->rotate.y = (f32)platform->pointer_delta_y;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_SPACE))
    {
        input->jump = 1.0f;
    }
}

// ----------------------------------------------------------------------------
// Function: control_clamp_pitch
// Purpose:  Limits a pitch angle so the camera cannot flip over.
// Params:   pitch - pitch angle in degrees
// Returns:  pitch limited to [-CAMERA_PITCH_LIMIT, CAMERA_PITCH_LIMIT].
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
control_clamp_pitch(const f32 pitch)
{
    if (pitch > CAMERA_PITCH_LIMIT)
    {
        return CAMERA_PITCH_LIMIT;
    }

    if (pitch < -CAMERA_PITCH_LIMIT)
    {
        return -CAMERA_PITCH_LIMIT;
    }

    return pitch;
}

// ----------------------------------------------------------------------------
// Function: control_drive
// Purpose:  Steers the free camera: moves it along its own axes and turns
//           it with the pointer.
// Params:   control - control state
// Returns:  nothing
// Reads:    control.input, control.orientation
// Writes:   control.position, control.rotation, control.orientation
// ----------------------------------------------------------------------------
static void
control_drive(Control *control)
{
    const Inputs *input = &control->input;

    const Vec3 direction = vec3_add(
        vec3_add(
            vec3_scale(input->move.x, quaternion_get_right(control->orientation)),
            vec3_scale(input->move.y, quaternion_get_forward(control->orientation))
        ),
        vec3_scale(input->move.z, vec3_make(0.0f, 0.0f, 1.0f))
    );

    const Vec3 velocity = vec3_scale(DEBUG_CONTROL_SPEED, direction);

    control->position = vec3_add(control->position, vec3_scale(FIXED_FRAME_TIME_32, velocity));

    control->rotation.z -= CAMERA_SENSITIVITY_X * input->rotate.x;
    control->rotation.x -= CAMERA_SENSITIVITY_Y * input->rotate.y;

    control->rotation.x = control_clamp_pitch(control->rotation.x);

    control->orientation = quaternion_from_euler_degrees(
        control->rotation.x,
        control->rotation.y,
        control->rotation.z
    );
}

// ----------------------------------------------------------------------------
// Function: control_drive_actor
// Purpose:  Steers the possessed actor: sets its horizontal velocity from
//           the movement intent relative to its heading, turns its rotation
//           target with the pointer, starts a jump when requested and sets which
//           way it climbs a ladder it touches.
// Params:   control - control state
//           actor   - actor table that holds the possessed actor
//           row     - row of the possessed actor
// Returns:  nothing
// Reads:    control.input; actor.movement_yaw, actor.move_speed,
//           actor.is_grounded
// Writes:   actor.velocity, actor.rotation_target, actor.climb_direction,
//           actor.motion
// Notes:    The actor the player drives moves with continuous collision, as a
//           capsule, so that it can be steered anywhere and slides around the edge
//           of a ladder's opening it comes at off center.
// ----------------------------------------------------------------------------
static void
control_drive_actor(const Control *control,
                    ActorTable *actor,
                    const s32 row)
{
    const Inputs *input = &control->input;

    const Vec3 movement_rotation = vec3_make(0.0f, 0.0f, actor->movement_yaw[row]);
    const Vec3 forward = rotation_get_forward(movement_rotation);
    const Vec3 right = rotation_get_right(movement_rotation);
    const Vec3 forward_xy = vec3_make(forward.x, forward.y, 0.0f);

    const Vec3 velocity_right = vec3_scale(input->move.x, right);
    const Vec3 velocity_forward = vec3_scale(input->move.y, forward_xy);

    const Vec3 velocity = vec3_scale(
        actor->move_speed[row],
        vec3_normalize(vec3_add(velocity_right, velocity_forward))
    );

    actor->velocity[AXIS_X][row] = velocity.x;
    actor->velocity[AXIS_Y][row] = velocity.y;
    actor->climb_direction[row] = input->move.z;
    actor->motion[row] = (u8)ACTOR_MOTION_PHYSICS;

    actor->rotation_target[AXIS_Z][row] -= CAMERA_SENSITIVITY_X * input->rotate.x;
    actor->rotation_target[AXIS_X][row] -= CAMERA_SENSITIVITY_Y * input->rotate.y;

    actor->rotation_target[AXIS_X][row] = control_clamp_pitch(actor->rotation_target[AXIS_X][row]);

    if (input->jump == 1.0f && actor->is_grounded[row])
    {
        actor->velocity[AXIS_Z][row] = ACTOR_DEFAULT_JUMP_SPEED;
    }
}

// ----------------------------------------------------------------------------
// Function: control_sync_to_actor
// Purpose:  Places the camera at the eyes of the possessed actor, as it is drawn
//           between simulation steps, looking the way the player turns it.
// Params:   control - control state
//           actor   - actor table that holds the possessed actor
//           row     - row of the possessed actor
//           blend   - share of a simulation step since the last one, 0 to 1
// Returns:  nothing
// Reads:    actor.position, actor.previous_position, actor.rotation_target
// Writes:   control.position, control.rotation, control.orientation
// ----------------------------------------------------------------------------
static void
control_sync_to_actor(Control *control,
                      const ActorTable *actor,
                      const s32 row,
                      const f32 blend)
{
    const Vec3 eye_offset = vec3_make(0.0f, 0.0f, CONTROL_EYE_HEIGHT);
    const Vec3 previous = vec3_make(
        actor->previous_position[AXIS_X][row],
        actor->previous_position[AXIS_Y][row],
        actor->previous_position[AXIS_Z][row]
    );

    control->position = vec3_add(
        vec3_lerp(previous, actor_table_get_position(actor, row), f32_clamp(blend, 0.0f, 1.0f)),
        eye_offset
    );
    control->rotation = actor_table_get_rotation_target(actor, row);
    // The view turns with the pointer every frame, not with the simulation's steps.
    control->orientation = quaternion_from_euler_degrees(
        control->rotation.x,
        control->rotation.y,
        control->rotation.z
    );
}

// ----------------------------------------------------------------------------
// Function: control_toggle_possession
// Purpose:  Switches between driving the judge and flying the free camera, a debug
//           tool.
//           Releasing the judge stops it where it stands and has it move over the
//           cells as the units the simulation steers do; taking it back restores
//           its walking speed.
// Params:   control    - control state
//           population - population that holds the judge
// Returns:  nothing
// Reads:    control.actor_id, population.judge_id
// Writes:   control.actor_id; the judge's move_speed, velocity, climb_direction
//           and motion
// ----------------------------------------------------------------------------
static void
control_toggle_possession(Control *control,
                          Population *population)
{
    ActorTable *actor = &population->actor;
    const int is_taking = control->actor_id == TABLE_KEY_NONE;
    const s32 actor_id = is_taking ? population->judge_id : control->actor_id;
    const s32 row = actor_table_find_row(actor, actor_id);

    assert(row != TABLE_ROW_NONE);

    if (row != TABLE_ROW_NONE)
    {
        actor->move_speed[row] = is_taking ? JUDGE_DEFAULT_MOVE_SPEED : 0.0f;

        actor->velocity[AXIS_X][row] = 0.0f;
        actor->velocity[AXIS_Y][row] = 0.0f;
        actor->velocity[AXIS_Z][row] = 0.0f;
        actor->climb_direction[row] = 0.0f;

        if (!is_taking)
        {
            actor->motion[row] = (u8)ACTOR_MOTION_GRID;
        }
    }

    control->actor_id = is_taking ? actor_id : TABLE_KEY_NONE;
}

// Documented in src/app/control.h.
void
control_view_overview(Control *control,
                      const Platform *platform,
                      const f64 seconds)
{
    const f32 angle = (f32)SDL_fmod(seconds * (f64)CONTROL_OVERVIEW_TURN_SPEED, 360.0);
    const SinCos around = f32_sin_cos(f32_to_radians(angle));
    const f32 pitch = -f32_to_degrees(
        f32_atan2(CONTROL_OVERVIEW_HEIGHT, CONTROL_OVERVIEW_DISTANCE)
    );

    control->actor_id = TABLE_KEY_NONE;
    control->position = vec3_make(
        WORLD_CENTER_F32 + around.cos * CONTROL_OVERVIEW_DISTANCE,
        WORLD_CENTER_F32 + around.sin * CONTROL_OVERVIEW_DISTANCE,
        (f32)ROOF_Z + CONTROL_OVERVIEW_HEIGHT
    );
    // It looks back across the roof at its middle.
    control->rotation = vec3_make(pitch, 0.0f, angle + 180.0f);
    control->orientation = quaternion_from_euler_degrees(
        control->rotation.x,
        control->rotation.y,
        control->rotation.z
    );

    control->projection_matrix = mat4_projection(
        f32_to_radians(CONTROL_FIELD_OF_VIEW),
        platform->aspect_ratio,
        CONTROL_NEAR_PLANE,
        CONTROL_FAR_PLANE
    );
    control->view_matrix = mat4_view(control->position, control->orientation);
}

// Documented in src/app/control.h.
void
control_init(Control *control,
             const Population *population)
{
    memset(control, 0, sizeof(*control));

    control->actor_id = population->judge_id;

    control->position = vec3_make(0.0f, 0.0f, 0.0f);
    control->rotation = vec3_make(0.0f, 0.0f, 0.0f);
    control->orientation = quaternion_identity();

    control->view_matrix = mat4_diagonal(1.0f);

    control->projection_matrix = mat4_projection(
        f32_to_radians(CONTROL_FIELD_OF_VIEW),
        WINDOW_ASPECT_RATIO,
        CONTROL_NEAR_PLANE,
        CONTROL_FAR_PLANE
    );

    LOG_INFO("CONTROL INIT");
}

// Documented in src/app/control.h.
void
control_update(Control *control,
               const Platform *platform,
               Population *population,
               const int input_enabled,
               const int is_flying,
               const f32 blend)
{
    control->projection_matrix = mat4_projection(
        f32_to_radians(CONTROL_FIELD_OF_VIEW),
        platform->aspect_ratio,
        CONTROL_NEAR_PLANE,
        CONTROL_FAR_PLANE
    );

    // The free camera is a debug tool: without DEBUG_TOOLS_ENABLED the player
    // always sees through the judge's eyes.
    const int wants_flying = DEBUG_TOOLS_ENABLED && is_flying;

    if (wants_flying != (control->actor_id == TABLE_KEY_NONE))
    {
        control_toggle_possession(control, population);
    }

    control_gather_inputs(control, platform, input_enabled);

    if (control->actor_id == TABLE_KEY_NONE)
    {
        control_drive(control);
    }
    else
    {
        const s32 row = actor_table_find_row(&population->actor, control->actor_id);

        assert(row != TABLE_ROW_NONE);

        if (row != TABLE_ROW_NONE)
        {
            control_drive_actor(control, &population->actor, row);
            control_sync_to_actor(control, &population->actor, row, blend);
        }
    }

    control->view_matrix = mat4_view(control->position, control->orientation);
}

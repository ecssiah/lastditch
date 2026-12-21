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

// Parameters of the perspective projection.

// Vertical field of view, in degrees.
#define CONTROL_FIELD_OF_VIEW 60.0f
// Distance of the near clipping plane.
#define CONTROL_NEAR_PLANE 0.1f
// Distance of the far clipping plane: past the farthest corner of the skyline, which
// is long lost in the haze by then.
#define CONTROL_FAR_PLANE 2000.0f
// Height of an actor's eyes above its collider center.
#define CONTROL_EYE_HEIGHT 0.7f

// The view from above the tower while no game is under way.

// Distance of the camera from the middle of the roof, across it, in cells.
#define CONTROL_OVERVIEW_DISTANCE 150.0f
// Height of the camera above the roof, in cells.
#define CONTROL_OVERVIEW_HEIGHT 90.0f
// Speed of the camera's circle about the tower, in degrees per second.
#define CONTROL_OVERVIEW_TURN_SPEED 3.0f

// Decodes this frame's button and pointer state into intent.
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

// Limits a pitch angle so the camera cannot flip over.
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

// Steers the free camera: moves it along its own axes and turns it with the pointer.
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

// Steers the possessed actor: sets its horizontal velocity from the movement intent relative to its
// heading, turns its rotation target with the pointer, starts a jump when requested and sets which
// way it climbs a ladder it touches. The actor the player drives moves with continuous collision,
// as a capsule, so that it can be steered anywhere and slides around the edge of a ladder's opening
// it comes at off center.
static void
control_drive_actor(const Control *control,
                    Agent *agent)
{
    const Inputs *input = &control->input;

    const Vec3 movement_rotation = vec3_make(0.0f, 0.0f, agent->movement_yaw);
    const Vec3 forward = rotation_get_forward(movement_rotation);
    const Vec3 right = rotation_get_right(movement_rotation);
    const Vec3 forward_xy = vec3_make(forward.x, forward.y, 0.0f);

    const Vec3 velocity_right = vec3_scale(input->move.x, right);
    const Vec3 velocity_forward = vec3_scale(input->move.y, forward_xy);

    const Vec3 velocity = vec3_scale(
        agent->move_speed,
        vec3_normalize(vec3_add(velocity_right, velocity_forward))
    );

    agent->velocity.x = velocity.x;
    agent->velocity.y = velocity.y;
    agent->climb_direction = input->move.z;
    agent->motion = (u8)AGENT_MOTION_PHYSICS;

    agent->rotation_target.z -= CAMERA_SENSITIVITY_X * input->rotate.x;
    agent->rotation_target.x -= CAMERA_SENSITIVITY_Y * input->rotate.y;

    agent->rotation_target.x = control_clamp_pitch(agent->rotation_target.x);

    if (input->jump == 1.0f && agent->is_grounded)
    {
        agent->velocity.z = ACTOR_DEFAULT_JUMP_SPEED;
    }
}

// Places the camera at the eyes of the possessed actor, as it is drawn between simulation steps,
// looking the way the player turns it.
static void
control_sync_to_actor(Control *control,
                      const Agent *agent,
                      const f32 blend)
{
    const Vec3 eye_offset = vec3_make(0.0f, 0.0f, CONTROL_EYE_HEIGHT);

    control->position = vec3_add(
        vec3_lerp(agent->previous_position, agent->position, f32_clamp(blend, 0.0f, 1.0f)),
        eye_offset
    );
    control->rotation = agent->rotation_target;
    // The view turns with the pointer every frame, not with the simulation's steps.
    control->orientation = quaternion_from_euler_degrees(
        control->rotation.x,
        control->rotation.y,
        control->rotation.z
    );
}

// Switches between driving the judge and flying the free camera, a debug tool. Releasing the judge
// stops it where it stands and has it move over the cells as the units the simulation steers do;
// taking it back restores its walking speed.
static void
control_toggle_possession(Control *control,
                          Population *population)
{
    const int is_taking = control->actor_id == AGENT_ID_NONE;
    const s32 actor_id = is_taking ? population->judge_id : control->actor_id;
    Agent *agent = agent_list_find(&population->agents, actor_id);

    assert(agent != NULL);

    if (agent != NULL)
    {
        agent->move_speed = is_taking ? JUDGE_DEFAULT_MOVE_SPEED : 0.0f;

        agent->velocity.x = 0.0f;
        agent->velocity.y = 0.0f;
        agent->velocity.z = 0.0f;
        agent->climb_direction = 0.0f;

        if (!is_taking)
        {
            agent->motion = (u8)AGENT_MOTION_GRID;
        }
    }

    control->actor_id = is_taking ? actor_id : AGENT_ID_NONE;
}

// Places the camera above the tower, looking down across the roof at its middle from the edge of
// the city, on a slow circle about it: the view while no game is under way. It holds no actor.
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

    control->actor_id = AGENT_ID_NONE;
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

// Resets the camera and takes possession of the judge.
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

// Runs one frame of player control: lets go of the judge for the free camera or takes it back as
// is_flying says, decodes input, steers the possessed actor or the free camera and recomputes the
// camera matrices.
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

    if (wants_flying != (control->actor_id == AGENT_ID_NONE))
    {
        control_toggle_possession(control, population);
    }

    control_gather_inputs(control, platform, input_enabled);

    if (control->actor_id == AGENT_ID_NONE)
    {
        control_drive(control);
    }
    else
    {
        Agent *agent = agent_list_find(&population->agents, control->actor_id);

        assert(agent != NULL);

        if (agent != NULL)
        {
            control_drive_actor(control, agent);
            control_sync_to_actor(control, agent, blend);
        }
    }

    control->view_matrix = mat4_view(control->position, control->orientation);
}

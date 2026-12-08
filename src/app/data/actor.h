// ============================================================================
// File:    src/app/data/actor.h
// Layer:   app
// Purpose: The actor table: everything that moves through the world.
// ============================================================================

#ifndef APP_DATA_ACTOR_H
#define APP_DATA_ACTOR_H

#include "app/data/actor_reference.h"
#include "app/data/block_reference.h"

#include "core/geometry.h"
#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Enum:    ActorType
// Purpose: Domain of ActorTable.actor_type.
// ----------------------------------------------------------------------------
typedef enum ActorType
{
    ACTOR_TYPE_NONE,                // No role assigned.
    // The leader of a nation, marked by its hat. Population.judge_id is the one
    // the player embodies.
    ACTOR_TYPE_JUDGE,
    ACTOR_TYPE_AGENT,               // A member of a nation that acts on its own.
    ACTOR_TYPE_COUNT                // Number of actor types.
} ActorType;

// ----------------------------------------------------------------------------
// Enum:    SpecializationType
// Purpose: Domain of ActorTable.specialization: the calling an agent's judge has
//          given it.
// ----------------------------------------------------------------------------
typedef enum SpecializationType
{
    // Has no duties of its own yet.
    SPECIALIZATION_MILITARY,
    // Has no duties of its own yet.
    SPECIALIZATION_RELIGIOUS,
    // Deals with the trader under the Trade rule.
    SPECIALIZATION_ECONOMIC,
    // Number of specializations.
    SPECIALIZATION_COUNT,
    // Not given one yet. Judges stay this way.
    SPECIALIZATION_NONE = SPECIALIZATION_COUNT
} SpecializationType;

// ----------------------------------------------------------------------------
// Reference: SPECIALIZATION_NAME
// Purpose:   Name of each specialization, shown to the player.
// Key:       SpecializationType
// Order:     rows in SpecializationType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const SPECIALIZATION_NAME[SPECIALIZATION_COUNT];

// ----------------------------------------------------------------------------
// Record:  ActorRecord
// Purpose: One row of the actor table as a value, used to insert actors.
// ----------------------------------------------------------------------------
typedef struct ActorRecord
{
    s32 actor_id;                   // Primary key of the row.
    ActorType actor_type;           // Role of the actor.
    NationType nation_type;         // Nation the actor belongs to.
    f32 move_speed;                 // Horizontal speed when moving, in cells per second.
    f32 turn_speed;                 // Rate at which the actor turns towards rotation_target.
    Vec3 position;                  // Center of the actor's collider, in world space.
    Vec3 position_target;           // Position the actor is heading for.
    Quaternion orientation;         // Current orientation, smoothed towards rotation_target.
    Vec3 rotation_target;           // Wanted Euler rotation in degrees: x pitch, y roll, z yaw.
    f32 movement_yaw;               // Current heading in degrees, smoothed towards rotation_target.z.
    Vec3 velocity;                  // Velocity in cells per second.
    int collision_enabled;          // Whether the actor collides with blocks.
    Vec3 collider_radius;           // Half extents of the actor's box collider.
    int is_grounded;                // Whether the actor stood on a block after the last physics step.
} ActorRecord;

// ----------------------------------------------------------------------------
// Table:    ActorTable
// Purpose:  State of every actor. The table is column-oriented so that each
//           system touches only the attributes it works on: physics reads
//           and writes position, velocity and the collider columns, one axis
//           at a time; rendering reads nation_type, position and
//           movement_yaw; and so on.
// Key:      actor_id, a surrogate key issued by id_sequence
// Order:    clustered on actor_id, ascending; rows are only ever appended
// Lifetime: filled by population_init; updated every simulation step by
//           the work functions and by control; released by actor_table_free
// ----------------------------------------------------------------------------
typedef struct ActorTable
{
    s32 row_count;                      // Number of rows stored.
    s32 row_capacity;                   // Number of rows the columns can hold.
    Sequence id_sequence;               // Issues actor_id values.
    s32 *actor_id;                      // [PK] Key of the actor.
    u8 *actor_type;                     // ActorType of the actor.x
    NationType *nation_type;            // [FK -> NATION_DIRECTION] Nation the actor belongs to.
    f32 *move_speed;                    // Horizontal speed when moving, in cells per second.
    f32 *turn_speed;                    // Rate at which the actor turns towards its rotation target.
    f32 *position[AXIS_COUNT];          // Center of the collider in world space, one column per axis.
    f32 *position_target[AXIS_COUNT];   // Position the actor is heading for, one column per axis.
    Quaternion *orientation;            // Current orientation, smoothed towards the rotation target.
    f32 *rotation_target[AXIS_COUNT];   // Wanted Euler rotation in degrees, one column per axis: pitch, roll, yaw.
    f32 *movement_yaw;                  // Current heading in degrees, smoothed towards rotation_target[AXIS_Z].
    f32 *velocity[AXIS_COUNT];          // Velocity in cells per second, one column per axis.
    u8 *collision_enabled;              // Non-zero when the actor collides with blocks.
    f32 *collider_radius[AXIS_COUNT];   // Half extents of the box collider, one column per axis.
    u8 *is_grounded;                    // [derived] Non-zero when the last physics step ended standing on a block.
    u8 *is_kinematic;                   // Non-zero while another system moves the actor; physics leaves it alone. Starts at zero.
    BlockType *held_block;              // [FK -> BLOCK_TYPE_NAME] The one block the actor holds, or BLOCK_TYPE_NONE. Starts empty.
    s32 *technical_ability;             // Gathering work the actor does per simulation step. Starts at AGENT_TECHNICAL_ABILITY.
    // SpecializationType of the actor. Starts at SPECIALIZATION_NONE.
    u8 *specialization;
    // [derived] How much of its speed and gathering work an agent has left, from
    // NEED_STRENGTH_MIN to 1.0, set by need_update. Starts at 1.0; a judge keeps that.
    f32 *strength;
    // Which way the actor climbs a ladder it touches: 1 up, -1 down, 0 holding still. Starts at zero.
    f32 *climb_direction;
} ActorTable;

// ----------------------------------------------------------------------------
// Function: actor_table_insert
// Purpose:  Appends one actor to the table.
// Params:   table  - table to insert into
//           record - values of the new row; its actor_id must be greater
//                    than every key in the table
// Returns:  The row at which the actor was stored.
// Reads:    record
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 actor_table_insert(ActorTable *table,
                       const ActorRecord *record);

// ----------------------------------------------------------------------------
// Function: actor_table_find_row
// Purpose:  Looks up an actor by key.
// Params:   table    - table to search
//           actor_id - key to look up
// Returns:  The row of the actor, or TABLE_ROW_NONE.
// Reads:    table.actor_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 actor_table_find_row(const ActorTable *table,
                         s32 actor_id);

// ----------------------------------------------------------------------------
// Function: actor_table_get_position
// Purpose:  Reads the three position columns of one row as a vector.
// Params:   table - table to read
//           row   - row to read, 0 <= row < row_count
// Returns:  The position of the actor.
// Reads:    table.position
// Writes:   nothing
// ----------------------------------------------------------------------------
Vec3 actor_table_get_position(const ActorTable *table,
                              s32 row);

// ----------------------------------------------------------------------------
// Function: actor_table_get_rotation_target
// Purpose:  Reads the three rotation target columns of one row as a vector.
// Params:   table - table to read
//           row   - row to read, 0 <= row < row_count
// Returns:  The wanted Euler rotation of the actor, in degrees.
// Reads:    table.rotation_target
// Writes:   nothing
// ----------------------------------------------------------------------------
Vec3 actor_table_get_rotation_target(const ActorTable *table,
                                     s32 row);

// ----------------------------------------------------------------------------
// Function: actor_table_free
// Purpose:  Releases the storage of the table and resets it to empty.
// Params:   table - table to release
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
void actor_table_free(ActorTable *table);

#endif

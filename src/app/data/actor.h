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
    // No role assigned.
    ACTOR_TYPE_NONE,
    // The leader of a nation, marked by its hat. Population.judge_id is the one
    // the player embodies.
    ACTOR_TYPE_JUDGE,
    // A member of a nation that acts on its own.
    ACTOR_TYPE_AGENT,
    // One of the unaffiliated raiders of the tower's floors, of no nation, who keeps
    // to its floor and fights the tribes' agents it finds there.
    ACTOR_TYPE_RAIDER,
    // Number of actor types.
    ACTOR_TYPE_COUNT
} ActorType;

// ----------------------------------------------------------------------------
// Enum:    ActorCondition
// Purpose: Domain of ActorTable.condition: whether an actor lives.
// ----------------------------------------------------------------------------
typedef enum ActorCondition
{
    // Alive and acting.
    ACTOR_CONDITION_ALIVE,
    // Killed. The body stays where it fell, and anyone can take what it has.
    ACTOR_CONDITION_DEAD
} ActorCondition;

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
    // Primary key of the row.
    s32 actor_id;
    // Role of the actor.
    ActorType actor_type;
    // Nation the actor belongs to.
    NationType nation_type;
    // Horizontal speed when moving, in cells per second.
    f32 move_speed;
    // Rate at which the actor turns towards rotation_target.
    f32 turn_speed;
    // Center of the actor's collider, in world space.
    Vec3 position;
    // Position the actor is heading for.
    Vec3 position_target;
    // Current orientation, smoothed towards rotation_target.
    Quaternion orientation;
    // Wanted Euler rotation in degrees: x pitch, y roll, z yaw.
    Vec3 rotation_target;
    // Current heading in degrees, smoothed towards rotation_target.z.
    f32 movement_yaw;
    // Velocity in cells per second.
    Vec3 velocity;
    // Whether the actor collides with blocks.
    int collision_enabled;
    // Half extents of the actor's box collider.
    Vec3 collider_radius;
    // Whether the actor stood on a block after the last physics step.
    int is_grounded;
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
//           the work functions and by control; room for ACTOR_CAPACITY rows set
//           up by actor_table_init, from the population's arena, which releases it
// ----------------------------------------------------------------------------
typedef struct ActorTable
{
    // Number of rows stored.
    s32 row_count;
    // Number of rows the columns can hold.
    s32 row_capacity;
    // Issues actor_id values.
    Sequence id_sequence;
    // [PK] Key of the actor.
    s32 *actor_id;
    // ActorType of the actor.
    u8 *actor_type;
    // [FK -> NATION_DIRECTION] Nation the actor belongs to, or NATION_TYPE_NONE for a
    // raider.
    NationType *nation_type;
    // Horizontal speed when moving, in cells per second.
    f32 *move_speed;
    // Rate at which the actor turns towards its rotation target.
    f32 *turn_speed;
    // Center of the collider in world space, one column per axis.
    f32 *position[AXIS_COUNT];
    // Position the actor is heading for, one column per axis.
    f32 *position_target[AXIS_COUNT];
    // Current orientation, smoothed towards the rotation target.
    Quaternion *orientation;
    // Wanted Euler rotation in degrees, one column per axis: pitch, roll, yaw.
    f32 *rotation_target[AXIS_COUNT];
    // Current heading in degrees, smoothed towards rotation_target[AXIS_Z].
    f32 *movement_yaw;
    // Velocity in cells per second, one column per axis.
    f32 *velocity[AXIS_COUNT];
    // Non-zero when the actor collides with blocks.
    u8 *collision_enabled;
    // Half extents of the box collider, one column per axis.
    f32 *collider_radius[AXIS_COUNT];
    // [derived] Non-zero when the last physics step ended standing on a block.
    u8 *is_grounded;
    // Non-zero while another system moves the actor; physics leaves it alone. Starts at zero.
    u8 *is_kinematic;
    // [FK -> BLOCK_TYPE_NAME] The one block the actor holds, or BLOCK_TYPE_NONE. Starts empty.
    BlockType *held_block;
    // Gathering work the actor does per simulation step. Starts at AGENT_TECHNICAL_ABILITY.
    s32 *technical_ability;
    // SpecializationType of the actor. Starts at SPECIALIZATION_NONE.
    u8 *specialization;
    // [derived] How much of its speed and gathering work an agent has left, from
    // NEED_STRENGTH_MIN to 1.0, set by need_update. Starts at 1.0; a judge keeps that.
    f32 *strength;
    // Which way the actor climbs a ladder it touches: 1 up, -1 down, 0 holding still. Starts at zero.
    f32 *climb_direction;
    // ActorCondition of the actor. Starts alive.
    u8 *condition;
    // Level of a raider, which grows with the depth of its floor; 0 for everyone
    // else. Starts at 0.
    s32 *level;
    // Floor a raider keeps to; TABLE_ROW_NONE for everyone else. Starts at
    // TABLE_ROW_NONE.
    s32 *home_floor;
    // [FK -> ActorTable.actor_id] Enemy the actor is fighting, or TABLE_KEY_NONE.
    // Starts at TABLE_KEY_NONE.
    s32 *target_id;
    // Simulation steps until the actor's firearm can fire again. Starts at zero.
    s32 *fire_cooldown;
    // Non-zero for an actor that holds its ground where it was put, as the debug
    // command line spawns them: it goes nowhere of its own accord, watches every way
    // for enemies, fights them from where it stands and never flees. Starts at zero.
    u8 *stays_put;
    // Simulation steps a raider has left on its floor before it goes to a breach
    // to be taken away; 0 for everyone else. Starts at zero.
    s32 *stay_steps;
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
// Function: actor_table_init
// Purpose:  Sets up an empty actor table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void actor_table_init(ActorTable *table,
                      MemoryArena *arena,
                      s32 capacity);

// ----------------------------------------------------------------------------
// Function: actor_table_delete_row
// Purpose:  Removes one row, the actor, keeping the order of the rest.
// Params:   table - table to edit
//           row   - row to remove, 0 <= row < row_count
// Returns:  nothing
// Reads:    table.row_count
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
void actor_table_delete_row(ActorTable *table,
                            s32 row);

#endif

// ============================================================================
// File:    src/app/actor.h
// Layer:   app
// Purpose: The actor table: everything that moves through the world.
// ============================================================================

#ifndef APP_ACTOR_H
#define APP_ACTOR_H

#include "app/block.h"
#include "app/nation.h"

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
    // The trader who comes on a nation's ship: one of the nation's broader people, in
    // its look and with its calling, but not one of the agents on the roof. Nothing
    // counts or rules it, and the ship system moves it.
    ACTOR_TYPE_TRADER,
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
    // Deals with its tribe's trader.
    SPECIALIZATION_ECONOMIC,
    // Number of specializations.
    SPECIALIZATION_COUNT,
    // Not given one yet. Judges stay this way.
    SPECIALIZATION_NONE = SPECIALIZATION_COUNT
} SpecializationType;

// ----------------------------------------------------------------------------
// Enum:    ActivityType
// Purpose: Domain of ActorTable.activity: what an agent has set itself to do, as it
//          last decided for itself (app/survival.h). Key of ACTIVITY_TABLE.
// ----------------------------------------------------------------------------
typedef enum ActivityType
{
    // Getting home, eating and drinking, and wandering near the temple. The
    // activity of everyone who is not an agent.
    ACTIVITY_REST,
    // Searching the tower for server blocks and bringing them to the yard.
    ACTIVITY_SCAVENGE,
    // Carrying server blocks to the trader and provisions to the storage block.
    ACTIVITY_TRADE,
    // Raising the plating station and putting up the tribe's buildings.
    ACTIVITY_BUILD,
    // Standing in prayer at the tribe's temple.
    ACTIVITY_WORSHIP,
    // Number of activities.
    ACTIVITY_COUNT
} ActivityType;

// ----------------------------------------------------------------------------
// Enum:    ActorMotion
// Purpose: Domain of ActorTable.motion: how physics moves an actor.
// ----------------------------------------------------------------------------
typedef enum ActorMotion
{
    // Over the cells, as every unit the simulation steers moves: straight along its
    // route, standing on the block under the middle of it, stopping short of a
    // block in its way, and falling straight down its column when nothing holds
    // it. Its routes keep it on walkable cells, so it needs nothing finer.
    ACTOR_MOTION_GRID,
    // With continuous collision, as an upright capsule collider_radius[AXIS_X] round
    // pushed out of the blocks it meets, sliding around edges and corners: the
    // actor the player drives, which can be steered anywhere and comes at a ladder's
    // opening off center.
    ACTOR_MOTION_PHYSICS
} ActorMotion;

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

    // Wanted Euler rotation in degrees, one column per axis: pitch, roll, yaw.
    f32 *rotation_target[AXIS_COUNT];

    // Current heading in degrees, smoothed towards rotation_target[AXIS_Z].
    f32 *movement_yaw;

    // [derived] Center of the collider at the start of the last simulation step, one
    // column per axis, to draw the actor between steps. Starts at position.
    f32 *previous_position[AXIS_COUNT];

    // [derived] Heading at the start of the last simulation step. Starts at
    // movement_yaw.
    f32 *previous_yaw;

    // Velocity in cells per second, one column per axis.
    f32 *velocity[AXIS_COUNT];

    // Non-zero when the actor collides with blocks.
    u8 *collision_enabled;

    // Half extents of the collider, one column per axis.
    f32 *collider_radius[AXIS_COUNT];

    // ActorMotion that moves the actor. Starts at ACTOR_MOTION_GRID.
    u8 *motion;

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

    // GenderType of the actor, which picks its body and its name. Starts at
    // GENDER_MALE; see population_assign_gender.
    u8 *gender;

    // World time of the actor's birth, in seconds since the world began: before 0
    // for those born before the game. Its age is the years since. Starts at 0; see
    // life_init_age.
    s64 *birth_seconds;

    // World time a woman last had a child, or her birth if she has had none. Starts at 0.
    s64 *last_birth_seconds;

    // World time of the actor's death, in seconds since the world began; its body
    // lies until LIFE_BODY_DECAY_SECONDS after it. Starts at 0, and means nothing
    // while the actor lives; see combat_kill.
    s64 *death_seconds;

    // [FK -> ActorTable.actor_id] The actor's mother, or TABLE_KEY_NONE for one born
    // before the game. Starts at TABLE_KEY_NONE.
    s32 *mother_id;

    // [FK -> ActorTable.actor_id] The actor's father, or TABLE_KEY_NONE. Starts at
    // TABLE_KEY_NONE.
    s32 *father_id;

    // Non-zero while the actor is a child: it is smaller, wears nothing and only
    // rests until it grows up at LIFE_ADULT_AGE. Starts at zero.
    u8 *is_child;

    // [FK -> NATION_PERSONAL_NAME row of the actor's nation] The actor's name, or
    // ACTOR_NAME_NONE for one of no nation. Starts at ACTOR_NAME_NONE; see
    // population_name_actor.
    u16 *name;

    // ActivityType the agent has set itself to. Starts at ACTIVITY_REST.
    u8 *activity;

    // [derived] How much of its speed and gathering work an agent has left, from
    // NEED_STRENGTH_MIN to 1.0, set by need_update. Starts at 1.0; a judge keeps that.
    f32 *strength;

    // Which way the actor climbs a ladder it touches: 1 up, -1 down, 0 holding still. Starts at
    // zero.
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

    // Population.combat_step at which the actor was last hit; its shield recharges
    // once SHIELD_RECHARGE_DELAY_STEPS have passed since. Starts at zero.
    s32 *struck_step;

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

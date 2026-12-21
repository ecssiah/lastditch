// ============================================================================
// File:    src/app/agent.h
// Layer:   app
// Purpose: The agent: one struct for everything that moves through the world, and the
//          list that holds them all.
// ============================================================================

#ifndef APP_AGENT_H
#define APP_AGENT_H

#include "app/block.h"
#include "app/item.h"
#include "app/nation.h"
#include "app/navigation.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

// The part an agent plays, the domain of Agent.role. A judge is an agent like any other of its
// nation; the role says only what else it answers for.
typedef enum AgentRole
{
    // No role assigned.
    AGENT_ROLE_NONE,
    // The leader of a nation, marked by its hat. Population.judge_id is the one
    // the player embodies.
    AGENT_ROLE_JUDGE,
    // A member of a nation that acts on its own.
    AGENT_ROLE_MEMBER,
    // One of the unaffiliated raiders of the tower's floors, of no nation, who keeps
    // to its floor and fights the tribes' agents it finds there.
    AGENT_ROLE_RAIDER,
    // The trader who comes on a nation's ship: one of the nation's broader people, in
    // its look and with its calling, but not one of the agents on the roof. Nothing
    // counts or rules it, and the ship system moves it.
    AGENT_ROLE_TRADER,
    // Number of actor types.
    AGENT_ROLE_COUNT
} AgentRole;

// Whether an actor lives, the domain of Agent.condition.
typedef enum AgentCondition
{
    // Alive and acting.
    AGENT_CONDITION_ALIVE,
    // Killed. The body stays where it fell, and anyone can take what it has.
    AGENT_CONDITION_DEAD
} AgentCondition;

// The callings a judge can give an agent, the domain of Agent.specialization.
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

// What an agent has set itself to do, as it last decided for itself (app/survival.h). The domain of
// Agent.activity and the key of ACTIVITY_TABLE.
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

// How physics moves an actor, the domain of Agent.motion.
typedef enum AgentMotion
{
    // Over the cells, as every unit the simulation steers moves: straight along its
    // route, standing on the block under the middle of it, stopping short of a
    // block in its way, and falling straight down its column when nothing holds
    // it. Its routes keep it on walkable cells, so it needs nothing finer.
    AGENT_MOTION_GRID,
    // With continuous collision, as an upright capsule collider_radius[AXIS_X] round
    // pushed out of the blocks it meets, sliding around edges and corners: the
    // actor the player drives, which can be steered anywhere and comes at a ladder's
    // opening off center.
    AGENT_MOTION_PHYSICS
} AgentMotion;

extern const char *const SPECIALIZATION_NAME[SPECIALIZATION_COUNT];

// Value of an id that names no agent.
#define AGENT_ID_NONE (-1)

// Everything one agent is and has: a tribe's member, a judge, a trader or a raider. Systems take
// the Agent they work on by pointer. A pointer stays good until an agent is removed from the list.
typedef struct Agent
{
    // Unique number of the agent, issued by the list and never reused. It is kept only where one
    // agent refers to another.
    s32 id;

    // Part the agent plays.
    AgentRole role;

    // [FK -> NATION_DIRECTION] Nation the agent belongs to, or NATION_TYPE_NONE for a raider.
    NationType nation_type;

    // Horizontal speed when moving, in cells per second.
    f32 move_speed;

    // Rate at which the agent turns towards its rotation target.
    f32 turn_speed;

    // Center of the collider in world space.
    Vec3 position;

    // Position the agent is heading for.
    Vec3 position_target;

    // Wanted Euler rotation in degrees: x pitch, y roll, z yaw.
    Vec3 rotation_target;

    // Current heading in degrees, smoothed towards rotation_target.z.
    f32 movement_yaw;

    // [derived] Center of the collider at the start of the last simulation step, to draw the agent
    // between steps. Starts at position.
    Vec3 previous_position;

    // [derived] Heading at the start of the last simulation step. Starts at movement_yaw.
    f32 previous_yaw;

    // Velocity in cells per second.
    Vec3 velocity;

    // Non-zero when the agent collides with blocks.
    u8 collision_enabled;

    // Half extents of the collider.
    Vec3 collider_radius;

    // AgentMotion that moves the agent. Starts at AGENT_MOTION_GRID.
    u8 motion;

    // [derived] Non-zero when the last physics step ended standing on a block.
    u8 is_grounded;

    // Non-zero while another system moves the agent; physics leaves it alone. Starts at zero.
    u8 is_kinematic;

    // [FK -> BLOCK_TYPE_NAME] The one block the agent holds, or BLOCK_TYPE_NONE. Starts empty.
    BlockType held_block;

    // Gathering work the agent does per simulation step. Starts at AGENT_TECHNICAL_ABILITY.
    s32 technical_ability;

    // SpecializationType of the agent. Starts at SPECIALIZATION_NONE.
    u8 specialization;

    // GenderType of the agent, which picks its body and its name. Starts at GENDER_MALE; see
    // population_assign_gender.
    u8 gender;

    // World time of the agent's birth, in seconds since the world began: before 0 for those born
    // before the game. Its age is the years since. Starts at 0; see life_init_age.
    s64 birth_seconds;

    // World time a woman last had a child, or her birth if she has had none. Starts at 0.
    s64 last_birth_seconds;

    // World time of the agent's death, in seconds since the world began; its body lies until
    // LIFE_BODY_DECAY_SECONDS after it. Starts at 0, and means nothing while the agent lives; see
    // combat_kill.
    s64 death_seconds;

    // [FK -> Agent.id] The agent's mother, or AGENT_ID_NONE for one born before the game.
    s32 mother_id;

    // [FK -> Agent.id] The agent's father, or AGENT_ID_NONE.
    s32 father_id;

    // Non-zero while the agent is a child: it is smaller, wears nothing and only rests until it
    // grows up at LIFE_ADULT_AGE. Starts at zero.
    u8 is_child;

    // [FK -> NATION_PERSONAL_NAME row of the agent's nation] The agent's name, or ACTOR_NAME_NONE
    // for one of no nation. See population_name_actor.
    u16 name;

    // ActivityType the agent has set itself to. Starts at ACTIVITY_REST.
    u8 activity;

    // [derived] How much of its speed and gathering work an agent has left, from NEED_STRENGTH_MIN
    // to 1.0, set by need_update. Starts at 1.0; a judge keeps that.
    f32 strength;

    // Which way the agent climbs a ladder it touches: 1 up, -1 down, 0 holding still.
    f32 climb_direction;

    // AgentCondition of the agent. Starts alive.
    u8 condition;

    // Level of a raider, which grows with the depth of its floor; 0 for everyone else.
    s32 level;

    // Floor a raider keeps to; -1 for everyone else.
    s32 home_floor;

    // [FK -> Agent.id] Enemy the agent is fighting, or AGENT_ID_NONE.
    s32 target_id;

    // Simulation steps until the agent's firearm can fire again.
    s32 fire_cooldown;

    // Population.combat_step at which the agent was last hit; its shield recharges once
    // SHIELD_RECHARGE_DELAY_STEPS have passed since.
    s32 struck_step;

    // Non-zero for an agent that holds its ground where it was put, as the debug command line
    // spawns them: it goes nowhere of its own accord, watches every way for enemies, fights them
    // from where it stands and never flees.
    u8 stays_put;

    // Simulation steps a raider has left on its floor before it goes to a breach to be taken
    // away; 0 for everyone else.
    s32 stay_steps;

    // How fed the agent is, from 0.0, nothing left, to 1.0, full. Only members of a nation's tribe
    // weaken; see agent_has_needs.
    f32 food;

    // How watered the agent is, from 0.0 to 1.0.
    f32 water;

    // How rested the agent is, from 0.0 to 1.0.
    f32 energy;

    // Number of items the agent carries.
    s32 item_count;

    // The items the agent carries, in the order they were picked up. Rations and water are
    // carried this way between the trader and the storage block.
    Item item[INVENTORY_CAPACITY];

    // Whether anything is worn in each slot, in EquipmentSlot order.
    u8 is_worn[EQUIPMENT_SLOT_COUNT];

    // The item worn in each slot, which is visible on the agent's body; meaningless unless is_worn
    // is set. A worn item takes up no entry of item.
    Item worn[EQUIPMENT_SLOT_COUNT];

    // Number of tasks the agent has.
    s32 task_count;

    // The agent's tasks, in order; the first is the one it is doing. Only agents that steer
    // themselves are given any; see agent_has_tasks.
    Task task[TASK_CAPACITY];

    // The route the agent is walking, if any.
    Path path;
} Agent;

// What a new agent starts with; everything else starts as the comment of its Agent member says.
typedef struct AgentRecord
{
    // Part the agent plays.
    AgentRole role;

    // Nation the agent belongs to.
    NationType nation_type;

    // Horizontal speed when moving, in cells per second.
    f32 move_speed;

    // Rate at which the agent turns towards rotation_target.
    f32 turn_speed;

    // Center of the agent's collider, in world space.
    Vec3 position;

    // Position the agent is heading for.
    Vec3 position_target;

    // Wanted Euler rotation in degrees: x pitch, y roll, z yaw.
    Vec3 rotation_target;

    // Current heading in degrees.
    f32 movement_yaw;

    // Velocity in cells per second.
    Vec3 velocity;

    // Whether the agent collides with blocks.
    int collision_enabled;

    // Half extents of the agent's box collider.
    Vec3 collider_radius;

    // Whether the agent stood on a block after the last physics step.
    int is_grounded;
} AgentRecord;

// Every agent, in the order they were added, which is the order of their ids. Room for capacity
// agents is taken from the population's arena by agent_list_init.
typedef struct AgentList
{
    // The agents, count of them in use.
    Agent *agent;

    // Number of agents in the list.
    s32 count;

    // Number of agents the list can hold.
    s32 capacity;

    // Id the next added agent gets.
    s32 next_id;
} AgentList;

void agent_list_init(AgentList *list,
                     MemoryArena *arena,
                     s32 capacity);

int agent_has_needs(const Agent *agent);

int agent_has_tasks(const Agent *agent);

Agent *agent_list_add(AgentList *list,
                      const AgentRecord *record);

Agent *agent_list_find(const AgentList *list,
                       s32 id);

s32 agent_list_get_index(const AgentList *list,
                         const Agent *agent);

void agent_list_remove(AgentList *list,
                       Agent *agent);

#endif

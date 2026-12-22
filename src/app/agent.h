#ifndef APP_AGENT_H
#define APP_AGENT_H

#include "app/block.h"
#include "app/item.h"
#include "app/nation.h"
#include "app/navigation.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

typedef enum AgentRole
{
    AGENT_ROLE_NONE,
    AGENT_ROLE_JUDGE,
    AGENT_ROLE_MEMBER,
    AGENT_ROLE_RAIDER,
    AGENT_ROLE_TRADER,
    AGENT_ROLE_COUNT
} AgentRole;

typedef enum AgentCondition
{
    AGENT_CONDITION_ALIVE,
    AGENT_CONDITION_DEAD
} AgentCondition;

typedef enum ClassType
{
    CLASS_MILITARY,
    CLASS_RELIGIOUS,
    CLASS_ECONOMIC,
    CLASS_COUNT,
    CLASS_NONE = CLASS_COUNT
} ClassType;

typedef enum ActivityType
{
    ACTIVITY_REST,
    ACTIVITY_SCAVENGE,
    ACTIVITY_TRADE,
    ACTIVITY_BUILD,
    ACTIVITY_WORSHIP,
    ACTIVITY_SALVAGE,
    ACTIVITY_CARE,
    ACTIVITY_PRODUCE,
    ACTIVITY_HOME,
    ACTIVITY_COUNT
} ActivityType;

typedef enum AgentMotion
{
    AGENT_MOTION_GRID,
    AGENT_MOTION_PHYSICS
} AgentMotion;

extern const char *const CLASS_NAME[CLASS_COUNT];

#define AGENT_ID_NONE (-1)

typedef struct Agent
{
    s32 id;
    AgentRole role;
    NationType nation_type;
    f32 move_speed;
    f32 turn_speed;
    Vec3 position;
    Vec3 position_target;
    Vec3 rotation_target;
    f32 movement_yaw;
    Vec3 previous_position;
    f32 previous_yaw;
    Vec3 velocity;
    u8 collision_enabled;
    Vec3 collider_radius;
    u8 motion;
    u8 is_grounded;
    u8 is_kinematic;
    BlockType held_block;
    s32 technical_ability;
    u8 class_type;
    s32 currency;
    s32 component[COMPONENT_TYPE_COUNT];
    u8 gender;
    s64 birth_seconds;
    s64 last_birth_seconds;
    s64 death_seconds;
    s32 household_id;
    u8 is_child;
    u16 name;
    u8 activity;
    f32 strength;
    f32 climb_direction;
    u8 condition;
    s32 level;
    s32 home_floor;
    s32 target_id;
    s32 fire_cooldown;
    s32 struck_step;
    u8 stays_put;
    s32 stay_steps;
    f32 food;
    f32 water;
    f32 energy;
    s32 item_count;
    Item item[INVENTORY_CAPACITY];
    u8 is_worn[EQUIPMENT_SLOT_COUNT];
    Item worn[EQUIPMENT_SLOT_COUNT];
    s32 task_count;
    Task task[TASK_CAPACITY];
    Path path;
} Agent;

typedef struct AgentList
{
    Agent *agent;
    s32 count;
    s32 capacity;
    s32 next_id;
} AgentList;

void agent_list_init(AgentList *list,
                     MemoryArena *arena,
                     s32 capacity);

int agent_has_needs(const Agent *agent);

int agent_has_tasks(const Agent *agent);

Agent *agent_list_add(AgentList *list,
                      AgentRole role,
                      NationType nation_type,
                      Vec3 position,
                      f32 yaw);

Agent *agent_list_find(const AgentList *list,
                       s32 id);

s32 agent_list_get_index(const AgentList *list,
                         const Agent *agent);

void agent_list_remove(AgentList *list,
                       Agent *agent);

#endif

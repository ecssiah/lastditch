#include "app/agent.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"

const char *const CLASS_NAME[CLASS_COUNT] =
{
    "Military",
    "Religious",
    "Economic"
};

int
agent_has_needs(const Agent *agent)
{
    return agent->role == AGENT_ROLE_MEMBER;
}

int
agent_has_tasks(const Agent *agent)
{
    return agent->role == AGENT_ROLE_MEMBER || agent->role == AGENT_ROLE_RAIDER;
}

void
agent_list_init(AgentList *list,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(list, 0, sizeof(*list));

    list->agent = (Agent *)memory_arena_push(arena, sizeof(Agent), capacity);
    list->capacity = capacity;
}

Agent *
agent_list_add(AgentList *list,
               const AgentRole role,
               const NationType nation_type,
               const Vec3 position,
               const f32 yaw)
{
    memory_require_room("agent", list->count + 1, list->capacity);

    Agent *agent = &list->agent[list->count];

    memset(agent, 0, sizeof(*agent));

    agent->id = list->next_id;
    agent->role = role;
    agent->nation_type = nation_type;
    agent->move_speed = ACTOR_DEFAULT_MOVE_SPEED;
    agent->turn_speed = ACTOR_DEFAULT_TURN_SPEED;
    agent->position = position;
    agent->position_target = position;
    agent->rotation_target = vec3_make(0.0f, 0.0f, yaw);
    agent->movement_yaw = yaw;
    agent->previous_position = position;
    agent->previous_yaw = yaw;
    agent->collision_enabled = 1;
    agent->collider_radius = vec3_make(
        LIFE_ADULT_RADIUS,
        LIFE_ADULT_RADIUS,
        LIFE_ADULT_HALF_HEIGHT
    );
    agent->motion = (u8)AGENT_MOTION_GRID;
    agent->held_block = BLOCK_TYPE_NONE;
    agent->technical_ability = AGENT_TECHNICAL_ABILITY;
    agent->class_type = (u8)CLASS_NONE;
    agent->currency = 0;
    memset(agent->component, 0, sizeof(agent->component));
    agent->gender = (u8)GENDER_MALE;
    agent->household_id = INDEX_NONE;
    agent->name = ACTOR_NAME_NONE;
    agent->activity = (u8)ACTIVITY_REST;
    agent->strength = 1.0f;
    agent->condition = (u8)AGENT_CONDITION_ALIVE;
    agent->home_floor = -1;
    agent->target_id = AGENT_ID_NONE;
    agent->food = 1.0f;
    agent->water = 1.0f;
    agent->energy = 1.0f;

    list->next_id += 1;
    list->count += 1;

    return agent;
}

Agent *
agent_list_find(const AgentList *list,
                const s32 id)
{
    s32 low = 0;
    s32 high = list->count - 1;

    while (low <= high)
    {
        const s32 middle = low + (high - low) / 2;

        if (list->agent[middle].id == id)
        {
            return &list->agent[middle];
        }

        if (list->agent[middle].id < id)
        {
            low = middle + 1;
        }
        else
        {
            high = middle - 1;
        }
    }

    return NULL;
}

s32
agent_list_get_index(const AgentList *list,
                     const Agent *agent)
{
    const s32 index = (s32)(agent - list->agent);

    assert(index >= 0 && index < list->count);

    return index;
}

void
agent_list_remove(AgentList *list,
                  Agent *agent)
{
    const s32 index = agent_list_get_index(list, agent);

    memmove(
        &list->agent[index],
        &list->agent[index + 1],
        (size_t)(list->count - index - 1) * sizeof(Agent)
    );

    list->count -= 1;
}

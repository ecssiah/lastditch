// ============================================================================
// File:    src/app/agent.c
// Layer:   app
// Purpose: The list of agents declared in app/agent.h.
// ============================================================================

#include "app/agent.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"

// The name of each specialization, shown to the player, in SpecializationType order.
const char *const SPECIALIZATION_NAME[SPECIALIZATION_COUNT] =
{
    "Military",
    "Religious",
    "Economic"
};

// Tells whether an agent's needs run down: only the members of a tribe weaken, so judges, traders
// and raiders never do.
int
agent_has_needs(const Agent *agent)
{
    return agent->role == AGENT_ROLE_MEMBER;
}

// Tells whether an agent steers itself, working through a task list over a route: the members of a
// tribe and the raiders do. Judges and traders are moved by the player or by the ship system.
int
agent_has_tasks(const Agent *agent)
{
    return agent->role == AGENT_ROLE_MEMBER || agent->role == AGENT_ROLE_RAIDER;
}

// Sets up an empty list with room for the given number of agents, taken from the arena. The list
// is released with the arena.
void
agent_list_init(AgentList *list,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(list, 0, sizeof(*list));

    list->agent = (Agent *)memory_arena_push(arena, sizeof(Agent), capacity);
    list->capacity = capacity;
}

// Adds an agent at the end of the list and returns it, with the next id. Logs and exits when the
// list is full.
Agent *
agent_list_add(AgentList *list,
               const AgentRecord *record)
{
    memory_require_room("agent", list->count + 1, list->capacity);

    Agent *agent = &list->agent[list->count];

    memset(agent, 0, sizeof(*agent));

    agent->id = list->next_id;
    agent->role = record->role;
    agent->nation_type = record->nation_type;
    agent->move_speed = record->move_speed;
    agent->turn_speed = record->turn_speed;
    agent->position = record->position;
    agent->position_target = record->position_target;
    agent->rotation_target = record->rotation_target;
    agent->movement_yaw = record->movement_yaw;
    agent->previous_position = record->position;
    agent->previous_yaw = record->movement_yaw;
    agent->velocity = record->velocity;
    agent->collision_enabled = record->collision_enabled ? 1 : 0;
    agent->collider_radius = record->collider_radius;
    agent->motion = (u8)AGENT_MOTION_GRID;
    agent->is_grounded = record->is_grounded ? 1 : 0;
    agent->held_block = BLOCK_TYPE_NONE;
    agent->technical_ability = AGENT_TECHNICAL_ABILITY;
    agent->specialization = (u8)SPECIALIZATION_NONE;
    agent->gender = (u8)GENDER_MALE;
    agent->mother_id = AGENT_ID_NONE;
    agent->father_id = AGENT_ID_NONE;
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

// Finds an agent by id by binary search. Returns NULL when there is none, as for one that has been
// removed.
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

// Tells where an agent stands in the list, from 0 to count - 1.
s32
agent_list_get_index(const AgentList *list,
                     const Agent *agent)
{
    const s32 index = (s32)(agent - list->agent);

    assert(index >= 0 && index < list->count);

    return index;
}

// Takes an agent out of the list, keeping the order of the rest. The pointers of the agents after
// it no longer name the same agents.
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

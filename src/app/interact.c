#include "app/interact.h"

#include <SDL3/SDL_stdinc.h>

#include "app/construction.h"
#include "app/life.h"
#include "app/constants.h"

typedef enum InteractNeed
{
    INTERACT_NEED_FOOD,
    INTERACT_NEED_WATER,
    INTERACT_NEED_ENERGY,
    INTERACT_NEED_COUNT
} InteractNeed;

typedef enum InteractNeedLevel
{
    INTERACT_NEED_LEVEL_WANTING,
    INTERACT_NEED_LEVEL_BAD,
    INTERACT_NEED_LEVEL_DESPERATE,
    INTERACT_NEED_LEVEL_COUNT
} InteractNeedLevel;

static const char *const INTERACT_NEED_LINE[INTERACT_NEED_COUNT][INTERACT_NEED_LEVEL_COUNT] =
{
    {
        "I could do with a ration soon.",
        "I'm hungry, judge, and I need a ration.",
        "I'm starving and can barely lift my arms."
    },
    {
        "I could use a drink before long.",
        "I'm thirsty, judge, and I need water.",
        "I'm parched and won't last without water."
    },
    {
        "I'm starting to tire.",
        "I'm worn out, judge, and I need rest.",
        "I can hardly stand and need rest now."
    }
};

static const char INTERACT_LINE_WELL[] = "I'm well, judge, and nothing troubles me.";
static const char INTERACT_LINE_RESTLESS[] = "I'm well, judge, but our people grow restless.";
static const char INTERACT_LINE_FADING[] = "I'm well, judge, but our faith is fading.";
static const char INTERACT_LINE_STRANGER[] = "You are not my judge.";
static const char INTERACT_LINE_OTHER_JUDGE[] = "I rule my own people, judge, as you rule yours.";
static const char INTERACT_LINE_OTHER_TRADER[] = "I trade only with my own people.";
static const char INTERACT_LINE_TRADER_COMING[] = "I'll be open for trade soon, judge.";
static const char INTERACT_LINE_TRADER_OPEN[] =
    "Bring me server blocks, and I'll give you food and water.";
static const char INTERACT_LINE_TRADER_SOLD_OUT[] = "I've sold all I brought this time.";
static const char INTERACT_LINE_TRADER_LEAVING[] = "I'm done trading until I come back.";
static const char INTERACT_LINE_DEAD[] = "(There is no answer. They are dead.)";

const char *
interact_describe_needs(const f32 food,
                        const f32 water,
                        const f32 energy)
{
    const f32 value[INTERACT_NEED_COUNT] = { food, water, energy };
    s32 lowest = INTERACT_NEED_FOOD;

    for (s32 need = 1; need < INTERACT_NEED_COUNT; ++need)
    {
        if (value[need] < value[lowest])
        {
            lowest = need;
        }
    }

    if (value[lowest] >= NEED_CONSUME_BELOW)
    {
        return INTERACT_LINE_WELL;
    }

    InteractNeedLevel level = INTERACT_NEED_LEVEL_WANTING;

    if (value[lowest] < INTERACT_NEED_DESPERATE_BELOW)
    {
        level = INTERACT_NEED_LEVEL_DESPERATE;
    }
    else if (value[lowest] < INTERACT_NEED_BAD_BELOW)
    {
        level = INTERACT_NEED_LEVEL_BAD;
    }

    return INTERACT_NEED_LINE[lowest][level];
}

Agent *
interact_find_target(const World *world,
                     Population *population,
                     const Vec3 eye,
                     const Vec3 forward)
{
    f32 nearest = world_cast_ray(world, eye, forward, INTERACT_RANGE);
    Agent *target = NULL;
    const Vec3 end = vec3_add(eye, vec3_scale(INTERACT_RANGE, forward));
    const f32 reach = 1.0f;
    const s32 floor_low = world_get_floor((s32)f32_floor(f32_min(eye.z, end.z) - reach));
    const s32 floor_high = world_get_floor((s32)f32_floor(f32_max(eye.z, end.z) + reach));
    Agent *near[AGENT_CAPACITY];
    s32 near_count = 0;

    for (s32 floor = floor_low; floor <= floor_high; ++floor)
    {
        near_count += actor_grid_find(
            &population->actor_grid,
            &population->agents,
            floor,
            f32_min(eye.x, end.x) - reach,
            f32_min(eye.y, end.y) - reach,
            f32_max(eye.x, end.x) + reach,
            f32_max(eye.y, end.y) + reach,
            near + near_count,
            AGENT_CAPACITY - near_count
        );
    }

    for (s32 index = 0; index < near_count; ++index)
    {
        Agent *agent = near[index];

        const AgentRole type = (AgentRole)agent->role;

        if ((type != AGENT_ROLE_MEMBER && type != AGENT_ROLE_JUDGE && type != AGENT_ROLE_TRADER) ||
            agent->id == population->judge_id)
        {
            continue;
        }

        const f32 distance = ray_hit_box(
            eye,
            forward,
            agent->position,
            agent->collider_radius
        );

        if (
            distance != RAY_MISS &&
            (
                distance < nearest ||
                (
                    distance == nearest &&
                    (target == NULL || agent > target)
                )
            )
        )
        {
            target = agent;
            nearest = distance;
        }
    }

    return target;
}

static const char *
interact_describe_trader(const Population *population,
                         const NationType nation)
{
    const Ship *ship = &population->ship[nation];

    switch ((ShipPhase)ship->phase)
    {
        case SHIP_PHASE_OPEN:
            return ship->ration_stock > 0 || ship->water_stock > 0
                ? INTERACT_LINE_TRADER_OPEN
                : INTERACT_LINE_TRADER_SOLD_OUT;

        case SHIP_PHASE_LOADING:
        case SHIP_PHASE_LEAVING:
            return INTERACT_LINE_TRADER_LEAVING;

        default:
            return INTERACT_LINE_TRADER_COMING;
    }
}

static void
interact_talk(Population *population,
              const Agent *agent,
              const s64 now)
{
    const Agent *judge = agent_list_find(&population->agents, population->judge_id);
    const NationType nation = agent->nation_type;
    const AgentRole type = (AgentRole)agent->role;
    const u8 specialization = agent->specialization;
    const int is_own = judge != NULL && judge->nation_type == nation;

    char speaker[DIALOG_SPEAKER_CAPACITY];
    char nation_name[DIALOG_SPEAKER_CAPACITY];
    const char *name = nation_get_personal_name(nation, agent->name);
    const char *role = (
        type == AGENT_ROLE_JUDGE
        ? "judge"
        : (type == AGENT_ROLE_TRADER ? "trader" : (agent->is_child ? "child" : "agent"))
    );
    const s32 age = life_get_age(population, agent, now);

    SDL_strlcpy(nation_name, NATION_TYPE_NAME[nation], sizeof(nation_name));
    nation_name[0] = (char)SDL_toupper((unsigned char)nation_name[0]);

    if (type == AGENT_ROLE_MEMBER && !agent->is_child && specialization < SPECIALIZATION_COUNT)
    {
        SDL_snprintf(
            speaker,
            sizeof(speaker),
            "%s%s%d, %s %s, %s",
            name != NULL ? name : "",
            name != NULL ? ", " : "",
            (int)age,
            nation_name,
            role,
            SPECIALIZATION_NAME[specialization]
        );
    }
    else
    {
        SDL_snprintf(
            speaker,
            sizeof(speaker),
            "%s%s%d, %s %s",
            name != NULL ? name : "",
            name != NULL ? ", " : "",
            (int)age,
            nation_name,
            role
        );
    }

    if (type == AGENT_ROLE_JUDGE)
    {
        dialog_open(&population->dialog, agent->id, speaker, INTERACT_LINE_OTHER_JUDGE);
        return;
    }

    if (type == AGENT_ROLE_TRADER)
    {
        dialog_open(
            &population->dialog,
            agent->id,
            speaker,
            is_own ? interact_describe_trader(population, nation) : INTERACT_LINE_OTHER_TRADER
        );
        return;
    }

    const char *text = (
        agent->condition == AGENT_CONDITION_ALIVE
        ? INTERACT_LINE_STRANGER
        : INTERACT_LINE_DEAD
    );

    if (
        judge != NULL &&
        judge->nation_type == nation &&
        agent->condition == AGENT_CONDITION_ALIVE
    )
    {
        if (agent_has_needs(agent))
        {
            text = interact_describe_needs(
                agent->food,
                agent->water,
                agent->energy
            );

            if (
                text == INTERACT_LINE_WELL &&
                population->nation_stability[nation] < STABILITY_RESTLESS
            )
            {
                text = INTERACT_LINE_RESTLESS;
            }
            else if (
                text == INTERACT_LINE_WELL &&
                population->nation_devotion[nation] < DEVOTION_FADING
            )
            {
                text = INTERACT_LINE_FADING;
            }

            const char *work = construction_describe_work(population, agent);

            if (text == INTERACT_LINE_WELL && work != NULL)
            {
                text = work;
            }
        }
    }

    dialog_open(&population->dialog, agent->id, speaker, text);
}

void
interact_update(const World *world,
                Population *population,
                const Control *control,
                const Platform *platform,
                const int input_enabled)
{
    Dialog *dialog = &population->dialog;

    if (control->actor_id != population->judge_id)
    {
        dialog_close(dialog);

        return;
    }

    if (input_enabled && platform_button_is_pressed(platform, BUTTON_TYPE_F))
    {
        const Vec3 forward = quaternion_get_forward(control->orientation);
        const Agent *target = interact_find_target(world, population, control->position, forward);

        if (
            target == NULL ||
            (dialog->is_open && dialog->speaker_id == target->id)
        )
        {
            dialog_close(dialog);
        }
        else
        {
            interact_talk(population, target, (s64)clock_get_world_seconds(&world->clock));
        }

        return;
    }

    if (dialog->is_open)
    {
        const Agent *speaker = agent_list_find(&population->agents, dialog->speaker_id);

        if (
            speaker == NULL ||
            vec3_length(vec3_subtract(speaker->position, control->position)) >
            INTERACT_CLOSE_RANGE
        )
        {
            dialog_close(dialog);
        }
    }
}

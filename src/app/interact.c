// ============================================================================
// File:    src/app/interact.c
// Layer:   app
// Purpose: Implementation of the judge's interactions declared in app/interact.h.
// ============================================================================

#include "app/interact.h"

#include <SDL3/SDL_stdinc.h>

#include "app/construction.h"
#include "app/data/constants.h"

// ----------------------------------------------------------------------------
// Enum:    InteractNeed
// Purpose: The needs an agent can talk about. Key of INTERACT_NEED_LINE.
// ----------------------------------------------------------------------------
typedef enum InteractNeed
{
    INTERACT_NEED_FOOD,
    INTERACT_NEED_WATER,
    INTERACT_NEED_ENERGY,
    INTERACT_NEED_COUNT
} InteractNeed;

// ----------------------------------------------------------------------------
// Enum:    InteractNeedLevel
// Purpose: How badly an agent is off for a need. Key of INTERACT_NEED_LINE.
// ----------------------------------------------------------------------------
typedef enum InteractNeedLevel
{
    // Below NEED_CONSUME_BELOW: it would take a ration or a rest if it could.
    INTERACT_NEED_LEVEL_WANTING,
    // Below INTERACT_NEED_BAD_BELOW: it is weakening.
    INTERACT_NEED_LEVEL_BAD,
    // Below INTERACT_NEED_DESPERATE_BELOW: it has almost nothing left.
    INTERACT_NEED_LEVEL_DESPERATE,
    INTERACT_NEED_LEVEL_COUNT
} InteractNeedLevel;

// ----------------------------------------------------------------------------
// Reference: INTERACT_NEED_LINE
// Purpose:   What an agent says to its judge about its most pressing need.
// Key:       InteractNeed, InteractNeedLevel
// Order:     rows in InteractNeed order, columns in InteractNeedLevel order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Reference: interaction lines
// Purpose:   What an agent says when it has no need to speak of, what one of
//            another nation says to a judge that is not its own, and what a body
//            says.
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const char INTERACT_LINE_WELL[] = "I'm well, judge, and nothing troubles me.";
static const char INTERACT_LINE_STRANGER[] = "You are not my judge.";
static const char INTERACT_LINE_DEAD[] = "(There is no answer. They are dead.)";

// Documented in src/app/interact.h.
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

// Documented in src/app/interact.h.
s32
interact_find_target(const World *world,
                     const Population *population,
                     const Vec3 eye,
                     const Vec3 forward)
{
    const ActorTable *actor = &population->actor;

    // Whatever the ray meets, it meets before the first block in its way.
    f32 nearest = world_cast_ray(world, eye, forward, INTERACT_RANGE);
    s32 target = TABLE_ROW_NONE;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] != ACTOR_TYPE_AGENT)
        {
            continue;
        }

        const Vec3 radius = vec3_make(
            actor->collider_radius[AXIS_X][row],
            actor->collider_radius[AXIS_Y][row],
            actor->collider_radius[AXIS_Z][row]
        );

        const f32 distance = ray_hit_box(eye, forward, actor_table_get_position(actor, row), radius);

        if (distance != RAY_MISS && distance <= nearest)
        {
            target = row;
            nearest = distance;
        }
    }

    return target;
}

// ----------------------------------------------------------------------------
// Function: interact_talk
// Purpose:  Opens the dialog with what an agent says to the player's judge: its
//           most pressing need if it is of the judge's nation, a refusal if not,
//           and nothing at all if it is dead.
// Params:   population - population database
//           row        - row of the agent in the actor table
// Returns:  nothing
// Reads:    population.judge_id, population.need, actor.nation_type,
//           actor.specialization, NATION_TYPE_NAME, SPECIALIZATION_NAME
// Writes:   population.dialog
// ----------------------------------------------------------------------------
static void
interact_talk(Population *population,
              const s32 row)
{
    const ActorTable *actor = &population->actor;
    const NeedTable *need = &population->need;
    const s32 judge_row = actor_table_find_row(actor, population->judge_id);
    const NationType nation = actor->nation_type[row];
    const u8 specialization = actor->specialization[row];

    char speaker[DIALOG_SPEAKER_CAPACITY];

    if (specialization < SPECIALIZATION_COUNT)
    {
        SDL_snprintf(speaker, sizeof(speaker), "%s agent, %s", NATION_TYPE_NAME[nation], SPECIALIZATION_NAME[specialization]);
    }
    else
    {
        SDL_snprintf(speaker, sizeof(speaker), "%s agent", NATION_TYPE_NAME[nation]);
    }

    speaker[0] = (char)SDL_toupper((unsigned char)speaker[0]);

    const char *text = actor->condition[row] == ACTOR_CONDITION_ALIVE ? INTERACT_LINE_STRANGER : INTERACT_LINE_DEAD;

    if (judge_row != TABLE_ROW_NONE && actor->nation_type[judge_row] == nation && actor->condition[row] == ACTOR_CONDITION_ALIVE)
    {
        const s32 need_row = need_table_find_row(need, actor->actor_id[row]);

        if (need_row != TABLE_ROW_NONE)
        {
            text = interact_describe_needs(need->food[need_row], need->water[need_row], need->energy[need_row]);

            // With nothing troubling it, an agent speaks of the work in its hands.
            const char *work = construction_describe_work(population, actor->actor_id[row]);

            if (text == INTERACT_LINE_WELL && work != NULL)
            {
                text = work;
            }
        }
    }

    dialog_open(&population->dialog, actor->actor_id[row], speaker, text);
}

// Documented in src/app/interact.h.
void
interact_update(const World *world,
                Population *population,
                const Control *control,
                const Platform *platform,
                const int input_enabled)
{
    Dialog *dialog = &population->dialog;
    const ActorTable *actor = &population->actor;

    if (control->actor_id != population->judge_id)
    {
        dialog_close(dialog);

        return;
    }

    if (input_enabled && platform_button_is_pressed(platform, BUTTON_TYPE_F))
    {
        const Vec3 forward = quaternion_get_forward(control->orientation);
        const s32 target = interact_find_target(world, population, control->position, forward);

        if (target == TABLE_ROW_NONE || (dialog->is_open && dialog->speaker_id == actor->actor_id[target]))
        {
            dialog_close(dialog);
        }
        else
        {
            interact_talk(population, target);
        }

        return;
    }

    if (dialog->is_open)
    {
        const s32 speaker_row = actor_table_find_row(actor, dialog->speaker_id);

        if (speaker_row == TABLE_ROW_NONE ||
            vec3_length(vec3_subtract(actor_table_get_position(actor, speaker_row), control->position)) > INTERACT_CLOSE_RANGE)
        {
            dialog_close(dialog);
        }
    }
}

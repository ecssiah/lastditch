// ============================================================================
// File:    src/app/interact.c
// Layer:   app
// Purpose: Implementation of the judge's interactions declared in app/interact.h.
// ============================================================================

#include "app/interact.h"

#include <SDL3/SDL_stdinc.h>

#include "app/construction.h"
#include "app/life.h"
#include "app/constants.h"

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
// Purpose:   What an agent says when it has no need to speak of, when its own needs
//            are met but its people are restless or its faith fading, what one of
//            another nation says to a judge that is not its own, what a body says,
//            what another nation's judge and trader say, and what the judge's own
//            trader says as its ship comes, opens, sells out and goes.
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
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
    // Only those in the squares about the ray, widened by the most an actor reaches
    // from its middle, can be met.
    const Vec3 end = vec3_add(eye, vec3_scale(INTERACT_RANGE, forward));
    const f32 reach = 1.0f;
    const s32 floor_low = world_get_floor((s32)f32_floor(f32_min(eye.z, end.z) - reach));
    const s32 floor_high = world_get_floor((s32)f32_floor(f32_max(eye.z, end.z) + reach));
    s32 near[ACTOR_CAPACITY];
    s32 near_count = 0;

    for (s32 floor = floor_low; floor <= floor_high; ++floor)
    {
        near_count += actor_grid_find(
            &population->actor_grid,
            floor,
            f32_min(eye.x, end.x) - reach,
            f32_min(eye.y, end.y) - reach,
            f32_max(eye.x, end.x) + reach,
            f32_max(eye.y, end.y) + reach,
            near + near_count,
            ACTOR_CAPACITY - near_count
        );
    }

    for (s32 index = 0; index < near_count; ++index)
    {
        const s32 row = near[index];

        // An actor added since the index was built is not yet in it, and one removed
        // has left it before any search.
        if (row >= actor->row_count)
        {
            continue;
        }

        // Agents, judges and traders can be talked to; raiders cannot, and nor can the
        // judge the player is, whose eyes the ray starts from.
        const ActorType type = (ActorType)actor->actor_type[row];

        if ((type != ACTOR_TYPE_AGENT && type != ACTOR_TYPE_JUDGE && type != ACTOR_TYPE_TRADER) ||
            actor->actor_id[row] == population->judge_id)
        {
            continue;
        }

        const Vec3 radius = vec3_make(
            actor->collider_radius[AXIS_X][row],
            actor->collider_radius[AXIS_Y][row],
            actor->collider_radius[AXIS_Z][row]
        );

        const f32 distance = ray_hit_box(
            eye,
            forward,
            actor_table_get_position(actor, row),
            radius
        );

        // The nearest is met, and of those as near, the last in the table.
        if (
            distance != RAY_MISS &&
            (
                distance < nearest ||
                (
                    distance == nearest &&
                    (target == TABLE_ROW_NONE || row > target)
                )
            )
        )
        {
            target = row;
            nearest = distance;
        }
    }

    return target;
}

// ----------------------------------------------------------------------------
// Function: interact_describe_trader
// Purpose:  Finds what a nation's trader says to its own judge, by where its ship
//           is in its round: open for trade soon while it comes in and walks out,
//           what it trades while open, that it has sold out once it has, and that it
//           is done while it walks back aboard and leaves.
// Params:   population - population database
//           nation     - nation of the trader
// Returns:  The sentence; a compiled in string.
// Reads:    population.ship
// Writes:   nothing
// ----------------------------------------------------------------------------
static const char *
interact_describe_trader(const Population *population,
                         const NationType nation)
{
    const ShipTable *ship = &population->ship;

    switch ((ShipPhase)ship->phase[nation])
    {
        case SHIP_PHASE_OPEN:
            return ship->ration_stock[nation] > 0 || ship->water_stock[nation] > 0
                ? INTERACT_LINE_TRADER_OPEN
                : INTERACT_LINE_TRADER_SOLD_OUT;

        case SHIP_PHASE_LOADING:
        case SHIP_PHASE_LEAVING:
            return INTERACT_LINE_TRADER_LEAVING;

        default:
            return INTERACT_LINE_TRADER_COMING;
    }
}

// ----------------------------------------------------------------------------
// Function: interact_talk
// Purpose:  Opens the dialog, under the actor's name, age and what it is, with what it
//           says to the player's judge. An agent of the judge's nation speaks of its
//           most pressing need, or, well itself, of its people's unrest or fading
//           faith, or of the work in its hands; one of another nation refuses. The
//           judge's own trader speaks of trade; another nation's trader and judge
//           say they keep to their own. A body says nothing at all.
// Params:   population - population database
//           row        - row of the actor in the actor table
//           now        - world time, in seconds since the world began, for its age
// Returns:  nothing
// Reads:    population.judge_id, population.need, population.nation_stability,
//           population.nation_devotion, population.ship, actor.actor_type,
//           actor.birth_seconds, actor.is_child,
//           actor.nation_type, actor.specialization, actor.name,
//           NATION_PERSONAL_NAME, NATION_TYPE_NAME, SPECIALIZATION_NAME
// Writes:   population.dialog
// ----------------------------------------------------------------------------
static void
interact_talk(Population *population,
              const s32 row,
              const s64 now)
{
    const ActorTable *actor = &population->actor;
    const NeedTable *need = &population->need;
    const s32 judge_row = actor_table_find_row(actor, population->judge_id);
    const NationType nation = actor->nation_type[row];
    const ActorType type = (ActorType)actor->actor_type[row];
    const u8 specialization = actor->specialization[row];
    const int is_own = judge_row != TABLE_ROW_NONE && actor->nation_type[judge_row] == nation;

    char speaker[DIALOG_SPEAKER_CAPACITY];
    char nation_name[DIALOG_SPEAKER_CAPACITY];
    const char *name = nation_get_personal_name(nation, actor->name[row]);
    const char *role = (
        type == ACTOR_TYPE_JUDGE
        ? "judge"
        : (type == ACTOR_TYPE_TRADER ? "trader" : (actor->is_child[row] ? "child" : "agent"))
    );
    const s32 age = life_get_age(population, row, now);

    SDL_strlcpy(nation_name, NATION_TYPE_NAME[nation], sizeof(nation_name));
    nation_name[0] = (char)SDL_toupper((unsigned char)nation_name[0]);

    // The name and age first, then what it is: "Vsevolod, 24, Bear agent, Economic",
    // or "Kurush, 37, Lion trader". An agent's calling follows; a trader's is in its
    // title, and a child has none.
    if (type == ACTOR_TYPE_AGENT && !actor->is_child[row] && specialization < SPECIALIZATION_COUNT)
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

    if (type == ACTOR_TYPE_JUDGE)
    {
        dialog_open(&population->dialog, actor->actor_id[row], speaker, INTERACT_LINE_OTHER_JUDGE);
        return;
    }

    if (type == ACTOR_TYPE_TRADER)
    {
        dialog_open(
            &population->dialog,
            actor->actor_id[row],
            speaker,
            is_own ? interact_describe_trader(population, nation) : INTERACT_LINE_OTHER_TRADER
        );
        return;
    }

    const char *text = (
        actor->condition[row] == ACTOR_CONDITION_ALIVE
        ? INTERACT_LINE_STRANGER
        : INTERACT_LINE_DEAD
    );

    if (
        judge_row != TABLE_ROW_NONE &&
        actor->nation_type[judge_row] == nation &&
        actor->condition[row] == ACTOR_CONDITION_ALIVE
    )
    {
        const s32 need_row = need_table_find_row(need, actor->actor_id[row]);

        if (need_row != TABLE_ROW_NONE)
        {
            text = interact_describe_needs(
                need->food[need_row],
                need->water[need_row],
                need->energy[need_row]
            );

            // Well itself, an agent speaks of what troubles its people: unrest first,
            // then fading faith. This is how its judge learns of either.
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

        if (
            target == TABLE_ROW_NONE ||
            (dialog->is_open && dialog->speaker_id == actor->actor_id[target])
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
        const s32 speaker_row = actor_table_find_row(actor, dialog->speaker_id);

        if (
            speaker_row == TABLE_ROW_NONE ||
            vec3_length(
                vec3_subtract(actor_table_get_position(actor, speaker_row), control->position)
            ) > INTERACT_CLOSE_RANGE
        )
        {
            dialog_close(dialog);
        }
    }
}

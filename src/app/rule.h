// ============================================================================
// File:    src/app/rule.h
// Layer:   app
// Purpose: The ruling system. A judge rules only its own nation, and its rules shape
//          how agents go about their own lives (app/survival.h); none of them tells
//          an agent what to do. The first rule is the judge's focus, its aim as a
//          ruler: expansion, devotion or stability. A judge also sets the split of
//          its agents' callings.
// ============================================================================

#ifndef APP_RULE_H
#define APP_RULE_H

#include "app/agent.h"
#include "app/nation.h"

#include "core/types.h"

struct World;
struct Population;

// A judge's aim as a ruler. It is the key of FOCUS_TABLE and the domain of Population.nation_focus.
typedef enum FocusType
{
    // Growth: agents work harder and longer, keep a bigger reserve and build beyond a
    // shelter, on a lean store. It wears down the tribe's devotion and stability.
    FOCUS_EXPANSION,
    // Faith: agents worship at the temple, the religious first and the rest once there
    // is nothing to build. Devotion grows, at the cost of building and of the shocks
    // religious reform brings to stability.
    FOCUS_DEVOTION,
    // Order: agents rest well and keep a full store, build no more than a shelter, and
    // the religious keep devotion steady. Stability grows, at the cost of expansion.
    FOCUS_STABILITY,
    // Number of focuses.
    FOCUS_COUNT
} FocusType;

// A row of FOCUS_TABLE: the levers a focus sets for a nation's agents, and what it does to the
// nation's stability and devotion.
typedef struct FocusRecord
{
    // Name shown to the player.
    const char *name;

    // Rest below which an agent stops what it is doing and goes home to rest.
    f32 rest_below;

    // Rest an agent waits for at home before it goes back to work.
    f32 rest_until;

    // Rations, and as many water, per agent an economic agent wants in store.
    s32 stock_per_agent;

    // Components per agent the tribe wants in credit, piles and hands; its agents
    // scavenge while it has less.
    s32 reserve_per_agent;

    // Projects, rooms and hallways, the tribe builds: Population.nation_structure_limit.
    s32 structure_limit;

    // Devotion the tribe's agents worship toward: they worship only while the
    // tribe's devotion is below it.
    f32 devotion_aim;

    // Non-zero when every agent with nothing to build worships, not only the
    // religious.
    int everyone_worships;

    // Shift the focus itself brings to the stability the tribe settles at.
    f32 stability_shift;

    // Change in the tribe's devotion per minute that the focus itself brings.
    f32 devotion_per_minute;

    // Children a woman of the tribe has over her fertile years, on average, while she
    // is well: about 2.1 replaces the tribe, more grows it.
    f32 births_per_woman;

    // Agents of each specialization a judge ruling by itself aims for, out of
    // INITIAL_POPULATION_SIZE.
    s32 specialization_count[SPECIALIZATION_COUNT];
} FocusRecord;

extern const FocusRecord FOCUS_TABLE[FOCUS_COUNT];

void rule_set_focus(struct Population *population,
                    NationType nation,
                    FocusType focus);

void rule_follow_focus(struct World *world,
                       struct Population *population,
                       NationType nation);

s32 rule_count_specialization(const struct Population *population,
                              NationType nation,
                              SpecializationType specialization);

int rule_add_specialization(struct World *world,
                            struct Population *population,
                            NationType nation,
                            SpecializationType specialization);

int rule_remove_specialization(struct World *world,
                               struct Population *population,
                               NationType nation,
                               SpecializationType specialization);

NationType rule_get_judge_nation(const struct Population *population);

#endif

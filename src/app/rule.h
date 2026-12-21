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

#include "app/actor.h"
#include "app/nation.h"

#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Enum:    FocusType
// Purpose: Key of FOCUS_TABLE and domain of Population.nation_focus: a judge's aim
//          as a ruler.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Record:  FocusRecord
// Purpose: Row type of FOCUS_TABLE: the levers a focus sets for a nation's agents,
//          and what it does to the nation's stability and devotion.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Reference: FOCUS_TABLE
// Purpose:   What each focus means. Adding a focus is adding a row.
// Key:       FocusType
// Order:     rows in FocusType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const FocusRecord FOCUS_TABLE[FOCUS_COUNT];

// ----------------------------------------------------------------------------
// Function: rule_set_focus
// Purpose:  Gives a nation a focus and sets the levers that follow from it. A change
//           of focus is a shock: the nation loses FOCUS_CHANGE_SHOCK of its stability.
//           Giving the focus the nation already has does nothing.
// Params:   population - population database
//           nation     - nation to rule
//           focus      - focus to give
// Returns:  nothing
// Reads:    FOCUS_TABLE
// Writes:   population.nation_focus, population.nation_structure_limit,
//           population.nation_stability
// ----------------------------------------------------------------------------
void rule_set_focus(struct Population *population,
                    NationType nation,
                    FocusType focus);

// ----------------------------------------------------------------------------
// Function: rule_follow_focus
// Purpose:  Moves a nation's split of callings one agent toward the split its focus
//           aims for, as its agents spread themselves across the callings: one agent of a calling it has too
//           many of becomes unassigned, or an unassigned one takes a calling it has
//           too few of.
// Params:   world      - the world the agents act in
//           population - population database
//           nation     - nation to rule
// Returns:  nothing
// Reads:    population.nation_focus, FOCUS_TABLE, actor.specialization
// Writes:   see rule_add_specialization and rule_remove_specialization
// ----------------------------------------------------------------------------
void rule_follow_focus(struct World *world,
                       struct Population *population,
                       NationType nation);

// ----------------------------------------------------------------------------
// Function: rule_count_specialization
// Purpose:  Counts a nation's grown agents with a specialization; children are none.
// Params:   population     - population database
//           nation         - nation to count
//           specialization - specialization to count, or SPECIALIZATION_NONE
// Returns:  The number of agents.
// Reads:    population.tasks, actor.nation_type, actor.specialization
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 rule_count_specialization(const struct Population *population,
                              NationType nation,
                              SpecializationType specialization);

// ----------------------------------------------------------------------------
// Function: rule_add_specialization
// Purpose:  Gives one of a nation's unassigned grown agents a specialization; a child
//           is never given one. An agent
//           dealing with the trader that changes its calling gives up its place in
//           line and decides again what to do.
// Params:   world          - the world the agents act in
//           population     - population database
//           nation         - nation to rule
//           specialization - specialization to give
// Returns:  false, changing nothing, when no agent is unassigned.
// Reads:    population.tasks, actor.nation_type, actor.specialization,
//           actor.activity
// Writes:   actor.specialization and the agent's hat; see task_interrupt
// ----------------------------------------------------------------------------
int rule_add_specialization(struct World *world,
                            struct Population *population,
                            NationType nation,
                            SpecializationType specialization);

// ----------------------------------------------------------------------------
// Function: rule_remove_specialization
// Purpose:  Takes a specialization from one of a nation's agents, leaving it
//           unassigned, with the same effect on an agent dealing with the trader as
//           above.
// Params:   world          - the world the agents act in
//           population     - population database
//           nation         - nation to rule
//           specialization - specialization to take
// Returns:  false, changing nothing, when no agent has it.
// Reads:    population.tasks, actor.nation_type, actor.specialization,
//           actor.activity
// Writes:   actor.specialization and the agent's hat; see task_interrupt
// ----------------------------------------------------------------------------
int rule_remove_specialization(struct World *world,
                               struct Population *population,
                               NationType nation,
                               SpecializationType specialization);

// ----------------------------------------------------------------------------
// Function: rule_get_judge_nation
// Purpose:  Finds the nation the player's judge rules: its own.
// Params:   population - population database
// Returns:  The nation of the judge.
// Reads:    population.judge_id, actor.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
NationType rule_get_judge_nation(const struct Population *population);

#endif

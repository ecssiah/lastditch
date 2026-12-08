// ============================================================================
// File:    src/app/population.h
// Layer:   app
// Purpose: The population database (actors, their tasks and routes) and
//          the pass that spawns the initial population.
// ============================================================================

#ifndef APP_POPULATION_H
#define APP_POPULATION_H

#include "app/data/actor.h"
#include "app/data/task.h"
#include "app/data/constants.h"
#include "app/data/item.h"
#include "app/data/message.h"
#include "app/data/nation.h"
#include "app/data/need.h"
#include "app/data/path.h"
#include "app/data/ship.h"
#include "core/random.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// State:   Population
// Purpose: The population database: every table that describes the actors,
//          plus the random stream that spawning and behavior draw from.
// ----------------------------------------------------------------------------
typedef struct Population
{
    Random random;                  // Random stream of the population, seeded with POPULATION_SEED.
    // [FK -> ActorTable.actor_id] The judge the player embodies; TABLE_KEY_NONE
    // before population_init.
    s32 judge_id;
    ActorTable actor;               // Every actor.
    TaskTable tasks;                // What each actor that steers itself is doing and means to do.
    PathTable path;                 // The route of each actor that steers itself.
    // The items each agent carries.
    InventoryTable inventory;
    // The items each actor wears.
    EquipmentTable equipment;
    NavigationSearch search;        // Scratch storage of the path searches.
    u8 nation_rule[NATION_TYPE_COUNT];  // RuleType each nation is under, keyed by NationType.
    // How fed, watered and rested each agent is.
    NeedTable need;
    // The trading ship of each nation.
    ShipTable ship;
    // What the game has told the player lately.
    MessageTable message;
    // Parameter of the Scavenge rule: the lowest floor each nation's agents go to.
    s32 nation_scavenge_floor[NATION_TYPE_COUNT];
    // Rations in each nation's storage block.
    s32 nation_rations[NATION_TYPE_COUNT];
    // Water in each nation's storage block.
    s32 nation_water[NATION_TYPE_COUNT];
    // Components each nation has credited with its trader and not yet spent.
    s32 nation_components[NATION_TYPE_COUNT];
    // [derived] Components in each nation's stash piles, as judge_update last counted.
    s32 nation_pile_value[NATION_TYPE_COUNT];
    // Non-zero for each nation whose judge decides for itself: all but the player's.
    u8 nation_judge_is_ai[NATION_TYPE_COUNT];
    // Simulation steps each judge has let its current rule stand.
    s32 judge_rule_steps[NATION_TYPE_COUNT];
    // What each nation's piles were worth when its current scavenging shift began.
    s32 judge_shift_wealth[NATION_TYPE_COUNT];
} Population;

// ----------------------------------------------------------------------------
// Function: population_init
// Purpose:  Spawns the initial population: the player's judge, then
//           INITIAL_POPULATION_SIZE agents around each nation's home, in
//           NATION_SPAWN_ORDER order, then the other nations' judges. Sets up each
//           nation's ship, its agents' split, its store and its lowest floor.
// Params:   population - population to fill; must be zero-initialised
// Returns:  nothing
// Reads:    NATION_SPAWN_ORDER, NATION_DIRECTION, NATION_TYPE_NAME,
//           JUDGE_TEMPERAMENT_TABLE
// Writes:   population: actor, tasks, path, inventory, equipment, need, ship,
//           judge_id, random, and every per-nation column
// Notes:    Deterministic: the result depends only on POPULATION_SEED.
// ----------------------------------------------------------------------------
void population_init(Population *population);

// ----------------------------------------------------------------------------
// Function: population_quit
// Purpose:  Releases every table of the population.
// Params:   population - population to release
// Returns:  nothing
// Reads:    population
// Writes:   population
// ----------------------------------------------------------------------------
void population_quit(Population *population);

#endif

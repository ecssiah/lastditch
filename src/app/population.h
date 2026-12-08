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
#include "app/data/nation.h"
#include "app/data/path.h"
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
} Population;

// ----------------------------------------------------------------------------
// Function: population_init
// Purpose:  Spawns the initial population: the player's judge, then
//           INITIAL_POPULATION_SIZE agents around each nation's home, in
//           NATION_SPAWN_ORDER order.
// Params:   population - population to fill; must be zero-initialised
// Returns:  nothing
// Reads:    NATION_SPAWN_ORDER, NATION_DIRECTION, NATION_TYPE_NAME
// Writes:   population: actor, tasks, path, inventory, equipment, judge_id,
//           random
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

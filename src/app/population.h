// ============================================================================
// File:    src/app/population.h
// Layer:   app
// Purpose: The population database (actors, their tasks and routes) and
//          the pass that spawns the initial population.
// ============================================================================

#ifndef APP_POPULATION_H
#define APP_POPULATION_H

#include "app/actor.h"
#include "app/actor_grid.h"
#include "app/combat.h"
#include "app/constants.h"
#include "app/construction.h"
#include "app/dialog.h"
#include "app/item.h"
#include "app/message.h"
#include "app/nation.h"
#include "app/navigation.h"
#include "app/need.h"
#include "app/raider.h"
#include "app/task.h"
#include "app/trade.h"

#include "core/memory.h"
#include "core/random.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// State:   Population
// Purpose: The population database: every table that describes the actors,
//          plus the random stream that spawning and behavior draw from.
// ----------------------------------------------------------------------------
typedef struct Population
{
    // The one block every table of the population takes its storage from.
    MemoryArena memory;

    // Random stream of the population, seeded with POPULATION_SEED.
    Random random;

    // [FK -> ActorTable.actor_id] The judge the player embodies; TABLE_KEY_NONE
    // until the player chooses a tribe.
    s32 judge_id;

    // Every actor.
    ActorTable actor;

    // Where the actors are, by floor and square, for searches near a place; rebuilt
    // by the systems that search, as they begin.
    ActorGridIndex actor_grid;

    // What each actor that steers itself is doing and means to do.
    TaskTable tasks;

    // The route of each actor that steers itself.
    PathTable path;

    // The items each agent carries.
    InventoryTable inventory;

    // The items each actor wears.
    EquipmentTable equipment;

    // Scratch storage of the path searches.
    NavigationSearch search;

    // How fed, watered and rested each agent is.
    NeedTable need;

    // The trading ship of each nation.
    ShipTable ship;

    // What the game has told the player lately.
    MessageTable message;

    // What an actor last said to the player's judge, while the conversation lasts.
    Dialog dialog;

    // Lowest floor each nation's agents go down to when they scavenge.
    s32 nation_scavenge_floor[NATION_TYPE_COUNT];

    // Most projects, rooms and hallways, each nation's agents put up; they start no new
    // one once their nation has this many. Set by the nation's focus.
    s32 nation_structure_limit[NATION_TYPE_COUNT];

    // FocusType of each nation's judge: its aim as a ruler.
    u8 nation_focus[NATION_TYPE_COUNT];

    // How settled each nation is, from 0.0 to 1.0; below STABILITY_UNREST its agents
    // are in unrest.
    f32 nation_stability[NATION_TYPE_COUNT];

    // How devout each nation is, from 0.0 to 1.0.
    f32 nation_devotion[NATION_TYPE_COUNT];

    // Simulation steps each nation waits, having found nowhere left to build, before it
    // looks again; 0 when it is ready to build.
    s32 nation_construction_wait[NATION_TYPE_COUNT];

    // Rations in each nation's storage block.
    s32 nation_rations[NATION_TYPE_COUNT];

    // Water in each nation's storage block.
    s32 nation_water[NATION_TYPE_COUNT];

    // Metal plating each nation has recovered and not yet used.
    s32 nation_plating[NATION_TYPE_COUNT];

    // Server blocks worked into each nation's plating station so far, while it is raised.
    s32 nation_station_parts[NATION_TYPE_COUNT];

    // Block each nation sets into what it builds now: the generation of its insignia in
    // use, kept up to date by whoever gives it a new design.
    BlockType nation_insignia_block[NATION_TYPE_COUNT];

    // Block each nation sets at the corners of the rooms it builds now: the generation
    // of its corner post in use.
    BlockType nation_corner_post_block[NATION_TYPE_COUNT];

    // The buildings each nation has planned.
    StructureTable structure;

    // The vertical slices those buildings are made of.
    StructureSliceTable structure_slice;

    // [derived] Where the projects stand, for the searches near a place.
    StructureGridIndex structure_grid;

    // Components each nation has credited with its trader and not yet spent.
    s32 nation_components[NATION_TYPE_COUNT];

    // [derived] Components in each nation's stash piles, as judge_update last counted.
    s32 nation_pile_value[NATION_TYPE_COUNT];

    // [derived] Components in the server blocks each nation's agents hold, as
    // judge_update last counted.
    s32 nation_held_value[NATION_TYPE_COUNT];

    // [derived] Non-zero for each nation whose yard has no spot left to start a new
    // pile on, as judge_update last looked.
    u8 nation_yard_is_full[NATION_TYPE_COUNT];

    // [derived] Living agents of each nation, as judge_update last counted.
    s32 nation_agent_count[NATION_TYPE_COUNT];

    // Non-zero for each nation whose judge decides for itself: all but the player's.
    u8 nation_judge_is_ai[NATION_TYPE_COUNT];

    // Random stream of the raiders' arrivals and of every shot fired, seeded with
    // HOSTILE_SEED.
    Random hostile_random;

    // Random stream of births and of deaths of old age, seeded with LIFE_SEED.
    Random life_random;

    // The projectiles in flight.
    ProjectileTable projectile;

    // The hoverbikes bringing raiders in.
    HoverbikeTable hoverbike;

    // Simulation steps the fighting has run, which staggers the fighters' looks around.
    s32 combat_step;

    // Simulation steps until the next raider is sent for.
    s32 raider_arrival_wait;

    // Non-zero once the tower's floors have been given their first raiders.
    u8 raiders_are_placed;

    // Non-zero while raiders come to the tower at all. Set by population_init; a test
    // about something else may clear it before the first step.
    u8 raiders_are_enabled;
} Population;

// ----------------------------------------------------------------------------
// Reference: SPECIALIZATION_HAT
// Purpose:   What an agent of each class wears on its head, so that its class can
//            be seen: a cap for a soldier, a merchant's cap for a dealer, a wrap for
//            one of the faith.
// Key:       SpecializationType
// Order:     rows in SpecializationType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const ItemType SPECIALIZATION_HAT[SPECIALIZATION_COUNT];

// ----------------------------------------------------------------------------
// Function: population_set_specialization
// Purpose:  Gives an agent a class, or takes its class away, and changes its hat to
//           match: the hat of its old class comes off, and that of its new one, if
//           it has one, goes on. Every change of class goes through here, so an
//           agent always wears the hat of its class. A new soldier with its hands
//           free is issued a firearm, and one who leaves the Military hands it back.
// Params:   population     - population database
//           actor_row      - row of the agent in the actor table
//           specialization - its new class, or SPECIALIZATION_NONE
// Returns:  nothing
// Reads:    SPECIALIZATION_HAT, actor.actor_id
// Writes:   actor.specialization, population.equipment
// Notes:    Only what is worn on the head as a class hat is taken off, so a judge's
//           crown is never lost this way.
// ----------------------------------------------------------------------------
void population_set_specialization(Population *population,
                                   s32 actor_row,
                                   SpecializationType specialization);

// ----------------------------------------------------------------------------
// Function: population_has_room_for_actor
// Purpose:  Tells whether one more actor fits: the actor table, and every table
//           keyed by actor_id with it, hold ACTOR_CAPACITY rows.
// Params:   population - population database
// Returns:  true when there is room.
// Reads:    actor.row_count, actor.row_capacity
// Writes:   nothing
// ----------------------------------------------------------------------------
int population_has_room_for_actor(const Population *population);

// ----------------------------------------------------------------------------
// Function: population_remove_actor
// Purpose:  Takes an actor out of the population altogether, as when a raider
//           leaves the tower: its rows go from the actor table and from every table
//           keyed by actor_id, so that its room is free for another. Whatever still
//           names it, an enemy's target or a projectile's shooter, finds no one.
// Params:   population - population database
//           actor_id   - the actor
// Returns:  nothing
// Reads:    the actor_id columns of the tables
// Writes:   population.actor, population.tasks, population.path,
//           population.inventory, population.equipment, population.need
// ----------------------------------------------------------------------------
void population_remove_actor(Population *population,
                             s32 actor_id);

// ----------------------------------------------------------------------------
// Function: population_assign_gender
// Purpose:  Gives an actor its gender, keeping each nation's living people about
//           half men and half women: it is whichever its nation has fewer of, and
//           when the two are even, a draw from a stream of its own, seeded with
//           GENDER_SEED and the actor's key, so that it shifts no other draw. An
//           actor of no nation is a draw alone.
// Params:   population - population database
//           row        - row of the actor in the actor table
// Returns:  nothing
// Reads:    actor.actor_id, actor.nation_type, actor.condition, actor.gender
// Writes:   actor.gender
// ----------------------------------------------------------------------------
void population_assign_gender(Population *population,
                              s32 row);

// ----------------------------------------------------------------------------
// Function: population_name_actor
// Purpose:  Gives an actor of a nation a name of its gender from its nation's list:
//           from a place in the list drawn from a stream of its own, seeded with
//           NAME_SEED and the actor's key, so that naming shifts no other draw and
//           an actor keeps its name however many others there are, the first name
//           on from there of its gender that no living actor of its nation has. An
//           actor of no nation keeps ACTOR_NAME_NONE. Its gender is given first.
// Params:   population - population database
//           row        - row of the actor in the actor table
// Returns:  nothing
// Reads:    actor.actor_id, actor.nation_type, actor.condition, actor.gender,
//           actor.name, NATION_PERSONAL_NAME_COUNT, NATION_PERSONAL_NAME_GENDER
// Writes:   actor.name
// ----------------------------------------------------------------------------
void population_name_actor(Population *population,
                           s32 row);

// ----------------------------------------------------------------------------
// Function: population_spawn_agent
// Purpose:  Adds an agent of a nation, a man or a woman as keeps its nation about
//           even, named from its nation's list, with no class yet and wearing a
//           personal shield, and gives it the rows every agent has.
// Params:   population  - population database
//           nation_type - nation of the agent
//           position    - center of its collider, in world space
//           yaw         - its heading, in degrees
// Returns:  The row of the agent in the actor table.
// Reads:    population.actor.id_sequence
// Writes:   population.actor, population.tasks, population.path,
//           population.inventory, population.equipment, population.need
// ----------------------------------------------------------------------------
s32 population_spawn_agent(Population *population,
                           NationType nation_type,
                           Vec3 position,
                           f32 yaw);

// ----------------------------------------------------------------------------
// Function: population_init_tables
// Purpose:  Takes the population's one block of POPULATION_MEMORY_BYTES and sets up
//           every table of the population from it, empty, each with the room it
//           will ever need. population_init starts with it; a test that puts its
//           own actors in place calls it alone.
// Params:   population - population to set up; must be zero-initialised
// Returns:  nothing
// Reads:    nothing
// Writes:   population.memory and every table of the population
// ----------------------------------------------------------------------------
void population_init_tables(Population *population);

// ----------------------------------------------------------------------------
// Function: population_init
// Purpose:  Spawns the initial population: INITIAL_POPULATION_SIZE agents around
//           each nation's home, in NATION_SPAWN_ORDER order, then every nation's
//           judge at its home, everyone in a personal shield. Every judge rules for
//           itself, and judge_id is TABLE_KEY_NONE, until the player chooses a tribe
//           with population_choose_nation. Sets up each nation's ship, its agents' split, each with
//           the hat of its class and every soldier with a firearm, its store, its
//           lowest floor, its judge's first focus and the projects that lets it build,
//           its stability and devotion, and its count of agents. Everyone is given an
//           age at the start: agents in their twenties, judges in their early forties
//           (life_init_age).
//           The raiders come with the first simulation step; see
//           raider_update.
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
// Function: population_is_deciding
// Purpose:  Tests whether a step is one of an actor's decision steps: every
//           DECISION_STEPS, on a step set by its key, so that the actors' decisions
//           are spread evenly across the steps.
// Params:   step     - the simulation step, as world.clock counts it
//           actor_id - key of the actor
// Returns:  true when the actor decides on this step.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
int population_is_deciding(u64 step,
                           s32 actor_id);

// ----------------------------------------------------------------------------
// Function: population_choose_nation
// Purpose:  Gives the player a tribe: its judge becomes the one the player embodies
//           and stops ruling for itself, and its agents start scavenging from the
//           floor a player's tribe starts at.
// Params:   population - population whose judges are in place
//           nation     - the tribe chosen
// Returns:  nothing
// Reads:    actor.actor_type, actor.nation_type
// Writes:   population.judge_id, population.nation_judge_is_ai,
//           population.nation_scavenge_floor
// ----------------------------------------------------------------------------
void population_choose_nation(Population *population,
                              NationType nation);

// ----------------------------------------------------------------------------
// Function: population_quit
// Purpose:  Releases every table of the population, returning its block.
// Params:   population - population to release
// Returns:  nothing
// Reads:    population
// Writes:   population
// ----------------------------------------------------------------------------
void population_quit(Population *population);

#endif

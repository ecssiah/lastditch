// ============================================================================
// File:    src/app/population.h
// Layer:   app
// Purpose: The population database (the agents with their tasks and routes) and
//          the pass that spawns the initial population.
// ============================================================================

#ifndef APP_POPULATION_H
#define APP_POPULATION_H

#include "app/agent.h"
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

// The population database: the agents and every other table that describes the people, plus the
// random stream that spawning and behavior draw from.
typedef struct Population
{
    // The one block every table of the population takes its storage from.
    MemoryArena memory;

    // Random stream of the population, seeded with POPULATION_SEED.
    Random random;

    // [FK -> Agent.id] The judge the player embodies; AGENT_ID_NONE until the player chooses a
    // tribe.
    s32 judge_id;

    // Every agent.
    AgentList agents;

    // Where the agents are, by floor and square, for searches near a place; rebuilt
    // by the systems that search, as they begin.
    ActorGridIndex actor_grid;

    // Scratch storage of the path searches.
    NavigationSearch search;

    // The trading ship of each nation, in NationType order.
    Ship ship[NATION_TYPE_COUNT];

    // What the game has told the player lately.
    MessageLog message;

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

    // The buildings each nation has planned, and the vertical slices they are made of.
    StructureList structures;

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
    Projectile projectile[PROJECTILE_CAPACITY];

    // The hoverbikes bringing raiders in.
    Hoverbike hoverbike[HOVERBIKE_CAPACITY];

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

extern const ItemType SPECIALIZATION_HAT[SPECIALIZATION_COUNT];

void population_set_specialization(Population *population,
                                   Agent *agent,
                                   SpecializationType specialization);

int population_has_room_for_actor(const Population *population);

void population_remove_actor(Population *population,
                             s32 actor_id);

void population_assign_gender(Population *population,
                              Agent *agent);

void population_name_actor(Population *population,
                           Agent *agent);

Agent *population_spawn_agent(Population *population,
                              NationType nation_type,
                              Vec3 position,
                              f32 yaw);

void population_init_tables(Population *population);

void population_init(Population *population);

int population_is_deciding(u64 step,
                           s32 actor_id);

void population_choose_nation(Population *population,
                              NationType nation);

void population_quit(Population *population);

#endif

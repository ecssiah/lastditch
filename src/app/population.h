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

typedef struct Population
{
    MemoryArena memory;
    Random random;
    s32 judge_id;
    AgentList agents;
    ActorGridIndex actor_grid;
    NavigationSearch search;
    Ship ship[NATION_TYPE_COUNT];
    MessageLog message;
    Dialog dialog;
    s32 nation_scavenge_floor[NATION_TYPE_COUNT];
    s32 nation_structure_limit[NATION_TYPE_COUNT];
    u8 nation_focus[NATION_TYPE_COUNT];
    f32 nation_stability[NATION_TYPE_COUNT];
    f32 nation_devotion[NATION_TYPE_COUNT];
    s32 nation_construction_wait[NATION_TYPE_COUNT];
    s32 nation_rations[NATION_TYPE_COUNT];
    s32 nation_water[NATION_TYPE_COUNT];
    s32 nation_plating[NATION_TYPE_COUNT];
    s32 nation_station_parts[NATION_TYPE_COUNT];
    BlockType nation_insignia_block[NATION_TYPE_COUNT];
    BlockType nation_corner_post_block[NATION_TYPE_COUNT];
    StructureList structures;
    StructureGridIndex structure_grid;
    s32 nation_components[NATION_TYPE_COUNT];
    s32 nation_pile_value[NATION_TYPE_COUNT];
    s32 nation_held_value[NATION_TYPE_COUNT];
    u8 nation_yard_is_full[NATION_TYPE_COUNT];
    s32 nation_agent_count[NATION_TYPE_COUNT];
    u8 nation_judge_is_ai[NATION_TYPE_COUNT];
    Random hostile_random;
    Random life_random;
    Projectile projectile[PROJECTILE_CAPACITY];
    Hoverbike hoverbike[HOVERBIKE_CAPACITY];
    s32 combat_step;
    s32 raider_arrival_wait;
    u8 raiders_are_placed;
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

void population_init_lists(Population *population);

void population_init(Population *population);

int population_is_deciding(u64 step,
                           s32 actor_id);

void population_choose_nation(Population *population,
                              NationType nation);

void population_quit(Population *population);

#endif

#ifndef APP_TRADE_H
#define APP_TRADE_H

#include "app/nation.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

typedef enum ShipPhase
{
    SHIP_PHASE_AWAY,
    SHIP_PHASE_ARRIVING,
    SHIP_PHASE_UNLOADING,
    SHIP_PHASE_OPEN,
    SHIP_PHASE_LOADING,
    SHIP_PHASE_LEAVING,
    SHIP_PHASE_COUNT
} ShipPhase;

extern const s32 SHIP_PHASE_STEPS[SHIP_PHASE_COUNT];
extern const char *const SHIP_PHASE_NAME[SHIP_PHASE_COUNT];

typedef struct Ship
{
    u8 phase;
    s32 steps_left;
    s32 ration_stock;
    s32 water_stock;
    s32 next_ticket;
    f32 yaw;
    Vec3 position;
    Vec3 previous_position;
    s32 trader_id;
} Ship;

struct Agent;
struct World;
struct Population;

void trade_init_ships(struct Population *population);

void trade_update_ships(struct Population *population);

s32 trade_steps_until_open(const struct Population *population,
                           NationType nation);

s32 trade_get_pile_value(const struct World *world,
                         NationType nation);

int trade_agent_carries_provisions(const struct Population *population,
                                   const struct Agent *agent);

void trade_append_store_tasks(const struct World *world,
                              struct Population *population,
                              struct Agent *agent);

int trade_find_platform_stock(const struct World *world,
                              NationType nation,
                              s32 *found_x,
                              s32 *found_y);

void trade_plan(struct World *world,
                struct Population *population,
                struct Agent *agent);

TaskStatus trade_update_take_block(struct World *world,
                                   struct Population *population,
                                   struct Agent *agent);

s32 trade_get_line_place(const struct Population *population,
                         const struct Agent *agent,
                         NationType nation);

IVec2 trade_get_line_spot(NationType nation,
                          s32 place);

TaskStatus trade_update_offer(struct World *world,
                              struct Population *population,
                              struct Agent *agent);

TaskStatus trade_update_store(struct World *world,
                              struct Population *population,
                              struct Agent *agent);

#endif

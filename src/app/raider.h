#ifndef APP_RAIDER_H
#define APP_RAIDER_H

#include "app/constants.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

typedef enum HoverbikePhase
{
    HOVERBIKE_PHASE_ARRIVING,
    HOVERBIKE_PHASE_UNLOADING,
    HOVERBIKE_PHASE_LEAVING
} HoverbikePhase;

typedef struct Hoverbike
{
    u8 is_active;
    u8 phase;
    s32 steps_left;
    s32 breach;
    s32 passenger_id;
    u8 has_rider;
    f32 yaw;
    Vec3 position;
    Vec3 rider_position;
    Vec3 previous_position;
    f32 previous_yaw;
    Vec3 previous_rider_position;
} Hoverbike;

typedef struct HoverbikeRoute
{
    Vec3 hover;
    Vec3 approach;
    Vec3 start;
    Vec3 departure;
    Vec3 end;
    f32 yaw;
} HoverbikeRoute;

struct Agent;
struct World;
struct Population;

HoverbikeRoute raider_get_route(const struct World *world,
                                s32 breach);

s32 raider_get_floor_quota(s32 floor_number);

s32 raider_get_floor_level(s32 floor_number);

s32 raider_count_on_floor(const struct Population *population,
                          s32 floor_number);

struct Agent *raider_spawn(struct Population *population,
                           s32 floor_number,
                           s32 x,
                           s32 y,
                           f32 yaw);

struct Agent *raider_spawn_at_level(struct Population *population,
                                    s32 floor_number,
                                    s32 x,
                                    s32 y,
                                    f32 yaw,
                                    s32 level);

int raider_send_hoverbike(const struct World *world,
                          struct Population *population,
                          s32 breach);

void raider_update(const struct World *world,
                   struct Population *population);

void raider_update_stays(struct Population *population);

void raider_plan(struct World *world,
                 struct Population *population,
                 struct Agent *agent);

TaskStatus raider_update_depart(struct World *world,
                                struct Population *population,
                                struct Agent *agent);

#endif

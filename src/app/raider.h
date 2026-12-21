// ============================================================================
// File:    src/app/raider.h
// Layer:   app
// Purpose: The raiders of the tower, and the hoverbike table: unaffiliated agents
//          after the same server parts as the tribes, who fight the tribes' agents that
//          come down to their floors. Each keeps to its floor. The deeper the floor, the
//          more of them there are and the higher their level, so that the lower floors
//          are the hardest to scavenge. Each comes and goes on a hoverbike of its own,
//          through the breaches in the outer walls, so that every floor keeps close to
//          its number of them. The tribes' own scavenging is app/scavenge.h.
// ============================================================================

#ifndef APP_RAIDER_H
#define APP_RAIDER_H

#include "app/constants.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

// Where a hoverbike is in its one trip. It is the domain of Hoverbike.phase.
typedef enum HoverbikePhase
{
    // Flying in down the street in front of its breach, and drifting in to it.
    HOVERBIKE_PHASE_ARRIVING,
    // Hanging at the breach while its rider gets out, or in.
    HOVERBIKE_PHASE_UNLOADING,
    // Drifting out into the street ahead and flying on down it.
    HOVERBIKE_PHASE_LEAVING
} HoverbikePhase;

// A hoverbike on a trip to a breach in the tower's outer wall, each the raider's own: a craft that
// flies down the street in front of the breach, among the city's towers, and turns in to hang with
// the hatch in its left side against it and its deck level with the floor. It makes one trip, in
// and away: a new raider rides it in, standing in its cabin, and walks out into the tower, or it
// comes in empty for one waiting at the breach, who walks in and rides it away.
// Population.hoverbike
// is a fixed pool: it starts with all slots free, a slot is taken when a raider is sent for and
// freed when its hoverbike has flown away, and nothing is allocated or released. A slot is free
// while is_active is zero; a new trip takes the first free slot.
typedef struct Hoverbike
{
    // Non-zero while the slot holds a hoverbike on its trip.
    u8 is_active;

    // HoverbikePhase of the hoverbike.
    u8 phase;

    // Simulation steps left in the phase.
    s32 steps_left;

    // [FK -> World.breach index] Breach it flies to.
    s32 breach;

    // [FK -> Agent.id] Raider it comes to take away, or AGENT_ID_NONE for a hoverbike that brings
    // a new one.
    s32 passenger_id;

    // Non-zero while a raider rides it: a new one on the way in, or one taken away on the way
    // out.
    u8 has_rider;

    // Heading of the hoverbike, in degrees: down the street in front of its breach, the hatch in
    // its left side towards the tower, all the way.
    f32 yaw;

    // Bottom center of the hoverbike in world space.
    Vec3 position;

    // [derived] Center of its rider in world space: standing in the cabin, or on its walk between
    // the cabin and the cell inside the breach. Meaningful only while has_rider is set.
    Vec3 rider_position;

    // [derived] Bottom center at the start of the last simulation step, to draw the hoverbike
    // between steps.
    Vec3 previous_position;

    // [derived] Heading at the start of the last simulation step.
    f32 previous_yaw;

    // [derived] Center of its rider at the start of the last simulation step.
    Vec3 previous_rider_position;
} Hoverbike;

struct Agent;
struct World;
struct Population;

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

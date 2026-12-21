// ============================================================================
// File:    src/app/combat.h
// Layer:   app
// Purpose: The fighting in the tower and the projectile table. Fighters carry
//          firearms that fire projectiles, and everyone wears a personal shield that
//          takes the hits and loses some of its charge to each. Once it has none left,
//          the next hit kills. A fighter looks out for its enemies, the raiders for the
//          tribes' agents and the tribes' armed agents for the raiders, and shoots at
//          those it sees within range. A tribe's agent with no firearm runs for the roof
//          instead. The dead keep what they had, and any agent, of a tribe or not, can
//          take it from them.
// ============================================================================

#ifndef APP_COMBAT_H
#define APP_COMBAT_H

#include "app/constants.h"
#include "app/item.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

// One projectile in flight, fired from a firearm. A projectile flies straight until it strikes an
// enemy of its shooter or a block, or runs out of range. Population.projectile is a fixed set of
// slots, free while is_active is zero; a new projectile takes the first free slot.
typedef struct Projectile
{
    // Non-zero while the slot holds a projectile in flight.
    u8 is_active;

    // [FK -> Agent.id] Who fired it.
    s32 shooter_id;

    // Damage it does to what it strikes.
    f32 damage;

    // Simulation steps it may still fly.
    s32 steps_left;

    // Where it is, in world space.
    Vec3 position;

    // Its velocity in cells per second.
    Vec3 velocity;
} Projectile;

struct World;
struct Population;
struct Agent;

Item combat_make_firearm(s32 level);

Item combat_make_shield(s32 level);

Item *combat_get_worn(struct Agent *agent,
                      ItemType type);

int combat_are_enemies(const struct Population *population,
                       const struct Agent *agent,
                       const struct Agent *other);

void combat_strike(struct Population *population,
                   struct Agent *victim,
                   struct Agent *shooter,
                   f32 damage,
                   s64 now);

void combat_kill(struct Population *population,
                 struct Agent *agent,
                 s64 now);

void combat_flee(struct Population *population,
                 struct Agent *agent);

void combat_update(struct World *world,
                   struct Population *population);

int combat_can_loot(const struct Population *population,
                    const struct Agent *looter,
                    const struct Agent *body);

s32 combat_loot(struct Population *population,
                struct Agent *looter,
                struct Agent *body);

int combat_append_loot_tasks(const struct World *world,
                             struct Population *population,
                             struct Agent *agent);

TaskStatus combat_update_loot(struct World *world,
                              struct Population *population,
                              struct Agent *agent);

TaskStatus combat_update_engage(struct World *world,
                                struct Population *population,
                                struct Agent *agent);

TaskStatus combat_update_flee(struct World *world,
                              struct Population *population,
                              struct Agent *agent);

#endif

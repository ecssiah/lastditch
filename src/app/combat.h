#ifndef APP_COMBAT_H
#define APP_COMBAT_H

#include "app/constants.h"
#include "app/item.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

typedef struct Projectile
{
    u8 is_active;
    s32 shooter_id;
    f32 damage;
    s32 steps_left;
    Vec3 position;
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

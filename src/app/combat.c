// ============================================================================
// File:    src/app/combat.c
// Layer:   app
// Purpose: Implementation of the fighting declared in app/combat.h.
// ============================================================================

#include "app/combat.h"

#include "app/clock.h"
#include "app/construction.h"
#include "app/direction.h"
#include "app/navigation.h"
#include "app/population.h"
#include "app/scavenge.h"
#include "app/world.h"
#include "core/geometry.h"
#include "core/log.h"

// ----------------------------------------------------------------------------
// Function: combat_get_floor
// Purpose:  Finds the floor an actor is on.
// Params:   actor - actor table to read
//           row   - row of the actor
// Returns:  The floor number.
// Reads:    actor.position
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
combat_get_floor(const ActorTable *actor,
                 const s32 row)
{
    return world_get_floor((s32)f32_floor(actor->position[AXIS_Z][row]));
}

// ----------------------------------------------------------------------------
// Function: combat_get_distance
// Purpose:  Finds how far apart two actors stand, across the floor.
// Params:   actor - actor table to read
//           row   - row of one actor
//           other - row of the other
// Returns:  The distance in cells.
// Reads:    actor.position
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
combat_get_distance(const ActorTable *actor,
                    const s32 row,
                    const s32 other)
{
    const f32 dx = actor->position[AXIS_X][other] - actor->position[AXIS_X][row];
    const f32 dy = actor->position[AXIS_Y][other] - actor->position[AXIS_Y][row];

    return f32_square_root(dx * dx + dy * dy);
}

// ----------------------------------------------------------------------------
// Function: combat_face
// Purpose:  Turns an actor towards another.
// Params:   actor - actor table to edit
//           row   - row of the actor turning
//           other - row of the one it turns to
// Returns:  nothing
// Reads:    actor.position
// Writes:   actor.rotation_target
// ----------------------------------------------------------------------------
static void
combat_face(ActorTable *actor,
            const s32 row,
            const s32 other)
{
    const f32 dx = actor->position[AXIS_X][other] - actor->position[AXIS_X][row];
    const f32 dy = actor->position[AXIS_Y][other] - actor->position[AXIS_Y][row];
    f32 yaw = f32_to_degrees(f32_atan2(dy, dx));

    actor->rotation_target[AXIS_Z][row] = yaw < 0.0f ? yaw + 360.0f : yaw;
}

// Documented in src/app/combat.h.
Item
combat_make_firearm(const s32 level)
{
    const f32 steps = (f32)(level - 1);
    Item item = item_make(
        ITEM_TYPE_FIREARM,
        ITEM_AMOUNT_START,
        f32_min(
            FIREARM_ACCURACY_MAX,
            FIREARM_ACCURACY_BASE + FIREARM_ACCURACY_PER_LEVEL * steps));

    item.strength = FIREARM_DAMAGE_BASE * (1.0f + FIREARM_DAMAGE_PER_LEVEL * steps);

    return item;
}

// Documented in src/app/combat.h.
Item
combat_make_shield(const s32 level)
{
    Item item = item_make(ITEM_TYPE_SHIELD, 1.0f, ITEM_QUALITY_START);

    item.strength = SHIELD_STRENGTH_BASE * (1.0f + SHIELD_STRENGTH_PER_LEVEL * (f32)(level - 1));

    return item;
}

// ----------------------------------------------------------------------------
// Function: combat_get_worn_const
// Purpose:  Finds an item of a type an actor wears in its slot, to read.
// Params:   population - population database
//           actor_row  - row of the actor
//           type       - the type
// Returns:  The item, or NULL when the actor wears none.
// Reads:    population.equipment, ITEM_EQUIPMENT_SLOT
// Writes:   nothing
// ----------------------------------------------------------------------------
static const Item *
combat_get_worn_const(const Population *population,
                      const s32 actor_row,
                      const ItemType type)
{
    const EquipmentTable *equipment = &population->equipment;
    const s32 equipment_row = equipment_table_find_row(
        equipment,
        population->actor.actor_id[actor_row]);

    if (equipment_row == TABLE_ROW_NONE)
    {
        return NULL;
    }

    const Item *item = equipment_table_get_worn(
        equipment,
        equipment_row,
        ITEM_EQUIPMENT_SLOT[type]);

    return item != NULL && item->type == type ? item : NULL;
}

// Documented in src/app/combat.h.
Item *
combat_get_worn(Population *population,
                const s32 actor_row,
                const ItemType type)
{
    return (Item *)combat_get_worn_const(population, actor_row, type);
}

// Documented in src/app/combat.h.
int
combat_are_enemies(const Population *population,
                   const s32 row,
                   const s32 other)
{
    const ActorTable *actor = &population->actor;
    const int is_raider = actor->actor_type[row] == ACTOR_TYPE_RAIDER;
    const int other_is_raider = actor->actor_type[other] == ACTOR_TYPE_RAIDER;

    if (row == other ||
        actor->condition[row] != ACTOR_CONDITION_ALIVE ||
        actor->condition[other] != ACTOR_CONDITION_ALIVE)
    {
        return false;
    }

    return (is_raider && actor->actor_type[other] == ACTOR_TYPE_AGENT) ||
        (other_is_raider && actor->actor_type[row] == ACTOR_TYPE_AGENT);
}

// Documented in src/app/combat.h.
void
combat_kill(Population *population,
            const s32 row,
            const s64 now)
{
    ActorTable *actor = &population->actor;
    const s32 actor_id = actor->actor_id[row];
    const s32 task_row = task_table_find_row(&population->tasks, actor_id);
    const s32 path_row = path_table_find_row(&population->path, actor_id);

    actor->condition[row] = (u8)ACTOR_CONDITION_DEAD;
    actor->death_seconds[row] = now;
    actor->target_id[row] = TABLE_KEY_NONE;
    actor->is_kinematic[row] = 0;
    actor->climb_direction[row] = 0.0f;
    actor->velocity[AXIS_X][row] = 0.0f;
    actor->velocity[AXIS_Y][row] = 0.0f;

    if (task_row != TABLE_ROW_NONE)
    {
        population->tasks.task_count[task_row] = 0;
    }

    // Even one halfway up a ladder lets go.
    if (path_row != TABLE_ROW_NONE)
    {
        population->path.status[path_row] = (u8)PATH_STATUS_IDLE;
        population->path.stage[path_row] = (u8)PATH_STAGE_WALK;
        population->path.waypoint_count[path_row] = 0;
        population->path.waypoint_index[path_row] = 0;
    }

    LOG_INFO(
        "Actor %i killed at (%.1f %.1f %.1f)",
        (int)actor_id,
        (double)actor->position[AXIS_X][row],
        (double)actor->position[AXIS_Y][row],
        (double)actor->position[AXIS_Z][row]);
}

// Documented in src/app/combat.h.
void
combat_flee(Population *population,
            const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    TaskTable *tasks = &population->tasks;
    const s32 task_row = task_table_find_row(tasks, actor->actor_id[actor_row]);

    if (task_row == TABLE_ROW_NONE ||
        actor->condition[actor_row] != ACTOR_CONDITION_ALIVE ||
        actor->stays_put[actor_row] ||
        (tasks->task_count[task_row] > 0 &&
         tasks->type[task_row * TASK_CAPACITY] == TASK_TYPE_FLEE))
    {
        return;
    }

    const IVec2 rim = world_get_elevator_rim(
        world_find_nearest_elevator_access(
            actor->position[AXIS_X][actor_row],
            actor->position[AXIS_Y][actor_row]));

    construction_return_load(population, task_row, actor_row);

    tasks->task_count[task_row] = 0;

    task_table_append(tasks, task_row, TASK_TYPE_FLEE, rim.x, rim.y, ROOF_FLOOR_NUMBER, 0);
    task_table_append(tasks, task_row, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, FLEE_REST_STEPS);
}

// Documented in src/app/combat.h.
void
combat_strike(Population *population,
              const s32 victim_row,
              const s32 shooter_row,
              const f32 damage,
              const s64 now)
{
    ActorTable *actor = &population->actor;
    Item *shield = combat_get_worn(population, victim_row, ITEM_TYPE_SHIELD);

    if (shield == NULL || shield->amount <= 0.0f || shield->strength <= 0.0f)
    {
        combat_kill(population, victim_row, now);

        return;
    }

    shield->amount = f32_max(0.0f, shield->amount - damage / shield->strength);
    actor->struck_step[victim_row] = population->combat_step;

    // One with nothing to shoot back with runs, and so does one whose shield is
    // nearly spent, while it still can.
    if (actor->actor_type[victim_row] == ACTOR_TYPE_AGENT &&
        (combat_get_worn(population, victim_row, ITEM_TYPE_FIREARM) == NULL ||
         shield->amount < COMBAT_RETREAT_SHARE))
    {
        combat_flee(population, victim_row);

        return;
    }

    // Whoever is shot at, and can shoot back, does.
    if (actor->target_id[victim_row] == TABLE_KEY_NONE &&
        combat_get_worn(population, victim_row, ITEM_TYPE_FIREARM) != NULL &&
        combat_are_enemies(population, victim_row, shooter_row))
    {
        actor->target_id[victim_row] = actor->actor_id[shooter_row];
    }
}

// ----------------------------------------------------------------------------
// Function: combat_can_shoot_at
// Purpose:  Tests whether a fighter can shoot an enemy it already has: on its floor,
//           within range and with a clear line to it.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the fighter
//           target     - row of the enemy
// Returns:  true when it can.
// Reads:    world.cell.block_type, actor.position
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
combat_can_shoot_at(const World *world,
                    const Population *population,
                    const s32 row,
                    const s32 target)
{
    const ActorTable *actor = &population->actor;
    const s32 floor = combat_get_floor(actor, row);

    return combat_get_floor(actor, target) == floor &&
        combat_get_distance(actor, row, target) <= FIREARM_RANGE &&
        scavenge_line_of_sight(
            world,
            floor,
            actor->position[AXIS_X][row],
            actor->position[AXIS_Y][row],
            (s32)f32_floor(actor->position[AXIS_X][target]),
            (s32)f32_floor(actor->position[AXIS_Y][target]));
}

// ----------------------------------------------------------------------------
// Function: combat_find_enemy
// Purpose:  Looks out for an enemy: the nearest one in a fighter's view, on its
//           floor and within range. One that stays put looks every way.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the fighter
// Returns:  The row of the enemy, or TABLE_ROW_NONE.
// Reads:    world.cell.block_type, population.actor_grid, actor.position,
//           actor.movement_yaw
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
combat_find_enemy(const World *world,
                  const Population *population,
                  const s32 row)
{
    const ActorTable *actor = &population->actor;
    const s32 floor = combat_get_floor(actor, row);
    const f32 x = actor->position[AXIS_X][row];
    const f32 y = actor->position[AXIS_Y][row];
    s32 near[ACTOR_CAPACITY];
    s32 best = TABLE_ROW_NONE;
    f32 best_distance = FIREARM_RANGE;

    // Only those within range of its floor's squares can be in range.
    const s32 near_count = actor_grid_find(
        &population->actor_grid,
        floor,
        x - FIREARM_RANGE,
        y - FIREARM_RANGE,
        x + FIREARM_RANGE,
        y + FIREARM_RANGE,
        near,
        ACTOR_CAPACITY);

    for (s32 index = 0; index < near_count; ++index)
    {
        const s32 other = near[index];

        if (!combat_are_enemies(population, row, other) || combat_get_floor(actor, other) != floor)
        {
            continue;
        }

        const f32 distance = combat_get_distance(actor, row, other);

        // The nearest is chosen, and of those as near, the last in the table.
        if (distance > best_distance ||
            (distance == best_distance && best != TABLE_ROW_NONE && other < best))
        {
            continue;
        }

        // One holding its ground watches every way; anyone else sees what is ahead of it.
        const int is_seen = actor->stays_put[row]
            ? scavenge_line_of_sight(
                world,
                floor,
                x,
                y,
                (s32)f32_floor(actor->position[AXIS_X][other]),
                (s32)f32_floor(actor->position[AXIS_Y][other]))
            : scavenge_can_see(
                world,
                actor,
                row,
                floor,
                actor->position[AXIS_X][other],
                actor->position[AXIS_Y][other]);

        if (is_seen)
        {
            best = other;
            best_distance = distance;
        }
    }

    return best;
}

// ----------------------------------------------------------------------------
// Function: combat_fire
// Purpose:  Fires a fighter's firearm at its enemy: a projectile leaves the muzzle
//           for the enemy's middle, straying from that aim by up to
//           FIREARM_SPREAD_DEGREES for a firearm of no accuracy. With every
//           projectile slot in flight, the shot is not fired.
// Params:   population - population database
//           row        - row of the fighter
//           target     - row of the enemy
//           firearm    - the fighter's firearm
// Returns:  nothing
// Reads:    actor.position
// Writes:   population.projectile, population.hostile_random
// ----------------------------------------------------------------------------
static void
combat_fire(Population *population,
            const s32 row,
            const s32 target,
            const Item *firearm)
{
    ProjectileTable *projectile = &population->projectile;
    const ActorTable *actor = &population->actor;
    Random *random = &population->hostile_random;
    s32 slot = TABLE_ROW_NONE;

    for (s32 index = 0; index < PROJECTILE_CAPACITY && slot == TABLE_ROW_NONE; ++index)
    {
        slot = projectile->is_active[index] ? TABLE_ROW_NONE : index;
    }

    if (slot == TABLE_ROW_NONE)
    {
        return;
    }

    const Vec3 muzzle = vec3_add(
        actor_table_get_position(actor, row),
        vec3_make(0.0f, 0.0f, FIREARM_MUZZLE_HEIGHT));
    const Vec3 aim = vec3_subtract(actor_table_get_position(actor, target), muzzle);
    const f32 across = f32_square_root(aim.x * aim.x + aim.y * aim.y);
    const f32 spread = (1.0f - firearm->quality) * FIREARM_SPREAD_DEGREES;
    const f32 yaw =
        f32_atan2(aim.y, aim.x) +
        f32_to_radians(random_uniform_f32(random, -spread, spread));
    const f32 pitch =
        f32_atan2(aim.z, across) +
        f32_to_radians(random_uniform_f32(random, -spread, spread) * 0.5f);

    projectile->is_active[slot] = 1;
    projectile->shooter_id[slot] = actor->actor_id[row];
    projectile->damage[slot] = firearm->strength;
    projectile->steps_left[slot] = (s32)f32_ceil(
        FIREARM_RANGE * 1.5f / (PROJECTILE_SPEED * FIXED_FRAME_TIME_32));
    projectile->position[AXIS_X][slot] = muzzle.x;
    projectile->position[AXIS_Y][slot] = muzzle.y;
    projectile->position[AXIS_Z][slot] = muzzle.z;
    projectile->velocity[AXIS_X][slot] = f32_cos(pitch) * f32_cos(yaw) * PROJECTILE_SPEED;
    projectile->velocity[AXIS_Y][slot] = f32_cos(pitch) * f32_sin(yaw) * PROJECTILE_SPEED;
    projectile->velocity[AXIS_Z][slot] = f32_sin(pitch) * PROJECTILE_SPEED;
}

// ----------------------------------------------------------------------------
// Function: combat_update_fighter
// Purpose:  One step of one armed fighter: it keeps its enemy while it can shoot at
//           it, or looks out for a new one every COMBAT_SCAN_STEPS, and fires when
//           its firearm is ready. A raider that finds a new enemy stops what it
//           is doing, so that it goes after it.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the fighter
//           firearm    - the fighter's firearm
// Returns:  nothing
// Reads:    actor.target_id, actor.position, population.combat_step
// Writes:   actor.target_id, actor.fire_cooldown, actor.rotation_target,
//           population.tasks, population.path; see combat_fire
// ----------------------------------------------------------------------------
static void
combat_update_fighter(const World *world,
                      Population *population,
                      const s32 row,
                      const Item *firearm)
{
    ActorTable *actor = &population->actor;
    s32 target = actor->target_id[row] == TABLE_KEY_NONE
        ? TABLE_ROW_NONE
        : actor_table_find_row(actor, actor->target_id[row]);

    if (actor->fire_cooldown[row] > 0)
    {
        --actor->fire_cooldown[row];
    }

    // A raider chasing its enemy keeps it while it follows; anyone else only while
    // it can still shoot at it.
    if (target != TABLE_ROW_NONE && !combat_are_enemies(population, row, target))
    {
        target = TABLE_ROW_NONE;
    }

    if (target != TABLE_ROW_NONE &&
        actor->actor_type[row] != ACTOR_TYPE_RAIDER &&
        !combat_can_shoot_at(world, population, row, target))
    {
        target = TABLE_ROW_NONE;
    }

    if (target == TABLE_ROW_NONE &&
        (population->combat_step + actor->actor_id[row]) % COMBAT_SCAN_STEPS == 0)
    {
        target = combat_find_enemy(world, population, row);
    }

    actor->target_id[row] = target == TABLE_ROW_NONE ? TABLE_KEY_NONE : actor->actor_id[target];

    // A raider with an enemy, found or shot at by it, drops whatever else it was at,
    // and its plan goes after the enemy.
    if (target != TABLE_ROW_NONE && actor->actor_type[row] == ACTOR_TYPE_RAIDER)
    {
        TaskTable *tasks = &population->tasks;
        const s32 task_row = task_table_find_row(tasks, actor->actor_id[row]);

        if (task_row != TABLE_ROW_NONE &&
            tasks->task_count[task_row] > 0 &&
            tasks->type[task_row * TASK_CAPACITY] != TASK_TYPE_ENGAGE)
        {
            tasks->task_count[task_row] = 0;
        }
    }

    if (target == TABLE_ROW_NONE ||
        actor->fire_cooldown[row] > 0 ||
        !combat_can_shoot_at(world, population, row, target))
    {
        return;
    }

    combat_fire(population, row, target, firearm);

    actor->fire_cooldown[row] = FIREARM_COOLDOWN_STEPS;

    // One on its way somewhere shoots as it goes; one standing turns to its enemy.
    const s32 path_row = path_table_find_row(&population->path, actor->actor_id[row]);

    if (path_row == TABLE_ROW_NONE || population->path.status[path_row] != PATH_STATUS_READY)
    {
        combat_face(actor, row, target);
    }
}

// ----------------------------------------------------------------------------
// Function: combat_update_projectiles
// Purpose:  Flies every projectile on by one step. One that meets an enemy of its
//           shooter strikes it; one that meets a block, or has flown its range,
//           stops. Projectiles pass by everyone else.
// Params:   world      - the world to fly through
//           population - population database
// Returns:  nothing
// Reads:    world.cell.block_type, actor.position, actor.collider_radius; population.actor_grid
// Writes:   population.projectile; see combat_strike
// ----------------------------------------------------------------------------
static void
combat_update_projectiles(const World *world,
                          Population *population)
{
    ProjectileTable *projectile = &population->projectile;
    const ActorTable *actor = &population->actor;
    const f32 step = PROJECTILE_SPEED * FIXED_FRAME_TIME_32;
    s32 near[ACTOR_CAPACITY];

    for (s32 slot = 0; slot < PROJECTILE_CAPACITY; ++slot)
    {
        if (!projectile->is_active[slot])
        {
            continue;
        }

        const Vec3 origin = vec3_make(
            projectile->position[AXIS_X][slot],
            projectile->position[AXIS_Y][slot],
            projectile->position[AXIS_Z][slot]);
        const Vec3 velocity = vec3_make(
            projectile->velocity[AXIS_X][slot],
            projectile->velocity[AXIS_Y][slot],
            projectile->velocity[AXIS_Z][slot]);
        const Vec3 direction = vec3_normalize(velocity);
        const s32 shooter = actor_table_find_row(actor, projectile->shooter_id[slot]);
        const f32 blocked = world_cast_ray(world, origin, direction, step);
        s32 victim = TABLE_ROW_NONE;
        f32 nearest = blocked;
        // The flight this step, widened by the most an actor reaches from its middle.
        const Vec3 end = vec3_add(origin, vec3_scale(step, direction));
        const f32 reach = 1.0f;
        const s32 floor_low = world_get_floor((s32)f32_floor(f32_min(origin.z, end.z) - reach));
        const s32 floor_high = world_get_floor((s32)f32_floor(f32_max(origin.z, end.z) + reach));
        s32 near_count = 0;

        for (s32 floor = floor_low; floor <= floor_high && shooter != TABLE_ROW_NONE; ++floor)
        {
            near_count += actor_grid_find(
                &population->actor_grid,
                floor,
                f32_min(origin.x, end.x) - reach,
                f32_min(origin.y, end.y) - reach,
                f32_max(origin.x, end.x) + reach,
                f32_max(origin.y, end.y) + reach,
                near + near_count,
                ACTOR_CAPACITY - near_count);
        }

        for (s32 index = 0; index < near_count; ++index)
        {
            const s32 other = near[index];

            // Judges and traders are no fighters, and nothing strikes them.
            if (actor->actor_type[shooter] == actor->actor_type[other] ||
                actor->condition[other] != ACTOR_CONDITION_ALIVE ||
                actor->actor_type[other] == ACTOR_TYPE_JUDGE ||
                actor->actor_type[other] == ACTOR_TYPE_TRADER)
            {
                continue;
            }

            const Vec3 radius = vec3_make(
                actor->collider_radius[AXIS_X][other],
                actor->collider_radius[AXIS_Y][other],
                actor->collider_radius[AXIS_Z][other]);
            const f32 distance = ray_hit_box(
                origin,
                direction,
                actor_table_get_position(actor, other),
                radius);

            // The nearest is struck, and of those as near, the last in the table.
            if (distance != RAY_MISS &&
                (distance < nearest ||
                 (distance == nearest && (victim == TABLE_ROW_NONE || other > victim))))
            {
                victim = other;
                nearest = distance;
            }
        }

        if (victim != TABLE_ROW_NONE)
        {
            projectile->is_active[slot] = 0;

            // The shooter may have died since; the hit lands all the same.
            combat_strike(
                population,
                victim,
                shooter,
                projectile->damage[slot],
                (s64)clock_get_world_seconds(&world->clock));

            continue;
        }

        if (blocked < step || --projectile->steps_left[slot] <= 0)
        {
            projectile->is_active[slot] = 0;

            continue;
        }

        projectile->position[AXIS_X][slot] += velocity.x * FIXED_FRAME_TIME_32;
        projectile->position[AXIS_Y][slot] += velocity.y * FIXED_FRAME_TIME_32;
        projectile->position[AXIS_Z][slot] += velocity.z * FIXED_FRAME_TIME_32;
    }
}

// ----------------------------------------------------------------------------
// Function: combat_recharge_shield
// Purpose:  Recharges a living actor's shield by one step's share, once it has gone
//           SHIELD_RECHARGE_DELAY_STEPS unhit: from empty to full in
//           SHIELD_RECHARGE_SECONDS.
// Params:   population - population database
//           row        - row of the actor
// Returns:  nothing
// Reads:    actor.condition, actor.struck_step, population.combat_step
// Writes:   the actor's shield
// ----------------------------------------------------------------------------
static void
combat_recharge_shield(Population *population,
                       const s32 row)
{
    const ActorTable *actor = &population->actor;

    if (actor->condition[row] != ACTOR_CONDITION_ALIVE ||
        population->combat_step - actor->struck_step[row] < SHIELD_RECHARGE_DELAY_STEPS)
    {
        return;
    }

    Item *shield = combat_get_worn(population, row, ITEM_TYPE_SHIELD);

    if (shield != NULL && shield->amount < 1.0f)
    {
        shield->amount = f32_min(
            1.0f,
            shield->amount + FIXED_FRAME_TIME_32 / SHIELD_RECHARGE_SECONDS);
    }
}

// Documented in src/app/combat.h.
void
combat_update(World *world,
              Population *population)
{
    ActorTable *actor = &population->actor;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        combat_recharge_shield(population, row);

        if (actor->condition[row] != ACTOR_CONDITION_ALIVE ||
            actor->actor_type[row] == ACTOR_TYPE_JUDGE ||
            actor->is_kinematic[row])
        {
            continue;
        }

        const Item *firearm = combat_get_worn_const(population, row, ITEM_TYPE_FIREARM);

        if (firearm != NULL)
        {
            combat_update_fighter(world, population, row, firearm);
        }
        else if (actor->actor_type[row] == ACTOR_TYPE_AGENT &&
                 (population->combat_step + actor->actor_id[row]) % COMBAT_SCAN_STEPS == 0 &&
                 combat_find_enemy(world, population, row) != TABLE_ROW_NONE)
        {
            // A tribe's agent with nothing to fight with runs from what it sees.
            combat_flee(population, row);
        }
    }

    combat_update_projectiles(world, population);

    ++population->combat_step;
}

// ----------------------------------------------------------------------------
// Function: combat_get_worth
// Purpose:  Weighs a firearm or a shield, to tell the better of two: a firearm by
//           how hard and true it shoots, a shield by the charge it has left.
// Params:   item - the item
// Returns:  Its worth; higher is better.
// Reads:    item
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
combat_get_worth(const Item *item)
{
    return item->type == ITEM_TYPE_SHIELD
        ? item->strength * item->amount
        : item->strength * item->quality;
}

// ----------------------------------------------------------------------------
// Function: combat_inventory_has_room
// Purpose:  Tests whether an inventory would take an item: on a stack of a usable
//           item alike, or in a free entry.
// Params:   inventory - inventory table
//           row       - row of the agent
//           item      - the item
// Returns:  true when it would.
// Reads:    inventory
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
combat_inventory_has_room(const InventoryTable *inventory,
                          const s32 row,
                          const Item *item)
{
    return (
        inventory->item_count[row] < INVENTORY_CAPACITY ||
        (ITEM_CATEGORY[item->type] == ITEM_CATEGORY_USABLE &&
         inventory_table_find_type(inventory, row, item->type) != TABLE_ROW_NONE)
    );
}

// ----------------------------------------------------------------------------
// Function: combat_transfer
// Purpose:  Works out, or makes, what an agent takes from a body: see combat_loot.
// Params:   population - population database
//           looter_row - row of the agent
//           body_row   - row of the body
//           apply      - non-zero to move the items, zero only to count them
// Returns:  The number of items taken, or that would be.
// Reads:    population.equipment, population.inventory, actor.condition
// Writes:   population.equipment and population.inventory, when applied
// ----------------------------------------------------------------------------
static s32
combat_transfer(Population *population,
                const s32 looter_row,
                const s32 body_row,
                const int apply)
{
    const ActorTable *actor = &population->actor;
    EquipmentTable *equipment = &population->equipment;
    InventoryTable *inventory = &population->inventory;
    const s32 looter_equipment = equipment_table_find_row(equipment, actor->actor_id[looter_row]);
    const s32 body_equipment = equipment_table_find_row(equipment, actor->actor_id[body_row]);
    const s32 looter_inventory = inventory_table_find_row(inventory, actor->actor_id[looter_row]);
    const s32 body_inventory = inventory_table_find_row(inventory, actor->actor_id[body_row]);
    s32 taken = 0;

    if (actor->condition[body_row] != ACTOR_CONDITION_DEAD || looter_row == body_row ||
        looter_equipment == TABLE_ROW_NONE || body_equipment == TABLE_ROW_NONE ||
        looter_inventory == TABLE_ROW_NONE || body_inventory == TABLE_ROW_NONE)
    {
        return 0;
    }

    // The hand and the waist: what the head wears marks who the dead were, and stays.
    for (s32 slot = EQUIPMENT_SLOT_HAND; slot <= EQUIPMENT_SLOT_WAIST; ++slot)
    {
        const Item *found = equipment_table_get_worn(
            equipment,
            body_equipment,
            (EquipmentSlot)slot);
        const Item *own = equipment_table_get_worn(
            equipment,
            looter_equipment,
            (EquipmentSlot)slot);

        if (found == NULL)
        {
            continue;
        }

        const Item item = *found;

        if (own == NULL)
        {
            ++taken;

            if (apply)
            {
                equipment_table_take_off(equipment, body_equipment, (EquipmentSlot)slot);
                equipment_table_wear(equipment, looter_equipment, item);
            }
        }
        else if (combat_get_worth(&item) > combat_get_worth(own))
        {
            ++taken;

            // The old one is left on the body in its place.
            if (apply)
            {
                const Item old = *own;

                equipment_table_take_off(equipment, body_equipment, (EquipmentSlot)slot);
                equipment_table_take_off(equipment, looter_equipment, (EquipmentSlot)slot);
                equipment_table_wear(equipment, looter_equipment, item);
                equipment_table_wear(equipment, body_equipment, old);
            }
        }
        else if (combat_inventory_has_room(inventory, looter_inventory, &item))
        {
            ++taken;

            if (apply)
            {
                equipment_table_take_off(equipment, body_equipment, (EquipmentSlot)slot);
                inventory_table_add(inventory, looter_inventory, item);
            }
        }
    }

    for (s32 index = inventory->item_count[body_inventory] - 1; index >= 0; --index)
    {
        const Item item = inventory->item[body_inventory * INVENTORY_CAPACITY + index];

        if (!combat_inventory_has_room(inventory, looter_inventory, &item))
        {
            continue;
        }

        ++taken;

        if (apply)
        {
            inventory_table_add(inventory, looter_inventory, item);
            inventory_table_remove(inventory, body_inventory, index);
        }
    }

    return taken;
}

// Documented in src/app/combat.h.
int
combat_can_loot(const Population *population,
                const s32 looter_row,
                const s32 body_row)
{
    return combat_transfer((Population *)population, looter_row, body_row, false) > 0;
}

// Documented in src/app/combat.h.
s32
combat_loot(Population *population,
            const s32 looter_row,
            const s32 body_row)
{
    return combat_transfer(population, looter_row, body_row, true);
}

// ----------------------------------------------------------------------------
// Function: combat_body_is_claimed
// Purpose:  Tests whether another agent is on its way to loot a body.
// Params:   population - population database
//           row        - row of the asking agent in the task table
//           body_id    - actor_id of the body
// Returns:  true when another agent has looting it among its tasks.
// Reads:    population.tasks
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
combat_body_is_claimed(const Population *population,
                       const s32 row,
                       const s32 body_id)
{
    const TaskTable *tasks = &population->tasks;

    for (s32 other = 0; other < tasks->row_count; ++other)
    {
        for (s32 index = 0; index < tasks->task_count[other] && other != row; ++index)
        {
            const s32 offset = other * TASK_CAPACITY + index;

            if (tasks->type[offset] == TASK_TYPE_LOOT && tasks->x[offset] == body_id)
            {
                return true;
            }
        }
    }

    return false;
}

// Documented in src/app/combat.h.
int
combat_append_loot_tasks(const World *world,
                         Population *population,
                         const s32 row,
                         const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const s32 floor = combat_get_floor(actor, actor_row);
    s32 best = TABLE_ROW_NONE;
    f32 best_distance = f32_infinity();

    if (actor->condition[actor_row] != ACTOR_CONDITION_ALIVE)
    {
        return false;
    }

    const f32 here_x = actor->position[AXIS_X][actor_row];
    const f32 here_y = actor->position[AXIS_Y][actor_row];
    const f32 sight = (f32)SCAVENGE_SIGHT_RADIUS;
    s32 near[ACTOR_CAPACITY];
    const s32 near_count = actor_grid_find(
        &population->actor_grid,
        floor,
        here_x - sight,
        here_y - sight,
        here_x + sight,
        here_y + sight,
        near,
        ACTOR_CAPACITY);

    for (s32 index = 0; index < near_count; ++index)
    {
        const s32 body = near[index];

        if (actor->condition[body] != ACTOR_CONDITION_DEAD ||
            combat_get_floor(actor, body) != floor)
        {
            continue;
        }

        const f32 distance = combat_get_distance(actor, actor_row, body);

        // The nearest is chosen, and of those as near, the first in the table.
        if ((distance < best_distance || (distance == best_distance && body < best)) &&
            scavenge_can_see(
                world,
                actor,
                actor_row,
                floor,
                actor->position[AXIS_X][body],
                actor->position[AXIS_Y][body]) &&
            combat_can_loot(population, actor_row, body) &&
            !combat_body_is_claimed(population, row, actor->actor_id[body]))
        {
            best = body;
            best_distance = distance;
        }
    }

    if (best == TABLE_ROW_NONE)
    {
        return false;
    }

    const s32 x = (s32)f32_floor(actor->position[AXIS_X][best]);
    const s32 y = (s32)f32_floor(actor->position[AXIS_Y][best]);

    task_table_append(&population->tasks, row, TASK_TYPE_WALK, x, y, floor, 0);
    task_table_append(&population->tasks, row, TASK_TYPE_LOOT, actor->actor_id[best], 0, floor, 0);

    return true;
}

// Documented in src/app/combat.h.
TaskStatus
combat_update_loot(World *world,
                   Population *population,
                   const s32 row,
                   const s32 actor_row)
{
    const ActorTable *actor = &population->actor;
    const s32 offset = row * TASK_CAPACITY;
    const s32 body = actor_table_find_row(actor, population->tasks.x[offset]);

    (void)world;

    if (body == TABLE_ROW_NONE ||
        combat_get_floor(actor, body) != combat_get_floor(actor, actor_row) ||
        combat_get_distance(actor, actor_row, body) > LOOT_REACH)
    {
        return TASK_STATUS_FAILED;
    }

    combat_loot(population, actor_row, body);

    return TASK_STATUS_DONE;
}

// Documented in src/app/combat.h.
TaskStatus
combat_update_engage(World *world,
                     Population *population,
                     const s32 row,
                     const s32 actor_row)
{
    ActorTable *actor = &population->actor;
    TaskTable *tasks = &population->tasks;
    const s32 offset = row * TASK_CAPACITY;
    const s32 actor_id = actor->actor_id[actor_row];
    const s32 path_row = path_table_find_row(&population->path, actor_id);
    const s32 target = actor->target_id[actor_row] == TABLE_KEY_NONE
        ? TABLE_ROW_NONE
        : actor_table_find_row(actor, actor->target_id[actor_row]);
    const s32 floor = combat_get_floor(actor, actor_row);

    if (target == TABLE_ROW_NONE ||
        !combat_are_enemies(population, actor_row, target) ||
        combat_get_floor(actor, target) != floor ||
        combat_get_distance(actor, actor_row, target) > COMBAT_CHASE_RANGE ||
        (tasks->phase[offset] != 0 &&
         population->path.status[path_row] == PATH_STATUS_UNREACHABLE))
    {
        actor->target_id[actor_row] = TABLE_KEY_NONE;
        navigation_stop(population, actor_id);

        return TASK_STATUS_DONE;
    }

    // Near enough and in sight: it stands and fights.
    if (combat_get_distance(actor, actor_row, target) <= FIREARM_RANGE * COMBAT_ENGAGE_SHARE &&
        combat_can_shoot_at(world, population, actor_row, target))
    {
        navigation_stop(population, actor_id);
        combat_face(actor, actor_row, target);

        tasks->counter[offset] = 0;

        return TASK_STATUS_RUNNING;
    }

    // One holding its ground never goes after it, and fights only what comes into range.
    if (actor->stays_put[actor_row])
    {
        combat_face(actor, actor_row, target);

        return TASK_STATUS_RUNNING;
    }

    if (tasks->counter[offset] > 0)
    {
        --tasks->counter[offset];

        return TASK_STATUS_RUNNING;
    }

    tasks->phase[offset] = 1;
    tasks->counter[offset] = COMBAT_CHASE_STEPS;

    navigation_request(
        population,
        actor_id,
        (s32)f32_floor(actor->position[AXIS_X][target]),
        (s32)f32_floor(actor->position[AXIS_Y][target]),
        floor);

    return TASK_STATUS_RUNNING;
}

// Documented in src/app/combat.h.
TaskStatus
combat_update_flee(World *world,
                   Population *population,
                   const s32 row,
                   const s32 actor_row)
{
    TaskTable *tasks = &population->tasks;
    const s32 offset = row * TASK_CAPACITY;
    const s32 actor_id = tasks->actor_id[row];

    (void)world;
    (void)actor_row;

    if (tasks->phase[offset] == 0)
    {
        tasks->phase[offset] = 1;

        navigation_request(
            population,
            actor_id,
            tasks->x[offset],
            tasks->y[offset],
            tasks->floor_number[offset]);

        return TASK_STATUS_RUNNING;
    }

    const u8 status = population->path.status[path_table_find_row(&population->path, actor_id)];

    if (status == PATH_STATUS_IDLE)
    {
        return TASK_STATUS_DONE;
    }

    return status == PATH_STATUS_UNREACHABLE ? TASK_STATUS_FAILED : TASK_STATUS_RUNNING;
}

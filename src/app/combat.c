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

static s32
combat_get_floor(const Agent *agent)
{
    return world_get_floor((s32)f32_floor(agent->position.z));
}

static f32
combat_get_distance(const Agent *agent,
                    const Agent *other)
{
    const f32 dx = other->position.x - agent->position.x;
    const f32 dy = other->position.y - agent->position.y;

    return f32_square_root(dx * dx + dy * dy);
}

static void
combat_face(Agent *agent,
            const Agent *other)
{
    const f32 dx = other->position.x - agent->position.x;
    const f32 dy = other->position.y - agent->position.y;
    f32 yaw = f32_to_degrees(f32_atan2(dy, dx));

    agent->rotation_target.z = yaw < 0.0f ? yaw + 360.0f : yaw;
}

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

Item
combat_make_shield(const s32 level)
{
    Item item = item_make(ITEM_TYPE_SHIELD, 1.0f, ITEM_QUALITY_START);

    item.strength = SHIELD_STRENGTH_BASE * (1.0f + SHIELD_STRENGTH_PER_LEVEL * (f32)(level - 1));

    return item;
}

static const Item *
combat_get_worn_const(const Agent *agent,
                      const ItemType type)
{
    const Item *item = equipment_get_worn(agent, ITEM_EQUIPMENT_SLOT[type]);

    return item != NULL && item->type == type ? item : NULL;
}

Item *
combat_get_worn(Agent *agent,
                const ItemType type)
{
    return (Item *)combat_get_worn_const(agent, type);
}

int
combat_are_enemies(const Population *population,
                   const Agent *agent,
                   const Agent *other)
{
    const int is_raider = agent->role == AGENT_ROLE_RAIDER;
    const int other_is_raider = other->role == AGENT_ROLE_RAIDER;

    (void)population;

    if (agent == other ||
        agent->condition != AGENT_CONDITION_ALIVE ||
        other->condition != AGENT_CONDITION_ALIVE)
    {
        return false;
    }

    return (is_raider && other->role == AGENT_ROLE_MEMBER) ||
        (other_is_raider && agent->role == AGENT_ROLE_MEMBER);
}

void
combat_kill(Population *population,
            Agent *agent,
            const s64 now)
{
    (void)population;

    agent->condition = (u8)AGENT_CONDITION_DEAD;
    agent->death_seconds = now;
    agent->target_id = AGENT_ID_NONE;
    agent->is_kinematic = 0;
    agent->climb_direction = 0.0f;
    agent->velocity.x = 0.0f;
    agent->velocity.y = 0.0f;

    if (agent_has_tasks(agent))
    {
        agent->task_count = 0;

        agent->path.status = (u8)PATH_STATUS_IDLE;
        agent->path.stage = (u8)PATH_STAGE_WALK;
        agent->path.waypoint_count = 0;
        agent->path.waypoint_index = 0;
    }

    LOG_INFO(
        "Actor %i killed at (%.1f %.1f %.1f)",
        (int)agent->id,
        (double)agent->position.x,
        (double)agent->position.y,
        (double)agent->position.z);
}

void
combat_flee(Population *population,
            Agent *agent)
{
    if (!agent_has_tasks(agent) ||
        agent->condition != AGENT_CONDITION_ALIVE ||
        agent->stays_put ||
        (agent->task_count > 0 &&
         agent->task[0].type == TASK_TYPE_FLEE))
    {
        return;
    }

    const IVec2 rim = world_get_elevator_rim(
        world_find_nearest_elevator_access(
            agent->position.x,
            agent->position.y));

    construction_return_load(population, agent);

    agent->task_count = 0;

    task_append(agent, TASK_TYPE_FLEE, rim.x, rim.y, ROOF_FLOOR_NUMBER, 0);
    task_append(agent, TASK_TYPE_PAUSE, 0, 0, ROOF_FLOOR_NUMBER, FLEE_REST_STEPS);
}

void
combat_strike(Population *population,
              Agent *victim,
              Agent *shooter,
              const f32 damage,
              const s64 now)
{
    Item *shield = combat_get_worn(victim, ITEM_TYPE_SHIELD);

    if (shield == NULL || shield->amount <= 0.0f || shield->strength <= 0.0f)
    {
        combat_kill(population, victim, now);

        return;
    }

    shield->amount = f32_max(0.0f, shield->amount - damage / shield->strength);
    victim->struck_step = population->combat_step;

    if (victim->role == AGENT_ROLE_MEMBER &&
        (combat_get_worn(victim, ITEM_TYPE_FIREARM) == NULL ||
         shield->amount < COMBAT_RETREAT_SHARE))
    {
        combat_flee(population, victim);

        return;
    }

    if (victim->target_id == AGENT_ID_NONE &&
        combat_get_worn(victim, ITEM_TYPE_FIREARM) != NULL &&
        combat_are_enemies(population, victim, shooter))
    {
        victim->target_id = shooter->id;
    }
}

static int
combat_can_shoot_at(const World *world,
                    const Agent *agent,
                    const Agent *target)
{
    const s32 floor = combat_get_floor(agent);

    return combat_get_floor(target) == floor &&
        combat_get_distance(agent, target) <= FIREARM_RANGE &&
        scavenge_line_of_sight(
            world,
            floor,
            agent->position.x,
            agent->position.y,
            (s32)f32_floor(target->position.x),
            (s32)f32_floor(target->position.y));
}

static Agent *
combat_find_enemy(const World *world,
                  Population *population,
                  const Agent *agent)
{
    const s32 floor = combat_get_floor(agent);
    const f32 x = agent->position.x;
    const f32 y = agent->position.y;
    Agent *near[AGENT_CAPACITY];
    Agent *best = NULL;
    f32 best_distance = FIREARM_RANGE;

    const s32 near_count = actor_grid_find(
        &population->actor_grid,
        &population->agents,
        floor,
        x - FIREARM_RANGE,
        y - FIREARM_RANGE,
        x + FIREARM_RANGE,
        y + FIREARM_RANGE,
        near,
        AGENT_CAPACITY);

    for (s32 index = 0; index < near_count; ++index)
    {
        Agent *other = near[index];

        if (!combat_are_enemies(population, agent, other) || combat_get_floor(other) != floor)
        {
            continue;
        }

        const f32 distance = combat_get_distance(agent, other);

        if (distance > best_distance ||
            (distance == best_distance && best != NULL && other < best))
        {
            continue;
        }

        const int is_seen = agent->stays_put
            ? scavenge_line_of_sight(
                world,
                floor,
                x,
                y,
                (s32)f32_floor(other->position.x),
                (s32)f32_floor(other->position.y))
            : scavenge_can_see(
                world,
                agent,
                floor,
                other->position.x,
                other->position.y);

        if (is_seen)
        {
            best = other;
            best_distance = distance;
        }
    }

    return best;
}

static void
combat_fire(Population *population,
            const Agent *agent,
            const Agent *target,
            const Item *firearm)
{
    Random *random = &population->hostile_random;
    s32 slot = INDEX_NONE;

    for (s32 index = 0; index < PROJECTILE_CAPACITY && slot == INDEX_NONE; ++index)
    {
        slot = population->projectile[index].is_active ? INDEX_NONE : index;
    }

    if (slot == INDEX_NONE)
    {
        return;
    }

    const Vec3 muzzle = vec3_add(
        agent->position,
        vec3_make(0.0f, 0.0f, FIREARM_MUZZLE_HEIGHT));
    const Vec3 aim = vec3_subtract(target->position, muzzle);
    const f32 across = f32_square_root(aim.x * aim.x + aim.y * aim.y);
    const f32 spread = (1.0f - firearm->quality) * FIREARM_SPREAD_DEGREES;
    const f32 yaw =
        f32_atan2(aim.y, aim.x) +
        f32_to_radians(random_uniform_f32(random, -spread, spread));
    const f32 pitch =
        f32_atan2(aim.z, across) +
        f32_to_radians(random_uniform_f32(random, -spread, spread) * 0.5f);

    Projectile *projectile = &population->projectile[slot];

    projectile->is_active = 1;
    projectile->shooter_id = agent->id;
    projectile->damage = firearm->strength;
    projectile->steps_left = (s32)f32_ceil(
        FIREARM_RANGE * 1.5f / (PROJECTILE_SPEED * FIXED_FRAME_TIME_32));
    projectile->position = muzzle;
    projectile->velocity = vec3_make(
        f32_cos(pitch) * f32_cos(yaw) * PROJECTILE_SPEED,
        f32_cos(pitch) * f32_sin(yaw) * PROJECTILE_SPEED,
        f32_sin(pitch) * PROJECTILE_SPEED);
}

static void
combat_update_fighter(const World *world,
                      Population *population,
                      Agent *agent,
                      const Item *firearm)
{
    Agent *target = agent->target_id == AGENT_ID_NONE
        ? NULL
        : agent_list_find(&population->agents, agent->target_id);

    if (agent->fire_cooldown > 0)
    {
        --agent->fire_cooldown;
    }

    if (target != NULL && !combat_are_enemies(population, agent, target))
    {
        target = NULL;
    }

    if (target != NULL &&
        agent->role != AGENT_ROLE_RAIDER &&
        !combat_can_shoot_at(world, agent, target))
    {
        target = NULL;
    }

    if (target == NULL &&
        (population->combat_step + agent->id) % COMBAT_SCAN_STEPS == 0)
    {
        target = combat_find_enemy(world, population, agent);
    }

    agent->target_id = target == NULL ? AGENT_ID_NONE : target->id;

    if (target != NULL && agent->role == AGENT_ROLE_RAIDER)
    {
        if (agent_has_tasks(agent) &&
            agent->task_count > 0 &&
            agent->task[0].type != TASK_TYPE_ENGAGE)
        {
            agent->task_count = 0;
        }
    }

    if (target == NULL ||
        agent->fire_cooldown > 0 ||
        !combat_can_shoot_at(world, agent, target))
    {
        return;
    }

    combat_fire(population, agent, target, firearm);

    agent->fire_cooldown = FIREARM_COOLDOWN_STEPS;

    if (!agent_has_tasks(agent) || agent->path.status != PATH_STATUS_READY)
    {
        combat_face(agent, target);
    }
}

static void
combat_update_projectiles(const World *world,
                          Population *population)
{
    const f32 step = PROJECTILE_SPEED * FIXED_FRAME_TIME_32;
    Agent *near[AGENT_CAPACITY];

    for (s32 slot = 0; slot < PROJECTILE_CAPACITY; ++slot)
    {
        Projectile *projectile = &population->projectile[slot];

        if (!projectile->is_active)
        {
            continue;
        }

        const Vec3 origin = projectile->position;
        const Vec3 velocity = projectile->velocity;
        const Vec3 direction = vec3_normalize(velocity);
        Agent *shooter = agent_list_find(&population->agents, projectile->shooter_id);
        const f32 blocked = world_cast_ray(world, origin, direction, step);
        Agent *victim = NULL;
        f32 nearest = blocked;
        const Vec3 end = vec3_add(origin, vec3_scale(step, direction));
        const f32 reach = 1.0f;
        const s32 floor_low = world_get_floor((s32)f32_floor(f32_min(origin.z, end.z) - reach));
        const s32 floor_high = world_get_floor((s32)f32_floor(f32_max(origin.z, end.z) + reach));
        s32 near_count = 0;

        for (s32 floor = floor_low; floor <= floor_high && shooter != NULL; ++floor)
        {
            near_count += actor_grid_find(
                &population->actor_grid,
                &population->agents,
                floor,
                f32_min(origin.x, end.x) - reach,
                f32_min(origin.y, end.y) - reach,
                f32_max(origin.x, end.x) + reach,
                f32_max(origin.y, end.y) + reach,
                near + near_count,
                AGENT_CAPACITY - near_count);
        }

        for (s32 index = 0; index < near_count; ++index)
        {
            Agent *other = near[index];

            if (shooter->role == other->role ||
                other->condition != AGENT_CONDITION_ALIVE ||
                other->role == AGENT_ROLE_JUDGE ||
                other->role == AGENT_ROLE_TRADER)
            {
                continue;
            }

            const f32 distance = ray_hit_box(
                origin,
                direction,
                other->position,
                other->collider_radius);

            if (distance != RAY_MISS &&
                (distance < nearest ||
                 (distance == nearest && (victim == NULL || other > victim))))
            {
                victim = other;
                nearest = distance;
            }
        }

        if (victim != NULL)
        {
            projectile->is_active = 0;

            combat_strike(
                population,
                victim,
                shooter,
                projectile->damage,
                (s64)clock_get_world_seconds(&world->clock));

            continue;
        }

        if (blocked < step || --projectile->steps_left <= 0)
        {
            projectile->is_active = 0;

            continue;
        }

        projectile->position.x += velocity.x * FIXED_FRAME_TIME_32;
        projectile->position.y += velocity.y * FIXED_FRAME_TIME_32;
        projectile->position.z += velocity.z * FIXED_FRAME_TIME_32;
    }
}

static void
combat_recharge_shield(Population *population,
                       Agent *agent)
{
    if (agent->condition != AGENT_CONDITION_ALIVE ||
        population->combat_step - agent->struck_step < SHIELD_RECHARGE_DELAY_STEPS)
    {
        return;
    }

    Item *shield = combat_get_worn(agent, ITEM_TYPE_SHIELD);

    if (shield != NULL && shield->amount < 1.0f)
    {
        shield->amount = f32_min(
            1.0f,
            shield->amount + FIXED_FRAME_TIME_32 / SHIELD_RECHARGE_SECONDS);
    }
}

void
combat_update(World *world,
              Population *population)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        combat_recharge_shield(population, agent);

        if (agent->condition != AGENT_CONDITION_ALIVE ||
            agent->role == AGENT_ROLE_JUDGE ||
            agent->is_kinematic)
        {
            continue;
        }

        const Item *firearm = combat_get_worn_const(agent, ITEM_TYPE_FIREARM);

        if (firearm != NULL)
        {
            combat_update_fighter(world, population, agent, firearm);
        }
        else if (agent->role == AGENT_ROLE_MEMBER &&
                 (population->combat_step + agent->id) % COMBAT_SCAN_STEPS == 0 &&
                 combat_find_enemy(world, population, agent) != NULL)
        {
            combat_flee(population, agent);
        }
    }

    combat_update_projectiles(world, population);

    ++population->combat_step;
}

static f32
combat_get_worth(const Item *item)
{
    return item->type == ITEM_TYPE_SHIELD
        ? item->strength * item->amount
        : item->strength * item->quality;
}

static int
combat_inventory_has_room(const Agent *agent,
                          const Item *item)
{
    return (
        agent->item_count < INVENTORY_CAPACITY ||
        (ITEM_CATEGORY[item->type] == ITEM_CATEGORY_USABLE &&
         inventory_find_type(agent, item->type) != INDEX_NONE)
    );
}

static s32
combat_transfer(Agent *looter,
                Agent *body,
                const int apply)
{
    s32 taken = 0;

    if (body->condition != AGENT_CONDITION_DEAD || looter == body)
    {
        return 0;
    }

    for (s32 slot = EQUIPMENT_SLOT_HAND; slot <= EQUIPMENT_SLOT_WAIST; ++slot)
    {
        const Item *found = equipment_get_worn(body, (EquipmentSlot)slot);
        const Item *own = equipment_get_worn(looter, (EquipmentSlot)slot);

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
                equipment_take_off(body, (EquipmentSlot)slot);
                equipment_wear(looter, item);
            }
        }
        else if (combat_get_worth(&item) > combat_get_worth(own))
        {
            ++taken;

            if (apply)
            {
                const Item old = *own;

                equipment_take_off(body, (EquipmentSlot)slot);
                equipment_take_off(looter, (EquipmentSlot)slot);
                equipment_wear(looter, item);
                equipment_wear(body, old);
            }
        }
        else if (combat_inventory_has_room(looter, &item))
        {
            ++taken;

            if (apply)
            {
                equipment_take_off(body, (EquipmentSlot)slot);
                inventory_add(looter, item);
            }
        }
    }

    for (s32 index = body->item_count - 1; index >= 0; --index)
    {
        const Item item = body->item[index];

        if (!combat_inventory_has_room(looter, &item))
        {
            continue;
        }

        ++taken;

        if (apply)
        {
            inventory_add(looter, item);
            inventory_remove(body, index);
        }
    }

    return taken;
}

int
combat_can_loot(const Population *population,
                const Agent *looter,
                const Agent *body)
{
    (void)population;

    return combat_transfer((Agent *)looter, (Agent *)body, false) > 0;
}

s32
combat_loot(Population *population,
            Agent *looter,
            Agent *body)
{
    (void)population;

    return combat_transfer(looter, body, true);
}

static int
combat_body_is_claimed(const Population *population,
                       const Agent *agent,
                       const s32 body_id)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *other = &population->agents.agent[index];

        for (s32 task_index = 0; task_index < other->task_count && other != agent; ++task_index)
        {
            const Task *task = &other->task[task_index];

            if (task->type == TASK_TYPE_LOOT && task->x == body_id)
            {
                return true;
            }
        }
    }

    return false;
}

int
combat_append_loot_tasks(const World *world,
                         Population *population,
                         Agent *agent)
{
    const s32 floor = combat_get_floor(agent);
    Agent *best = NULL;
    f32 best_distance = f32_infinity();

    if (agent->condition != AGENT_CONDITION_ALIVE)
    {
        return false;
    }

    const f32 here_x = agent->position.x;
    const f32 here_y = agent->position.y;
    const f32 sight = (f32)SCAVENGE_SIGHT_RADIUS;
    Agent *near[AGENT_CAPACITY];
    const s32 near_count = actor_grid_find(
        &population->actor_grid,
        &population->agents,
        floor,
        here_x - sight,
        here_y - sight,
        here_x + sight,
        here_y + sight,
        near,
        AGENT_CAPACITY);

    for (s32 index = 0; index < near_count; ++index)
    {
        Agent *body = near[index];

        if (body->condition != AGENT_CONDITION_DEAD ||
            combat_get_floor(body) != floor)
        {
            continue;
        }

        const f32 distance = combat_get_distance(agent, body);

        if ((distance < best_distance ||
             (distance == best_distance && best != NULL && body < best)) &&
            scavenge_can_see(
                world,
                agent,
                floor,
                body->position.x,
                body->position.y) &&
            combat_can_loot(population, agent, body) &&
            !combat_body_is_claimed(population, agent, body->id))
        {
            best = body;
            best_distance = distance;
        }
    }

    if (best == NULL)
    {
        return false;
    }

    const s32 x = (s32)f32_floor(best->position.x);
    const s32 y = (s32)f32_floor(best->position.y);

    task_append(agent, TASK_TYPE_WALK, x, y, floor, 0);
    task_append(agent, TASK_TYPE_LOOT, best->id, 0, floor, 0);

    return true;
}

TaskStatus
combat_update_loot(World *world,
                   Population *population,
                   Agent *agent)
{
    Agent *body = agent_list_find(&population->agents, agent->task[0].x);

    (void)world;

    if (body == NULL ||
        combat_get_floor(body) != combat_get_floor(agent) ||
        combat_get_distance(agent, body) > LOOT_REACH)
    {
        return TASK_STATUS_FAILED;
    }

    combat_loot(population, agent, body);

    return TASK_STATUS_DONE;
}

TaskStatus
combat_update_engage(World *world,
                     Population *population,
                     Agent *agent)
{
    Task *task = &agent->task[0];
    const Agent *target = agent->target_id == AGENT_ID_NONE
        ? NULL
        : agent_list_find(&population->agents, agent->target_id);
    const s32 floor = combat_get_floor(agent);

    if (target == NULL ||
        !combat_are_enemies(population, agent, target) ||
        combat_get_floor(target) != floor ||
        combat_get_distance(agent, target) > COMBAT_CHASE_RANGE ||
        (task->phase != 0 &&
         agent->path.status == PATH_STATUS_UNREACHABLE))
    {
        agent->target_id = AGENT_ID_NONE;
        navigation_stop(population, agent);

        return TASK_STATUS_DONE;
    }

    if (combat_get_distance(agent, target) <= FIREARM_RANGE * COMBAT_ENGAGE_SHARE &&
        combat_can_shoot_at(world, agent, target))
    {
        navigation_stop(population, agent);
        combat_face(agent, target);

        task->counter = 0;

        return TASK_STATUS_RUNNING;
    }

    if (agent->stays_put)
    {
        combat_face(agent, target);

        return TASK_STATUS_RUNNING;
    }

    if (task->counter > 0)
    {
        --task->counter;

        return TASK_STATUS_RUNNING;
    }

    task->phase = 1;
    task->counter = COMBAT_CHASE_STEPS;

    navigation_request(
        population,
        agent,
        (s32)f32_floor(target->position.x),
        (s32)f32_floor(target->position.y),
        floor);

    return TASK_STATUS_RUNNING;
}

TaskStatus
combat_update_flee(World *world,
                   Population *population,
                   Agent *agent)
{
    Task *task = &agent->task[0];

    (void)world;

    if (task->phase == 0)
    {
        task->phase = 1;

        navigation_request(
            population,
            agent,
            task->x,
            task->y,
            task->floor_number);

        return TASK_STATUS_RUNNING;
    }

    const u8 status = agent->path.status;

    if (status == PATH_STATUS_IDLE)
    {
        return TASK_STATUS_DONE;
    }

    return status == PATH_STATUS_UNREACHABLE ? TASK_STATUS_FAILED : TASK_STATUS_RUNNING;
}

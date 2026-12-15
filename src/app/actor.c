// ============================================================================
// File:    src/app/actor.c
// Layer:   app
// Purpose: Storage management of the actor table declared in app/actor.h.
// ============================================================================

#include "app/actor.h"

#include <assert.h>
#include <string.h>

#include "app/constants.h"

const char *const SPECIALIZATION_NAME[SPECIALIZATION_COUNT] =
{
    "Military",
    "Religious",
    "Economic"
};

// Documented in src/app/actor.h.
void
actor_table_delete_row(ActorTable *table,
                       const s32 row)
{
    assert(row >= 0 && row < table->row_count);
    column_close_row(table->actor_id, sizeof(s32), table->row_count, row);
    column_close_row(table->actor_type, sizeof(u8), table->row_count, row);
    column_close_row(table->nation_type, sizeof(NationType), table->row_count, row);
    column_close_row(table->move_speed, sizeof(f32), table->row_count, row);
    column_close_row(table->turn_speed, sizeof(f32), table->row_count, row);
    column_close_row(table->movement_yaw, sizeof(f32), table->row_count, row);
    column_close_row(table->previous_yaw, sizeof(f32), table->row_count, row);
    column_close_row(table->collision_enabled, sizeof(u8), table->row_count, row);
    column_close_row(table->is_grounded, sizeof(u8), table->row_count, row);
    column_close_row(table->is_kinematic, sizeof(u8), table->row_count, row);
    column_close_row(table->held_block, sizeof(BlockType), table->row_count, row);
    column_close_row(table->technical_ability, sizeof(s32), table->row_count, row);
    column_close_row(table->specialization, sizeof(u8), table->row_count, row);
    column_close_row(table->gender, sizeof(u8), table->row_count, row);
    column_close_row(table->birth_seconds, sizeof(s64), table->row_count, row);
    column_close_row(table->last_birth_seconds, sizeof(s64), table->row_count, row);
    column_close_row(table->death_seconds, sizeof(s64), table->row_count, row);
    column_close_row(table->mother_id, sizeof(s32), table->row_count, row);
    column_close_row(table->father_id, sizeof(s32), table->row_count, row);
    column_close_row(table->is_child, sizeof(u8), table->row_count, row);
    column_close_row(table->name, sizeof(u16), table->row_count, row);
    column_close_row(table->activity, sizeof(u8), table->row_count, row);
    column_close_row(table->strength, sizeof(f32), table->row_count, row);
    column_close_row(table->climb_direction, sizeof(f32), table->row_count, row);
    column_close_row(table->motion, sizeof(u8), table->row_count, row);
    column_close_row(table->condition, sizeof(u8), table->row_count, row);
    column_close_row(table->level, sizeof(s32), table->row_count, row);
    column_close_row(table->home_floor, sizeof(s32), table->row_count, row);
    column_close_row(table->target_id, sizeof(s32), table->row_count, row);
    column_close_row(table->fire_cooldown, sizeof(s32), table->row_count, row);
    column_close_row(table->struck_step, sizeof(s32), table->row_count, row);
    column_close_row(table->stays_put, sizeof(u8), table->row_count, row);
    column_close_row(table->stay_steps, sizeof(s32), table->row_count, row);
    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        column_close_row(table->position[axis], sizeof(f32), table->row_count, row);
        column_close_row(table->previous_position[axis], sizeof(f32), table->row_count, row);
        column_close_row(table->position_target[axis], sizeof(f32), table->row_count, row);
        column_close_row(table->rotation_target[axis], sizeof(f32), table->row_count, row);
        column_close_row(table->velocity[axis], sizeof(f32), table->row_count, row);
        column_close_row(table->collider_radius[axis], sizeof(f32), table->row_count, row);
    }

    table->row_count -= 1;
}

// Documented in src/app/actor.h.
void
actor_table_init(ActorTable *table,
                 MemoryArena *arena,
                 const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->actor_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->actor_type = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->nation_type = (NationType *)column_reserve(arena, sizeof(NationType), capacity);
    table->move_speed = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->turn_speed = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->movement_yaw = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->previous_yaw = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->collision_enabled = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->is_grounded = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->is_kinematic = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->held_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->technical_ability = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->specialization = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->gender = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->birth_seconds = (s64 *)column_reserve(arena, sizeof(s64), capacity);
    table->last_birth_seconds = (s64 *)column_reserve(arena, sizeof(s64), capacity);
    table->death_seconds = (s64 *)column_reserve(arena, sizeof(s64), capacity);
    table->mother_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->father_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->is_child = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->name = (u16 *)column_reserve(arena, sizeof(u16), capacity);
    table->activity = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->strength = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->climb_direction = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    table->motion = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->condition = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->level = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->home_floor = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->target_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->fire_cooldown = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->struck_step = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->stays_put = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->stay_steps = (s32 *)column_reserve(arena, sizeof(s32), capacity);

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        table->position[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
        table->previous_position[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
        table->position_target[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
        table->rotation_target[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
        table->velocity[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
        table->collider_radius[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    }

    table->row_capacity = capacity;
}

// Documented in src/app/actor.h.
s32
actor_table_insert(ActorTable *table,
                   const ActorRecord *record)
{
    const s32 row = table->row_count;

    assert(record->actor_id >= 0);
    assert(row == 0 || table->actor_id[row - 1] < record->actor_id);

    table_require_room("actor", row + 1, table->row_capacity);

    table->actor_id[row] = record->actor_id;
    table->actor_type[row] = (u8)record->actor_type;
    table->nation_type[row] = record->nation_type;
    table->move_speed[row] = record->move_speed;
    table->turn_speed[row] = record->turn_speed;
    table->movement_yaw[row] = record->movement_yaw;
    table->previous_yaw[row] = record->movement_yaw;
    table->collision_enabled[row] = record->collision_enabled ? 1 : 0;
    table->is_grounded[row] = record->is_grounded ? 1 : 0;
    table->is_kinematic[row] = 0;
    table->held_block[row] = BLOCK_TYPE_NONE;
    table->technical_ability[row] = AGENT_TECHNICAL_ABILITY;
    table->specialization[row] = (u8)SPECIALIZATION_NONE;
    table->gender[row] = (u8)GENDER_MALE;
    table->birth_seconds[row] = 0;
    table->last_birth_seconds[row] = 0;
    table->death_seconds[row] = 0;
    table->mother_id[row] = TABLE_KEY_NONE;
    table->father_id[row] = TABLE_KEY_NONE;
    table->is_child[row] = 0;
    table->name[row] = ACTOR_NAME_NONE;
    table->activity[row] = (u8)ACTIVITY_REST;
    table->strength[row] = 1.0f;
    table->climb_direction[row] = 0.0f;
    table->motion[row] = (u8)ACTOR_MOTION_GRID;
    table->condition[row] = (u8)ACTOR_CONDITION_ALIVE;
    table->level[row] = 0;
    table->home_floor[row] = TABLE_ROW_NONE;
    table->target_id[row] = TABLE_KEY_NONE;
    table->fire_cooldown[row] = 0;
    table->struck_step[row] = 0;
    table->stays_put[row] = 0;
    table->stay_steps[row] = 0;

    table->position[AXIS_X][row] = record->position.x;
    table->position[AXIS_Y][row] = record->position.y;
    table->position[AXIS_Z][row] = record->position.z;

    table->previous_position[AXIS_X][row] = record->position.x;
    table->previous_position[AXIS_Y][row] = record->position.y;
    table->previous_position[AXIS_Z][row] = record->position.z;

    table->position_target[AXIS_X][row] = record->position_target.x;
    table->position_target[AXIS_Y][row] = record->position_target.y;
    table->position_target[AXIS_Z][row] = record->position_target.z;

    table->rotation_target[AXIS_X][row] = record->rotation_target.x;
    table->rotation_target[AXIS_Y][row] = record->rotation_target.y;
    table->rotation_target[AXIS_Z][row] = record->rotation_target.z;

    table->velocity[AXIS_X][row] = record->velocity.x;
    table->velocity[AXIS_Y][row] = record->velocity.y;
    table->velocity[AXIS_Z][row] = record->velocity.z;

    table->collider_radius[AXIS_X][row] = record->collider_radius.x;
    table->collider_radius[AXIS_Y][row] = record->collider_radius.y;
    table->collider_radius[AXIS_Z][row] = record->collider_radius.z;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/actor.h.
s32
actor_table_find_row(const ActorTable *table,
                     const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/actor.h.
Vec3
actor_table_get_position(const ActorTable *table,
                         const s32 row)
{
    assert(row >= 0 && row < table->row_count);

    return vec3_make(
        table->position[AXIS_X][row],
        table->position[AXIS_Y][row],
        table->position[AXIS_Z][row]
    );
}

// Documented in src/app/actor.h.
Vec3
actor_table_get_rotation_target(const ActorTable *table,
                                const s32 row)
{
    assert(row >= 0 && row < table->row_count);

    return vec3_make(
        table->rotation_target[AXIS_X][row],
        table->rotation_target[AXIS_Y][row],
        table->rotation_target[AXIS_Z][row]
    );
}

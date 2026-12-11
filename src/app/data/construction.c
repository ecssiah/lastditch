// ============================================================================
// File:    src/app/data/construction.c
// Layer:   app
// Purpose: Storage of the construction tables declared in
//          app/data/construction.h.
// ============================================================================

#include "app/data/construction.h"

#include <string.h>

#include "app/data/constants.h"

// Documented in src/app/data/construction.h.
void
structure_table_init(StructureTable *table,
                     MemoryArena *arena,
                     const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->structure_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->nation_type = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->first_slice = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->slice_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->is_complete = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->kind = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->cluster = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->floor_number = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->top_min_x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->top_min_y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->top_max_x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->top_max_y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->parent = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->other = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->ladder_x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->ladder_y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->area_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->door_count = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->door_x = (s32 *)column_reserve(arena, sizeof(s32), capacity * STRUCTURE_DOOR_COUNT);
    table->door_y = (s32 *)column_reserve(arena, sizeof(s32), capacity * STRUCTURE_DOOR_COUNT);
    table->door_axis = (u8 *)column_reserve(arena, sizeof(u8), capacity * STRUCTURE_DOOR_COUNT);
    table->door_far_x = (s32 *)column_reserve(arena, sizeof(s32), capacity * STRUCTURE_DOOR_COUNT);
    table->door_far_y = (s32 *)column_reserve(arena, sizeof(s32), capacity * STRUCTURE_DOOR_COUNT);
    table->wall_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->base_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->floor_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->is_joined = (u8 *)column_reserve(arena, sizeof(u8), capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/data/construction.h.
s32
structure_table_insert(StructureTable *table,
                       const NationType nation_type,
                       const s32 first_slice)
{
    const s32 row = table->row_count;

    table_require_room("structure", row + 1, table->row_capacity);

    table->structure_id[row] = sequence_next(&table->id_sequence);
    table->nation_type[row] = (u8)nation_type;
    table->first_slice[row] = first_slice;
    table->slice_count[row] = 0;
    table->is_complete[row] = 0;
    table->kind[row] = (u8)STRUCTURE_KIND_ROOM;
    table->cluster[row] = table->structure_id[row];
    table->floor_number[row] = ROOF_FLOOR_NUMBER;
    table->top_min_x[row] = 0;
    table->top_min_y[row] = 0;
    table->top_max_x[row] = 0;
    table->top_max_y[row] = 0;
    table->parent[row] = TABLE_ROW_NONE;
    table->other[row] = TABLE_ROW_NONE;
    table->ladder_x[row] = TABLE_ROW_NONE;
    table->ladder_y[row] = TABLE_ROW_NONE;
    table->area_id[row] = TABLE_ROW_NONE;
    table->door_count[row] = 0;
    table->wall_block[row] = (BlockType)BLOCK_TYPE_METAL1;
    table->base_block[row] = (BlockType)BLOCK_TYPE_METAL1;
    table->floor_block[row] = (BlockType)BLOCK_TYPE_METAL1;
    table->is_joined[row] = 0;

    for (s32 door = 0; door < STRUCTURE_DOOR_COUNT; ++door)
    {
        const s32 index = row * STRUCTURE_DOOR_COUNT + door;

        table->door_x[index] = 0;
        table->door_y[index] = 0;
        table->door_axis[index] = (u8)AXIS_X;
        table->door_far_x[index] = 0;
        table->door_far_y[index] = 0;
    }

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/construction.h.
void
structure_slice_table_init(StructureSliceTable *table,
                           MemoryArena *arena,
                           const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->structure = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->kind = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->x = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->y = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->z_min = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->height = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->stand_floor = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->stage = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->base_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->block_type = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->insignia_z = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->insignia_block = (BlockType *)column_reserve(arena, sizeof(BlockType), capacity);
    table->ladder_direction = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->is_post = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->window_part = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->is_built = (u8 *)column_reserve(arena, sizeof(u8), capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/data/construction.h.
s32
structure_slice_table_insert(StructureSliceTable *table,
                             const s32 structure,
                             const SliceKind kind,
                             const IVec3 cell,
                             const s32 height,
                             const s32 stand_floor,
                             const u8 stage,
                             const BlockType base_block,
                             const BlockType block_type)
{
    const s32 row = table->row_count;

    table_require_room("structure slice", row + 1, table->row_capacity);

    table->structure[row] = structure;
    table->kind[row] = (u8)kind;
    table->x[row] = cell.x;
    table->y[row] = cell.y;
    table->z_min[row] = cell.z;
    table->height[row] = height;
    table->stand_floor[row] = stand_floor;
    table->stage[row] = stage;
    table->base_block[row] = base_block;
    table->block_type[row] = block_type;
    table->insignia_z[row] = TABLE_ROW_NONE;
    table->insignia_block[row] = (BlockType)BLOCK_TYPE_NONE;
    table->ladder_direction[row] = 0;
    table->is_post[row] = 0;
    table->window_part[row] = (u8)WINDOW_PART_NONE;
    table->is_built[row] = 0;

    table->row_count = row + 1;

    return row;
}


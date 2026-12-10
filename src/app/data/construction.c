// ============================================================================
// File:    src/app/data/construction.c
// Layer:   app
// Purpose: Storage of the construction tables declared in
//          app/data/construction.h.
// ============================================================================

#include "app/data/construction.h"

#include <string.h>

// Documented in src/app/data/construction.h.
s32
structure_table_insert(StructureTable *table,
                       const NationType nation_type,
                       const s32 first_slice)
{
    const s32 row = table->row_count;
    const s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    if (capacity != table->row_capacity)
    {
        table->structure_id = (s32 *)column_resize(table->structure_id, sizeof(s32), capacity);
        table->nation_type = (u8 *)column_resize(table->nation_type, sizeof(u8), capacity);
        table->first_slice = (s32 *)column_resize(table->first_slice, sizeof(s32), capacity);
        table->slice_count = (s32 *)column_resize(table->slice_count, sizeof(s32), capacity);
        table->is_complete = (u8 *)column_resize(table->is_complete, sizeof(u8), capacity);
        table->top_min_x = (s32 *)column_resize(table->top_min_x, sizeof(s32), capacity);
        table->top_min_y = (s32 *)column_resize(table->top_min_y, sizeof(s32), capacity);
        table->top_max_x = (s32 *)column_resize(table->top_max_x, sizeof(s32), capacity);
        table->top_max_y = (s32 *)column_resize(table->top_max_y, sizeof(s32), capacity);
        table->has_upper_room = (u8 *)column_resize(table->has_upper_room, sizeof(u8), capacity);
        table->upper_min_x = (s32 *)column_resize(table->upper_min_x, sizeof(s32), capacity);
        table->upper_min_y = (s32 *)column_resize(table->upper_min_y, sizeof(s32), capacity);
        table->upper_max_x = (s32 *)column_resize(table->upper_max_x, sizeof(s32), capacity);
        table->upper_max_y = (s32 *)column_resize(table->upper_max_y, sizeof(s32), capacity);
        table->row_capacity = capacity;
    }

    table->structure_id[row] = sequence_next(&table->id_sequence);
    table->nation_type[row] = (u8)nation_type;
    table->first_slice[row] = first_slice;
    table->slice_count[row] = 0;
    table->is_complete[row] = 0;
    table->top_min_x[row] = 0;
    table->top_min_y[row] = 0;
    table->top_max_x[row] = 0;
    table->top_max_y[row] = 0;
    table->has_upper_room[row] = 0;
    table->upper_min_x[row] = 0;
    table->upper_min_y[row] = 0;
    table->upper_max_x[row] = 0;
    table->upper_max_y[row] = 0;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/construction.h.
void
structure_table_free(StructureTable *table)
{
    column_free(table->structure_id);
    column_free(table->nation_type);
    column_free(table->first_slice);
    column_free(table->slice_count);
    column_free(table->is_complete);
    column_free(table->top_min_x);
    column_free(table->top_min_y);
    column_free(table->top_max_x);
    column_free(table->top_max_y);
    column_free(table->has_upper_room);
    column_free(table->upper_min_x);
    column_free(table->upper_min_y);
    column_free(table->upper_max_x);
    column_free(table->upper_max_y);

    memset(table, 0, sizeof(*table));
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
    const s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    if (capacity != table->row_capacity)
    {
        table->structure = (s32 *)column_resize(table->structure, sizeof(s32), capacity);
        table->kind = (u8 *)column_resize(table->kind, sizeof(u8), capacity);
        table->x = (s32 *)column_resize(table->x, sizeof(s32), capacity);
        table->y = (s32 *)column_resize(table->y, sizeof(s32), capacity);
        table->z_min = (s32 *)column_resize(table->z_min, sizeof(s32), capacity);
        table->height = (s32 *)column_resize(table->height, sizeof(s32), capacity);
        table->stand_floor = (s32 *)column_resize(table->stand_floor, sizeof(s32), capacity);
        table->stage = (u8 *)column_resize(table->stage, sizeof(u8), capacity);
        table->base_block = (BlockType *)column_resize(table->base_block, sizeof(BlockType), capacity);
        table->block_type = (BlockType *)column_resize(table->block_type, sizeof(BlockType), capacity);
        table->insignia_z = (s32 *)column_resize(table->insignia_z, sizeof(s32), capacity);
        table->insignia_block = (BlockType *)column_resize(table->insignia_block, sizeof(BlockType), capacity);
        table->ladder_direction = (u8 *)column_resize(table->ladder_direction, sizeof(u8), capacity);
        table->is_built = (u8 *)column_resize(table->is_built, sizeof(u8), capacity);
        table->row_capacity = capacity;
    }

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
    table->is_built[row] = 0;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/construction.h.
void
structure_slice_table_free(StructureSliceTable *table)
{
    column_free(table->structure);
    column_free(table->kind);
    column_free(table->x);
    column_free(table->y);
    column_free(table->z_min);
    column_free(table->height);
    column_free(table->stand_floor);
    column_free(table->stage);
    column_free(table->base_block);
    column_free(table->block_type);
    column_free(table->insignia_z);
    column_free(table->insignia_block);
    column_free(table->ladder_direction);
    column_free(table->is_built);

    memset(table, 0, sizeof(*table));
}

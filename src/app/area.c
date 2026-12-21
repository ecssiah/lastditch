// ============================================================================
// File:    src/app/area.c
// Layer:   app
// Purpose: Storage and maintenance of the area table, the link table, their
//          indexes and the area change set declared in app/area.h.
// ============================================================================

#include "app/area.h"

#include <assert.h>
#include <string.h>

// Documented in src/app/area.h.
void
area_table_init(AreaTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->area_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->area_type = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    table->floor_number = (s32 *)column_reserve(arena, sizeof(s32), capacity);

    for (s32 axis = 0; axis < AREA_AXIS_COUNT; ++axis)
    {
        table->bounds_min[axis] = (s32 *)column_reserve(arena, sizeof(s32), capacity);
        table->bounds_max[axis] = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    }

    table->row_capacity = capacity;
}

// Documented in src/app/area.h.
s32
area_table_insert(AreaTable *table,
                  const AreaRecord *record)
{
    const s32 row = key_column_find_insert_row(table->area_id, table->row_count, record->area_id);
    const s32 row_count = table->row_count;

    assert(record->area_id >= 0);
    assert(record->floor_number >= 0 && record->floor_number < FLOOR_COUNT);
    assert(row == row_count || table->area_id[row] != record->area_id);

    table_require_room("area", row_count + 1, table->row_capacity);

    column_open_row(table->area_id, sizeof(s32), row_count, row);
    column_open_row(table->area_type, sizeof(u8), row_count, row);
    column_open_row(table->floor_number, sizeof(s32), row_count, row);

    for (s32 axis = 0; axis < AREA_AXIS_COUNT; ++axis)
    {
        column_open_row(table->bounds_min[axis], sizeof(s32), row_count, row);
        column_open_row(table->bounds_max[axis], sizeof(s32), row_count, row);
    }

    table->area_id[row] = record->area_id;
    table->area_type[row] = (u8)record->area_type;
    table->floor_number[row] = record->floor_number;
    table->bounds_min[AXIS_X][row] = record->bounds.min.x;
    table->bounds_min[AXIS_Y][row] = record->bounds.min.y;
    table->bounds_max[AXIS_X][row] = record->bounds.max.x;
    table->bounds_max[AXIS_Y][row] = record->bounds.max.y;

    table->row_count = row_count + 1;
    table->revision += 1;

    return row;
}

// Documented in src/app/area.h.
void
area_table_delete(AreaTable *table,
                  const s32 area_id)
{
    const s32 row = area_table_find_row(table, area_id);
    const s32 row_count = table->row_count;

    assert(row != TABLE_ROW_NONE);

    if (row == TABLE_ROW_NONE)
    {
        return;
    }

    column_close_row(table->area_id, sizeof(s32), row_count, row);
    column_close_row(table->area_type, sizeof(u8), row_count, row);
    column_close_row(table->floor_number, sizeof(s32), row_count, row);

    for (s32 axis = 0; axis < AREA_AXIS_COUNT; ++axis)
    {
        column_close_row(table->bounds_min[axis], sizeof(s32), row_count, row);
        column_close_row(table->bounds_max[axis], sizeof(s32), row_count, row);
    }

    table->row_count = row_count - 1;
    table->revision += 1;
}

// Documented in src/app/area.h.
s32
area_table_find_row(const AreaTable *table,
                    const s32 area_id)
{
    return key_column_find_row(table->area_id, table->row_count, area_id);
}

// Documented in src/app/area.h.
AreaRecord
area_table_get_record(const AreaTable *table,
                      const s32 row)
{
    assert(row >= 0 && row < table->row_count);

    AreaRecord record;
    record.area_id = table->area_id[row];
    record.area_type = (AreaType)table->area_type[row];
    record.floor_number = table->floor_number[row];
    record.bounds = area_table_get_bounds(table, row);

    return record;
}

// Documented in src/app/area.h.
IBounds2
area_table_get_bounds(const AreaTable *table,
                      const s32 row)
{
    assert(row >= 0 && row < table->row_count);

    return ibounds2_make(
        table->bounds_min[AXIS_X][row],
        table->bounds_min[AXIS_Y][row],
        table->bounds_max[AXIS_X][row],
        table->bounds_max[AXIS_Y][row]
    );
}

// Documented in src/app/area.h.
void
area_table_clear(AreaTable *table)
{
    table->row_count = 0;
    table->revision += 1;
}

// Documented in src/app/area.h.
void
link_table_init(LinkTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->link_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->area_1_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->area_2_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->link_type = (u8 *)column_reserve(arena, sizeof(u8), capacity);
    s32 axis;
    table->axis = (u8 *)column_reserve(arena, sizeof(u8), capacity);

    for (axis = 0; axis < AREA_AXIS_COUNT; ++axis)
    {
        table->position[axis] = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    }

    table->row_capacity = capacity;
}

// Documented in src/app/area.h.
s32
link_table_insert(LinkTable *table,
                  const LinkRecord *record)
{
    const s32 row = key_column_find_insert_row(table->link_id, table->row_count, record->link_id);
    const s32 row_count = table->row_count;

    assert(record->link_id >= 0);
    assert(row == row_count || table->link_id[row] != record->link_id);

    table_require_room("link", row_count + 1, table->row_capacity);

    column_open_row(table->link_id, sizeof(s32), row_count, row);
    column_open_row(table->area_1_id, sizeof(s32), row_count, row);
    column_open_row(table->area_2_id, sizeof(s32), row_count, row);
    column_open_row(table->link_type, sizeof(u8), row_count, row);
    s32 axis;
    column_open_row(table->axis, sizeof(u8), row_count, row);

    for (axis = 0; axis < AREA_AXIS_COUNT; ++axis)
    {
        column_open_row(table->position[axis], sizeof(s32), row_count, row);
    }

    table->link_id[row] = record->link_id;
    table->area_1_id[row] = record->area_1_id;
    table->area_2_id[row] = record->area_2_id;
    table->link_type[row] = (u8)record->link_type;
    table->axis[row] = (u8)record->axis;
    table->position[AXIS_X][row] = record->position.x;
    table->position[AXIS_Y][row] = record->position.y;

    table->row_count = row_count + 1;
    table->revision += 1;

    return row;
}

// Documented in src/app/area.h.
void
link_table_delete(LinkTable *table,
                  const s32 link_id)
{
    const s32 row = link_table_find_row(table, link_id);
    const s32 row_count = table->row_count;

    assert(row != TABLE_ROW_NONE);

    if (row == TABLE_ROW_NONE)
    {
        return;
    }

    column_close_row(table->link_id, sizeof(s32), row_count, row);
    column_close_row(table->area_1_id, sizeof(s32), row_count, row);
    column_close_row(table->area_2_id, sizeof(s32), row_count, row);
    column_close_row(table->link_type, sizeof(u8), row_count, row);
    s32 axis;
    column_close_row(table->axis, sizeof(u8), row_count, row);

    for (axis = 0; axis < AREA_AXIS_COUNT; ++axis)
    {
        column_close_row(table->position[axis], sizeof(s32), row_count, row);
    }

    table->row_count = row_count - 1;
    table->revision += 1;
}

// Documented in src/app/area.h.
s32
link_table_find_row(const LinkTable *table,
                    const s32 link_id)
{
    return key_column_find_row(table->link_id, table->row_count, link_id);
}

// Documented in src/app/area.h.
LinkRecord
link_table_get_record(const LinkTable *table,
                      const s32 row)
{
    assert(row >= 0 && row < table->row_count);

    LinkRecord record;
    record.link_id = table->link_id[row];
    record.area_1_id = table->area_1_id[row];
    record.area_2_id = table->area_2_id[row];
    record.link_type = (LinkType)table->link_type[row];
    record.axis = (Axis)table->axis[row];
    record.position = ivec2_make(table->position[AXIS_X][row], table->position[AXIS_Y][row]);

    return record;
}

// Documented in src/app/area.h.
void
area_floor_index_init(AreaFloorIndex *index,
                      MemoryArena *arena,
                      const s32 area_capacity)
{
    memset(index, 0, sizeof(*index));

    index->area_row = (s32 *)column_reserve(arena, sizeof(s32), area_capacity);
    index->row_capacity = area_capacity;
    index->square_offset = (s32 *)column_reserve(arena, sizeof(s32), AREA_SQUARE_COUNT + 1);
    index->square_area_row = (s32 *)column_reserve(arena, sizeof(s32), AREA_SQUARE_ENTRY_CAPACITY);
    index->square_capacity = AREA_SQUARE_ENTRY_CAPACITY;
}

// ----------------------------------------------------------------------------
// Function: area_get_square_range
// Purpose:  Finds the squares of its floor an area reaches into, along one axis.
// Params:   bounds_min - first cell of the area along the axis
//           bounds_max - cell past the last along the axis
//           first      - receives the first square
//           last       - receives the last square
// Returns:  nothing
// Reads:    arguments only
// Writes:   first, last
// ----------------------------------------------------------------------------
static void
area_get_square_range(const s32 bounds_min,
                      const s32 bounds_max,
                      s32 *first,
                      s32 *last)
{
    *first = s32_max(0, bounds_min / AREA_SQUARE_CELLS);
    *last = s32_min(AREA_SQUARE_SIDE - 1, (bounds_max - 1) / AREA_SQUARE_CELLS);
}

// Documented in src/app/area.h.
void
area_link_index_init(AreaLinkIndex *index,
                     MemoryArena *arena,
                     const s32 area_capacity,
                     const s32 link_capacity)
{
    memset(index, 0, sizeof(*index));

    index->offset = (s32 *)column_reserve(arena, sizeof(s32), area_capacity + 2);
    index->offset_capacity = area_capacity + 2;
    index->link_row = (s32 *)column_reserve(arena, sizeof(s32), 2 * link_capacity);
    index->row_capacity = 2 * link_capacity;
}

// Documented in src/app/area.h.
void
area_change_set_init(AreaChangeSet *change_set,
                     MemoryArena *arena,
                     const s32 capacity)
{
    memset(change_set, 0, sizeof(*change_set));

    area_table_init(&change_set->insert, arena, capacity);

    change_set->delete_area_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    change_set->delete_capacity = capacity;
}

// Documented in src/app/area.h.
void
area_floor_index_build(AreaFloorIndex *index,
                       const AreaTable *table)
{
    table_require_room("area floor index", table->row_count, index->row_capacity);

    s32 floor_number;
    for (floor_number = 0; floor_number <= FLOOR_COUNT; ++floor_number)
    {
        index->offset[floor_number] = 0;
    }

    // Count the areas of each floor, one slot to the right, ...
    for (s32 row = 0; row < table->row_count; ++row)
    {
        index->offset[table->floor_number[row] + 1] += 1;
    }

    s32 cursor[FLOOR_COUNT];
    // ... turn the counts into the start offset of each floor, ...
    for (floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        index->offset[floor_number + 1] += index->offset[floor_number];
        cursor[floor_number] = index->offset[floor_number];
    }

    // ... and drop each row into the next free entry of its floor. Rows are
    // visited in key order, so every group ends up in key order as well.
    for (s32 row = 0; row < table->row_count; ++row)
    {
        index->area_row[cursor[table->floor_number[row]]++] = row;
    }

    // The squares, sorted the same way: counted, offset, and filled in key order.
    memset(index->square_offset, 0, sizeof(s32) * (AREA_SQUARE_COUNT + 1));

    for (s32 pass = 0; pass < 2; ++pass)
    {
        for (s32 row = 0; row < table->row_count; ++row)
        {
            const s32 floor_base = table->floor_number[row] * AREA_SQUARE_SIDE * AREA_SQUARE_SIDE;
            s32 x_first;
            s32 x_last;
            s32 y_first;
            s32 y_last;

            area_get_square_range(
                table->bounds_min[AXIS_X][row],
                table->bounds_max[AXIS_X][row],
                &x_first,
                &x_last
            );
            area_get_square_range(
                table->bounds_min[AXIS_Y][row],
                table->bounds_max[AXIS_Y][row],
                &y_first,
                &y_last
            );

            for (s32 square_y = y_first; square_y <= y_last; ++square_y)
            {
                for (s32 square_x = x_first; square_x <= x_last; ++square_x)
                {
                    const s32 square = floor_base + square_x + square_y * AREA_SQUARE_SIDE;

                    if (pass == 0)
                    {
                        index->square_offset[square + 1] += 1;
                    }
                    else
                    {
                        index->square_area_row[index->square_offset[square]++] = row;
                    }
                }
            }
        }

        if (pass == 0)
        {
            for (s32 square = 0; square < AREA_SQUARE_COUNT; ++square)
            {
                index->square_offset[square + 1] += index->square_offset[square];
            }

            table_require_room(
                "area square index",
                index->square_offset[AREA_SQUARE_COUNT],
                index->square_capacity
            );
        }
    }

    // Filling moved each square's offset to the start of the next; move them back.
    for (s32 square = AREA_SQUARE_COUNT; square > 0; --square)
    {
        index->square_offset[square] = index->square_offset[square - 1];
    }

    index->square_offset[0] = 0;
    index->area_revision = table->revision;
}

// Documented in src/app/area.h.
s32
area_floor_index_find_overlapping(const AreaFloorIndex *index,
                                  const AreaTable *table,
                                  const IBounds2 bounds,
                                  const s32 floor_number,
                                  s32 *rows,
                                  const s32 capacity)
{
    assert(index->area_revision == table->revision);

    const s32 x_min = s32_max(0, bounds.min.x);
    const s32 y_min = s32_max(0, bounds.min.y);
    const s32 x_max = s32_min(WORLD_SIZE_IN_CELLS, bounds.max.x);
    const s32 y_max = s32_min(WORLD_SIZE_IN_CELLS, bounds.max.y);
    s32 count = 0;

    if (x_min >= x_max || y_min >= y_max || floor_number < 0 || floor_number >= FLOOR_COUNT)
    {
        return 0;
    }

    for (
        s32 square_y = y_min / AREA_SQUARE_CELLS;
        square_y <= (y_max - 1) / AREA_SQUARE_CELLS;
        ++square_y
    )
    {
        for (
            s32 square_x = x_min / AREA_SQUARE_CELLS;
            square_x <= (x_max - 1) / AREA_SQUARE_CELLS;
            ++square_x
        )
        {
            const s32 square = (
                square_x +
                square_y * AREA_SQUARE_SIDE +
                floor_number * AREA_SQUARE_SIDE * AREA_SQUARE_SIDE
            );

            for (
                s32 entry = index->square_offset[square];
                entry < index->square_offset[square + 1];
                ++entry
            )
            {
                const s32 row = index->square_area_row[entry];

                if (!ibounds2_overlaps(area_table_get_bounds(table, row), bounds))
                {
                    continue;
                }

                // An area reaching into several squares is listed once; the list is
                // kept in ascending order as it grows.
                s32 at = count;

                while (at > 0 && rows[at - 1] > row)
                {
                    --at;
                }

                if (at > 0 && rows[at - 1] == row)
                {
                    continue;
                }

                table_require_room("area overlap search", count + 1, capacity);

                for (s32 move = count; move > at; --move)
                {
                    rows[move] = rows[move - 1];
                }

                rows[at] = row;
                ++count;
            }
        }
    }

    return count;
}

// Documented in src/app/area.h.
const s32 *
area_floor_index_get_rows(const AreaFloorIndex *index,
                          const AreaTable *table,
                          const s32 floor_number,
                          s32 *row_count)
{
    assert(index->area_revision == table->revision);
    assert(floor_number >= 0 && floor_number < FLOOR_COUNT);

    (void)table;

    *row_count = index->offset[floor_number + 1] - index->offset[floor_number];

    return index->area_row + index->offset[floor_number];
}

// Documented in src/app/area.h.
void
area_link_index_build(AreaLinkIndex *index,
                      const AreaTable *area_table,
                      const LinkTable *link_table)
{
    const s32 area_count = area_table->row_count;
    const s32 entry_count = 2 * link_table->row_count;

    // The build needs one scratch slot beyond the area_count + 1 offsets.
    table_require_room("area link index offsets", area_count + 2, index->offset_capacity);
    table_require_room("area link index", entry_count, index->row_capacity);

    s32 link_row;

    for (s32 area_row = 0; area_row < area_count + 2; ++area_row)
    {
        index->offset[area_row] = 0;
    }

    // Count the links of each area, two slots to the right, ...
    for (link_row = 0; link_row < link_table->row_count; ++link_row)
    {
        const s32 area_1_row = area_table_find_row(area_table, link_table->area_1_id[link_row]);
        const s32 area_2_row = area_table_find_row(area_table, link_table->area_2_id[link_row]);

        assert(area_1_row != TABLE_ROW_NONE && area_2_row != TABLE_ROW_NONE);

        index->offset[area_1_row + 2] += 1;
        index->offset[area_2_row + 2] += 1;
    }

    // ... turn the counts into start offsets, now one slot to the right, ...
    for (s32 area_row = 0; area_row < area_count; ++area_row)
    {
        index->offset[area_row + 2] += index->offset[area_row + 1];
    }

    // ... and use each start offset as the fill cursor of its area. When the
    // loop ends every cursor has advanced to the end of its group, which is
    // the start of the next one: the offsets are then in their final slots.
    // Links are visited in key order, so every group ends up in key order.
    for (link_row = 0; link_row < link_table->row_count; ++link_row)
    {
        const s32 area_1_row = area_table_find_row(area_table, link_table->area_1_id[link_row]);
        const s32 area_2_row = area_table_find_row(area_table, link_table->area_2_id[link_row]);

        index->link_row[index->offset[area_1_row + 1]++] = link_row;
        index->link_row[index->offset[area_2_row + 1]++] = link_row;
    }

    index->area_revision = area_table->revision;
    index->link_revision = link_table->revision;
}

// Documented in src/app/area.h.
const s32 *
area_link_index_get_rows(const AreaLinkIndex *index,
                         const AreaTable *area_table,
                         const LinkTable *link_table,
                         const s32 area_row,
                         s32 *row_count)
{
    assert(index->area_revision == area_table->revision);
    assert(index->link_revision == link_table->revision);
    assert(area_row >= 0 && area_row < area_table->row_count);

    (void)area_table;
    (void)link_table;

    *row_count = index->offset[area_row + 1] - index->offset[area_row];

    return index->link_row + index->offset[area_row];
}

// Documented in src/app/area.h.
void
area_change_set_stage_insert(AreaChangeSet *change_set,
                             const AreaRecord *record)
{
    area_table_insert(&change_set->insert, record);
}

// Documented in src/app/area.h.
void
area_change_set_stage_delete(AreaChangeSet *change_set,
                             const s32 area_id)
{
    table_require_room(
        "area change set",
        change_set->delete_count + 1,
        change_set->delete_capacity
    );

    change_set->delete_area_id[change_set->delete_count++] = area_id;
}

// Documented in src/app/area.h.
void
area_change_set_apply(AreaChangeSet *change_set,
                      AreaTable *table)
{
    for (s32 index = 0; index < change_set->delete_count; ++index)
    {
        area_table_delete(table, change_set->delete_area_id[index]);
    }

    for (s32 row = 0; row < change_set->insert.row_count; ++row)
    {
        const AreaRecord record = area_table_get_record(&change_set->insert, row);

        area_table_insert(table, &record);
    }

    change_set->delete_count = 0;
    area_table_clear(&change_set->insert);
}

// Documented in src/app/area.h.
s32
area_floor_index_find(const AreaFloorIndex *index,
                      const AreaTable *table,
                      const s32 x,
                      const s32 y,
                      const s32 floor_number)
{
    assert(index->area_revision == table->revision);

    if (
        x < 0 ||
        y < 0 ||
        x >= WORLD_SIZE_IN_CELLS ||
        y >= WORLD_SIZE_IN_CELLS ||
        floor_number < 0 ||
        floor_number >= FLOOR_COUNT
    )
    {
        return TABLE_ROW_NONE;
    }

    const s32 square = (
        x / AREA_SQUARE_CELLS +
        y / AREA_SQUARE_CELLS * AREA_SQUARE_SIDE +
        floor_number * AREA_SQUARE_SIDE * AREA_SQUARE_SIDE
    );

    for (
        s32 entry = index->square_offset[square];
        entry < index->square_offset[square + 1];
        ++entry
    )
    {
        const s32 row = index->square_area_row[entry];

        if (x >= table->bounds_min[AXIS_X][row] && x < table->bounds_max[AXIS_X][row] &&
            y >= table->bounds_min[AXIS_Y][row] && y < table->bounds_max[AXIS_Y][row])
        {
            return row;
        }
    }

    return TABLE_ROW_NONE;
}

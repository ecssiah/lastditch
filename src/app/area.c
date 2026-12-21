// ============================================================================
// File:    src/app/area.c
// Layer:   app
// Purpose: Storage and maintenance of the area list, the link list, their
//          indexes and the area change set declared in app/area.h.
// ============================================================================

#include "app/area.h"

#include <assert.h>
#include <string.h>


// Sets up an empty area list that can hold capacity areas, taking its room from the arena.
void
area_list_init(AreaList *list,
               MemoryArena *arena,
               const s32 capacity)
{
    memset(list, 0, sizeof(*list));

    list->area = (Area *)memory_arena_push(arena, sizeof(Area), capacity);
    list->capacity = capacity;
}

// Issues the next area id, greater than every id issued before it.
s32
area_list_issue_id(AreaList *list)
{
    return list->next_id++;
}

// Adds an area in id order, shifting the areas after it, and returns where it was stored.
Area *
area_list_insert(AreaList *list,
                 const Area *area)
{
    s32 low = 0;
    s32 high = list->count;

    assert(area->area_id >= 0);
    assert(area->floor_number >= 0 && area->floor_number < FLOOR_COUNT);

    while (low < high)
    {
        const s32 middle = low + (high - low) / 2;

        if (list->area[middle].area_id < area->area_id)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    assert(low == list->count || list->area[low].area_id != area->area_id);

    memory_require_room("area", list->count + 1, list->capacity);

    memmove(
        &list->area[low + 1],
        &list->area[low],
        sizeof(Area) * (size_t)(list->count - low)
    );

    list->area[low] = *area;
    list->count += 1;
    list->revision += 1;

    return &list->area[low];
}

// Removes the area with the given id, shifting the areas after it.
void
area_list_delete(AreaList *list,
                 const s32 area_id)
{
    const Area *area = area_list_find(list, area_id);

    assert(area != NULL);

    if (area == NULL)
    {
        return;
    }

    const s32 index = area_list_get_index(list, area);

    memmove(
        &list->area[index],
        &list->area[index + 1],
        sizeof(Area) * (size_t)(list->count - index - 1)
    );

    list->count -= 1;
    list->revision += 1;
}

// Finds the area with the given id by binary search, or returns NULL.
Area *
area_list_find(const AreaList *list,
               const s32 area_id)
{
    s32 low = 0;
    s32 high = list->count;

    while (low < high)
    {
        const s32 middle = low + (high - low) / 2;

        if (list->area[middle].area_id < area_id)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    if (low < list->count && list->area[low].area_id == area_id)
    {
        return &list->area[low];
    }

    return NULL;
}

// Gives the place of an area of the list in its array.
s32
area_list_get_index(const AreaList *list,
                    const Area *area)
{
    const s32 index = (s32)(area - list->area);

    assert(index >= 0 && index < list->count);

    return index;
}

// Empties the list. Ids already issued are not reissued.
void
area_list_clear(AreaList *list)
{
    list->count = 0;
    list->revision += 1;
}

// Sets up an empty link list that can hold capacity links, taking its room from the arena.
void
link_list_init(LinkList *list,
               MemoryArena *arena,
               const s32 capacity)
{
    memset(list, 0, sizeof(*list));

    list->link = (Link *)memory_arena_push(arena, sizeof(Link), capacity);
    list->capacity = capacity;
}

// Issues the next link id, greater than every id issued before it.
s32
link_list_issue_id(LinkList *list)
{
    return list->next_id++;
}

// Adds a link in id order, shifting the links after it, and returns where it was stored.
Link *
link_list_insert(LinkList *list,
                 const Link *link)
{
    s32 low = 0;
    s32 high = list->count;

    assert(link->link_id >= 0);

    while (low < high)
    {
        const s32 middle = low + (high - low) / 2;

        if (list->link[middle].link_id < link->link_id)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    assert(low == list->count || list->link[low].link_id != link->link_id);

    memory_require_room("link", list->count + 1, list->capacity);

    memmove(
        &list->link[low + 1],
        &list->link[low],
        sizeof(Link) * (size_t)(list->count - low)
    );

    list->link[low] = *link;
    list->count += 1;
    list->revision += 1;

    return &list->link[low];
}

// Removes the link with the given id, shifting the links after it.
void
link_list_delete(LinkList *list,
                 const s32 link_id)
{
    const Link *link = link_list_find(list, link_id);

    assert(link != NULL);

    if (link == NULL)
    {
        return;
    }

    const s32 index = link_list_get_index(list, link);

    memmove(
        &list->link[index],
        &list->link[index + 1],
        sizeof(Link) * (size_t)(list->count - index - 1)
    );

    list->count -= 1;
    list->revision += 1;
}

// Finds the link with the given id by binary search, or returns NULL.
Link *
link_list_find(const LinkList *list,
               const s32 link_id)
{
    s32 low = 0;
    s32 high = list->count;

    while (low < high)
    {
        const s32 middle = low + (high - low) / 2;

        if (list->link[middle].link_id < link_id)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    if (low < list->count && list->link[low].link_id == link_id)
    {
        return &list->link[low];
    }

    return NULL;
}

// Gives the place of a link of the list in its array.
s32
link_list_get_index(const LinkList *list,
                    const Link *link)
{
    const s32 index = (s32)(link - list->link);

    assert(index >= 0 && index < list->count);

    return index;
}

// Sets up an empty floor index with room for area_capacity areas.
void
area_floor_index_init(AreaFloorIndex *index,
                      MemoryArena *arena,
                      const s32 area_capacity)
{
    memset(index, 0, sizeof(*index));

    index->area_row = (s32 *)memory_arena_push(arena, sizeof(s32), area_capacity);
    index->row_capacity = area_capacity;
    index->square_offset = (s32 *)memory_arena_push(arena, sizeof(s32), AREA_SQUARE_COUNT + 1);
    index->square_area_row = (s32 *)memory_arena_push(
        arena,
        sizeof(s32),
        AREA_SQUARE_ENTRY_CAPACITY
    );
    index->square_capacity = AREA_SQUARE_ENTRY_CAPACITY;
}

// Finds the squares of its floor an area reaches into, along one axis.
static void
area_get_square_range(const s32 bounds_min,
                      const s32 bounds_max,
                      s32 *first,
                      s32 *last)
{
    *first = s32_max(0, bounds_min / AREA_SQUARE_CELLS);
    *last = s32_min(AREA_SQUARE_SIDE - 1, (bounds_max - 1) / AREA_SQUARE_CELLS);
}

// Sets up an empty link index with room for the given numbers of areas and links.
void
area_link_index_init(AreaLinkIndex *index,
                     MemoryArena *arena,
                     const s32 area_capacity,
                     const s32 link_capacity)
{
    memset(index, 0, sizeof(*index));

    index->offset = (s32 *)memory_arena_push(arena, sizeof(s32), area_capacity + 2);
    index->offset_capacity = area_capacity + 2;
    index->link_index = (s32 *)memory_arena_push(arena, sizeof(s32), 2 * link_capacity);
    index->row_capacity = 2 * link_capacity;
}

// Sets up an empty change set that can stage capacity inserts and capacity deletes.
void
area_change_set_init(AreaChangeSet *change_set,
                     MemoryArena *arena,
                     const s32 capacity)
{
    memset(change_set, 0, sizeof(*change_set));

    area_list_init(&change_set->insert, arena, capacity);

    change_set->delete_area_id = (s32 *)memory_arena_push(arena, sizeof(s32), capacity);
    change_set->delete_capacity = capacity;
}

// Sorts the areas of the list by floor and by square, each group in id order.
void
area_floor_index_build(AreaFloorIndex *index,
                       const AreaList *list)
{
    memory_require_room("area floor index", list->count, index->row_capacity);

    s32 floor_number;
    for (floor_number = 0; floor_number <= FLOOR_COUNT; ++floor_number)
    {
        index->offset[floor_number] = 0;
    }

    // Count the areas of each floor, one slot to the right, ...
    for (s32 area_index = 0; area_index < list->count; ++area_index)
    {
        index->offset[list->area[area_index].floor_number + 1] += 1;
    }

    s32 cursor[FLOOR_COUNT];
    // ... turn the counts into the start offset of each floor, ...
    for (floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        index->offset[floor_number + 1] += index->offset[floor_number];
        cursor[floor_number] = index->offset[floor_number];
    }

    // ... and drop each area into the next free entry of its floor. Areas are visited in id
    // order, so every group ends up in id order as well.
    for (s32 area_index = 0; area_index < list->count; ++area_index)
    {
        index->area_row[cursor[list->area[area_index].floor_number]++] = area_index;
    }

    // The squares, sorted the same way: counted, offset, and filled in id order.
    memset(index->square_offset, 0, sizeof(s32) * (AREA_SQUARE_COUNT + 1));

    for (s32 pass = 0; pass < 2; ++pass)
    {
        for (s32 area_index = 0; area_index < list->count; ++area_index)
        {
            const Area *area = &list->area[area_index];
            const s32 floor_base = area->floor_number * AREA_SQUARE_SIDE * AREA_SQUARE_SIDE;
            s32 x_first;
            s32 x_last;
            s32 y_first;
            s32 y_last;

            area_get_square_range(area->bounds.min.x, area->bounds.max.x, &x_first, &x_last);
            area_get_square_range(area->bounds.min.y, area->bounds.max.y, &y_first, &y_last);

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
                        index->square_area_row[index->square_offset[square]++] = area_index;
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

            memory_require_room(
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
    index->area_revision = list->revision;
}

// Finds every area overlapping the bounds on a floor, in ascending area index order, and returns
// how many. Asks for room and exits when capacity is too small.
s32
area_floor_index_find_overlapping(const AreaFloorIndex *index,
                                  const AreaList *list,
                                  const IBounds2 bounds,
                                  const s32 floor_number,
                                  Area **found,
                                  const s32 capacity)
{
    assert(index->area_revision == list->revision);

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
                Area *area = &list->area[index->square_area_row[entry]];

                if (!ibounds2_overlaps(area->bounds, bounds))
                {
                    continue;
                }

                // An area reaching into several squares is listed once; the list is kept in
                // ascending order as it grows, and areas are in id order in the array.
                s32 at = count;

                while (at > 0 && found[at - 1] > area)
                {
                    --at;
                }

                if (at > 0 && found[at - 1] == area)
                {
                    continue;
                }

                memory_require_room("area overlap search", count + 1, capacity);

                for (s32 move = count; move > at; --move)
                {
                    found[move] = found[move - 1];
                }

                found[at] = area;
                ++count;
            }
        }
    }

    return count;
}

// Gives the indices of the areas of a floor, in id order, and how many there are.
const s32 *
area_floor_index_get_indices(const AreaFloorIndex *index,
                             const AreaList *list,
                             const s32 floor_number,
                             s32 *count)
{
    assert(index->area_revision == list->revision);
    assert(floor_number >= 0 && floor_number < FLOOR_COUNT);

    (void)list;

    *count = index->offset[floor_number + 1] - index->offset[floor_number];

    return index->area_row + index->offset[floor_number];
}

// Groups the links by the areas they join, each group in id order.
void
area_link_index_build(AreaLinkIndex *index,
                      const AreaList *areas,
                      const LinkList *links)
{
    const s32 area_count = areas->count;
    const s32 entry_count = 2 * links->count;

    // The build needs one scratch slot beyond the area_count + 1 offsets.
    memory_require_room("area link index offsets", area_count + 2, index->offset_capacity);
    memory_require_room("area link index", entry_count, index->row_capacity);

    s32 link_i;

    for (s32 area_i = 0; area_i < area_count + 2; ++area_i)
    {
        index->offset[area_i] = 0;
    }

    // Count the links of each area, two slots to the right, ...
    for (link_i = 0; link_i < links->count; ++link_i)
    {
        const Area *area_1 = area_list_find(areas, links->link[link_i].area_1_id);
        const Area *area_2 = area_list_find(areas, links->link[link_i].area_2_id);

        assert(area_1 != NULL && area_2 != NULL);

        index->offset[area_list_get_index(areas, area_1) + 2] += 1;
        index->offset[area_list_get_index(areas, area_2) + 2] += 1;
    }

    // ... turn the counts into start offsets, now one slot to the right, ...
    for (s32 area_i = 0; area_i < area_count; ++area_i)
    {
        index->offset[area_i + 2] += index->offset[area_i + 1];
    }

    // ... and use each start offset as the fill cursor of its area. When the loop ends every
    // cursor has advanced to the end of its group, which is the start of the next one: the
    // offsets are then in their final slots. Links are visited in id order, so every group ends
    // up in id order.
    for (link_i = 0; link_i < links->count; ++link_i)
    {
        const Area *area_1 = area_list_find(areas, links->link[link_i].area_1_id);
        const Area *area_2 = area_list_find(areas, links->link[link_i].area_2_id);

        index->link_index[index->offset[area_list_get_index(areas, area_1) + 1]++] = link_i;
        index->link_index[index->offset[area_list_get_index(areas, area_2) + 1]++] = link_i;
    }

    index->area_revision = areas->revision;
    index->link_revision = links->revision;
}

// Gives the indices of the links touching an area, in id order, and how many there are.
const s32 *
area_link_index_get_indices(const AreaLinkIndex *index,
                            const AreaList *areas,
                            const LinkList *links,
                            const Area *area,
                            s32 *count)
{
    assert(index->area_revision == areas->revision);
    assert(index->link_revision == links->revision);

    const s32 area_index = area_list_get_index(areas, area);

    *count = index->offset[area_index + 1] - index->offset[area_index];

    return index->link_index + index->offset[area_index];
}

// Stages an area to be inserted when the change set is applied.
void
area_change_set_stage_insert(AreaChangeSet *change_set,
                             const Area *area)
{
    area_list_insert(&change_set->insert, area);
}

// Stages the deletion of an area to happen when the change set is applied.
void
area_change_set_stage_delete(AreaChangeSet *change_set,
                             const s32 area_id)
{
    memory_require_room(
        "area change set",
        change_set->delete_count + 1,
        change_set->delete_capacity
    );

    change_set->delete_area_id[change_set->delete_count++] = area_id;
}

// Applies the staged deletes, then the staged inserts, and empties the change set.
void
area_change_set_apply(AreaChangeSet *change_set,
                      AreaList *list)
{
    for (s32 index = 0; index < change_set->delete_count; ++index)
    {
        area_list_delete(list, change_set->delete_area_id[index]);
    }

    for (s32 index = 0; index < change_set->insert.count; ++index)
    {
        area_list_insert(list, &change_set->insert.area[index]);
    }

    change_set->delete_count = 0;
    area_list_clear(&change_set->insert);
}

// Finds the area holding a cell of a floor, or returns NULL when none does.
Area *
area_floor_index_find(const AreaFloorIndex *index,
                      const AreaList *list,
                      const s32 x,
                      const s32 y,
                      const s32 floor_number)
{
    assert(index->area_revision == list->revision);

    if (
        x < 0 ||
        y < 0 ||
        x >= WORLD_SIZE_IN_CELLS ||
        y >= WORLD_SIZE_IN_CELLS ||
        floor_number < 0 ||
        floor_number >= FLOOR_COUNT
    )
    {
        return NULL;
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
        Area *area = &list->area[index->square_area_row[entry]];

        if (
            x >= area->bounds.min.x && x < area->bounds.max.x &&
            y >= area->bounds.min.y && y < area->bounds.max.y
        )
        {
            return area;
        }
    }

    return NULL;
}

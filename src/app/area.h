#ifndef APP_AREA_H
#define APP_AREA_H

#include "app/constants.h"

#include "core/geometry.h"
#include "core/memory.h"
#include "core/types.h"

#define AREA_AXIS_COUNT 2

typedef enum AreaType
{
    AREA_TYPE_FREE,
    AREA_TYPE_ROOM,
    AREA_TYPE_ELEVATOR_TOP,
    AREA_TYPE_ELEVATOR_MID,
    AREA_TYPE_ELEVATOR_BASE,
    AREA_TYPE_TEMPLE,
    AREA_TYPE_PLATFORM,
    AREA_TYPE_COUNT
} AreaType;

typedef struct Area
{
    s32 area_id;
    AreaType area_type;
    s32 floor_number;
    IBounds2 bounds;
} Area;

typedef struct AreaList
{
    Area *area;
    s32 count;
    s32 capacity;
    u32 revision;
    s32 next_id;
} AreaList;

typedef enum LinkType
{
    LINK_TYPE_WALK,
    LINK_TYPE_VERTICAL
} LinkType;

typedef struct Link
{
    s32 link_id;
    s32 area_1_id;
    s32 area_2_id;
    LinkType link_type;
    Axis axis;
    IVec2 position;
} Link;

typedef struct LinkList
{
    Link *link;
    s32 count;
    s32 capacity;
    u32 revision;
    s32 next_id;
} LinkList;

typedef struct Border
{
    s32 area_1_id;
    s32 area_2_id;
    Axis axis;
    IBounds2 bounds;
} Border;

#define AREA_SQUARE_CELLS 8
#define AREA_SQUARE_SIDE (WORLD_SIZE_IN_CELLS / AREA_SQUARE_CELLS)
#define AREA_SQUARE_COUNT (FLOOR_COUNT * AREA_SQUARE_SIDE * AREA_SQUARE_SIDE)

typedef struct AreaFloorIndex
{
    u32 area_revision;
    s32 area_index_capacity;
    s32 offset[FLOOR_COUNT + 1];
    s32 *area_index;
    s32 *square_offset;
    s32 *square_area_index;
    s32 square_capacity;
} AreaFloorIndex;

typedef struct AreaLinkIndex
{
    u32 area_revision;
    u32 link_revision;
    s32 offset_capacity;
    s32 link_index_capacity;
    s32 *offset;
    s32 *link_index;
} AreaLinkIndex;

typedef struct AreaChangeSet
{
    AreaList insert;
    s32 delete_count;
    s32 delete_capacity;
    s32 *delete_area_id;
} AreaChangeSet;

void area_list_init(AreaList *list,
                    MemoryArena *arena,
                    s32 capacity);

s32 area_list_issue_id(AreaList *list);

Area *area_list_insert(AreaList *list,
                       const Area *area);

void area_list_delete(AreaList *list,
                      s32 area_id);

Area *area_list_find(const AreaList *list,
                     s32 area_id);

s32 area_list_get_index(const AreaList *list,
                        const Area *area);

void area_list_clear(AreaList *list);

void link_list_init(LinkList *list,
                    MemoryArena *arena,
                    s32 capacity);

s32 link_list_issue_id(LinkList *list);

Link *link_list_insert(LinkList *list,
                       const Link *link);

void link_list_delete(LinkList *list,
                      s32 link_id);

Link *link_list_find(const LinkList *list,
                     s32 link_id);

s32 link_list_get_index(const LinkList *list,
                        const Link *link);

void area_floor_index_init(AreaFloorIndex *index,
                           MemoryArena *arena,
                           s32 area_capacity);

void area_link_index_init(AreaLinkIndex *index,
                          MemoryArena *arena,
                          s32 area_capacity,
                          s32 link_capacity);

void area_change_set_init(AreaChangeSet *change_set,
                          MemoryArena *arena,
                          s32 capacity);

void area_floor_index_build(AreaFloorIndex *index,
                            const AreaList *list);

Area *area_floor_index_find(const AreaFloorIndex *index,
                            const AreaList *list,
                            s32 x,
                            s32 y,
                            s32 floor_number);

s32 area_floor_index_find_overlapping(const AreaFloorIndex *index,
                                      const AreaList *list,
                                      IBounds2 bounds,
                                      s32 floor_number,
                                      Area **found,
                                      s32 capacity);

const s32 *area_floor_index_get_indices(const AreaFloorIndex *index,
                                        const AreaList *list,
                                        s32 floor_number,
                                        s32 *count);

void area_link_index_build(AreaLinkIndex *index,
                           const AreaList *areas,
                           const LinkList *links);

const s32 *area_link_index_get_indices(const AreaLinkIndex *index,
                                       const AreaList *areas,
                                       const LinkList *links,
                                       const Area *area,
                                       s32 *count);

void area_change_set_stage_insert(AreaChangeSet *change_set,
                                  const Area *area);

void area_change_set_stage_delete(AreaChangeSet *change_set,
                                  s32 area_id);

void area_change_set_apply(AreaChangeSet *change_set,
                           AreaList *list);

#endif

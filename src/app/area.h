// ============================================================================
// File:    src/app/area.h
// Layer:   app
// Purpose: The navigation layout of the world: the areas (rectangular regions of a
//          floor), the links (doorways between adjacent areas), the indexes
//          derived from them and the change set used to edit the areas in batches.
// ============================================================================

#ifndef APP_AREA_H
#define APP_AREA_H

#include "app/constants.h"

#include "core/geometry.h"
#include "core/memory.h"
#include "core/types.h"

// Areas and links live in the horizontal plane of a floor.
// Axes of an area's bounds: AXIS_X and AXIS_Y.
#define AREA_AXIS_COUNT 2

// Domain of Area.area_type. The type selects which rows of AREA_STRUCTURE_TABLE are built into the
// cells of an area.
typedef enum AreaType
{
    // Open floor; nothing is built.
    AREA_TYPE_FREE,
    // Walled room of the tower.
    AREA_TYPE_ROOM,
    // Topmost segment of the elevator shaft.
    AREA_TYPE_ELEVATOR_TOP,
    // Elevator shaft segment with segments above and below.
    AREA_TYPE_ELEVATOR_MID,
    // Lowest segment of the elevator shaft.
    AREA_TYPE_ELEVATOR_BASE,
    // Reserved for temples; nothing is built.
    AREA_TYPE_TEMPLE,
    // Platform attached to the outside of the roof.
    AREA_TYPE_PLATFORM,
    // Number of area types.
    AREA_TYPE_COUNT
} AreaType;

// One rectangular area of a floor. Areas of one floor never overlap. Every area has an id that is
// issued by its AreaList and never reused.
typedef struct Area
{
    // Unique id of the area.
    s32 area_id;
    // What the area is and what gets built in it.
    AreaType area_type;
    // Floor the area lies on, 0 <= floor_number < FLOOR_COUNT.
    s32 floor_number;
    // Half-open rectangle of cells the area covers.
    IBounds2 bounds;
} Area;

// Partition of each floor into areas. The areas are kept in id order, so a lookup by id is a binary
// search and scans visit areas in id order. World generation fills and edits it, and projects add
// areas as they are built.
typedef struct AreaList
{
    // The areas, count of them in use.
    Area *area;

    // Number of areas in the list.
    s32 count;

    // Number of areas the list can hold.
    s32 capacity;

    // Incremented by every insert and delete; lets indexes detect staleness.
    u32 revision;

    // Id the next call to area_list_issue_id returns.
    s32 next_id;
} AreaList;

// Domain of Link.link_type: how a link is traversed.
typedef enum LinkType
{
    // A border between two areas of one floor, walked across.
    LINK_TYPE_WALK,
    // A cell column joining a floor directly to the floor above it.
    LINK_TYPE_VERTICAL
} LinkType;

// One connection between two areas: a walk link across a border shared on one floor, or a vertical
// link between a floor and the one above it. No link stores a height: floors are its only vertical
// coordinate, through its areas, so a link can only ever join floor levels. Every link is usable:
// world_link_is_walkable holds for each link once world_init returns.
typedef struct Link
{
    // Unique id of the link.
    s32 link_id;

    // [FK -> Area.area_id] First area joined by the link.
    s32 area_1_id;

    // [FK -> Area.area_id] Second area joined by the link.
    s32 area_2_id;

    // How the link is traversed.
    LinkType link_type;

    // Axis along which the shared border runs; AXIS_Z for a vertical link.
    Axis axis;

    // Lower cell across the middle of the border, or the column of a vertical link.
    IVec2 position;
} Link;

// Every link, in id order, issued ids never reused. World generation fills it with
// world_calculate_links and corrects it with world_resolve_links, and projects add links as they
// are built.
typedef struct LinkList
{
    // The links, count of them in use.
    Link *link;

    // Number of links in the list.
    s32 count;

    // Number of links the list can hold.
    s32 capacity;

    // Incremented by every insert and delete; lets indexes detect staleness.
    u32 revision;

    // Id the next call to link_list_issue_id returns.
    s32 next_id;
} LinkList;

// The strip of cells along which two areas touch, as computed by world_calculate_border. An
// intermediate result on the way from a pair of areas to a link; never stored.
typedef struct Border
{
    // First area of the pair.
    s32 area_1_id;
    // Second area of the pair.
    s32 area_2_id;
    // Axis along which the border runs.
    Axis axis;
    // Two cell wide strip centered on the border; empty when the areas do not touch.
    IBounds2 bounds;
} Border;

// The squares the area floor index sorts each floor's areas into.
// Cells along each side of a square.
#define AREA_SQUARE_CELLS 8
// Squares along each side of a floor.
#define AREA_SQUARE_SIDE (WORLD_SIZE_IN_CELLS / AREA_SQUARE_CELLS)
// Squares of every floor.
#define AREA_SQUARE_COUNT (FLOOR_COUNT * AREA_SQUARE_SIDE * AREA_SQUARE_SIDE)

// Answers "which areas lie on floor F", and "which area holds cell X, Y of floor F", without
// scanning every area. Stored as one list of area indices grouped by floor, and one list of the
// areas that reach into each square of AREA_SQUARE_CELLS cells of each floor, so that finding the
// area of a cell looks only at the few areas of its square. An area index is the place of an area
// in AreaList.area. Groups are in floor order and in square order, and the indices of a group are
// in ascending area_id order. It is derived from an AreaList by area_floor_index_build and is valid
// only for the revision of the list it was built from.
typedef struct AreaFloorIndex
{
    // AreaList.revision the index was built from.
    u32 area_revision;

    // Number of entries area_row can hold.
    s32 row_capacity;

    // Floor F owns entries [offset[F], offset[F + 1]) of area_row.
    s32 offset[FLOOR_COUNT + 1];

    // [FK -> AreaList index] Area indices grouped by floor.
    s32 *area_row;

    // Square S owns entries [square_offset[S], square_offset[S + 1]) of
    // square_area_row.
    s32 *square_offset;

    // [FK -> AreaList index] Area indices grouped by the squares they reach into.
    s32 *square_area_row;

    // Number of entries square_area_row can hold.
    s32 square_capacity;
} AreaFloorIndex;

// Answers "which links touch area A", the many-to-many relation between areas and links, without
// scanning every link. Groups are in area index order, and the link indices of a group are in
// ascending link_id order. It is derived from an AreaList and a LinkList by area_link_index_build
// and is valid only for the revisions it was built from.
typedef struct AreaLinkIndex
{
    // AreaList.revision the index was built from.
    u32 area_revision;

    // LinkList.revision the index was built from.
    u32 link_revision;

    // Number of entries offset can hold.
    s32 offset_capacity;

    // Number of entries link_index can hold.
    s32 row_capacity;

    // The area with index R owns entries [offset[R], offset[R + 1]) of link_index.
    s32 *offset;

    // [FK -> LinkList index] Link indices grouped by area.
    s32 *link_index;
} AreaLinkIndex;

// A batch of pending edits to the area list. World generation decides on edits while scanning the
// list; staging them here and applying them afterwards keeps the scan free of the areas it is
// itself creating or removing. Staged inserts stay in area_id order, and staged deletes in the
// order they were staged. It is empty between uses.
typedef struct AreaChangeSet
{
    // Areas waiting to be inserted.
    AreaList insert;
    // Number of ids waiting to be deleted.
    s32 delete_count;
    // Number of ids delete_area_id can hold.
    s32 delete_capacity;
    // [FK -> Area.area_id] Ids of areas waiting to be deleted.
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

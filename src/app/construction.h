#ifndef APP_CONSTRUCTION_H
#define APP_CONSTRUCTION_H

#include "app/block.h"
#include "app/constants.h"
#include "app/nation.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/memory.h"
#include "core/types.h"

typedef enum SliceKind
{
    SLICE_KIND_WALL,
    SLICE_KIND_LADDER,
    SLICE_KIND_FLOOR,
    SLICE_KIND_OPENING
} SliceKind;

typedef enum WindowPart
{
    WINDOW_PART_NONE,
    WINDOW_PART_SILL,
    WINDOW_PART_HEAD,
    WINDOW_PART_INFILL
} WindowPart;

typedef enum StructureKind
{
    STRUCTURE_KIND_ROOM,
    STRUCTURE_KIND_HALLWAY
} StructureKind;

#define STRUCTURE_DOOR_COUNT 2

typedef struct Structure
{
    s32 id;
    u8 nation_type;
    s32 first_slice;
    s32 slice_count;
    u8 is_complete;
    u8 kind;
    s32 cluster;
    s32 floor_number;
    s32 top_min_x;
    s32 top_min_y;
    s32 top_max_x;
    s32 top_max_y;
    s32 parent;
    s32 other;
    s32 ladder_x;
    s32 ladder_y;
    s32 area_id;
    u8 door_count;
    s32 door_x[STRUCTURE_DOOR_COUNT];
    s32 door_y[STRUCTURE_DOOR_COUNT];
    u8 door_axis[STRUCTURE_DOOR_COUNT];
    s32 door_far_x[STRUCTURE_DOOR_COUNT];
    s32 door_far_y[STRUCTURE_DOOR_COUNT];
    BlockType wall_block;
    BlockType base_block;
    BlockType floor_block;
    u8 is_joined;
} Structure;

typedef struct Slice
{
    s32 structure;
    u8 kind;
    s32 x;
    s32 y;
    s32 z_min;
    s32 height;
    s32 stand_floor;
    u8 stage;
    BlockType base_block;
    BlockType block_type;
    s32 insignia_z;
    BlockType insignia_block;
    u8 is_post;
    u8 ladder_direction;
    u8 window_part;
    u8 is_built;
} Slice;

typedef struct StructureList
{
    Structure *structure;
    s32 count;
    s32 capacity;
    Slice *slice;
    s32 slice_count;
    s32 slice_capacity;
} StructureList;

void structure_list_init(StructureList *list,
                         MemoryArena *arena,
                         s32 capacity,
                         s32 slice_capacity);

Structure *structure_list_add(StructureList *list,
                              NationType nation_type,
                              s32 first_slice);

Structure *structure_list_find(const StructureList *list,
                               s32 id);

Slice *structure_list_add_slice(StructureList *list,
                                s32 structure,
                                SliceKind kind,
                                IVec3 cell,
                                s32 height,
                                s32 stand_floor,
                                u8 stage,
                                BlockType base_block,
                                BlockType block_type);

#define STRUCTURE_GRID_SQUARE_CELLS 8
#define STRUCTURE_GRID_SIDE (WORLD_SIZE_IN_CELLS / STRUCTURE_GRID_SQUARE_CELLS)
#define STRUCTURE_GRID_SQUARE_COUNT (FLOOR_COUNT * STRUCTURE_GRID_SIDE * STRUCTURE_GRID_SIDE)
#define STRUCTURE_GRID_REACH 32

typedef struct StructureGridIndex
{
    s32 *first_index;
    s32 *next_index;
} StructureGridIndex;

void structure_grid_init(StructureGridIndex *index,
                         MemoryArena *arena,
                         s32 capacity);

void structure_grid_add(StructureGridIndex *index,
                        s32 structure_id,
                        IBounds2 bounds,
                        s32 floor_number);

s32 structure_grid_find(const StructureGridIndex *index,
                        const StructureList *list,
                        s32 floor_number,
                        IBounds2 bounds,
                        Structure **found,
                        s32 capacity);

struct Agent;
struct World;
struct Population;

int construction_plan(struct World *world,
                      struct Population *population,
                      struct Agent *agent);

void construction_return_load(struct Population *population,
                              struct Agent *agent);

int construction_nation_has_work(const struct Population *population,
                                 NationType nation);

int construction_block_is_built(const struct Population *population,
                                BlockType block_type);

const char *construction_describe_work(const struct Population *population,
                                       const struct Agent *agent);

TaskStatus construction_update_raise(struct World *world,
                                     struct Population *population,
                                     struct Agent *agent);

TaskStatus construction_update_recover(struct World *world,
                                       struct Population *population,
                                       struct Agent *agent);

TaskStatus construction_update_form(struct World *world,
                                    struct Population *population,
                                    struct Agent *agent);

TaskStatus construction_update_build(struct World *world,
                                     struct Population *population,
                                     struct Agent *agent);

#endif

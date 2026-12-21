// ============================================================================
// File:    src/app/nation.h
// Layer:   app
// Purpose: Nations: the reference tables of each nation, and where each one is. A
//          nation's direction, in NATION_DIRECTION, is the single source of its home,
//          temple and platform: they are all one layout, rotated around the world
//          center to face that direction.
// ============================================================================

#ifndef APP_NATION_H
#define APP_NATION_H

#include "core/geometry.h"
#include "core/types.h"

// Keys of the nation type reference tables.
typedef enum NationTypeId
{
#define NATION(id, name, texture, direction) NATION_TYPE_ ## id,
#include "nation_types.def"
#undef NATION
    // Number of nations.
    NATION_TYPE_COUNT
} NationTypeId;

// Storage type of a NationTypeId in tables.
typedef u8 NationType;
typedef char NationTypeCapacityCheck[NATION_TYPE_COUNT < 256 ? 1 : -1];

// The value of NationType for an actor of no nation, and how many looks an actor can have.
// Nation of an actor that belongs to none: a raider. Never an index of a per-nation
// table.
#define NATION_TYPE_NONE NATION_TYPE_COUNT
// Looks the actor model has: one per nation, then the raiders', at NATION_TYPE_NONE.
#define ACTOR_LOOK_COUNT (NATION_TYPE_COUNT + 1)

// Domain of Agent.gender and of the gender of a personal name: whether an actor is a man or a
// woman, which picks its body and its name.
typedef enum GenderType
{
    // A man: broadest at the shoulders.
    GENDER_MALE,
    // A woman: broadest at the hips.
    GENDER_FEMALE,
    // Number of genders.
    GENDER_COUNT
} GenderType;

// The bodies of the actor model: a man's, a woman's, a boy's and a girl's. A body is its gender,
// and a child's is GENDER_COUNT further on; see ACTOR_BODY_OF.
typedef enum ActorBody
{
    // A man.
    ACTOR_BODY_MALE,
    // A woman.
    ACTOR_BODY_FEMALE,
    // A boy: a man's body, smaller.
    ACTOR_BODY_BOY,
    // A girl: a woman's body, smaller.
    ACTOR_BODY_GIRL,
    // Number of bodies.
    ACTOR_BODY_COUNT
} ActorBody;

// The ActorBody of a gender, a child's or a grown-up's.
#define ACTOR_BODY_OF(gender, is_child) ((s32)(gender) + ((is_child) ? GENDER_COUNT : 0))

// How many actor models there are: one for each look and body.
// Actor models: each look's bodies in ActorBody order, look after look. The model of
// a look and body is look * ACTOR_BODY_COUNT + body.
#define ACTOR_MODEL_COUNT (ACTOR_LOOK_COUNT * ACTOR_BODY_COUNT)

extern const char *const ACTOR_BODY_FILE_NAME[ACTOR_BODY_COUNT];

extern const char *const NATION_TYPE_NAME[NATION_TYPE_COUNT];

extern const char *const NATION_TEXTURE_NAME[NATION_TYPE_COUNT];

extern const char *const ACTOR_TEXTURE_NAME[ACTOR_MODEL_COUNT];

extern const u8 NATION_DIRECTION[NATION_TYPE_COUNT];

extern const NationType NATION_SPAWN_ORDER[NATION_TYPE_COUNT];

IVec3 nation_get_home(NationType nation_type);

IBounds2 nation_get_layout_bounds(NationType nation_type,
                                  s32 depth_min,
                                  s32 depth_max,
                                  s32 along_min,
                                  s32 along_max);

IBounds2 nation_get_temple_bounds(NationType nation_type);

IBounds2 nation_get_temple_floor_bounds(NationType nation_type,
                                        s32 level);

void nation_get_temple_ladder(NationType nation_type,
                              s32 level,
                              s32 index,
                              s32 *x,
                              s32 *y,
                              u8 *direction);

IBounds2 nation_get_yard_bounds(NationType nation_type);

IBounds2 nation_get_platform_bounds(NationType nation_type);

IVec3 nation_get_storage_cell(NationType nation_type);

IVec3 nation_get_plating_station_cell(NationType nation_type);

IBounds2 nation_get_plot_bounds(NationType nation_type,
                                s32 plot);

IVec3 nation_get_totem_cell(NationType nation_type,
                            s32 totem);

// The name an actor of no nation has.
// Value of Agent.name for an actor with no name: one of no nation.
#define ACTOR_NAME_NONE 0xFFFF

extern const char *const *const NATION_PERSONAL_NAME[NATION_TYPE_COUNT];
extern const s32 NATION_PERSONAL_NAME_COUNT[NATION_TYPE_COUNT];

extern const u8 *const NATION_PERSONAL_NAME_GENDER[NATION_TYPE_COUNT];

const char *nation_get_personal_name(NationType nation_type,
                                     u16 name);

#endif

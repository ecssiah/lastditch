#ifndef APP_NATION_H
#define APP_NATION_H

#include "core/geometry.h"
#include "core/types.h"

typedef enum NationTypeId
{
#define NATION(id, name, texture, direction) NATION_TYPE_ ## id,
#include "nation_types.def"
#undef NATION
    NATION_TYPE_COUNT
} NationTypeId;

typedef u8 NationType;
typedef char NationTypeCapacityCheck[NATION_TYPE_COUNT < 256 ? 1 : -1];

#define NATION_TYPE_NONE NATION_TYPE_COUNT
#define ACTOR_LOOK_COUNT (NATION_TYPE_COUNT + 1)

typedef enum GenderType
{
    GENDER_MALE,
    GENDER_FEMALE,
    GENDER_COUNT
} GenderType;

typedef enum ActorBody
{
    ACTOR_BODY_MALE,
    ACTOR_BODY_FEMALE,
    ACTOR_BODY_BOY,
    ACTOR_BODY_GIRL,
    ACTOR_BODY_COUNT
} ActorBody;

#define ACTOR_BODY_OF(gender, is_child) ((s32)(gender) + ((is_child) ? GENDER_COUNT : 0))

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

IVec3 nation_get_salvage_cell(NationType nation_type);

IVec3 nation_get_provision_cell(NationType nation_type,
                                s32 provision);

IVec3 nation_get_metalcrafting_cell(NationType nation_type);

IBounds2 nation_get_plot_bounds(NationType nation_type,
                                s32 plot);

IVec3 nation_get_totem_cell(NationType nation_type,
                            s32 totem);

#define ACTOR_NAME_NONE 0xFFFF

extern const char *const *const NATION_PERSONAL_NAME[NATION_TYPE_COUNT];
extern const s32 NATION_PERSONAL_NAME_COUNT[NATION_TYPE_COUNT];

extern const u8 *const NATION_PERSONAL_NAME_GENDER[NATION_TYPE_COUNT];

extern const char *const *const NATION_SURNAME[NATION_TYPE_COUNT];
extern const s32 NATION_SURNAME_COUNT[NATION_TYPE_COUNT];

const char *nation_get_surname(NationType nation_type,
                               u16 surname);

const char *nation_get_personal_name(NationType nation_type,
                                     u16 name);

#endif

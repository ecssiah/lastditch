#include "app/nation.h"

#include "app/production.h"

#include "app/constants.h"
#include "app/direction.h"

const char *const NATION_TYPE_NAME[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) #name,
#include "nation_types.def"
#undef NATION
};

const char *const NATION_TEXTURE_NAME[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) #texture,
#include "nation_types.def"
#undef NATION
};

const char *const ACTOR_BODY_FILE_NAME[ACTOR_BODY_COUNT] =
{
    "male",
    "female",
    "boy",
    "girl"
};

const char *const ACTOR_TEXTURE_NAME[ACTOR_MODEL_COUNT] =
{
#define NATION(id, name, texture, direction) \
    #texture "_male", #texture "_female", #texture "_boy", #texture "_girl",
#include "nation_types.def"
#undef NATION
    "raider_male",
    "raider_female",
    "raider_boy",
    "raider_girl"
};

const u8 NATION_DIRECTION[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) (u8)DIRECTION_ ## direction,
#include "nation_types.def"
#undef NATION
};

static const char *const NATION_NAME_BEAR[] =
{
#define NAME(text, gender) text,
#include "names_bear.def"
#undef NAME
};

static const u8 NATION_NAME_GENDER_BEAR[] =
{
#define NAME(text, gender) (u8)GENDER_ ## gender,
#include "names_bear.def"
#undef NAME
};

static const char *const NATION_NAME_EAGLE[] =
{
#define NAME(text, gender) text,
#include "names_eagle.def"
#undef NAME
};

static const u8 NATION_NAME_GENDER_EAGLE[] =
{
#define NAME(text, gender) (u8)GENDER_ ## gender,
#include "names_eagle.def"
#undef NAME
};

static const char *const NATION_NAME_LION[] =
{
#define NAME(text, gender) text,
#include "names_lion.def"
#undef NAME
};

static const u8 NATION_NAME_GENDER_LION[] =
{
#define NAME(text, gender) (u8)GENDER_ ## gender,
#include "names_lion.def"
#undef NAME
};

static const char *const NATION_NAME_WOLF[] =
{
#define NAME(text, gender) text,
#include "names_wolf.def"
#undef NAME
};

static const u8 NATION_NAME_GENDER_WOLF[] =
{
#define NAME(text, gender) (u8)GENDER_ ## gender,
#include "names_wolf.def"
#undef NAME
};

const char *const *const NATION_PERSONAL_NAME[NATION_TYPE_COUNT] =
{
    [NATION_TYPE_BEAR] = NATION_NAME_BEAR,
    [NATION_TYPE_EAGLE] = NATION_NAME_EAGLE,
    [NATION_TYPE_LION] = NATION_NAME_LION,
    [NATION_TYPE_WOLF] = NATION_NAME_WOLF
};

const u8 *const NATION_PERSONAL_NAME_GENDER[NATION_TYPE_COUNT] =
{
    [NATION_TYPE_BEAR] = NATION_NAME_GENDER_BEAR,
    [NATION_TYPE_EAGLE] = NATION_NAME_GENDER_EAGLE,
    [NATION_TYPE_LION] = NATION_NAME_GENDER_LION,
    [NATION_TYPE_WOLF] = NATION_NAME_GENDER_WOLF
};

const s32 NATION_PERSONAL_NAME_COUNT[NATION_TYPE_COUNT] =
{
    [NATION_TYPE_BEAR] = (s32)(sizeof(NATION_NAME_BEAR) / sizeof(NATION_NAME_BEAR[0])),
    [NATION_TYPE_EAGLE] = (s32)(sizeof(NATION_NAME_EAGLE) / sizeof(NATION_NAME_EAGLE[0])),
    [NATION_TYPE_LION] = (s32)(sizeof(NATION_NAME_LION) / sizeof(NATION_NAME_LION[0])),
    [NATION_TYPE_WOLF] = (s32)(sizeof(NATION_NAME_WOLF) / sizeof(NATION_NAME_WOLF[0]))
};

static const char *const NATION_SURNAME_BEAR[] =
{
#define SURNAME(text) text,
#include "surnames_bear.def"
#undef SURNAME
};

static const char *const NATION_SURNAME_EAGLE[] =
{
#define SURNAME(text) text,
#include "surnames_eagle.def"
#undef SURNAME
};

static const char *const NATION_SURNAME_LION[] =
{
#define SURNAME(text) text,
#include "surnames_lion.def"
#undef SURNAME
};

static const char *const NATION_SURNAME_WOLF[] =
{
#define SURNAME(text) text,
#include "surnames_wolf.def"
#undef SURNAME
};

const char *const *const NATION_SURNAME[NATION_TYPE_COUNT] =
{
    [NATION_TYPE_BEAR] = NATION_SURNAME_BEAR,
    [NATION_TYPE_EAGLE] = NATION_SURNAME_EAGLE,
    [NATION_TYPE_LION] = NATION_SURNAME_LION,
    [NATION_TYPE_WOLF] = NATION_SURNAME_WOLF
};

const s32 NATION_SURNAME_COUNT[NATION_TYPE_COUNT] =
{
    [NATION_TYPE_BEAR] = (s32)(sizeof(NATION_SURNAME_BEAR) / sizeof(NATION_SURNAME_BEAR[0])),
    [NATION_TYPE_EAGLE] = (s32)(sizeof(NATION_SURNAME_EAGLE) / sizeof(NATION_SURNAME_EAGLE[0])),
    [NATION_TYPE_LION] = (s32)(sizeof(NATION_SURNAME_LION) / sizeof(NATION_SURNAME_LION[0])),
    [NATION_TYPE_WOLF] = (s32)(sizeof(NATION_SURNAME_WOLF) / sizeof(NATION_SURNAME_WOLF[0]))
};

const char *
nation_get_personal_name(const NationType nation_type,
                         const u16 name)
{
    if (
        nation_type >= NATION_TYPE_COUNT ||
        name == ACTOR_NAME_NONE ||
        (s32)name >= NATION_PERSONAL_NAME_COUNT[nation_type]
    )
    {
        return NULL;
    }

    return NATION_PERSONAL_NAME[nation_type][name];
}

const char *
nation_get_surname(const NationType nation_type,
                   const u16 surname)
{
    if (
        nation_type >= NATION_TYPE_COUNT ||
        surname == ACTOR_NAME_NONE ||
        (s32)surname >= NATION_SURNAME_COUNT[nation_type]
    )
    {
        return NULL;
    }

    return NATION_SURNAME[nation_type][surname];
}

const NationType NATION_SPAWN_ORDER[NATION_TYPE_COUNT] =
{
    NATION_TYPE_WOLF,
    NATION_TYPE_EAGLE,
    NATION_TYPE_LION,
    NATION_TYPE_BEAR
};

IVec3
nation_get_home(const NationType nation_type)
{
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation_type]];

    return ivec3_make(
        WORLD_CENTER_S32 + normal[AXIS_X] * NATION_HOME_OFFSET,
        WORLD_CENTER_S32 + normal[AXIS_Y] * NATION_HOME_OFFSET,
        ROOF_Z + 3
    );
}

IBounds2
nation_get_layout_bounds(const NationType nation_type,
                         const s32 depth_min,
                         const s32 depth_max,
                         const s32 along_min,
                         const s32 along_max)
{
    const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[nation_type]];
    const s32 along_x = -normal[AXIS_Y];
    const s32 along_y = normal[AXIS_X];

    const s32 first_x = WORLD_CENTER_S32 + normal[AXIS_X] * depth_min + along_x * along_min;
    const s32 first_y = WORLD_CENTER_S32 + normal[AXIS_Y] * depth_min + along_y * along_min;
    const s32 second_x = WORLD_CENTER_S32 + normal[AXIS_X] * depth_max + along_x * along_max;
    const s32 second_y = WORLD_CENTER_S32 + normal[AXIS_Y] * depth_max + along_y * along_max;

    return ibounds2_make(
        s32_min(first_x, second_x),
        s32_min(first_y, second_y),
        s32_max(first_x, second_x),
        s32_max(first_y, second_y)
    );
}

IBounds2
nation_get_temple_bounds(const NationType nation_type)
{
    const s32 depth_max = TOWER_SIZE / 2 - TEMPLE_BORDER_OFFSET;

    return nation_get_layout_bounds(
        nation_type,
        depth_max - TEMPLE_SIZE_Y,
        depth_max,
        -TEMPLE_SIZE_X / 2,
        TEMPLE_SIZE_X / 2
    );
}

IBounds2
nation_get_temple_floor_bounds(const NationType nation_type,
                               const s32 level)
{
    const s32 depth_max = TOWER_SIZE / 2 - TEMPLE_BORDER_OFFSET;
    const s32 inset = level * TEMPLE_FLOOR_INSET;

    return nation_get_layout_bounds(
        nation_type,
        depth_max - TEMPLE_SIZE_Y + inset,
        depth_max - inset,
        -TEMPLE_SIZE_X / 2 + inset,
        TEMPLE_SIZE_X / 2 - inset
    );
}

void
nation_get_temple_ladder(const NationType nation_type,
                         const s32 level,
                         const s32 index,
                         s32 *x,
                         s32 *y,
                         u8 *direction)
{
    const s32 depth = TOWER_SIZE / 2 - TEMPLE_BORDER_OFFSET - TEMPLE_SIZE_Y / 2;
    const s32 offset = TEMPLE_LADDER_ALONG - level * TEMPLE_LADDER_ALONG_STEP;

    const s32 along = index == 0 ? -offset - 1 : offset;
    const IBounds2 cell = nation_get_layout_bounds(nation_type, depth, depth + 1, along, along + 1);

    *x = cell.min.x;
    *y = cell.min.y;
    *direction = (u8)NATION_DIRECTION[nation_type];
}

IBounds2
nation_get_yard_bounds(const NationType nation_type)
{
    const s32 half = YARD_PATH_CLEARANCE + STASH_COLUMN_COUNT / 2 * YARD_SPACING;

    return nation_get_layout_bounds(
        nation_type,
        YARD_BACK_DEPTH - (STASH_ROW_COUNT - 1) * YARD_SPACING,
        YARD_BACK_DEPTH + 1,
        -half,
        half
    );
}

IVec3
nation_get_salvage_cell(const NationType nation_type)
{
    const IBounds2 cell = nation_get_layout_bounds(
        nation_type,
        SALVAGE_STATION_DEPTH,
        SALVAGE_STATION_DEPTH + 1,
        SALVAGE_STATION_ALONG,
        SALVAGE_STATION_ALONG + 1
    );

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

IVec3
nation_get_provision_cell(const NationType nation_type,
                          const s32 provision)
{
    const s32 depth = provision == PROVISION_FOOD ? FOOD_STATION_DEPTH : WATER_STATION_DEPTH;
    const s32 along = provision == PROVISION_FOOD ? FOOD_STATION_ALONG : WATER_STATION_ALONG;
    const IBounds2 cell = nation_get_layout_bounds(nation_type, depth, depth + 1, along, along + 1);

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

IVec3
nation_get_metalcrafting_cell(const NationType nation_type)
{
    const IBounds2 cell = nation_get_layout_bounds(
        nation_type,
        METALCRAFTING_STATION_DEPTH,
        METALCRAFTING_STATION_DEPTH + 1,
        METALCRAFTING_STATION_ALONG,
        METALCRAFTING_STATION_ALONG + 1
    );

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

IVec3
nation_get_totem_cell(const NationType nation_type,
                      const s32 totem)
{
    const s32 along = totem == 0 ? -TOTEM_ALONG - 1 : TOTEM_ALONG;
    const IBounds2 cell = nation_get_layout_bounds(
        nation_type,
        TOTEM_DEPTH,
        TOTEM_DEPTH + 1,
        along,
        along + 1
    );

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

IBounds2
nation_get_platform_bounds(const NationType nation_type)
{
    return nation_get_layout_bounds(
        nation_type,
        TOWER_SIZE / 2,
        TOWER_SIZE / 2 + PLATFORM_SIZE_Y,
        -PLATFORM_SIZE_X / 2,
        PLATFORM_SIZE_X / 2
    );
}

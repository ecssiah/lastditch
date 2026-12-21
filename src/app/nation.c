// ============================================================================
// File:    src/app/nation.c
// Layer:   app
// Purpose: Nation names, actor textures and directions in NationTypeId order.
// ============================================================================

#include "app/nation.h"

#include "app/constants.h"
#include "app/direction.h"

// Name of each nation. Indexed by NationTypeId.
const char *const NATION_TYPE_NAME[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) #name,
#include "nation_types.def"
#undef NATION
};

// Base name of the texture file, under assets/textures/actor, worn by the actors of each nation.
// Indexed by NationTypeId.
const char *const NATION_TEXTURE_NAME[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) #texture,
#include "nation_types.def"
#undef NATION
};

// The name of each body, as the actor model and textures name it: assets/model/actor_<name>.obj and
// assets/textures/actor/<look>_<name>.png. Indexed by ActorBody.
const char *const ACTOR_BODY_FILE_NAME[ACTOR_BODY_COUNT] =
{
    "male",
    "female",
    "boy",
    "girl"
};

// Base name of the texture file, under assets/textures/actor, of each actor model: each nation's
// men's, women's, boys' and girls' textures, then the raiders'. Rows are in NationTypeId order,
// then the raiders, each look's bodies in ActorBody order.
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

// The side of the tower each nation belongs to, as a Direction. Every position in a nation's
// territory is derived from it; see app/nation.h. Indexed by NationTypeId.
const u8 NATION_DIRECTION[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) (u8)DIRECTION_ ## direction,
#include "nation_types.def"
#undef NATION
};

// The names of each nation's list and whether each is a man's or a woman's, behind
// NATION_PERSONAL_NAME and NATION_PERSONAL_NAME_GENDER, in the order of the nation's file.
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

// The personal names each nation's people are given, from data/names_<nation>.def, men's and
// women's together, and how many each list holds: Bear in the manner of ancient Rus', Eagle of
// reconstructed Proto-Indo-European, Lion of Old Persian and Wolf of reconstructed Proto-Germanic.
// Rows follow the order of the nation's file; a saved game keeps names as rows, so rows are only
// ever added at the end.
const char *const *const NATION_PERSONAL_NAME[NATION_TYPE_COUNT] =
{
    [NATION_TYPE_BEAR] = NATION_NAME_BEAR,
    [NATION_TYPE_EAGLE] = NATION_NAME_EAGLE,
    [NATION_TYPE_LION] = NATION_NAME_LION,
    [NATION_TYPE_WOLF] = NATION_NAME_WOLF
};

// Whether each name of each nation's list is a man's or a woman's: a GenderType, beside
// NATION_PERSONAL_NAME, in the same order.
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

// Finds the text of a name of a nation's list. Returns the name, or NULL for ACTOR_NAME_NONE, a row
// past the end of the list, or a nation that has no list.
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

// The nations in the order in which their agents are spawned. That order determines
// the actor keys and random draws the agents receive.
const NationType NATION_SPAWN_ORDER[NATION_TYPE_COUNT] =
{
    NATION_TYPE_WOLF,
    NATION_TYPE_EAGLE,
    NATION_TYPE_LION,
    NATION_TYPE_BEAR
};

// Finds the cell around which a nation's agents are spawned and wander, inside the nation's
// temple.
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

// Converts a rectangle of a nation's layout to world cell coordinates. The layout measures depth
// outward from the world center along the nation's direction, and along at a quarter turn
// counterclockwise from it, so every nation's rectangle is the same one rotated.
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

    // These are cell boundaries, not cells, so two opposite corners rotate
    // exactly and the half-open rectangle between them keeps its size.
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

// Finds the rectangle of a nation's temple on the roof.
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

// Finds one storey of a nation's temple. Each is smaller than the one below by TEMPLE_FLOOR_INSET
// on every side, which leaves a patio around it.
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

// Finds one of the ladders inside a storey of a nation's temple, which goes up through an opening
// in its ceiling and comes out inside the storey above. Its cell and direction are written through
// the pointers.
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

    // The cells -offset - 1 and offset lie the same distance either side of the middle.
    const s32 along = index == 0 ? -offset - 1 : offset;
    const IBounds2 cell = nation_get_layout_bounds(nation_type, depth, depth + 1, along, along + 1);

    *x = cell.min.x;
    *y = cell.min.y;
    *direction = (u8)NATION_DIRECTION[nation_type];
}

// Finds the rectangle of a nation's yard: the open ground behind its temple, toward its trading
// platform, where its stash piles lie on either side of the main path. The temple itself is holy
// ground and takes no work.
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

// Finds the cell of a nation's storage block, at the end of its yard and clear of its stash spots.
IVec3
nation_get_storage_cell(const NationType nation_type)
{
    const IBounds2 cell = nation_get_layout_bounds(
        nation_type,
        NATION_STORAGE_DEPTH,
        NATION_STORAGE_DEPTH + 1,
        NATION_STORAGE_ALONG,
        NATION_STORAGE_ALONG + 1
    );

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

// Finds the cell of a nation's plating station, at the end of its yard and clear of its stash
// spots.
IVec3
nation_get_plating_station_cell(const NationType nation_type)
{
    const IBounds2 cell = nation_get_layout_bounds(
        nation_type,
        PLATING_STATION_DEPTH,
        PLATING_STATION_DEPTH + 1,
        PLATING_STATION_ALONG,
        PLATING_STATION_ALONG + 1
    );

    return ivec3_make(cell.min.x, cell.min.y, ROOF_Z + 1);
}

// Finds the bottom cell of one of the totems in front of a nation's temple.
IVec3
nation_get_totem_cell(const NationType nation_type,
                      const s32 totem)
{
    // The cells -TOTEM_ALONG - 1 and TOTEM_ALONG lie the same distance either side
    // of the middle of the temple's front.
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

// Finds the rectangle of a nation's trading platform, attached to the outside of the roof.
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

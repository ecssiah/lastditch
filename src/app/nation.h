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

// ----------------------------------------------------------------------------
// Enum:    NationTypeId
// Purpose: Keys of the nation type reference tables.
// ----------------------------------------------------------------------------
typedef enum NationTypeId
{
#define NATION(id, name, texture, direction) NATION_TYPE_ ## id,
#include "nation_types.def"
#undef NATION
    // Number of nations.
    NATION_TYPE_COUNT
} NationTypeId;

// ----------------------------------------------------------------------------
// Type:    NationType
// Purpose: Storage type of a NationTypeId in tables.
// ----------------------------------------------------------------------------
typedef u8 NationType;
typedef char NationTypeCapacityCheck[NATION_TYPE_COUNT < 256 ? 1 : -1];

// ----------------------------------------------------------------------------
// Constants: nation sentinels
// Purpose:   The value of NationType for an actor of no nation, and how many looks an
//            actor can have.
// ----------------------------------------------------------------------------
// Nation of an actor that belongs to none: a raider. Never an index of a per-nation
// table.
#define NATION_TYPE_NONE NATION_TYPE_COUNT
// Looks the actor model has: one per nation, then the raiders', at NATION_TYPE_NONE.
#define ACTOR_LOOK_COUNT (NATION_TYPE_COUNT + 1)

// ----------------------------------------------------------------------------
// Enum:    GenderType
// Purpose: Domain of ActorTable.gender and of the gender of a personal name: whether
//          an actor is a man or a woman, which picks its body and its name.
// ----------------------------------------------------------------------------
typedef enum GenderType
{
    // A man: broadest at the shoulders.
    GENDER_MALE,
    // A woman: broadest at the hips.
    GENDER_FEMALE,
    // Number of genders.
    GENDER_COUNT
} GenderType;

// ----------------------------------------------------------------------------
// Enum:    ActorBody
// Purpose: The bodies of the actor model: a man's, a woman's, a boy's and a girl's.
//          A body is its gender, and a child's is GENDER_COUNT further on; see
//          ACTOR_BODY_OF.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Macro:   ACTOR_BODY_OF
// Purpose: The ActorBody of a gender, a child's or a grown-up's.
// ----------------------------------------------------------------------------
#define ACTOR_BODY_OF(gender, is_child) ((s32)(gender) + ((is_child) ? GENDER_COUNT : 0))

// ----------------------------------------------------------------------------
// Constants: actor models
// Purpose:   How many actor models there are: one for each look and body.
// ----------------------------------------------------------------------------
// Actor models: each look's bodies in ActorBody order, look after look. The model of
// a look and body is look * ACTOR_BODY_COUNT + body.
#define ACTOR_MODEL_COUNT (ACTOR_LOOK_COUNT * ACTOR_BODY_COUNT)

// ----------------------------------------------------------------------------
// Reference: ACTOR_BODY_FILE_NAME
// Purpose:   The name of each body, as the actor model and textures name it:
//            assets/model/actor_<name>.obj and assets/textures/actor/<look>_<name>.png.
// Key:       ActorBody
// Order:     rows in ActorBody order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const ACTOR_BODY_FILE_NAME[ACTOR_BODY_COUNT];

// ----------------------------------------------------------------------------
// Reference: NATION_TYPE_NAME
// Purpose:   Name of each nation.
// Key:       NationTypeId
// Order:     rows in NationTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const NATION_TYPE_NAME[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: NATION_TEXTURE_NAME
// Purpose:   Base name of the texture file, under assets/textures/actor,
//            worn by the actors of each nation.
// Key:       NationTypeId
// Order:     rows in NationTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const NATION_TEXTURE_NAME[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: ACTOR_TEXTURE_NAME
// Purpose:   Base name of the texture file, under assets/textures/actor, of each actor
//            model: each nation's men's, women's, boys' and girls' textures, then
//            the raiders'.
// Key:       actor model: look * ACTOR_BODY_COUNT + body, the look a NationType or
//            NATION_TYPE_NONE for the raiders
// Order:     rows in NationTypeId order, then the raiders, each look's bodies in
//            ActorBody order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const ACTOR_TEXTURE_NAME[ACTOR_MODEL_COUNT];

// ----------------------------------------------------------------------------
// Reference: NATION_DIRECTION
// Purpose:   The side of the tower each nation belongs to, as a Direction. Every
//            position in a nation's territory is derived from it; see
//            app/nation.h.
// Key:       NationTypeId
// Order:     rows in NationTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const u8 NATION_DIRECTION[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: NATION_SPAWN_ORDER
// Purpose:   The nations in the order in which their agents are spawned.
// Key:       row number
// Order:     spawn order, which determines the actor keys and random draws the
//            agents receive
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const NationType NATION_SPAWN_ORDER[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Function: nation_get_home
// Purpose:  Finds the cell around which a nation's agents are spawned and wander.
// Params:   nation_type - nation to query
// Returns:  The home cell, inside the nation's temple.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec3 nation_get_home(NationType nation_type);

// ----------------------------------------------------------------------------
// Function: nation_get_layout_bounds
// Purpose:  Converts a rectangle of a nation's layout to world cell coordinates.
//           The layout measures depth outward from the world center along the
//           nation's direction, and along at a quarter turn counterclockwise
//           from it, so every nation's rectangle is the same one rotated.
// Params:   nation_type - nation whose direction is used
//           depth_min   - inclusive start of the rectangle in depth
//           depth_max   - exclusive end of the rectangle in depth
//           along_min   - inclusive start of the rectangle along the tower edge
//           along_max   - exclusive end of the rectangle along the tower edge
// Returns:  The rectangle in world cell coordinates.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IBounds2 nation_get_layout_bounds(NationType nation_type,
                                  s32 depth_min,
                                  s32 depth_max,
                                  s32 along_min,
                                  s32 along_max);

// ----------------------------------------------------------------------------
// Function: nation_get_temple_bounds
// Purpose:  Finds the rectangle of a nation's temple on the roof.
// Params:   nation_type - nation to query
// Returns:  The temple's bounds.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IBounds2 nation_get_temple_bounds(NationType nation_type);

// ----------------------------------------------------------------------------
// Function: nation_get_temple_floor_bounds
// Purpose:  Finds one storey of a nation's temple. Each is smaller than the one below by
//           TEMPLE_FLOOR_INSET on every side, which leaves a patio around it.
// Params:   nation_type - nation to query
//           level       - the storey, 0 <= level < TEMPLE_FLOOR_COUNT, from the roof up
// Returns:  The storey's bounds.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IBounds2 nation_get_temple_floor_bounds(NationType nation_type,
                                        s32 level);

// ----------------------------------------------------------------------------
// Function: nation_get_temple_ladder
// Purpose:  Finds one of the ladders inside a storey of a nation's temple, which goes up
//           through an opening in its ceiling and comes out inside the storey above.
// Params:   nation_type - nation to query
//           level       - the storey it goes up from, 0 <= level < TEMPLE_FLOOR_COUNT - 1
//           index       - which of its ladders, 0 <= index < TEMPLE_LADDERS_PER_FLOOR
//           x           - receives its column along X
//           y           - receives its column along Y
//           direction   - receives the side of its cell it is mounted on
// Returns:  nothing
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   x, y, direction
// ----------------------------------------------------------------------------
void nation_get_temple_ladder(NationType nation_type,
                              s32 level,
                              s32 index,
                              s32 *x,
                              s32 *y,
                              u8 *direction);

// ----------------------------------------------------------------------------
// Function: nation_get_yard_bounds
// Purpose:  Finds the rectangle of a nation's yard: the open ground behind its temple,
//           toward its trading platform, where its stash piles lie on either side of
//           the main path. The temple itself is holy ground and takes no work.
// Params:   nation_type - nation to query
// Returns:  The yard's bounds.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IBounds2 nation_get_yard_bounds(NationType nation_type);

// ----------------------------------------------------------------------------
// Function: nation_get_platform_bounds
// Purpose:  Finds the rectangle of a nation's trading platform, attached to the
//           outside of the roof.
// Params:   nation_type - nation to query
// Returns:  The platform's bounds.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IBounds2 nation_get_platform_bounds(NationType nation_type);

// ----------------------------------------------------------------------------
// Function: nation_get_storage_cell
// Purpose:  Finds the cell of a nation's storage block, at the end of its yard and clear
//           of its stash spots.
// Params:   nation_type - nation to query
// Returns:  The cell, standing on the roof.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec3 nation_get_storage_cell(NationType nation_type);

// ----------------------------------------------------------------------------
// Function: nation_get_plating_station_cell
// Purpose:  Finds the cell of a nation's plating station, at the end of its yard and
//           clear of its stash spots.
// Params:   nation_type - nation to query
// Returns:  The cell, standing on the roof.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec3 nation_get_plating_station_cell(NationType nation_type);

// ----------------------------------------------------------------------------
IBounds2 nation_get_plot_bounds(NationType nation_type,
                                s32 plot);

// ----------------------------------------------------------------------------
// Function: nation_get_totem_cell
// Purpose:  Finds the bottom cell of one of the totems in front of a nation's
//           temple.
// Params:   nation_type - nation to query
//           totem       - which totem, 0 <= totem < TOTEM_COUNT
// Returns:  The cell, standing on the roof.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec3 nation_get_totem_cell(NationType nation_type,
                            s32 totem);

// ----------------------------------------------------------------------------
// Constants: personal names
// Purpose:   The name an actor of no nation has.
// ----------------------------------------------------------------------------
// Value of ActorTable.name for an actor with no name: one of no nation.
#define ACTOR_NAME_NONE 0xFFFF

// ----------------------------------------------------------------------------
// Reference: NATION_PERSONAL_NAME, NATION_PERSONAL_NAME_COUNT
// Purpose:   The personal names each nation's people are given, from
//            data/names_<nation>.def, men's and women's together, and how many each
//            list holds: Bear in the
//            manner of ancient Rus', Eagle of reconstructed Proto-Indo-European, Lion
//            of Old Persian and Wolf of reconstructed Proto-Germanic.
// Key:       NationTypeId, then row of the nation's list
// Order:     rows in the order of the nation's file; a saved game keeps names as
//            rows, so rows are only ever added at the end
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const *const NATION_PERSONAL_NAME[NATION_TYPE_COUNT];
extern const s32 NATION_PERSONAL_NAME_COUNT[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: NATION_PERSONAL_NAME_GENDER
// Purpose:   Whether each name of each nation's list is a man's or a woman's: a
//            GenderType, beside NATION_PERSONAL_NAME.
// Key:       NationTypeId, then row of the nation's list
// Order:     as NATION_PERSONAL_NAME
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const u8 *const NATION_PERSONAL_NAME_GENDER[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Function: nation_get_personal_name
// Purpose:  Finds the text of a name of a nation's list.
// Params:   nation_type - nation whose list it is
//           name        - row of the list, or ACTOR_NAME_NONE
// Returns:  The name, or NULL for ACTOR_NAME_NONE, a row past the end of the list,
//           or a nation that has no list.
// Reads:    NATION_PERSONAL_NAME, NATION_PERSONAL_NAME_COUNT
// Writes:   nothing
// ----------------------------------------------------------------------------
const char *nation_get_personal_name(NationType nation_type,
                                     u16 name);

#endif

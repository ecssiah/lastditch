// ============================================================================
// File:    src/app/data/nation.h
// Layer:   app
// Purpose: Where each nation is. A nation's direction, in NATION_DIRECTION, is
//          the single source of its home, temple and platform: they are all
//          one layout, rotated around the world center to face that direction.
// ============================================================================

#ifndef APP_DATA_NATION_H
#define APP_DATA_NATION_H

#include "app/data/actor_reference.h"

#include "core/geometry.h"
#include "core/types.h"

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
// Purpose:  Finds the cell of a nation's storage block, inside its temple and clear
//           of its stash spots.
// Params:   nation_type - nation to query
// Returns:  The cell, standing on the temple floor.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
// ----------------------------------------------------------------------------
IVec3 nation_get_storage_cell(NationType nation_type);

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

#endif

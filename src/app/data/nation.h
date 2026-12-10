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
// Function: nation_get_plot_bounds
// Purpose:  Finds one of the plots on which a nation builds, either side of its
//           temple. Each is one whole area of the roof, and no two nations' plots
//           overlap.
// Params:   nation_type - nation to query
//           plot        - which plot, 0 <= plot < CONSTRUCTION_PLOT_COUNT; those on the
//                         plating station's side of the temple come first, and on each
//                         side the one level with the yard comes first
// Returns:  The plot's bounds.
// Reads:    NATION_DIRECTION, DIRECTION_NORMAL
// Writes:   nothing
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

#endif

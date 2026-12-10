// ============================================================================
// File:    src/app/skyline.h
// Layer:   app
// Purpose: The skyline: the plain boxes that stand for the city around the
//          tower. Eight towers stand around it on a three by three grid, the
//          tower in the middle square, with the streets between them, and a
//          ninth box carries the tower down from its lowest floor. They are
//          scenery and nothing else: they have no cells, no collision and no
//          place in the simulation.
// ============================================================================

#ifndef APP_SKYLINE_H
#define APP_SKYLINE_H

#include "core/color.h"
#include "core/geometry.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: skyline boxes
// Purpose:   How many boxes make up the skyline.
// ----------------------------------------------------------------------------
// The towers around the tower: every square of the grid but the middle one.
#define SKYLINE_TOWER_COUNT 8
// The towers and the base of the tower.
#define SKYLINE_BOX_COUNT (SKYLINE_TOWER_COUNT + 1)

// ----------------------------------------------------------------------------
// Function: skyline_get_box
// Purpose:  Gives where one box of the skyline stands and how its facade looks.
// Params:   box     - box to describe, 0 <= box < SKYLINE_BOX_COUNT; the last is
//                     the base of the tower
//           min     - receives the lowest corner of the box, in world space
//           max     - receives the highest corner of the box, in world space
//           tone    - receives the color of the box's facade, before shading
// Returns:  nothing
// Reads:    SKYLINE_TOWER_TABLE
// Writes:   min, max, tone
// ----------------------------------------------------------------------------
void skyline_get_box(s32 box,
                     Vec3 *min,
                     Vec3 *max,
                     Color *tone);

#endif

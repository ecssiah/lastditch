// ============================================================================
// File:    src/core/geometry/bounds.h
// Layer:   core
// Purpose: Axis-aligned bounds. Integer bounds are half-open: a cell belongs
//          to the bounds when min <= coordinate < max on every axis, so two
//          bounds that merely share an edge do not overlap.
// ============================================================================

#ifndef CORE_GEOMETRY_BOUNDS_H
#define CORE_GEOMETRY_BOUNDS_H

#include "core/geometry/vector.h"
#include "core/types.h"

// Capacities of the fixed-size bounds containers.
// Most pieces a rectangle subtraction can produce.
#define IBOUNDS2_LIST_CAPACITY 4

// Half-open integer rectangle in the horizontal plane.
typedef struct IBounds2
{
    // Inclusive lower corner.
    IVec2 min;
    // Exclusive upper corner.
    IVec2 max;
} IBounds2;

// Result of subtracting one rectangle from another: up to four non-overlapping rectangles.
typedef struct IBounds2List
{
    // The rectangles; the first count are valid.
    IBounds2 values[IBOUNDS2_LIST_CAPACITY];
    // Number of valid rectangles.
    s32 count;
} IBounds2List;

IBounds2 ibounds2_make(s32 min_x,
                       s32 min_y,
                       s32 max_x,
                       s32 max_y);

IVec2 ibounds2_size(IBounds2 bounds);

int ibounds2_overlaps(IBounds2 left,
                      IBounds2 right);

IBounds2 ibounds2_intersection(IBounds2 left,
                               IBounds2 right);

IBounds2List ibounds2_subtract(IBounds2 left,
                               IBounds2 right);

#endif

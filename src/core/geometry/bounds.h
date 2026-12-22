#ifndef CORE_GEOMETRY_BOUNDS_H
#define CORE_GEOMETRY_BOUNDS_H

#include "core/geometry/vector.h"
#include "core/types.h"

#define IBOUNDS2_LIST_CAPACITY 4

typedef struct IBounds2
{
    IVec2 min;
    IVec2 max;
} IBounds2;

typedef struct IBounds2List
{
    IBounds2 values[IBOUNDS2_LIST_CAPACITY];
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

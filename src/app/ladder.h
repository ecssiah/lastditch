#ifndef APP_LADDER_H
#define APP_LADDER_H

#include "app/constants.h"

#include "core/memory.h"
#include "core/types.h"

typedef struct Ladder
{
    s32 x;
    s32 y;
    s32 z_min;
    s32 z_max;
    u8 direction;
    s32 column_next;
} Ladder;

typedef struct LadderList
{
    Ladder *ladder;
    s32 count;
    s32 capacity;
    s32 *column_first;
} LadderList;

Ladder *ladder_list_add_span(LadderList *list,
                             s32 x,
                             s32 y,
                             s32 z_min,
                             s32 z_max,
                             u8 direction);

Ladder *ladder_list_find_touching(const LadderList *list,
                                  f32 x_min,
                                  f32 x_max,
                                  f32 y_min,
                                  f32 y_max,
                                  f32 z_min,
                                  f32 z_max);

Ladder *ladder_list_find_at(const LadderList *list,
                            s32 x,
                            s32 y,
                            s32 z);

void ladder_list_init(LadderList *list,
                      MemoryArena *arena,
                      s32 capacity);

#endif

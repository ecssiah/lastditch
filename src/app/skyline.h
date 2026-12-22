#ifndef APP_SKYLINE_H
#define APP_SKYLINE_H

#include "core/color.h"
#include "core/geometry.h"
#include "core/types.h"

#define SKYLINE_TOWER_COUNT 8
#define SKYLINE_BOX_COUNT (SKYLINE_TOWER_COUNT + 1)

void skyline_get_box(s32 box,
                     Vec3 *min,
                     Vec3 *max,
                     Color *tone);

#endif

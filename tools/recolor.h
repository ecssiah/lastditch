#ifndef TOOL_RECOLOR_H
#define TOOL_RECOLOR_H

#include "core/types.h"
#include "tool.h"

typedef struct RecolorRecord
{
    const char *name;
    const char *source;
    const char *target;
    ToolColor color;
    s32 grey_spread;
    f64 gain;
} RecolorRecord;

void recolor_generate(const RecolorRecord *recolor,
                      const char *asset_directory);

#endif

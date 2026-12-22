#ifndef TOOL_ACTOR_MODEL_H
#define TOOL_ACTOR_MODEL_H

#include "core/types.h"
#include "tool.h"

#define ACTOR_MODEL_FACE_CAPACITY 128

#define ACTOR_LAYER(half_x, half_y, z0, z1) { (half_x), (half_y), (z0), (z1) }

typedef struct ActorLayerRecord
{
    s32 half_x;
    s32 half_y;
    s32 z0;
    s32 z1;
} ActorLayerRecord;

typedef struct ActorBodyRecord
{
    const char *name;
    const ActorLayerRecord *layers;
    s32 layer_count;
    s32 eye_z;
} ActorBodyRecord;

typedef struct ActorLookRecord
{
    const char *name;
    ToolColor color;
} ActorLookRecord;

void actor_model_generate(const ActorBodyRecord *body,
                          const ActorLookRecord *looks,
                          s32 look_count,
                          const char *asset_directory);

#endif

#ifndef TOOL_ASSET_DATA_H
#define TOOL_ASSET_DATA_H

#include "actor_model.h"
#include "app/nation.h"
#include "box_model.h"
#include "recolor.h"
#include "tile_pattern.h"
#include "tool.h"

extern const char *const TOOL_NATION_NAME[NATION_TYPE_COUNT];
extern const ToolColor TOOL_NATION_COLOR[NATION_TYPE_COUNT];

extern const BoxModelRecord BOX_MODEL_RECORD[];
extern const s32 BOX_MODEL_COUNT;

extern const ActorBodyRecord ACTOR_BODY_RECORD[];
extern const s32 ACTOR_BODY_RECORD_COUNT;

extern const ActorLookRecord ACTOR_LOOK_RECORD[];
extern const s32 ACTOR_LOOK_RECORD_COUNT;

extern const TilePatternRecord TILE_PATTERN_RECORD[];
extern const s32 TILE_PATTERN_COUNT;

extern const RecolorRecord RECOLOR_RECORD[];
extern const s32 RECOLOR_COUNT;

#endif

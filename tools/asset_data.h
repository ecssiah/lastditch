// ============================================================================
// File:    tools/asset_data.h
// Layer:   tool
// Purpose: The reference tables the asset generators are driven by: every model
//          built from boxes, the actors' bodies and looks, every banded tile and
//          every recolored texture, and the nations each is made for. Adding an
//          asset is adding a row.
// ============================================================================

#ifndef TOOL_ASSET_DATA_H
#define TOOL_ASSET_DATA_H

#include "actor_model.h"
#include "app/nation.h"
#include "box_model.h"
#include "recolor.h"
#include "tile_pattern.h"
#include "tool.h"

extern const char *const NATION_NAME_TABLE[NATION_TYPE_COUNT];
extern const ToolColor NATION_COLOR_TABLE[NATION_TYPE_COUNT];

extern const BoxModelRecord BOX_MODEL_TABLE[];
extern const s32 BOX_MODEL_COUNT;

extern const ActorBodyRecord ACTOR_BODY_TABLE[];
extern const s32 ACTOR_BODY_TABLE_COUNT;

extern const ActorLookRecord ACTOR_LOOK_TABLE[];
extern const s32 ACTOR_LOOK_TABLE_COUNT;

extern const TilePatternRecord TILE_PATTERN_TABLE[];
extern const s32 TILE_PATTERN_COUNT;

extern const RecolorRecord RECOLOR_TABLE[];
extern const s32 RECOLOR_COUNT;

#endif

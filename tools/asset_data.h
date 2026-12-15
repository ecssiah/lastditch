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

// ----------------------------------------------------------------------------
// Reference: NATION_NAME_TABLE, NATION_COLOR_TABLE
// Purpose:   The name of each nation, as its files are named, and its color, worn
//            on its crown and carved into its insignia.
// Key:       NationTypeId
// Order:     the rows of data/nation_types.def
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
extern const char *const NATION_NAME_TABLE[NATION_TYPE_COUNT];
extern const ToolColor NATION_COLOR_TABLE[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: BOX_MODEL_TABLE
// Purpose:   Every model built from boxes: the items worn on the head, the items
//            of the fighting and the craft that fly to the tower.
// Key:       row number; each row's name is unique
// Order:     none; each model is written on its own
// Lifetime:  compiled in (tools/model_data.c); read-only
// ----------------------------------------------------------------------------
extern const BoxModelRecord BOX_MODEL_TABLE[];
extern const s32 BOX_MODEL_COUNT;

// ----------------------------------------------------------------------------
// Reference: ACTOR_BODY_TABLE
// Purpose:   The actors' bodies: men's, women's, boys' and girls'.
// Key:       row number; each row's name is unique, and is the suffix of the
//            actor model and textures of ACTOR_BODY_FILE_NAME
// Order:     none; each body is written on its own
// Lifetime:  compiled in (tools/model_data.c); read-only
// ----------------------------------------------------------------------------
extern const ActorBodyRecord ACTOR_BODY_TABLE[];
extern const s32 ACTOR_BODY_TABLE_COUNT;

// ----------------------------------------------------------------------------
// Reference: ACTOR_LOOK_TABLE
// Purpose:   The look of each tribe's people, painted on every body: a texture
//            textures/actor/<look>_<body>.png for each. The raiders' look is
//            recolored from the Wolf's (RECOLOR_TABLE).
// Key:       row number; each row's name is unique
// Order:     none
// Lifetime:  compiled in (tools/model_data.c); read-only
// ----------------------------------------------------------------------------
extern const ActorLookRecord ACTOR_LOOK_TABLE[];
extern const s32 ACTOR_LOOK_TABLE_COUNT;

// ----------------------------------------------------------------------------
// Reference: TILE_PATTERN_TABLE
// Purpose:   Every banded block face generated for each nation: the template of
//            its insignia.
// Key:       row number; each row's name is unique
// Order:     none
// Lifetime:  compiled in (tools/texture_data.c); read-only
// ----------------------------------------------------------------------------
extern const TilePatternRecord TILE_PATTERN_TABLE[];
extern const s32 TILE_PATTERN_COUNT;

// ----------------------------------------------------------------------------
// Reference: RECOLOR_TABLE
// Purpose:   Every texture made by recoloring another: the raiders' look.
// Key:       row number; each row's name is unique
// Order:     none
// Lifetime:  compiled in (tools/texture_data.c); read-only
// ----------------------------------------------------------------------------
extern const RecolorRecord RECOLOR_TABLE[];
extern const s32 RECOLOR_COUNT;

#endif

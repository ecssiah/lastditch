// ============================================================================
// File:    tools/texture_data.c
// Layer:   tool
// Purpose: The nations the assets are made for, and the textures that are not
//          painted on a model, as data: the banded tile of each nation's insignia
//          for tools/tile_pattern.c, and the raiders' look for tools/recolor.c.
// ============================================================================

#include "asset_data.h"

// The name of each nation, as its files are named, in the order of the rows of
// data/nation_types.def.
const char *const NATION_NAME_TABLE[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) #name,
#include "nation_types.def"
#undef NATION
};

// The color of each nation, worn on its crown and carved into its insignia, in the order of the
// rows of data/nation_types.def.
const ToolColor NATION_COLOR_TABLE[NATION_TYPE_COUNT] =
{
    [NATION_TYPE_BEAR] = { 60, 160, 96 },
    [NATION_TYPE_EAGLE] = { 64, 116, 204 },
    [NATION_TYPE_LION] = { 136, 82, 204 },
    [NATION_TYPE_WOLF] = { 204, 64, 76 },
};

// Write a TileColorRecord: a color of its own, the nation's color scaled by a factor, or no color,
// for a band that needs only one.
#define TILE_COLOR(red, green, blue) { { (red), (green), (blue) }, 0, 1.0 }
#define TILE_NATION(factor) { { 0, 0, 0 }, 1, (factor) }
#define TILE_NONE TILE_COLOR(0, 0, 0)

// The stone the insignia is carved in, and the bone set into it.
// The stone.
#define INSIGNIA_STONE TILE_COLOR(92, 88, 82)
// The stone in shadow, cut deep.
#define INSIGNIA_STONE_DARK TILE_COLOR(58, 55, 51)
// The bone.
#define INSIGNIA_BONE TILE_COLOR(214, 204, 178)

// The pattern of the insignia, a carved stone tile: a frame, a band of teeth inside it and a
// stepped diamond at the center with an eye, in the nation's color. The faces of the totems in
// front of each temple show it. The first band a pixel falls in colors it, and the last covers all.
static const TileBandRecord INSIGNIA_BANDS[] =
{
    // The frame: a dark rim, a band of the nation's color and a dark groove.
    { TILE_MEASURE_EDGE, 0, 1, TILE_FILL_SOLID, INSIGNIA_STONE_DARK, TILE_NONE, 0 },
    { TILE_MEASURE_EDGE, 2, 4, TILE_FILL_SOLID, TILE_NATION(0.70), TILE_NONE, 0 },
    { TILE_MEASURE_EDGE, 5, 5, TILE_FILL_SOLID, INSIGNIA_STONE_DARK, TILE_NONE, 0 },
    // A band of bone teeth pointing inward, three pixels deep.
    { TILE_MEASURE_EDGE, 6, 9, TILE_FILL_TEETH, INSIGNIA_BONE, INSIGNIA_STONE, 8 },
    // The stepped diamond: the eye, rings of bone, the nation's color and stone, a
    // checker of the nation's color, and fine rings of bone and stone.
    { TILE_MEASURE_DIAMOND, 0, 3, TILE_FILL_SOLID, INSIGNIA_STONE_DARK, TILE_NONE, 0 },
    { TILE_MEASURE_DIAMOND, 4, 6, TILE_FILL_SOLID, INSIGNIA_BONE, TILE_NONE, 0 },
    { TILE_MEASURE_DIAMOND, 7, 11, TILE_FILL_SOLID, TILE_NATION(1.0), TILE_NONE, 0 },
    { TILE_MEASURE_DIAMOND, 12, 13, TILE_FILL_SOLID, INSIGNIA_STONE_DARK, TILE_NONE, 0 },
    { TILE_MEASURE_DIAMOND, 14, 16, TILE_FILL_CHECKER, TILE_NATION(0.80), TILE_NONE, 2 },
    { TILE_MEASURE_DIAMOND, 14, 18, TILE_FILL_ALTERNATE, INSIGNIA_BONE, INSIGNIA_STONE, 0 },
    // The plain stone between.
    { TILE_MEASURE_ANY, 0, 0, TILE_FILL_SOLID, INSIGNIA_STONE, TILE_NONE, 0 },
};

// Every banded block face generated for each nation: the template of its insignia.
const TilePatternRecord TILE_PATTERN_TABLE[] =
{
    { "insignia", "block", FACE_TEXTURE_SIZE, INSIGNIA_BANDS, ARRAY_COUNT(INSIGNIA_BANDS), 11 },
};

// The number of rows of TILE_PATTERN_TABLE.
const s32 TILE_PATTERN_COUNT = ARRAY_COUNT(TILE_PATTERN_TABLE);

// Every texture made by recoloring another: the raiders' look.
const RecolorRecord RECOLOR_TABLE[] =
{
    // The raiders' look, for each body: the wolf's actor texture, its colors turned to
    // the drab, rusted grey of the unaffiliated, with the eyes left as they are.
    {
        "raider_male",
        "textures/actor/agent_wolf_male.png",
        "textures/actor/raider_male.png",
        { 118, 104, 88 },
        12,
        1.15
    },
    {
        "raider_female",
        "textures/actor/agent_wolf_female.png",
        "textures/actor/raider_female.png",
        { 118, 104, 88 },
        12,
        1.15
    },
    {
        "raider_boy",
        "textures/actor/agent_wolf_boy.png",
        "textures/actor/raider_boy.png",
        { 118, 104, 88 },
        12,
        1.15
    },
    {
        "raider_girl",
        "textures/actor/agent_wolf_girl.png",
        "textures/actor/raider_girl.png",
        { 118, 104, 88 },
        12,
        1.15
    },
};

// The number of rows of RECOLOR_TABLE.
const s32 RECOLOR_COUNT = ARRAY_COUNT(RECOLOR_TABLE);

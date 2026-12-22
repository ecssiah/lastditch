#include "asset_data.h"

const char *const TOOL_NATION_NAME[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) #name,
#include "nation_types.def"
#undef NATION
};

const ToolColor TOOL_NATION_COLOR[NATION_TYPE_COUNT] =
{
    [NATION_TYPE_BEAR] = { 60, 160, 96 },
    [NATION_TYPE_EAGLE] = { 64, 116, 204 },
    [NATION_TYPE_LION] = { 136, 82, 204 },
    [NATION_TYPE_WOLF] = { 204, 64, 76 },
};

#define TILE_COLOR(red, green, blue) { { (red), (green), (blue) }, 0, 1.0 }
#define TILE_NATION(factor) { { 0, 0, 0 }, 1, (factor) }
#define TILE_NONE TILE_COLOR(0, 0, 0)

#define INSIGNIA_STONE TILE_COLOR(92, 88, 82)
#define INSIGNIA_STONE_DARK TILE_COLOR(58, 55, 51)
#define INSIGNIA_BONE TILE_COLOR(214, 204, 178)

static const TileBandRecord INSIGNIA_BANDS[] =
{
    { TILE_MEASURE_EDGE, 0, 1, TILE_FILL_SOLID, INSIGNIA_STONE_DARK, TILE_NONE, 0 },
    { TILE_MEASURE_EDGE, 2, 4, TILE_FILL_SOLID, TILE_NATION(0.70), TILE_NONE, 0 },
    { TILE_MEASURE_EDGE, 5, 5, TILE_FILL_SOLID, INSIGNIA_STONE_DARK, TILE_NONE, 0 },
    { TILE_MEASURE_EDGE, 6, 9, TILE_FILL_TEETH, INSIGNIA_BONE, INSIGNIA_STONE, 8 },
    { TILE_MEASURE_DIAMOND, 0, 3, TILE_FILL_SOLID, INSIGNIA_STONE_DARK, TILE_NONE, 0 },
    { TILE_MEASURE_DIAMOND, 4, 6, TILE_FILL_SOLID, INSIGNIA_BONE, TILE_NONE, 0 },
    { TILE_MEASURE_DIAMOND, 7, 11, TILE_FILL_SOLID, TILE_NATION(1.0), TILE_NONE, 0 },
    { TILE_MEASURE_DIAMOND, 12, 13, TILE_FILL_SOLID, INSIGNIA_STONE_DARK, TILE_NONE, 0 },
    { TILE_MEASURE_DIAMOND, 14, 16, TILE_FILL_CHECKER, TILE_NATION(0.80), TILE_NONE, 2 },
    { TILE_MEASURE_DIAMOND, 14, 18, TILE_FILL_ALTERNATE, INSIGNIA_BONE, INSIGNIA_STONE, 0 },
    { TILE_MEASURE_ANY, 0, 0, TILE_FILL_SOLID, INSIGNIA_STONE, TILE_NONE, 0 },
};

const TilePatternRecord TILE_PATTERN_RECORD[] =
{
    { "insignia", "block", FACE_TEXTURE_SIZE, INSIGNIA_BANDS, ARRAY_COUNT(INSIGNIA_BANDS), 11 },
};

const s32 TILE_PATTERN_COUNT = ARRAY_COUNT(TILE_PATTERN_RECORD);

const RecolorRecord RECOLOR_RECORD[] =
{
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

const s32 RECOLOR_COUNT = ARRAY_COUNT(RECOLOR_RECORD);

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

#define STATION_METAL TILE_COLOR(116, 120, 126)
#define STATION_METAL_DARK TILE_COLOR(54, 57, 62)

#define STATION_SIDE_BANDS(name, accent, fill, period) \
    static const TileBandRecord name[] = \
    { \
        { TILE_MEASURE_EDGE, 0, 2, TILE_FILL_SOLID, STATION_METAL_DARK, TILE_NONE, 0 }, \
        { TILE_MEASURE_EDGE, 3, 5, TILE_FILL_SOLID, STATION_METAL, TILE_NONE, 0 }, \
        { TILE_MEASURE_DIAMOND, 0, 12, (fill), accent, STATION_METAL_DARK, (period) }, \
        { TILE_MEASURE_DIAMOND, 13, 15, TILE_FILL_SOLID, STATION_METAL_DARK, TILE_NONE, 0 }, \
        { TILE_MEASURE_ANY, 0, 0, TILE_FILL_SOLID, STATION_METAL, TILE_NONE, 0 }, \
    }

#define STATION_TOP_BANDS(name, accent, fill, period) \
    static const TileBandRecord name[] = \
    { \
        { TILE_MEASURE_EDGE, 0, 2, TILE_FILL_SOLID, STATION_METAL_DARK, TILE_NONE, 0 }, \
        { TILE_MEASURE_EDGE, 3, 6, TILE_FILL_SOLID, accent, TILE_NONE, 0 }, \
        { TILE_MEASURE_EDGE, 7, 9, TILE_FILL_SOLID, STATION_METAL_DARK, TILE_NONE, 0 }, \
        { TILE_MEASURE_EDGE, 10, 15, (fill), accent, STATION_METAL_DARK, (period) }, \
        { TILE_MEASURE_ANY, 0, 0, TILE_FILL_SOLID, STATION_METAL, TILE_NONE, 0 }, \
    }

#define SALVAGE_ACCENT TILE_COLOR(214, 128, 46)
#define FOOD_ACCENT TILE_COLOR(96, 162, 70)
#define WATER_ACCENT TILE_COLOR(62, 138, 204)
#define METALCRAFTING_ACCENT TILE_COLOR(188, 66, 50)
#define BED_ACCENT TILE_COLOR(150, 100, 172)

STATION_SIDE_BANDS(BED_SIDE_BANDS, BED_ACCENT, TILE_FILL_SOLID, 0);
STATION_TOP_BANDS(BED_TOP_BANDS, BED_ACCENT, TILE_FILL_SOLID, 0);
STATION_SIDE_BANDS(SALVAGE_SIDE_BANDS, SALVAGE_ACCENT, TILE_FILL_CHECKER, 4);
STATION_TOP_BANDS(SALVAGE_TOP_BANDS, SALVAGE_ACCENT, TILE_FILL_TEETH, 8);
STATION_SIDE_BANDS(FOOD_SIDE_BANDS, FOOD_ACCENT, TILE_FILL_SOLID, 0);
STATION_TOP_BANDS(FOOD_TOP_BANDS, FOOD_ACCENT, TILE_FILL_ALTERNATE, 0);
STATION_SIDE_BANDS(WATER_SIDE_BANDS, WATER_ACCENT, TILE_FILL_ALTERNATE, 0);
STATION_TOP_BANDS(WATER_TOP_BANDS, WATER_ACCENT, TILE_FILL_SOLID, 0);
STATION_SIDE_BANDS(METALCRAFTING_SIDE_BANDS, METALCRAFTING_ACCENT, TILE_FILL_CHECKER, 2);
STATION_TOP_BANDS(METALCRAFTING_TOP_BANDS, METALCRAFTING_ACCENT, TILE_FILL_CHECKER, 4);

#define STATION_TILE(name, bands, seed) \
    { (name), "block", FACE_TEXTURE_SIZE, (bands), ARRAY_COUNT(bands), (seed), false }

const TilePatternRecord TILE_PATTERN_RECORD[] =
{
    { "insignia", "block", FACE_TEXTURE_SIZE, INSIGNIA_BANDS, ARRAY_COUNT(INSIGNIA_BANDS), 11, true },
    STATION_TILE("salvage_station_side", SALVAGE_SIDE_BANDS, 23),
    STATION_TILE("salvage_station_top", SALVAGE_TOP_BANDS, 29),
    STATION_TILE("food_station_side", FOOD_SIDE_BANDS, 31),
    STATION_TILE("food_station_top", FOOD_TOP_BANDS, 37),
    STATION_TILE("water_station_side", WATER_SIDE_BANDS, 41),
    STATION_TILE("water_station_top", WATER_TOP_BANDS, 43),
    STATION_TILE("metalcrafting_station_side", METALCRAFTING_SIDE_BANDS, 47),
    STATION_TILE("metalcrafting_station_top", METALCRAFTING_TOP_BANDS, 53),
    STATION_TILE("bed_side", BED_SIDE_BANDS, 59),
    STATION_TILE("bed_top", BED_TOP_BANDS, 61),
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

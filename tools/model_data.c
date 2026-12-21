// ============================================================================
// File:    tools/model_data.c
// Layer:   tool
// Purpose: The models built from boxes, as data for tools/box_model.c: the items
//          worn on the head, the items of the fighting and the craft that fly to
//          the tower. Each model is a table of materials, a table of boxes on the
//          pixel grid of the blocks, 64 pixels to a cell, and a row of
//          BOX_MODEL_TABLE. +X is the way the model faces and +Z is up.
//
//          A worn item stands on its slot, EQUIPMENT_SLOT_HEIGHT: the head slot is
//          the actor's brow, just above its eyes. Its texture and designs are
//          written per item; the judge's crown has a texture and design for every
//          nation, its stone in the nation's color, and each class hat a design
//          for every nation: the template the tribe's hats start from, which its
//          player can redesign in the game (src/app/design.h).
// ============================================================================

#include "asset_data.h"

// ----------------------------------------------------------------------------
// Reference: HEAD_WEARER, BODY_WEARER
// Purpose:   The actor about a slot, whose faces the items worn there hide: seen
//            from the head slot, a body 36 pixels across up to 9, 30 across up to
//            15 and 22 across up to 21; and about the hand and waist slots, a body
//            36 pixels across.
// Key:       row number
// Order:     none
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const BoxRecord HEAD_WEARER[] =
{
    BOX(-18, 18, -18, 18, -200, 9, BOX_MATERIAL_NONE),
    BOX(-15, 15, -15, 15, 9, 15, BOX_MATERIAL_NONE),
    BOX(-11, 11, -11, 11, 15, 21, BOX_MATERIAL_NONE),
};
static const BoxRecord BODY_WEARER[] =
{
    BOX(-18, 18, -18, 18, -100, 100, BOX_MATERIAL_NONE),
};

// ----------------------------------------------------------------------------
// Constants: shared colors
// Purpose:   Colors more than one model is made of.
// ----------------------------------------------------------------------------
// Gold, of the crown and of the merchant's button.
#define GOLD_RED 198
#define GOLD_GREEN 156
#define GOLD_BLUE 54

// ----------------------------------------------------------------------------
// Enum:    MilitaryCapMaterial
// Purpose: Keys of MILITARY_CAP_MATERIALS.
// ----------------------------------------------------------------------------
typedef enum MilitaryCapMaterial
{
    // The stiff band.
    MILITARY_CAP_BAND,
    // The crown of the cap.
    MILITARY_CAP_CLOTH,
    // The peak.
    MILITARY_CAP_PEAK,
    // The badge.
    MILITARY_CAP_BADGE
} MilitaryCapMaterial;

// ----------------------------------------------------------------------------
// Reference: MILITARY_CAP_MATERIALS, MILITARY_CAP_BOXES
// Purpose:   A flat-topped cap with a stiff band and a short peak in front.
// Key:       MilitaryCapMaterial; row number
// Order:     the colors of the design; none
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const MaterialRecord MILITARY_CAP_MATERIALS[] =
{
    MATERIAL("band", 60, 66, 40),
    MATERIAL("cloth", 88, 98, 58),
    MATERIAL("peak", 42, 38, 32),
    MATERIAL("badge", 180, 144, 62),
};
static const BoxRecord MILITARY_CAP_BOXES[] =
{
    BOX_SQUARE(20, 0, 5, MILITARY_CAP_BAND),
    BOX_SQUARE(19, 5, 23, MILITARY_CAP_CLOTH),
    BOX(20, 25, -14, 14, 0, 2, MILITARY_CAP_PEAK),
    BOX(19, 20, -3, 3, 9, 15, MILITARY_CAP_BADGE),
};

// ----------------------------------------------------------------------------
// Enum:    MerchantCapMaterial
// Purpose: Keys of MERCHANT_CAP_MATERIALS.
// ----------------------------------------------------------------------------
typedef enum MerchantCapMaterial
{
    // The fur band.
    MERCHANT_CAP_FUR,
    // The full crown that spills over the band.
    MERCHANT_CAP_CLOTH,
    // The smaller top.
    MERCHANT_CAP_CLOTH_TOP,
    // The button on top.
    MERCHANT_CAP_BUTTON
} MerchantCapMaterial;

// ----------------------------------------------------------------------------
// Reference: MERCHANT_CAP_MATERIALS, MERCHANT_CAP_BOXES
// Purpose:   A soft cap: a fur band, a full crown that spills over it, a smaller
//            top and a button.
// Key:       MerchantCapMaterial; row number
// Order:     the colors of the design; none
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const MaterialRecord MERCHANT_CAP_MATERIALS[] =
{
    MATERIAL("fur", 96, 68, 42),
    MATERIAL("cloth", 132, 36, 44),
    MATERIAL("cloth_top", 116, 32, 40),
    MATERIAL("button", GOLD_RED, GOLD_GREEN, GOLD_BLUE),
};
static const BoxRecord MERCHANT_CAP_BOXES[] =
{
    BOX_SQUARE(20, 0, 4, MERCHANT_CAP_FUR),
    BOX_SQUARE(23, 4, 13, MERCHANT_CAP_CLOTH),
    BOX_SQUARE(19, 13, 22, MERCHANT_CAP_CLOTH_TOP),
    BOX_SQUARE(3, 22, 24, MERCHANT_CAP_BUTTON),
};

// ----------------------------------------------------------------------------
// Enum:    HeadWrapMaterial
// Purpose: Keys of HEAD_WRAP_MATERIALS.
// ----------------------------------------------------------------------------
typedef enum HeadWrapMaterial
{
    // The lighter turns of cloth.
    HEAD_WRAP_LINEN,
    // The darker turns of cloth.
    HEAD_WRAP_LINEN_DARK,
    // The pin in front.
    HEAD_WRAP_PIN
} HeadWrapMaterial;

// ----------------------------------------------------------------------------
// Reference: HEAD_WRAP_MATERIALS, HEAD_WRAP_BOXES
// Purpose:   Turns of cloth, alternating in shade, narrowing to a knot, with a
//            pin in front.
// Key:       HeadWrapMaterial; row number
// Order:     the colors of the design; none
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const MaterialRecord HEAD_WRAP_MATERIALS[] =
{
    MATERIAL("linen", 216, 206, 180),
    MATERIAL("linen_dark", 188, 176, 148),
    MATERIAL("pin", 70, 82, 150),
};
static const BoxRecord HEAD_WRAP_BOXES[] =
{
    BOX_SQUARE(19, 0, 5, HEAD_WRAP_LINEN),
    BOX_SQUARE(20, 5, 10, HEAD_WRAP_LINEN_DARK),
    BOX_SQUARE(18, 10, 15, HEAD_WRAP_LINEN),
    BOX_SQUARE(15, 15, 22, HEAD_WRAP_LINEN_DARK),
    BOX_SQUARE(9, 22, 25, HEAD_WRAP_LINEN),
    BOX(20, 21, -2, 2, 6, 9, HEAD_WRAP_PIN),
};

// ----------------------------------------------------------------------------
// Enum:    JudgeCrownMaterial
// Purpose: Keys of JUDGE_CROWN_MATERIALS.
// ----------------------------------------------------------------------------
typedef enum JudgeCrownMaterial
{
    // The band and its points.
    JUDGE_CROWN_GOLD,
    // The stone, of the nation's color.
    JUDGE_CROWN_GEM
} JudgeCrownMaterial;

// ----------------------------------------------------------------------------
// Reference: JUDGE_CROWN_MATERIALS, JUDGE_CROWN_BOXES
// Purpose:   A band about the brow, two pixels thick, hugging the head; points,
//            a broad one in front, one in the middle of each other side and a
//            small post at each corner; and a stone of the nation's color on the
//            front of the band.
// Key:       JudgeCrownMaterial; row number
// Order:     the colors of the design; none
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const MaterialRecord JUDGE_CROWN_MATERIALS[] =
{
    MATERIAL("gold", GOLD_RED, GOLD_GREEN, GOLD_BLUE),
    MATERIAL_NATION("gem"),
};
static const BoxRecord JUDGE_CROWN_BOXES[] =
{
    BOX(18, 20, -20, 20, 0, 6, JUDGE_CROWN_GOLD),
    BOX(-20, -18, -20, 20, 0, 6, JUDGE_CROWN_GOLD),
    BOX(-18, 18, 18, 20, 0, 6, JUDGE_CROWN_GOLD),
    BOX(-18, 18, -20, -18, 0, 6, JUDGE_CROWN_GOLD),
    BOX(18, 20, -3, 3, 6, 11, JUDGE_CROWN_GOLD),
    BOX(-20, -18, -2, 2, 6, 10, JUDGE_CROWN_GOLD),
    BOX(-2, 2, 18, 20, 6, 10, JUDGE_CROWN_GOLD),
    BOX(-2, 2, -20, -18, 6, 10, JUDGE_CROWN_GOLD),
    BOX(18, 20, 18, 20, 6, 9, JUDGE_CROWN_GOLD),
    BOX(18, 20, -20, -18, 6, 9, JUDGE_CROWN_GOLD),
    BOX(-20, -18, 18, 20, 6, 9, JUDGE_CROWN_GOLD),
    BOX(-20, -18, -20, -18, 6, 9, JUDGE_CROWN_GOLD),
    BOX(20, 21, -2, 2, 1, 5, JUDGE_CROWN_GEM),
};

// ----------------------------------------------------------------------------
// Enum:    FirearmMaterial
// Purpose: Keys of FIREARM_MATERIALS.
// ----------------------------------------------------------------------------
typedef enum FirearmMaterial
{
    // The grip, in the hand slot.
    FIREARM_GRIP,
    // The receiver.
    FIREARM_BODY,
    // The barrel.
    FIREARM_BARREL,
    // The sight on top.
    FIREARM_SIGHT,
    // The stock.
    FIREARM_STOCK
} FirearmMaterial;

// ----------------------------------------------------------------------------
// Reference: FIREARM_MATERIALS, FIREARM_BOXES
// Purpose:   A short rifle held at the right side, its grip in the hand slot: a
//            stock and receiver, a barrel reaching forward and a sight on top.
// Key:       FirearmMaterial; row number
// Order:     none
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const MaterialRecord FIREARM_MATERIALS[] =
{
    MATERIAL("grip", 58, 46, 36),
    MATERIAL("body", 72, 76, 82),
    MATERIAL("barrel", 44, 46, 50),
    MATERIAL("sight", 30, 30, 32),
    MATERIAL("stock", 86, 62, 42),
};
static const BoxRecord FIREARM_BOXES[] =
{
    BOX(2, 7, -24, -20, 0, 5, FIREARM_GRIP),
    BOX(-6, 14, -24, -20, 5, 10, FIREARM_BODY),
    BOX(14, 25, -23, -21, 7, 9, FIREARM_BARREL),
    BOX(8, 12, -23, -21, 10, 12, FIREARM_SIGHT),
    BOX(-12, -6, -24, -20, 4, 9, FIREARM_STOCK),
};

// ----------------------------------------------------------------------------
// Enum:    ShieldMaterial
// Purpose: Keys of SHIELD_MATERIALS.
// ----------------------------------------------------------------------------
typedef enum ShieldMaterial
{
    // The belt.
    SHIELD_BELT,
    // The emitter's housing.
    SHIELD_HOUSING,
    // The emitter's glowing lens.
    SHIELD_LENS
} ShieldMaterial;

// ----------------------------------------------------------------------------
// Reference: SHIELD_MATERIALS, SHIELD_BOXES
// Purpose:   A belt about the waist, a little proud of the body, with the emitter
//            in front: a housing and its glowing lens.
// Key:       ShieldMaterial; row number
// Order:     none
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const MaterialRecord SHIELD_MATERIALS[] =
{
    MATERIAL("belt", 52, 50, 46),
    MATERIAL("housing", 96, 100, 108),
    MATERIAL("lens", 110, 200, 236),
};
static const BoxRecord SHIELD_BOXES[] =
{
    BOX(18, 20, -20, 20, 0, 4, SHIELD_BELT),
    BOX(-20, -18, -20, 20, 0, 4, SHIELD_BELT),
    BOX(-18, 18, 18, 20, 0, 4, SHIELD_BELT),
    BOX(-18, 18, -20, -18, 0, 4, SHIELD_BELT),
    BOX(20, 23, -5, 5, 0, 6, SHIELD_HOUSING),
    BOX(23, 24, -3, 3, 1, 5, SHIELD_LENS),
};

// ----------------------------------------------------------------------------
// Enum:    ShipMaterial
// Purpose: Keys of SHIP_MATERIALS.
// ----------------------------------------------------------------------------
typedef enum ShipMaterial
{
    // Hull plating.
    SHIP_HULL,
    // Darker hull plating.
    SHIP_HULL_DARK,
    // The skids.
    SHIP_SKID,
    // The bridge's windows.
    SHIP_GLASS,
    // The fin.
    SHIP_TRIM,
    // The stripes down the sides.
    SHIP_STRIPE,
    // The engines.
    SHIP_ENGINE,
    // The glow of the exhausts.
    SHIP_GLOW,
    // The lamp over the doorway.
    SHIP_LAMP,
    // The mast.
    SHIP_METAL
} ShipMaterial;

// ----------------------------------------------------------------------------
// Reference: SHIP_MATERIALS, SHIP_BOXES
// Purpose:   The trading ship that docks beside each nation's platform, long along
//            Y, its nose at +Y, the way it flies, with its doorway in the side at
//            -X, which faces the platform: a hold two cells wide and two high,
//            x -4 to 2, y -1 to 1, z 1 to 3, opens on to a deck one cell above its
//            bottom, the top of the lower hull, down the middle of which its trader
//            walks out.
// Key:       ShipMaterial; row number
// Order:     none
// Lifetime:  compiled in; read-only
// ----------------------------------------------------------------------------
static const MaterialRecord SHIP_MATERIALS[] =
{
    MATERIAL_PLATES("hull", 146, 154, 166, 152, 40),
    MATERIAL_PLATES("hull_dark", 86, 92, 104, 152, 40),
    MATERIAL_PATTERN("skid", 52, 52, 58, MATERIAL_PATTERN_SPECKLE),
    MATERIAL_PATTERN("glass", 64, 132, 178, MATERIAL_PATTERN_GLASS),
    MATERIAL_PATTERN("trim", 176, 116, 44, MATERIAL_PATTERN_STRIPE),
    MATERIAL_PATTERN("stripe", 192, 136, 46, MATERIAL_PATTERN_STRIPE),
    MATERIAL_PATTERN("engine", 62, 64, 72, MATERIAL_PATTERN_RIBS),
    MATERIAL_PATTERN("glow", 255, 168, 72, MATERIAL_PATTERN_GLOW),
    MATERIAL_PATTERN("lamp", 240, 230, 170, MATERIAL_PATTERN_GLOW),
    MATERIAL_PATTERN("metal", 120, 122, 126, MATERIAL_PATTERN_SPECKLE),
};
static const BoxRecord SHIP_BOXES[] =
{
    // Skids under the lower hull, the lowest of the ship.
    BOX_IN_CELLS(-3.0, -2.5, -4.5, 4.0, 0.0, 0.25, SHIP_SKID),
    BOX_IN_CELLS(3.5, 4.0, -4.5, 4.0, 0.0, 0.25, SHIP_SKID),
    // The lower hull, whose top is the deck.
    BOX_IN_CELLS(-3.5, 4.5, -5.5, 5.0, 0.25, 1.0, SHIP_HULL_DARK),
    // The upper hull around the hold: before it, behind it, beyond it and over it.
    BOX_IN_CELLS(-3.5, 4.5, 1.0, 5.0, 1.0, 3.5, SHIP_HULL),
    BOX_IN_CELLS(-3.5, 4.5, -5.5, -1.0, 1.0, 3.5, SHIP_HULL),
    BOX_IN_CELLS(2.0, 4.5, -1.0, 1.0, 1.0, 3.5, SHIP_HULL),
    BOX_IN_CELLS(-3.5, 2.0, -1.0, 1.0, 3.0, 3.5, SHIP_HULL),
    // The upper deck, set in from the hull's edges, and the spine along it.
    BOX_IN_CELLS(-3.0, 4.0, -5.0, 4.5, 3.5, 4.0, SHIP_HULL),
    BOX_IN_CELLS(-1.5, 2.5, -4.5, 2.0, 4.0, 4.5, SHIP_HULL_DARK),
    // The step down from the doorway on to the platform.
    BOX_IN_CELLS(-4.0, -3.5, -1.0, 1.0, 0.75, 1.0, SHIP_HULL_DARK),
    // Sponsons along both sides, clear of the doorway.
    BOX_IN_CELLS(-4.0, -3.5, 1.5, 4.0, 0.75, 2.0, SHIP_HULL_DARK),
    BOX_IN_CELLS(-4.0, -3.5, -4.5, -1.5, 0.75, 2.0, SHIP_HULL_DARK),
    BOX_IN_CELLS(4.5, 5.0, -4.5, 3.5, 0.75, 2.25, SHIP_HULL_DARK),
    // The nose, stepping in towards its tip, its top stepping down to it.
    BOX_IN_CELLS(-3.0, 4.0, 5.0, 6.0, 0.5, 3.0, SHIP_HULL),
    BOX_IN_CELLS(-2.0, 3.0, 6.0, 6.75, 1.0, 2.5, SHIP_HULL),
    BOX_IN_CELLS(-1.0, 2.0, 6.75, 7.25, 1.25, 2.0, SHIP_HULL_DARK),
    // The bridge on the spine, forward, and the band of its windows.
    BOX_IN_CELLS(-1.75, 2.75, 2.0, 4.0, 4.0, 5.0, SHIP_HULL),
    BOX_IN_CELLS(-1.5, 2.5, 4.0, 4.0625, 4.25, 4.75, SHIP_GLASS),
    BOX_IN_CELLS(-1.8125, -1.75, 2.25, 3.75, 4.25, 4.75, SHIP_GLASS),
    BOX_IN_CELLS(2.75, 2.8125, 2.25, 3.75, 4.25, 4.75, SHIP_GLASS),
    // The mast on the bridge.
    BOX_IN_CELLS(0.4375, 0.5625, 2.75, 2.875, 5.0, 6.0, SHIP_METAL),
    // The fin on the back of the spine.
    BOX_IN_CELLS(0.25, 0.75, -5.5, -3.5, 4.0, 5.5, SHIP_TRIM),
    // The twin engines astern, and the glow of their exhausts.
    BOX_IN_CELLS(-3.25, -1.0, -7.0, -5.5, 0.75, 3.0, SHIP_ENGINE),
    BOX_IN_CELLS(2.0, 4.25, -7.0, -5.5, 0.75, 3.0, SHIP_ENGINE),
    BOX_IN_CELLS(-3.0, -1.25, -7.0625, -7.0, 1.0, 2.75, SHIP_GLOW),
    BOX_IN_CELLS(2.25, 4.0, -7.0625, -7.0, 1.0, 2.75, SHIP_GLOW),
    // A stripe down each side, broken by the doorway, and the lamp over it.
    BOX_IN_CELLS(-3.5625, -3.5, -5.0, -1.0, 2.5, 2.75, SHIP_STRIPE),
    BOX_IN_CELLS(-3.5625, -3.5, 1.0, 4.5, 2.5, 2.75, SHIP_STRIPE),
    BOX_IN_CELLS(4.5, 4.5625, -5.0, 4.5, 2.5, 2.75, SHIP_STRIPE),
    BOX_IN_CELLS(-3.5625, -3.5, -0.25, 0.25, 3.125, 3.25, SHIP_LAMP),
};

// ----------------------------------------------------------------------------
// Enum:    HoverbikeMaterial
// Purpose: Keys of HOVERBIKE_MATERIALS.
// ----------------------------------------------------------------------------
typedef enum HoverbikeMaterial
{
    // Hull plating.
    HOVERBIKE_BODY,
    // The lower hull and the engine pods.
    HOVERBIKE_POD,
    // The sill and the frame of the hatch, and the fin.
    HOVERBIKE_METAL,
    // The hover plates' glow and the engines'.
    HOVERBIKE_GLOW,
    // The headlamps.
    HOVERBIKE_LAMP,
    // The stripes down the sides.
    HOVERBIKE_STRIPE
} HoverbikeMaterial;

// ----------------------------------------------------------------------------
// Reference: HOVERBIKE_MATERIALS, HOVERBIKE_BOXES
// Purpose:   The hoverbike each raider rides to and from a breach in the outer
//            walls, facing +X: its raider rides standing in the cabin in its middle,
//            as the trader rides the ship's hold, and steps out through a hatch in
//            its left side, at +Y, which it brings alongside the breach. The lower
//            hull, on a skirt of hover plates, has its top for the deck, half a cell
//            above the bottom. The cabin over it, x -0.875 to 0.875, y -0.625 to
//            0.625, z 0.5 to 2.75, is open through the hatch, x -0.625 to 0.625 up to
//            z 2.5, and a window in the right side. The nose is ahead of the cabin,
//            the engine block behind it, with a pair of engine pods at the back and a
//            fin over the tail, so that nothing stands out from the hatch's side.
// Key:       HoverbikeMaterial; row number
// Order:     none
// Lifetime:  compiled in; read-only
// Notes:     Keep the deck, the cabin and the reach of the left side in step with
//            HOVERBIKE_DECK_HEIGHT, HOVERBIKE_CABIN_OFFSET and HOVERBIKE_STANDOFF
//            in src/app/constants.h.
// ----------------------------------------------------------------------------
static const MaterialRecord HOVERBIKE_MATERIALS[] =
{
    MATERIAL_PLATES("body", 150, 70, 46, 48, 20),
    MATERIAL_PATTERN("pod", 64, 62, 60, MATERIAL_PATTERN_SPECKLE),
    MATERIAL_PATTERN("metal", 120, 122, 126, MATERIAL_PATTERN_SPECKLE),
    MATERIAL_PATTERN("glow", 110, 210, 255, MATERIAL_PATTERN_GLOW),
    MATERIAL_PATTERN("lamp", 240, 230, 170, MATERIAL_PATTERN_GLOW),
    MATERIAL_PATTERN("stripe", 214, 180, 60, MATERIAL_PATTERN_STRIPE),
};
static const BoxRecord HOVERBIKE_BOXES[] =
{
    // The hover plates under the hull, and the glow under them, the lowest of it.
    BOX_IN_CELLS(-1.5, 1.5, -0.625, 0.625, 0.0, 0.0625, HOVERBIKE_GLOW),
    // The lower hull, whose top is the deck, and the sill of the hatch.
    BOX_IN_CELLS(-2.0, 2.0, -1.0, 1.0, 0.0625, 0.5, HOVERBIKE_POD),
    BOX_IN_CELLS(-0.625, 0.625, 1.0, 1.125, 0.375, 0.5, HOVERBIKE_METAL),
    // The engine block behind the cabin, and the nose ahead of it.
    BOX_IN_CELLS(-2.0, -0.875, -1.0, 1.0, 0.5, 2.75, HOVERBIKE_BODY),
    BOX_IN_CELLS(0.875, 2.0, -1.0, 1.0, 0.5, 2.75, HOVERBIKE_BODY),
    // The right side of the cabin, with its window: below it, above it, behind it
    // and before it.
    BOX_IN_CELLS(-0.875, 0.875, -1.0, -0.625, 0.5, 1.625, HOVERBIKE_BODY),
    BOX_IN_CELLS(-0.875, 0.875, -1.0, -0.625, 2.5, 2.75, HOVERBIKE_BODY),
    BOX_IN_CELLS(-0.875, -0.5, -1.0, -0.625, 1.625, 2.5, HOVERBIKE_BODY),
    BOX_IN_CELLS(0.5, 0.875, -1.0, -0.625, 1.625, 2.5, HOVERBIKE_BODY),
    // The left side, the hatch between its posts, under its lintel.
    BOX_IN_CELLS(-0.875, -0.625, 0.625, 1.0, 0.5, 2.75, HOVERBIKE_BODY),
    BOX_IN_CELLS(0.625, 0.875, 0.625, 1.0, 0.5, 2.75, HOVERBIKE_BODY),
    BOX_IN_CELLS(-0.625, 0.625, 0.625, 1.0, 2.5, 2.75, HOVERBIKE_BODY),
    // The roof.
    BOX_IN_CELLS(-2.0, 2.0, -1.0, 1.0, 2.75, 3.125, HOVERBIKE_BODY),
    // The frame round the hatch.
    BOX_IN_CELLS(-0.75, -0.625, 1.0, 1.0625, 0.5, 2.625, HOVERBIKE_METAL),
    BOX_IN_CELLS(0.625, 0.75, 1.0, 1.0625, 0.5, 2.625, HOVERBIKE_METAL),
    BOX_IN_CELLS(-0.625, 0.625, 1.0, 1.0625, 2.5, 2.625, HOVERBIKE_METAL),
    // The headlamps on the nose.
    BOX_IN_CELLS(2.0, 2.0625, 0.5, 0.8125, 1.5, 1.75, HOVERBIKE_LAMP),
    BOX_IN_CELLS(2.0, 2.0625, -0.8125, -0.5, 1.5, 1.75, HOVERBIKE_LAMP),
    // The engine pods at the back, the glow at the back of each, and the fin over
    // the tail.
    BOX_IN_CELLS(-2.5, -2.0, 0.25, 0.875, 0.75, 2.0, HOVERBIKE_POD),
    BOX_IN_CELLS(-2.5, -2.0, -0.875, -0.25, 0.75, 2.0, HOVERBIKE_POD),
    BOX_IN_CELLS(-2.5625, -2.5, 0.3125, 0.8125, 0.875, 1.875, HOVERBIKE_GLOW),
    BOX_IN_CELLS(-2.5625, -2.5, -0.8125, -0.3125, 0.875, 1.875, HOVERBIKE_GLOW),
    BOX_IN_CELLS(-2.0, -1.0, -0.0625, 0.0625, 3.125, 3.75, HOVERBIKE_METAL),
    // A stripe down each side under the roof, broken by the hatch's frame on the left.
    BOX_IN_CELLS(-2.0, 2.0, -1.0625, -1.0, 2.5625, 2.6875, HOVERBIKE_STRIPE),
    BOX_IN_CELLS(-2.0, -0.75, 1.0, 1.0625, 2.5625, 2.6875, HOVERBIKE_STRIPE),
    BOX_IN_CELLS(0.75, 2.0, 1.0, 1.0625, 2.5625, 2.6875, HOVERBIKE_STRIPE),
};

// ----------------------------------------------------------------------------
// Macro:   TABLE_OF
// Purpose: Writes an array and its number of rows, as a BoxModelRecord takes them.
// ----------------------------------------------------------------------------
#define TABLE_OF(array) (array), ARRAY_COUNT(array)

// ----------------------------------------------------------------------------
// Constants: craft tiles
// Purpose:   How the craft's faces are cut.
// ----------------------------------------------------------------------------
// Reference: ACTOR_MALE_LAYERS, ACTOR_FEMALE_LAYERS
// Purpose:   The bodies of men and women, from the feet up, in pixels. Both keep the
//            simple rounded block of the actors, its head, its height and its
//            rounded top, so that what is worn on the head fits either: a man is
//            broad at the shoulders, and a woman slimmer throughout, with a slight
//            line at the hips.
// Key:       row number
// Order:     from the feet up
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const ActorLayerRecord ACTOR_MALE_LAYERS[] =
{
    // half depth, half width, bottom, top
    ACTOR_LAYER(10, 10, -58, -52),
    ACTOR_LAYER(12, 12, -52, -46),
    // Legs, slim under the broad chest.
    ACTOR_LAYER(14, 14, -46, -28),
    // Waist.
    ACTOR_LAYER(15, 16, -28, -10),
    // Chest and shoulders, the broadest of him by far.
    ACTOR_LAYER(19, 24, -10, 14),
    // Head.
    ACTOR_LAYER(18, 18, 14, 46),
    ACTOR_LAYER(15, 15, 46, 52),
    ACTOR_LAYER(11, 11, 52, 58),
};

static const ActorLayerRecord ACTOR_FEMALE_LAYERS[] =
{
    ACTOR_LAYER(10, 10, -58, -52),
    ACTOR_LAYER(13, 13, -52, -46),
    // Legs.
    ACTOR_LAYER(14, 15, -46, -30),
    // Hips, a little fuller than the waist.
    ACTOR_LAYER(15, 17, -30, -16),
    // Waist.
    ACTOR_LAYER(14, 14, -16, -2),
    // Chest.
    ACTOR_LAYER(15, 15, -2, 14),
    // Head, the broadest of her: she is slimmer than him throughout.
    ACTOR_LAYER(18, 18, 14, 46),
    ACTOR_LAYER(15, 15, 46, 52),
    ACTOR_LAYER(11, 11, 52, 58),
};

// ----------------------------------------------------------------------------
// Reference: ACTOR_BOY_LAYERS, ACTOR_GIRL_LAYERS
// Purpose:   The bodies of boys and girls, from the feet up, in pixels: smaller than
//            a grown body, 76 pixels tall against 116, with a head large for the
//            body. A boy is broad at the shoulders as a man is, a girl slim as a
//            woman is.
// Key:       row number
// Order:     from the feet up
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const ActorLayerRecord ACTOR_BOY_LAYERS[] =
{
    ACTOR_LAYER(7, 7, -38, -34),
    ACTOR_LAYER(9, 9, -34, -30),
    // Legs.
    ACTOR_LAYER(10, 10, -30, -18),
    // Chest and shoulders.
    ACTOR_LAYER(14, 16, -18, 2),
    // Head.
    ACTOR_LAYER(14, 14, 2, 28),
    ACTOR_LAYER(11, 11, 28, 33),
    ACTOR_LAYER(8, 8, 33, 38),
};

static const ActorLayerRecord ACTOR_GIRL_LAYERS[] =
{
    ACTOR_LAYER(7, 7, -38, -34),
    ACTOR_LAYER(9, 9, -34, -30),
    // Legs.
    ACTOR_LAYER(9, 10, -30, -18),
    // Body, slimmer than the head.
    ACTOR_LAYER(10, 11, -18, 2),
    // Head.
    ACTOR_LAYER(14, 14, 2, 28),
    ACTOR_LAYER(11, 11, 28, 33),
    ACTOR_LAYER(8, 8, 33, 38),
};

// Documented in tools/asset_data.h.
const ActorBodyRecord ACTOR_BODY_TABLE[] =
{
    // name, layers, height of the bottom of the eyes: low enough on the head to sit
    // clear of the brim of what is worn on it
    { "male", ACTOR_MALE_LAYERS, ARRAY_COUNT(ACTOR_MALE_LAYERS), 22 },
    { "female", ACTOR_FEMALE_LAYERS, ARRAY_COUNT(ACTOR_FEMALE_LAYERS), 22 },
    { "boy", ACTOR_BOY_LAYERS, ARRAY_COUNT(ACTOR_BOY_LAYERS), 12 },
    { "girl", ACTOR_GIRL_LAYERS, ARRAY_COUNT(ACTOR_GIRL_LAYERS), 12 },
};

// Documented in tools/asset_data.h.
const s32 ACTOR_BODY_TABLE_COUNT = ARRAY_COUNT(ACTOR_BODY_TABLE);

// Documented in tools/asset_data.h.
const ActorLookRecord ACTOR_LOOK_TABLE[] =
{
    // name, color of the sides facing along X
    { "agent_bear", { 96, 126, 106 } },
    { "agent_eagle", { 96, 107, 126 } },
    { "agent_lion", { 106, 96, 126 } },
    { "agent_wolf", { 126, 96, 100 } },
};

// Documented in tools/asset_data.h.
const s32 ACTOR_LOOK_TABLE_COUNT = ARRAY_COUNT(ACTOR_LOOK_TABLE);

// ----------------------------------------------------------------------------
// Longest side of a piece of a craft's face, in pixels: four cells.
#define CRAFT_TILE_SIZE 256

// Documented in tools/asset_data.h.
const BoxModelRecord BOX_MODEL_TABLE[] =
{
    {
        "military_cap", "item", TABLE_OF(MILITARY_CAP_BOXES), TABLE_OF(HEAD_WEARER),
        TABLE_OF(MILITARY_CAP_MATERIALS),
        ITEM_TEXTURE_SIZE, SWATCH_LAYOUT_SHELVES, 0, WOBBLE_SPACE_TEXTURE, 0, 1
    },
    {
        "merchant_cap", "item", TABLE_OF(MERCHANT_CAP_BOXES), TABLE_OF(HEAD_WEARER),
        TABLE_OF(MERCHANT_CAP_MATERIALS),
        ITEM_TEXTURE_SIZE, SWATCH_LAYOUT_SHELVES, 0, WOBBLE_SPACE_TEXTURE, 1, 1
    },
    {
        "head_wrap", "item", TABLE_OF(HEAD_WRAP_BOXES), TABLE_OF(HEAD_WEARER),
        TABLE_OF(HEAD_WRAP_MATERIALS),
        ITEM_TEXTURE_SIZE, SWATCH_LAYOUT_SHELVES, 0, WOBBLE_SPACE_TEXTURE, 2, 1
    },
    {
        "judge_crown", "item", TABLE_OF(JUDGE_CROWN_BOXES), TABLE_OF(HEAD_WEARER),
        TABLE_OF(JUDGE_CROWN_MATERIALS),
        ITEM_TEXTURE_SIZE, SWATCH_LAYOUT_SHELVES, 0, WOBBLE_SPACE_TEXTURE, 3, 1
    },
    {
        "firearm", "item", TABLE_OF(FIREARM_BOXES), TABLE_OF(BODY_WEARER),
        TABLE_OF(FIREARM_MATERIALS),
        ITEM_TEXTURE_SIZE, SWATCH_LAYOUT_SHELVES, 0, WOBBLE_SPACE_TEXTURE, 16, 0
    },
    {
        "shield", "item", TABLE_OF(SHIELD_BOXES), TABLE_OF(BODY_WEARER), TABLE_OF(SHIELD_MATERIALS),
        ITEM_TEXTURE_SIZE, SWATCH_LAYOUT_SHELVES, 0, WOBBLE_SPACE_TEXTURE, 17, 0
    },
    {
        "ship", "ship", TABLE_OF(SHIP_BOXES), NULL, 0, TABLE_OF(SHIP_MATERIALS),
        SHIP_TEXTURE_SIZE, SWATCH_LAYOUT_SKYLINE, CRAFT_TILE_SIZE, WOBBLE_SPACE_SWATCH, 3, 0
    },
    {
        "hoverbike", "hoverbike", TABLE_OF(HOVERBIKE_BOXES), NULL, 0, TABLE_OF(HOVERBIKE_MATERIALS),
        HOVERBIKE_TEXTURE_SIZE, SWATCH_LAYOUT_SKYLINE, CRAFT_TILE_SIZE, WOBBLE_SPACE_SWATCH, 5, 0
    },
};

// Documented in tools/asset_data.h.
const s32 BOX_MODEL_COUNT = ARRAY_COUNT(BOX_MODEL_TABLE);

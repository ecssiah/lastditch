// ============================================================================
// File:    src/app/item.h
// Layer:   app
// Purpose: Items: what they are, the items lying in the world, the items each agent
//          carries and the items each actor wears, and how items move from the world
//          into an agent's inventory and from there onto its body. These functions are
//          the only way either happens. An item is a personal possession and has
//          nothing to do with the one block an actor can hold.
// ============================================================================

#ifndef APP_ITEM_H
#define APP_ITEM_H

#include <stddef.h>

#include "app/nation.h"

#include "core/geometry.h"
#include "core/memory.h"
#include "core/types.h"

// How many items an agent can carry.
// Items one agent can carry at once.
#define INVENTORY_CAPACITY 4

// Domain of Item.type and key of the item reference tables.
typedef enum ItemType
{
    // Food.
    ITEM_TYPE_RATION,
    // Drink.
    ITEM_TYPE_WATER,
    // Fuel.
    ITEM_TYPE_FUEL,
    // A stack of metal plating carried to a building site, enough for one vertical slice.
    ITEM_TYPE_PLATING,
    // The cap that marks a military agent.
    ITEM_TYPE_MILITARY_CAP,
    // The cap that marks an economic agent.
    ITEM_TYPE_MERCHANT_CAP,
    // The wrap that marks a religious agent.
    ITEM_TYPE_HEAD_WRAP,
    // A firearm that fires projectiles. Its strength is the damage of each shot and
    // its quality how true it shoots.
    ITEM_TYPE_FIREARM,
    // A personal shield, worn at the waist, that takes the hits its wearer suffers. Its
    // strength is the damage it takes when fully charged, and its amount the share of
    // that charge it has left: its strength as a percentage.
    ITEM_TYPE_SHIELD,
    // The golden band that marks a judge. Its stone takes the color of the item's
    // nation.
    ITEM_TYPE_JUDGE_CROWN,
    // Number of item types.
    ITEM_TYPE_COUNT
} ItemType;

// Ranges of ItemType. Usable types come first, so that these counts are also the bounds of a loop
// over each group.
// Number of usable item types.
#define ITEM_USABLE_TYPE_COUNT (ITEM_TYPE_PLATING + 1)
// Layers of the item texture array: one per item type, and one more per nation
// beyond the first for the judge's crown, which is the last type.
#define ITEM_TEXTURE_LAYER_COUNT (ITEM_TYPE_JUDGE_CROWN + NATION_TYPE_COUNT)

// What an item is for: domain of ITEM_CATEGORY.
typedef enum ItemCategory
{
    // Consumed from an inventory.
    ITEM_CATEGORY_USABLE,
    // Worn in a slot on the body.
    ITEM_CATEGORY_EQUIPMENT
} ItemCategory;

// The places on the body an item can be worn, and domain of ITEM_EQUIPMENT_SLOT.
typedef enum EquipmentSlot
{
    // Not worn anywhere: the slot of an item that is not equipment.
    EQUIPMENT_SLOT_NONE = -1,
    // On top of the head.
    EQUIPMENT_SLOT_HEAD,
    // In the right hand.
    EQUIPMENT_SLOT_HAND,
    // About the waist.
    EQUIPMENT_SLOT_WAIST,
    // Number of slots on a body.
    EQUIPMENT_SLOT_COUNT
} EquipmentSlot;

// One item or stack of like items, wherever it is. This is a fat struct: every item has every stat,
// whatever its type, and a stat that means nothing to a type stays zero. A new characteristic is a
// new member here, with no per-type variants, so an item moves between tables by plain copy.
typedef struct Item
{
    // What the item is.
    ItemType type;

    // Name of the item, shown to the player. Points at a compiled-in string.
    const char *name;

    // Short description of the item, shown to the player. Points at a compiled-in string.
    const char *description;

    // How much of it is left, from 0.0 to 1.0.
    f32 amount;

    // How good it is, from 0.0 to 1.0.
    f32 quality;

    // How much force it carries: the damage of a firearm's shot, or the damage a
    // shield takes when fully charged. Zero for everything else.
    f32 strength;

    // How many of the item there are, at least 1. Usable items alike in every other way
    // stack in an inventory, where a stack takes up one entry. What is worn never stacks.
    s32 quantity;

    // Nation the item belongs to. Only a judge's crown has one, which sets its color
    // when it is drawn from its item model; a worn crown, like a worn hat, is the
    // design of its wearer's nation (app/culture.h).
    NationType nation_type;
} Item;

extern const char *const ITEM_TYPE_NAME[ITEM_TYPE_COUNT];
extern const char *const ITEM_DISPLAY_NAME[ITEM_TYPE_COUNT];
extern const char *const ITEM_DESCRIPTION[ITEM_TYPE_COUNT];
extern const ItemCategory ITEM_CATEGORY[ITEM_TYPE_COUNT];
extern const EquipmentSlot ITEM_EQUIPMENT_SLOT[ITEM_TYPE_COUNT];

extern const char *const ITEM_TEXTURE_NAME[ITEM_TEXTURE_LAYER_COUNT];

extern const f32 EQUIPMENT_SLOT_HEIGHT[EQUIPMENT_SLOT_COUNT];

extern const char *const EQUIPMENT_SLOT_NAME[EQUIPMENT_SLOT_COUNT];

// An item lying in the world, anywhere on a floor. Items are not on the block grid: they are not
// part of the cells, a cell can hold several, and agents walk through them.
typedef struct WorldItem
{
    // Unique id of the item, issued by its list and never reused.
    s32 item_id;

    // The item, always read and written whole.
    Item item;

    // Point on the floor the item stands on, in world space.
    Vec3 position;
} WorldItem;

// The items lying in the world, in id order. It starts empty, and an item goes when item_pick_up
// moves it to an inventory.
typedef struct WorldItemList
{
    // The items, count of them in use.
    WorldItem *entry;

    // Number of items in the list.
    s32 count;

    // Number of items the list can hold.
    s32 capacity;

    // Id the next added item gets.
    s32 next_id;
} WorldItemList;

Item item_make(ItemType type,
               f32 amount,
               f32 quality);

Item item_make_judge_crown(NationType nation_type);

s32 item_get_texture_layer(const Item *item);

void world_item_list_init(WorldItemList *list,
                          MemoryArena *arena,
                          s32 capacity);

WorldItem *world_item_list_add(WorldItemList *list,
                               Item item,
                               Vec3 position);

WorldItem *world_item_list_find(const WorldItemList *list,
                                s32 item_id);

void world_item_list_remove(WorldItemList *list,
                            WorldItem *entry);

struct Agent;

int inventory_add(struct Agent *agent,
                  Item item);

s32 inventory_find_type(const struct Agent *agent,
                        ItemType type);

s32 inventory_count_quantity(const struct Agent *agent);

void inventory_remove(struct Agent *agent,
                      s32 index);

int equipment_wear(struct Agent *agent,
                   Item item);

void equipment_take_off(struct Agent *agent,
                        EquipmentSlot slot);

const Item *equipment_get_worn(const struct Agent *agent,
                               EquipmentSlot slot);

int item_pick_up(WorldItemList *items,
                 struct Agent *agent,
                 WorldItem *entry);

int item_equip(struct Agent *agent,
               s32 index);

void item_format_inventory(const struct Agent *agent,
                           char *buffer,
                           size_t capacity);

#endif

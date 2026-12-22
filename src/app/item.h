#ifndef APP_ITEM_H
#define APP_ITEM_H

#include <stddef.h>

#include "app/nation.h"

#include "core/geometry.h"
#include "core/memory.h"
#include "core/types.h"

#define INVENTORY_CAPACITY 4

typedef enum ItemType
{
    ITEM_TYPE_RATION,
    ITEM_TYPE_WATER,
    ITEM_TYPE_FUEL,
    ITEM_TYPE_METAL_BLOCK,
    ITEM_TYPE_MILITARY_CAP,
    ITEM_TYPE_MERCHANT_CAP,
    ITEM_TYPE_HEAD_WRAP,
    ITEM_TYPE_FIREARM,
    ITEM_TYPE_SHIELD,
    ITEM_TYPE_JUDGE_CROWN,
    ITEM_TYPE_COUNT
} ItemType;

#define ITEM_USABLE_TYPE_COUNT (ITEM_TYPE_METAL_BLOCK + 1)
#define ITEM_TEXTURE_LAYER_COUNT (ITEM_TYPE_JUDGE_CROWN + NATION_TYPE_COUNT)

typedef enum ItemCategory
{
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_EQUIPMENT
} ItemCategory;

typedef enum EquipmentSlot
{
    EQUIPMENT_SLOT_NONE = -1,
    EQUIPMENT_SLOT_HEAD,
    EQUIPMENT_SLOT_HAND,
    EQUIPMENT_SLOT_WAIST,
    EQUIPMENT_SLOT_COUNT
} EquipmentSlot;

typedef struct Item
{
    ItemType type;
    const char *name;
    const char *description;
    f32 amount;
    f32 quality;
    f32 strength;
    s32 quantity;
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

typedef struct WorldItem
{
    s32 item_id;
    Item item;
    Vec3 position;
} WorldItem;

typedef struct WorldItemList
{
    WorldItem *entry;
    s32 count;
    s32 capacity;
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

s32 inventory_count_type(const struct Agent *agent,
                         ItemType type);

int inventory_take_one(struct Agent *agent,
                       ItemType type);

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

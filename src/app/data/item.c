// ============================================================================
// File:    src/app/data/item.c
// Layer:   app
// Purpose: Reference tables and storage of the item tables declared in
//          app/data/item.h.
// ============================================================================

#include "app/data/item.h"

#include <assert.h>
#include <string.h>

const char *const ITEM_TYPE_NAME[ITEM_TYPE_COUNT] = { "ration", "water", "fuel", "judge_hat" };
const char *const ITEM_DISPLAY_NAME[ITEM_TYPE_COUNT] = { "Ration", "Water", "Fuel", "Judge Hat" };
const char *const ITEM_DESCRIPTION[ITEM_TYPE_COUNT] =
{
    "A meal sealed in a glass package.",
    "A bottle of clean drinking water.",
    "A compact energy cell.",
    "The hat that marks its wearer as the judge of a nation."
};
const ItemCategory ITEM_CATEGORY[ITEM_TYPE_COUNT] =
{
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_EQUIPMENT
};
const EquipmentSlot ITEM_EQUIPMENT_SLOT[ITEM_TYPE_COUNT] =
{
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_HEAD
};
const char *const ITEM_TEXTURE_NAME[ITEM_TEXTURE_LAYER_COUNT] =
{
    "ration",
    "water",
    "fuel",
#define NATION(id, name, texture, direction) "judge_hat_" #name,
#include "nation_types.def"
#undef NATION
};
// 46 pixels of the block grid: the top of the actor model's body, where its head
// narrows, so that a hat's brim rests on its shoulders.
const f32 EQUIPMENT_SLOT_HEIGHT[EQUIPMENT_SLOT_COUNT] = { 0.71875f };
const char *const EQUIPMENT_SLOT_NAME[EQUIPMENT_SLOT_COUNT] = { "Head" };

// Documented in src/app/data/item.h.
Item
item_make(const ItemType type,
          const f32 amount,
          const f32 quality)
{
    Item item;

    memset(&item, 0, sizeof(item));

    item.type = type;
    item.name = ITEM_DISPLAY_NAME[type];
    item.description = ITEM_DESCRIPTION[type];
    item.amount = f32_clamp(amount, 0.0f, 1.0f);
    item.quality = f32_clamp(quality, 0.0f, 1.0f);

    return item;
}

// Documented in src/app/data/item.h.
Item
item_make_judge_hat(const NationType nation_type)
{
    Item item = item_make(ITEM_TYPE_JUDGE_HAT, 1.0f, 1.0f);

    item.nation_type = nation_type;

    return item;
}

// Documented in src/app/data/item.h.
s32
item_get_texture_layer(const Item *item)
{
    return item->type == ITEM_TYPE_JUDGE_HAT
        ? (s32)ITEM_TYPE_JUDGE_HAT + (s32)item->nation_type
        : (s32)item->type;
}

// Documented in src/app/data/item.h.
s32
item_table_insert(ItemTable *table,
                  const Item item,
                  const Vec3 position)
{
    const s32 row = table->row_count;
    const s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    if (capacity != table->row_capacity)
    {
        table->item_id = (s32 *)column_resize(table->item_id, sizeof(s32), capacity);
        table->item = (Item *)column_resize(table->item, sizeof(Item), capacity);

        for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
        {
            table->position[axis] = (f32 *)column_resize(table->position[axis], sizeof(f32), capacity);
        }

        table->row_capacity = capacity;
    }

    table->item_id[row] = sequence_next(&table->id_sequence);
    table->item[row] = item;
    table->position[AXIS_X][row] = position.x;
    table->position[AXIS_Y][row] = position.y;
    table->position[AXIS_Z][row] = position.z;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/item.h.
s32
item_table_find_row(const ItemTable *table,
                    const s32 item_id)
{
    return key_column_find_row(table->item_id, table->row_count, item_id);
}

// Documented in src/app/data/item.h.
Vec3
item_table_get_position(const ItemTable *table,
                        const s32 row)
{
    assert(row >= 0 && row < table->row_count);

    return vec3_make(
        table->position[AXIS_X][row],
        table->position[AXIS_Y][row],
        table->position[AXIS_Z][row]
    );
}

// Documented in src/app/data/item.h.
void
item_table_delete_row(ItemTable *table,
                      const s32 row)
{
    const s32 row_count = table->row_count;

    assert(row >= 0 && row < row_count);

    column_close_row(table->item_id, sizeof(s32), row_count, row);
    column_close_row(table->item, sizeof(Item), row_count, row);

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        column_close_row(table->position[axis], sizeof(f32), row_count, row);
    }

    table->row_count = row_count - 1;
}

// Documented in src/app/data/item.h.
void
item_table_free(ItemTable *table)
{
    column_free(table->item_id);
    column_free(table->item);

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        column_free(table->position[axis]);
    }

    memset(table, 0, sizeof(*table));
}

// Documented in src/app/data/item.h.
s32
inventory_table_insert(InventoryTable *table,
                       const s32 actor_id)
{
    const s32 row = table->row_count;
    const s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    if (capacity != table->row_capacity)
    {
        table->actor_id = (s32 *)column_resize(table->actor_id, sizeof(s32), capacity);
        table->item_count = (s32 *)column_resize(table->item_count, sizeof(s32), capacity);
        table->item = (Item *)column_resize(table->item, sizeof(Item) * INVENTORY_CAPACITY, capacity);
        table->row_capacity = capacity;
    }

    table->actor_id[row] = actor_id;
    table->item_count[row] = 0;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/item.h.
s32
inventory_table_find_row(const InventoryTable *table,
                         const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/data/item.h.
int
inventory_table_add(InventoryTable *table,
                    const s32 row,
                    const Item item)
{
    if (table->item_count[row] >= INVENTORY_CAPACITY)
    {
        return false;
    }

    table->item[row * INVENTORY_CAPACITY + table->item_count[row]] = item;

    ++table->item_count[row];

    return true;
}

// Documented in src/app/data/item.h.
void
inventory_table_remove(InventoryTable *table,
                       const s32 row,
                       const s32 index)
{
    Item *items = &table->item[row * INVENTORY_CAPACITY];
    const s32 last = table->item_count[row] - 1;

    assert(index >= 0 && index <= last);

    memmove(&items[index], &items[index + 1], sizeof(Item) * (size_t)(last - index));

    table->item_count[row] = last;
}

// Documented in src/app/data/item.h.
void
inventory_table_free(InventoryTable *table)
{
    column_free(table->actor_id);
    column_free(table->item_count);
    column_free(table->item);

    memset(table, 0, sizeof(*table));
}

// Documented in src/app/data/item.h.
s32
equipment_table_insert(EquipmentTable *table,
                       const s32 actor_id)
{
    const s32 row = table->row_count;
    const s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    if (capacity != table->row_capacity)
    {
        table->actor_id = (s32 *)column_resize(table->actor_id, sizeof(s32), capacity);
        table->is_worn = (u8 *)column_resize(table->is_worn, sizeof(u8) * EQUIPMENT_SLOT_COUNT, capacity);
        table->item = (Item *)column_resize(table->item, sizeof(Item) * EQUIPMENT_SLOT_COUNT, capacity);
        table->row_capacity = capacity;
    }

    table->actor_id[row] = actor_id;
    memset(&table->is_worn[row * EQUIPMENT_SLOT_COUNT], 0, sizeof(u8) * EQUIPMENT_SLOT_COUNT);

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/item.h.
s32
equipment_table_find_row(const EquipmentTable *table,
                         const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/data/item.h.
int
equipment_table_wear(EquipmentTable *table,
                     const s32 row,
                     const Item item)
{
    const s32 entry = row * EQUIPMENT_SLOT_COUNT + (s32)ITEM_EQUIPMENT_SLOT[item.type];

    if (ITEM_CATEGORY[item.type] != ITEM_CATEGORY_EQUIPMENT || table->is_worn[entry])
    {
        return false;
    }

    table->is_worn[entry] = 1;
    table->item[entry] = item;

    return true;
}

// Documented in src/app/data/item.h.
const Item *
equipment_table_get_worn(const EquipmentTable *table,
                         const s32 row,
                         const EquipmentSlot slot)
{
    const s32 entry = row * EQUIPMENT_SLOT_COUNT + (s32)slot;

    return table->is_worn[entry] ? &table->item[entry] : NULL;
}

// Documented in src/app/data/item.h.
void
equipment_table_free(EquipmentTable *table)
{
    column_free(table->actor_id);
    column_free(table->is_worn);
    column_free(table->item);

    memset(table, 0, sizeof(*table));
}

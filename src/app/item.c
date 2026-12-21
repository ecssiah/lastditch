// ============================================================================
// File:    src/app/item.c
// Layer:   app
// Purpose: Implementation of the item functions declared in app/item.h.
// ============================================================================

#include "app/item.h"

#include <SDL3/SDL_stdinc.h>
#include <assert.h>
#include <string.h>

#include "core/log.h"

// The models and textures of what is worn and carried are generated from their rows
// of BOX_MODEL_TABLE in tools/model_data.c.
const char *const ITEM_TYPE_NAME[ITEM_TYPE_COUNT] =
{
    "ration", "water", "fuel", "plating", "military_cap", "merchant_cap", "head_wrap", "firearm",
    "shield", "judge_crown"
};
const char *const ITEM_DISPLAY_NAME[ITEM_TYPE_COUNT] =
{
    "Ration", "Water", "Fuel", "Metal Plating", "Military Cap", "Merchant's Cap", "Head Wrap",
    "Firearm", "Personal Shield", "Judge's Crown"
};
const char *const ITEM_DESCRIPTION[ITEM_TYPE_COUNT] =
{
    "A meal sealed in a glass package.",
    "A bottle of clean drinking water.",
    "A compact energy cell.",
    "A stack of metal plating, recovered from server parts, for building with.",
    "A flat-topped cap with a short peak, worn by those who serve as soldiers.",
    "A soft cap with a fur band, worn by those who deal for their nation.",
    "A length of linen wound about the head, worn by those who keep the faith.",
    "A short rifle that fires charged projectiles.",
    (
        "A belt and emitter that throws a field about its wearer, "
        "which weakens with every hit it takes."
    ),
    "A golden band about the brow that marks its wearer as the judge of a nation."
};
const ItemCategory ITEM_CATEGORY[ITEM_TYPE_COUNT] =
{
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT
};
const EquipmentSlot ITEM_EQUIPMENT_SLOT[ITEM_TYPE_COUNT] =
{
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_HEAD,
    EQUIPMENT_SLOT_HEAD,
    EQUIPMENT_SLOT_HEAD,
    EQUIPMENT_SLOT_HAND,
    EQUIPMENT_SLOT_WAIST,
    EQUIPMENT_SLOT_HEAD
};
const char *const ITEM_TEXTURE_NAME[ITEM_TEXTURE_LAYER_COUNT] =
{
    "ration",
    "water",
    "fuel",
    "plating",
    "military_cap",
    "merchant_cap",
    "head_wrap",
    "firearm",
    "shield",
#define NATION(id, name, texture, direction) "judge_crown_" #name,
#include "nation_types.def"
#undef NATION
};
// On the head, 37 pixels of the block grid up: the actor model's brow, just above its
// eyes, so that a crown rings the forehead and a cap covers the top of the head. In
// the hand, 12 pixels down, where the grip of a firearm is held at the side. At the
// waist, 16 pixels down, where a shield's belt is buckled.
const f32 EQUIPMENT_SLOT_HEIGHT[EQUIPMENT_SLOT_COUNT] = { 0.578125f, -0.1875f, -0.25f };
const char *const EQUIPMENT_SLOT_NAME[EQUIPMENT_SLOT_COUNT] = { "Head", "Hand", "Waist" };

// Documented in src/app/item.h.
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
    item.quantity = 1;

    return item;
}

// Documented in src/app/item.h.
Item
item_make_judge_crown(const NationType nation_type)
{
    Item item = item_make(ITEM_TYPE_JUDGE_CROWN, 1.0f, 1.0f);

    item.nation_type = nation_type;

    return item;
}

// Documented in src/app/item.h.
s32
item_get_texture_layer(const Item *item)
{
    return item->type == ITEM_TYPE_JUDGE_CROWN
        ? (s32)ITEM_TYPE_JUDGE_CROWN + (s32)item->nation_type
        : (s32)item->type;
}

// Documented in src/app/item.h.
void
item_table_init(ItemTable *table,
                MemoryArena *arena,
                const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->item_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->item = (Item *)column_reserve(arena, sizeof(Item), capacity);

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        table->position[axis] = (f32 *)column_reserve(arena, sizeof(f32), capacity);
    }

    table->row_capacity = capacity;
}

// Documented in src/app/item.h.
s32
item_table_insert(ItemTable *table,
                  const Item item,
                  const Vec3 position)
{
    const s32 row = table->row_count;

    table_require_room("item", row + 1, table->row_capacity);

    table->item_id[row] = sequence_next(&table->id_sequence);
    table->item[row] = item;
    table->position[AXIS_X][row] = position.x;
    table->position[AXIS_Y][row] = position.y;
    table->position[AXIS_Z][row] = position.z;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/item.h.
s32
item_table_find_row(const ItemTable *table,
                    const s32 item_id)
{
    return key_column_find_row(table->item_id, table->row_count, item_id);
}

// Documented in src/app/item.h.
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

// Documented in src/app/item.h.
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

// Documented in src/app/item.h.
void
inventory_table_delete_row(InventoryTable *table,
                           const s32 row)
{
    assert(row >= 0 && row < table->row_count);
    column_close_row(table->actor_id, sizeof(s32), table->row_count, row);
    column_close_row(table->item_count, sizeof(s32), table->row_count, row);
    column_close_row(table->item, sizeof(Item) * INVENTORY_CAPACITY, table->row_count, row);

    table->row_count -= 1;
}

// Documented in src/app/item.h.
void
inventory_table_init(InventoryTable *table,
                     MemoryArena *arena,
                     const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->actor_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->item_count = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->item = (Item *)column_reserve(arena, sizeof(Item) * INVENTORY_CAPACITY, capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/item.h.
s32
inventory_table_insert(InventoryTable *table,
                       const s32 actor_id)
{
    const s32 row = table->row_count;

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    table_require_room("inventory", row + 1, table->row_capacity);

    table->actor_id[row] = actor_id;
    table->item_count[row] = 0;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/item.h.
s32
inventory_table_find_row(const InventoryTable *table,
                         const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/item.h.
int
inventory_table_add(InventoryTable *table,
                    const s32 row,
                    const Item item)
{
    for (s32 index = 0; index < table->item_count[row]; ++index)
    {
        Item *stack = &table->item[row * INVENTORY_CAPACITY + index];

        if (
            ITEM_CATEGORY[item.type] == ITEM_CATEGORY_USABLE &&
            stack->type == item.type &&
            stack->nation_type == item.nation_type &&
            stack->amount == item.amount &&
            stack->quality == item.quality
        )
        {
            stack->quantity += item.quantity;

            return true;
        }
    }

    if (table->item_count[row] >= INVENTORY_CAPACITY)
    {
        return false;
    }

    table->item[row * INVENTORY_CAPACITY + table->item_count[row]] = item;

    ++table->item_count[row];

    return true;
}

// Documented in src/app/item.h.
s32
inventory_table_find_type(const InventoryTable *table,
                          const s32 row,
                          const ItemType type)
{
    for (s32 index = 0; index < table->item_count[row]; ++index)
    {
        if (table->item[row * INVENTORY_CAPACITY + index].type == type)
        {
            return index;
        }
    }

    return TABLE_ROW_NONE;
}

// Documented in src/app/item.h.
s32
inventory_table_count_quantity(const InventoryTable *table,
                               const s32 row)
{
    s32 quantity = 0;

    for (s32 index = 0; index < table->item_count[row]; ++index)
    {
        quantity += table->item[row * INVENTORY_CAPACITY + index].quantity;
    }

    return quantity;
}

// Documented in src/app/item.h.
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

// Documented in src/app/item.h.
void
equipment_table_delete_row(EquipmentTable *table,
                           const s32 row)
{
    assert(row >= 0 && row < table->row_count);
    column_close_row(table->actor_id, sizeof(s32), table->row_count, row);
    column_close_row(table->is_worn, sizeof(u8) * EQUIPMENT_SLOT_COUNT, table->row_count, row);
    column_close_row(table->item, sizeof(Item) * EQUIPMENT_SLOT_COUNT, table->row_count, row);

    table->row_count -= 1;
}

// Documented in src/app/item.h.
void
equipment_table_init(EquipmentTable *table,
                     MemoryArena *arena,
                     const s32 capacity)
{
    memset(table, 0, sizeof(*table));

    table->actor_id = (s32 *)column_reserve(arena, sizeof(s32), capacity);
    table->is_worn = (u8 *)column_reserve(arena, sizeof(u8) * EQUIPMENT_SLOT_COUNT, capacity);
    table->item = (Item *)column_reserve(arena, sizeof(Item) * EQUIPMENT_SLOT_COUNT, capacity);

    table->row_capacity = capacity;
}

// Documented in src/app/item.h.
s32
equipment_table_insert(EquipmentTable *table,
                       const s32 actor_id)
{
    const s32 row = table->row_count;

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    table_require_room("equipment", row + 1, table->row_capacity);

    table->actor_id[row] = actor_id;
    memset(&table->is_worn[row * EQUIPMENT_SLOT_COUNT], 0, sizeof(u8) * EQUIPMENT_SLOT_COUNT);

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/item.h.
s32
equipment_table_find_row(const EquipmentTable *table,
                         const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/item.h.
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

// Documented in src/app/item.h.
void
equipment_table_take_off(EquipmentTable *table,
                         const s32 row,
                         const EquipmentSlot slot)
{
    table->is_worn[row * EQUIPMENT_SLOT_COUNT + (s32)slot] = 0;
}

// Documented in src/app/item.h.
const Item *
equipment_table_get_worn(const EquipmentTable *table,
                         const s32 row,
                         const EquipmentSlot slot)
{
    const s32 entry = row * EQUIPMENT_SLOT_COUNT + (s32)slot;

    return table->is_worn[entry] ? &table->item[entry] : NULL;
}

// ----------------------------------------------------------------------------
// Constants: item tuning
// Purpose:   Sizes private to the item functions.
// ----------------------------------------------------------------------------
// Longest inventory text, with terminator.
#define ITEM_LOG_CAPACITY 320

// Documented in src/app/item.h.
int
item_pick_up(ItemTable *items,
             InventoryTable *inventory,
             const s32 row,
             const s32 item_row)
{
    if (!inventory_table_add(inventory, row, items->item[item_row]))
    {
        return false;
    }

    item_table_delete_row(items, item_row);

    char text[ITEM_LOG_CAPACITY];
    item_format_inventory(inventory, row, text, sizeof(text));

    LOG_INFO("%s", text);

    return true;
}

// Documented in src/app/item.h.
int
item_equip(InventoryTable *inventory,
           const s32 inventory_row,
           const s32 index,
           EquipmentTable *equipment,
           const s32 equipment_row)
{
    const Item item = inventory->item[inventory_row * INVENTORY_CAPACITY + index];

    if (!equipment_table_wear(equipment, equipment_row, item))
    {
        return false;
    }

    inventory_table_remove(inventory, inventory_row, index);

    LOG_INFO("Agent %i put on %s", (int)equipment->actor_id[equipment_row], item.name);

    return true;
}

// Documented in src/app/item.h.
void
item_format_inventory(const InventoryTable *inventory,
                      const s32 row,
                      char *buffer,
                      const size_t capacity)
{
    size_t length = (size_t)SDL_snprintf(
        buffer, capacity, "Agent %i inventory (%i/%i)",
        (int)inventory->actor_id[row], (int)inventory->item_count[row], INVENTORY_CAPACITY
    );

    for (s32 index = 0; index < inventory->item_count[row] && length < capacity; ++index)
    {
        const Item *item = &inventory->item[row * INVENTORY_CAPACITY + index];

        length += (size_t)SDL_snprintf(buffer + length, capacity - length, "\n    %s", item->name);

        if (item->quantity > 1 && length < capacity)
        {
            length += (size_t)SDL_snprintf(
                buffer + length,
                capacity - length,
                " x%i",
                (int)item->quantity
            );
        }

        if (length < capacity)
        {
            length += (size_t)SDL_snprintf(
                buffer + length,
                capacity - length,
                ": amount %.2f, quality %.2f",
                (double)item->amount,
                (double)item->quality
            );
        }
    }
}

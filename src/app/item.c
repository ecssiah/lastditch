// ============================================================================
// File:    src/app/item.c
// Layer:   app
// Purpose: Implementation of the item functions declared in app/item.h.
// ============================================================================

#include "app/item.h"

#include <string.h>

#include <SDL3/SDL_stdinc.h>

#include "core/log.h"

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
            length += (size_t)SDL_snprintf(buffer + length, capacity - length, " x%i", (int)item->quantity);
        }

        if (length < capacity)
        {
            length += (size_t)SDL_snprintf(buffer + length, capacity - length, ": amount %.2f, quality %.2f", (double)item->amount, (double)item->quality);
        }
    }
}

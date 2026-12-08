// ============================================================================
// File:    src/app/item.h
// Layer:   app
// Purpose: How items get into the world, move into an agent's inventory and move
//          from there onto its body. These functions are the only way any of that
//          happens. They never touch the block an actor holds.
// ============================================================================

#ifndef APP_ITEM_H
#define APP_ITEM_H

#include <stddef.h>

#include "app/data/item.h"
#include "core/types.h"

struct World;

// ----------------------------------------------------------------------------
// Function: item_scatter
// Purpose:  Scatters ITEM_SCATTER_COUNT items of random usable type at
//           random points of the roof, the floor where the agents spawn. A point
//           qualifies when the item's whole footprint fits on walkable ground of
//           an area, clear of other items and of stash spots, where a block
//           would one day bury it.
// Params:   world - world to fill; its generation must be complete
// Returns:  nothing
// Reads:    world.cell.block_type, world.area, NATION_DIRECTION
// Writes:   world.item
// Notes:    Deterministic: the result depends only on ITEM_SEED and the world.
//           It has a random stream of its own, so scattering changes nothing that
//           world generation or spawning draw.
// ----------------------------------------------------------------------------
void item_scatter(struct World *world);

// ----------------------------------------------------------------------------
// Function: item_pick_up
// Purpose:  Moves an item from the world into an agent's inventory and logs what
//           the agent now carries.
// Params:   items     - items in the world
//           inventory - inventories to update
//           row       - row of the agent in the inventory table
//           item_row  - row of the item in the item table
// Returns:  false, changing nothing, when the agent's inventory is full.
// Reads:    items.item, inventory
// Writes:   the item's row in items, the agent's row in inventory, the log
// ----------------------------------------------------------------------------
int item_pick_up(ItemTable *items,
                 InventoryTable *inventory,
                 s32 row,
                 s32 item_row);

// ----------------------------------------------------------------------------
// Function: item_equip
// Purpose:  Moves an item from an agent's inventory onto its body, freeing the
//           inventory entry, and logs it.
// Params:   inventory     - inventories to update
//           inventory_row - row of the agent in the inventory table
//           index         - entry of the item in the agent's inventory
//           equipment     - equipment to update
//           equipment_row - row of the agent in the equipment table
// Returns:  false, changing nothing, when the item is not equipment or its slot
//           is already taken.
// Reads:    inventory, equipment.is_worn
// Writes:   the agent's rows in inventory and equipment, the log
// ----------------------------------------------------------------------------
int item_equip(InventoryTable *inventory,
               s32 inventory_row,
               s32 index,
               EquipmentTable *equipment,
               s32 equipment_row);

// ----------------------------------------------------------------------------
// Function: item_format_inventory
// Purpose:  Writes what an agent carries as a topic line about the agent and an
//           indented line per item, for example
//           "Agent 17 inventory (1/4)\n    Ration: amount 1.00, quality 1.00".
// Params:   inventory - inventories to read
//           row       - row of the agent
//           buffer    - receives the text; always terminated
//           capacity  - size of the buffer, in bytes
// Returns:  nothing
// Reads:    inventory, ITEM_TYPE_NAME
// Writes:   buffer
// ----------------------------------------------------------------------------
void item_format_inventory(const InventoryTable *inventory,
                           s32 row,
                           char *buffer,
                           size_t capacity);

#endif

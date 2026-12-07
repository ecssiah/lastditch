// ============================================================================
// File:    src/app/data/inventory.h
// Layer:   app
// Purpose: The inventory table: the items each agent carries inside it.
// ============================================================================

#ifndef APP_DATA_INVENTORY_H
#define APP_DATA_INVENTORY_H

#include "app/data/block_reference.h"

#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: inventory limits
// Purpose:   How much one agent can carry.
// ----------------------------------------------------------------------------
#define INVENTORY_CAPACITY 4            // Items one agent can hold.

// ----------------------------------------------------------------------------
// Table:    InventoryTable
// Purpose:  What each agent carries. An item is a block that has been taken out
//           of the world and is held until it is put down somewhere.
// Key:      actor_id
// Order:    clustered on actor_id, ascending; rows are only ever appended
// Lifetime: filled by population_init; changed as agents pick up and put down
//           items; released by inventory_table_free
// Notes:    item holds INVENTORY_CAPACITY entries per row, starting at
//           row * INVENTORY_CAPACITY; the last one added is on top.
// ----------------------------------------------------------------------------
typedef struct InventoryTable
{
    s32 row_count;                  // Number of rows stored.
    s32 row_capacity;               // Number of rows the columns can hold.
    s32* actor_id;                  // [PK] [FK -> ActorTable.actor_id] Agent carrying the items.
    s32* item_count;                // Number of items the agent holds.
    BlockType* item;                // [FK -> BLOCK_TYPE_NAME] The items.
} InventoryTable;

// ----------------------------------------------------------------------------
// Function: inventory_table_insert
// Purpose:  Appends an empty inventory for an agent.
// Params:   table    - table to insert into
//           actor_id - key of the agent; must be greater than every key in the
//                      table
// Returns:  The row at which the entry was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 inventory_table_insert(InventoryTable* table, s32 actor_id);

// ----------------------------------------------------------------------------
// Function: inventory_table_find_row
// Purpose:  Looks up an inventory by the key of its agent.
// Params:   table    - table to search
//           actor_id - key to look up
// Returns:  The row of the inventory, or TABLE_ROW_NONE.
// Reads:    table.actor_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 inventory_table_find_row(const InventoryTable* table, s32 actor_id);

// ----------------------------------------------------------------------------
// Function: inventory_table_add_item
// Purpose:  Puts an item into an inventory.
// Params:   table      - table to edit
//           row        - row of the inventory
//           block_type - item to add
// Returns:  false when the inventory is full.
// Reads:    table.item_count
// Writes:   table.item, table.item_count
// ----------------------------------------------------------------------------
int inventory_table_add_item(InventoryTable* table, s32 row, BlockType block_type);

// ----------------------------------------------------------------------------
// Function: inventory_table_take_item
// Purpose:  Takes the item added last out of an inventory.
// Params:   table - table to edit
//           row   - row of the inventory
// Returns:  The item, or BLOCK_TYPE_NONE when the inventory is empty.
// Reads:    table.item, table.item_count
// Writes:   table.item_count
// ----------------------------------------------------------------------------
BlockType inventory_table_take_item(InventoryTable* table, s32 row);

// ----------------------------------------------------------------------------
// Function: inventory_table_free
// Purpose:  Releases the storage of the table and resets it to empty.
// Params:   table - table to release
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
void inventory_table_free(InventoryTable* table);

#endif

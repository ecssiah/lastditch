// ============================================================================
// File:    src/app/data/inventory.c
// Layer:   app
// Purpose: Storage of the inventory table declared in app/data/inventory.h.
// ============================================================================

#include "app/data/inventory.h"

#include <assert.h>
#include <string.h>

// Documented in src/app/data/inventory.h.
s32
inventory_table_insert(InventoryTable* table, const s32 actor_id)
{
    const s32 row = table->row_count;
    const s32 capacity = table_grow_capacity(table->row_capacity, row + 1);

    assert(row == 0 || table->actor_id[row - 1] < actor_id);

    if (capacity != table->row_capacity)
    {
        table->actor_id = (s32*)column_resize(table->actor_id, sizeof(s32), capacity);
        table->item_count = (s32*)column_resize(table->item_count, sizeof(s32), capacity);
        table->item = (BlockType*)column_resize(table->item, sizeof(BlockType) * INVENTORY_CAPACITY, capacity);
        table->row_capacity = capacity;
    }

    table->actor_id[row] = actor_id;
    table->item_count[row] = 0;

    table->row_count = row + 1;

    return row;
}

// Documented in src/app/data/inventory.h.
s32
inventory_table_find_row(const InventoryTable* table, const s32 actor_id)
{
    return key_column_find_row(table->actor_id, table->row_count, actor_id);
}

// Documented in src/app/data/inventory.h.
int
inventory_table_add_item(InventoryTable* table, const s32 row, const BlockType block_type)
{
    const s32 count = table->item_count[row];

    if (count >= INVENTORY_CAPACITY)
    {
        return false;
    }

    table->item[row * INVENTORY_CAPACITY + count] = block_type;
    table->item_count[row] = count + 1;

    return true;
}

// Documented in src/app/data/inventory.h.
BlockType
inventory_table_take_item(InventoryTable* table, const s32 row)
{
    if (table->item_count[row] == 0)
    {
        return BLOCK_TYPE_NONE;
    }

    --table->item_count[row];

    return table->item[row * INVENTORY_CAPACITY + table->item_count[row]];
}

// Documented in src/app/data/inventory.h.
void
inventory_table_free(InventoryTable* table)
{
    column_free(table->actor_id);
    column_free(table->item_count);
    column_free(table->item);

    memset(table, 0, sizeof(*table));
}

// ============================================================================
// File:    src/app/item.c
// Layer:   app
// Purpose: Implementation of the item functions declared in app/item.h.
// ============================================================================

#include "app/item.h"

#include <string.h>

#include <SDL3/SDL_stdinc.h>

#include "app/scavenge.h"
#include "app/world.h"
#include "core/geometry.h"
#include "core/log.h"
#include "core/random.h"

// ----------------------------------------------------------------------------
// Constants: item tuning
// Purpose:   Sizes private to the item functions.
// ----------------------------------------------------------------------------
// Random cells tried per item before scattering gives up.
#define ITEM_SCATTER_ATTEMPTS_PER_ITEM 64
// Longest inventory text, with terminator.
#define ITEM_LOG_CAPACITY 320

// ----------------------------------------------------------------------------
// Function: item_cell_is_stash_spot
// Purpose:  Tests whether a cell is a stash spot of any nation.
// Params:   x - cell along X
//           y - cell along Y
// Returns:  true when agents may pile blocks on the cell.
// Reads:    NATION_DIRECTION
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
item_cell_is_stash_spot(const s32 x,
                        const s32 y)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        for (s32 spot = 0; spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT; ++spot)
        {
            s32 spot_x;
            s32 spot_y;
            if (scavenge_get_stash_spot((NationType)nation, spot, &spot_x, &spot_y) && spot_x == x && spot_y == y)
            {
                return true;
            }
        }
    }

    return false;
}

// ----------------------------------------------------------------------------
// Function: item_point_can_hold
// Purpose:  Tests whether an item may be scattered onto a point of the roof.
// Params:   world - the world to read
//           x     - point along X
//           y     - point along Y
// Returns:  true when the point qualifies; see item_scatter.
// Reads:    world.cell.block_type, world.area, world.item, NATION_DIRECTION
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
item_point_can_hold(const World *world,
                    const f32 x,
                    const f32 y)
{
    const ItemTable *items = &world->item;

    // The footprint is smaller than a cell, so its corners find every cell it
    // touches.
    for (s32 corner = 0; corner < 4; ++corner)
    {
        const s32 cell_x = (s32)f32_floor(x + ((corner & 1) ? ITEM_FOOTPRINT_RADIUS : -ITEM_FOOTPRINT_RADIUS));
        const s32 cell_y = (s32)f32_floor(y + ((corner & 2) ? ITEM_FOOTPRINT_RADIUS : -ITEM_FOOTPRINT_RADIUS));

        if (world_find_area(world, cell_x, cell_y, ROOF_FLOOR_NUMBER) == TABLE_ROW_NONE ||
            !world_is_standable(world, cell_x, cell_y, ROOF_FLOOR_NUMBER) ||
            !world_is_solid(world, cell_x, cell_y, world_get_height(ROOF_FLOOR_NUMBER)) ||
            item_cell_is_stash_spot(cell_x, cell_y))
        {
            return false;
        }
    }

    for (s32 row = 0; row < items->row_count; ++row)
    {
        if (f32_abs(items->position[AXIS_X][row] - x) < 2.0f * ITEM_FOOTPRINT_RADIUS &&
            f32_abs(items->position[AXIS_Y][row] - y) < 2.0f * ITEM_FOOTPRINT_RADIUS)
        {
            return false;
        }
    }

    return true;
}

// Documented in src/app/item.h.
void
item_scatter(World *world)
{
    const f32 z = (f32)(world_get_height(ROOF_FLOOR_NUMBER) + 1);

    Random random;
    random_seed(&random, ITEM_SEED);

    for (s32 attempt = 0; attempt < ITEM_SCATTER_COUNT * ITEM_SCATTER_ATTEMPTS_PER_ITEM && world->item.row_count < ITEM_SCATTER_COUNT; ++attempt)
    {
        const f32 x = random_uniform_f32(&random, 0.0f, (f32)WORLD_SIZE_IN_CELLS);
        const f32 y = random_uniform_f32(&random, 0.0f, (f32)WORLD_SIZE_IN_CELLS);

        if (item_point_can_hold(world, x, y))
        {
            const ItemType type = (ItemType)random_uniform_s32(&random, 0, ITEM_USABLE_TYPE_COUNT - 1);

            item_table_insert(&world->item, item_make(type, ITEM_AMOUNT_START, ITEM_QUALITY_START), vec3_make(x, y, z));
        }
    }

    LOG_INFO("Scattered %i items on the roof", (int)world->item.row_count);
}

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

        length += (size_t)SDL_snprintf(
            buffer + length, capacity - length, "\n    %s: amount %.2f, quality %.2f",
            item->name, (double)item->amount, (double)item->quality
        );
    }
}

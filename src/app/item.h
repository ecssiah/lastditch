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
#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: item limits
// Purpose:   How many items an agent can carry.
// ----------------------------------------------------------------------------
// Items one agent can carry at once.
#define INVENTORY_CAPACITY 4

// ----------------------------------------------------------------------------
// Enum:    ItemType
// Purpose: Domain of Item.type and key of the item reference tables.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Constants: item type groups
// Purpose:   Ranges of ItemType. Usable types come first, so that these counts
//            are also the bounds of a loop over each group.
// ----------------------------------------------------------------------------
// Number of usable item types.
#define ITEM_USABLE_TYPE_COUNT (ITEM_TYPE_PLATING + 1)
// Layers of the item texture array: one per item type, and one more per nation
// beyond the first for the judge's crown, which is the last type.
#define ITEM_TEXTURE_LAYER_COUNT (ITEM_TYPE_JUDGE_CROWN + NATION_TYPE_COUNT)

// ----------------------------------------------------------------------------
// Enum:    ItemCategory
// Purpose: What an item is for: domain of ITEM_CATEGORY.
// ----------------------------------------------------------------------------
typedef enum ItemCategory
{
    // Consumed from an inventory.
    ITEM_CATEGORY_USABLE,
    // Worn in a slot on the body.
    ITEM_CATEGORY_EQUIPMENT
} ItemCategory;

// ----------------------------------------------------------------------------
// Enum:    EquipmentSlot
// Purpose: The places on the body an item can be worn, and domain of
//          ITEM_EQUIPMENT_SLOT.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Record:  Item
// Purpose: One item or stack of like items, wherever it is. This is a fat struct: every item has
//          every stat, whatever its type, and a stat that means nothing to a type
//          stays zero. A new characteristic is a new member here, with no
//          per-type variants, so an item moves between tables by plain copy.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Reference: ITEM_TYPE_NAME, ITEM_DISPLAY_NAME, ITEM_DESCRIPTION
// Purpose:   What is fixed about each type of item. The type name is the base
//            name of its model, assets/model/<name>.obj, and of its texture,
//            assets/textures/item/<name>.png. The display name and description
//            start every new item of the type. The category says what the type
//            is for, and the slot says where it is worn, or EQUIPMENT_SLOT_NONE
//            when it is not equipment.
// Key:       ItemType
// Order:     rows in ItemType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const ITEM_TYPE_NAME[ITEM_TYPE_COUNT];
extern const char *const ITEM_DISPLAY_NAME[ITEM_TYPE_COUNT];
extern const char *const ITEM_DESCRIPTION[ITEM_TYPE_COUNT];
extern const ItemCategory ITEM_CATEGORY[ITEM_TYPE_COUNT];
extern const EquipmentSlot ITEM_EQUIPMENT_SLOT[ITEM_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: ITEM_TEXTURE_NAME
// Purpose:   Base name of the image of each layer of the item texture array,
//            assets/textures/item/<name>.png.
// Key:       layer, as item_get_texture_layer returns it
// Order:     one row per item type, the judge's crown's row followed by the rest of
//            its nations
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const ITEM_TEXTURE_NAME[ITEM_TEXTURE_LAYER_COUNT];

// ----------------------------------------------------------------------------
// Reference: EQUIPMENT_SLOT_HEIGHT
// Purpose:   Height of the point an item in each slot stands on, above the center
//            of the actor wearing it. A whole number of pixels, so that what is worn
//            lines up with the pixels of the actor model.
// Key:       EquipmentSlot
// Order:     rows in EquipmentSlot order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const f32 EQUIPMENT_SLOT_HEIGHT[EQUIPMENT_SLOT_COUNT];

// ----------------------------------------------------------------------------
// Reference: EQUIPMENT_SLOT_NAME
// Purpose:   Name of each slot on the body, shown to the player.
// Key:       EquipmentSlot
// Order:     rows in EquipmentSlot order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const EQUIPMENT_SLOT_NAME[EQUIPMENT_SLOT_COUNT];

// ----------------------------------------------------------------------------
// Table:    ItemTable
// Purpose:  The items lying in the world, anywhere on a floor. Items are not on
//           the block grid: they are not part of the cell table, a cell can hold
//           several, and agents walk through them.
// Key:      item_id, a surrogate key issued by id_sequence
// Order:    clustered on item_id, ascending
// Lifetime: starts empty, and nothing adds to it at present; a row is deleted when
//           item_pick_up moves the item to an inventory; room set up by
//           item_table_init from the world's arena, which releases it
// ----------------------------------------------------------------------------
typedef struct ItemTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // Issues item_id values.
    Sequence id_sequence;

    // [PK] Key of the item.
    s32 *item_id;

    // The item, always read and written whole.
    Item *item;

    // Point on the floor the item stands on, in world space, one column per axis.
    f32 *position[AXIS_COUNT];
} ItemTable;

// ----------------------------------------------------------------------------
// Table:    InventoryTable
// Purpose:  The items each agent and judge carries. Rations and water are carried this
//           way between the trader and the storage block; the store itself only counts
//           them.
// Key:      actor_id
// Order:    clustered on actor_id, ascending; rows are only ever appended
// Lifetime: filled by population_init; updated by the trader's deals, by storing
//           provisions, by looting and by the functions of app/item.h; room set up
//           by inventory_table_init from the population's arena, which releases it
// Notes:    The item column holds INVENTORY_CAPACITY entries per row, starting at
//           row * INVENTORY_CAPACITY, in the order they were picked up. Every
//           actor has a row.
// ----------------------------------------------------------------------------
typedef struct InventoryTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // [PK] [FK -> ActorTable.actor_id] Actor the items belong to.
    s32 *actor_id;

    // Number of items the agent carries.
    s32 *item_count;

    // The items the agent carries.
    Item *item;
} InventoryTable;

// ----------------------------------------------------------------------------
// Table:    EquipmentTable
// Purpose:  The items each actor wears, which are visible on its body. A worn item
//           takes up no inventory entry.
// Key:      actor_id
// Order:    clustered on actor_id, ascending; rows are only ever appended
// Lifetime: filled by population_init; updated by equipment_table_wear and
//           equipment_table_take_off, as when an agent's class changes; room set
//           up by equipment_table_init from the population's arena, which releases
//           it
// Notes:    The is_worn and item columns hold EQUIPMENT_SLOT_COUNT entries per row,
//           starting at row * EQUIPMENT_SLOT_COUNT, in EquipmentSlot order. Every
//           actor has a row, the judge too.
// ----------------------------------------------------------------------------
typedef struct EquipmentTable
{
    // Number of rows stored.
    s32 row_count;

    // Number of rows the columns can hold.
    s32 row_capacity;

    // [PK] [FK -> ActorTable.actor_id] Actor wearing the items.
    s32 *actor_id;

    // Whether anything is worn in the slot.
    u8 *is_worn;

    // The item in the slot; meaningless unless is_worn is set.
    Item *item;
} EquipmentTable;

// ----------------------------------------------------------------------------
// Function: item_make
// Purpose:  Makes an item of a type, with the name and description of that type.
// Params:   type    - type of the item
//           amount  - how much of it is left; held to the range 0.0 to 1.0
//           quality - how good it is; held to the range 0.0 to 1.0
// Returns:  The item.
// Reads:    ITEM_DISPLAY_NAME, ITEM_DESCRIPTION
// Writes:   nothing
// ----------------------------------------------------------------------------
Item item_make(ItemType type,
               f32 amount,
               f32 quality);

// ----------------------------------------------------------------------------
// Function: item_make_judge_crown
// Purpose:  Makes the crown of a nation's judge.
// Params:   nation_type - nation of the judge who will wear it
// Returns:  The item.
// Reads:    ITEM_DISPLAY_NAME, ITEM_DESCRIPTION
// Writes:   nothing
// ----------------------------------------------------------------------------
Item item_make_judge_crown(NationType nation_type);

// ----------------------------------------------------------------------------
// Function: item_get_texture_layer
// Purpose:  Finds the layer of the item texture array an item is drawn with.
// Params:   item - the item
// Returns:  The layer, which is the item's type, offset by its nation for a
//           judge's crown.
// Reads:    item.type, item.nation_type
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 item_get_texture_layer(const Item *item);

// ----------------------------------------------------------------------------
// Function: item_table_insert
// Purpose:  Adds an item to the world, issuing its key.
// Params:   table    - table to insert into
//           item     - the item
//           position - point on the floor the item stands on
// Returns:  The row at which the item was stored.
// Reads:    table.id_sequence
// Writes:   table: every column, row_count, id_sequence
// ----------------------------------------------------------------------------
s32 item_table_insert(ItemTable *table,
                      Item item,
                      Vec3 position);

// ----------------------------------------------------------------------------
// Function: item_table_find_row
// Purpose:  Looks up an item by key.
// Params:   table   - table to search
//           item_id - key to look up
// Returns:  The row of the item, or TABLE_ROW_NONE once it has been taken.
// Reads:    table.item_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 item_table_find_row(const ItemTable *table,
                        s32 item_id);

// ----------------------------------------------------------------------------
// Function: item_table_get_position
// Purpose:  Reads the three position columns of one row as a vector.
// Params:   table - table to read
//           row   - row to read, 0 <= row < row_count
// Returns:  The point on the floor the item stands on.
// Reads:    table.position
// Writes:   nothing
// ----------------------------------------------------------------------------
Vec3 item_table_get_position(const ItemTable *table,
                             s32 row);

// ----------------------------------------------------------------------------
// Function: item_table_delete_row
// Purpose:  Removes an item from the world, keeping the row order.
// Params:   table - table to edit
//           row   - row to delete, 0 <= row < row_count
// Returns:  nothing
// Reads:    table
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
void item_table_delete_row(ItemTable *table,
                           s32 row);

// ----------------------------------------------------------------------------
// Function: item_table_init
// Purpose:  Sets up an empty item table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void item_table_init(ItemTable *table,
                     MemoryArena *arena,
                     s32 capacity);

// ----------------------------------------------------------------------------
// Function: inventory_table_insert
// Purpose:  Appends an agent carrying nothing.
// Params:   table    - table to insert into
//           actor_id - key of the agent; must be greater than every key in the
//                      table
// Returns:  The row at which the entry was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 inventory_table_insert(InventoryTable *table,
                           s32 actor_id);

// ----------------------------------------------------------------------------
// Function: inventory_table_find_row
// Purpose:  Looks up what an agent carries.
// Params:   table    - table to search
//           actor_id - key to look up
// Returns:  The row, or TABLE_ROW_NONE.
// Reads:    table.actor_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 inventory_table_find_row(const InventoryTable *table,
                             s32 actor_id);

// ----------------------------------------------------------------------------
// Function: inventory_table_add
// Purpose:  Adds an item to what an agent carries: to a stack of the same item if it is
//           usable and the agent has one, or else as a new entry.
// Params:   table - table to edit
//           row   - row of the agent
//           item  - the item
// Returns:  false, changing nothing, when it needs a new entry and the inventory is full.
// Reads:    the agent's item entries, table.item_count
// Writes:   the agent's item entries, table.item_count
// ----------------------------------------------------------------------------
int inventory_table_add(InventoryTable *table,
                        s32 row,
                        Item item);

// ----------------------------------------------------------------------------
// Function: inventory_table_find_type
// Purpose:  Finds the first entry of a type of item in what an agent carries.
// Params:   table - table to read
//           row   - row of the agent
//           type  - type to find
// Returns:  The entry, or TABLE_ROW_NONE when it carries none.
// Reads:    the agent's item entries, table.item_count
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 inventory_table_find_type(const InventoryTable *table,
                              s32 row,
                              ItemType type);

// ----------------------------------------------------------------------------
// Function: inventory_table_count_quantity
// Purpose:  Adds up how many items an agent carries, counting every one in a stack.
// Params:   table - table to read
//           row   - row of the agent
// Returns:  The number of items.
// Reads:    the agent's item entries, table.item_count
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 inventory_table_count_quantity(const InventoryTable *table,
                                   s32 row);

// ----------------------------------------------------------------------------
// Function: inventory_table_remove
// Purpose:  Takes an item out of what an agent carries, keeping the order of the
//           rest.
// Params:   table - table to edit
//           row   - row of the agent
//           index - entry to remove, 0 <= index < the agent's item_count
// Returns:  nothing
// Reads:    table.item_count
// Writes:   the agent's item entries, table.item_count
// ----------------------------------------------------------------------------
void inventory_table_remove(InventoryTable *table,
                            s32 row,
                            s32 index);

// ----------------------------------------------------------------------------
// Function: inventory_table_init
// Purpose:  Sets up an empty inventory table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void inventory_table_init(InventoryTable *table,
                          MemoryArena *arena,
                          s32 capacity);

// ----------------------------------------------------------------------------
// Function: inventory_table_delete_row
// Purpose:  Removes one row, the actor's inventory, keeping the order of the rest.
// Params:   table - table to edit
//           row   - row to remove, 0 <= row < row_count
// Returns:  nothing
// Reads:    table.row_count
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
void inventory_table_delete_row(InventoryTable *table,
                                s32 row);

// ----------------------------------------------------------------------------
// Function: equipment_table_insert
// Purpose:  Appends an actor wearing nothing.
// Params:   table    - table to insert into
//           actor_id - key of the actor; must be greater than every key in the
//                      table
// Returns:  The row at which the entry was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 equipment_table_insert(EquipmentTable *table,
                           s32 actor_id);

// ----------------------------------------------------------------------------
// Function: equipment_table_find_row
// Purpose:  Looks up what an actor wears.
// Params:   table    - table to search
//           actor_id - key to look up
// Returns:  The row, or TABLE_ROW_NONE.
// Reads:    table.actor_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 equipment_table_find_row(const EquipmentTable *table,
                             s32 actor_id);

// ----------------------------------------------------------------------------
// Function: equipment_table_wear
// Purpose:  Puts an item in the slot its type is worn in.
// Params:   table - table to edit
//           row   - row of the actor
//           item  - the item
// Returns:  false, changing nothing, when the item is not equipment or the slot
//           is already taken.
// Reads:    ITEM_CATEGORY, ITEM_EQUIPMENT_SLOT, table.is_worn
// Writes:   the actor's entry for the slot
// ----------------------------------------------------------------------------
int equipment_table_wear(EquipmentTable *table,
                         s32 row,
                         Item item);

// ----------------------------------------------------------------------------
// Function: equipment_table_take_off
// Purpose:  Empties a slot, discarding what was worn in it.
// Params:   table - table to edit
//           row   - row of the actor
//           slot  - slot to empty
// Returns:  nothing
// Reads:    nothing
// Writes:   the actor's entry for the slot
// ----------------------------------------------------------------------------
void equipment_table_take_off(EquipmentTable *table,
                              s32 row,
                              EquipmentSlot slot);

// ----------------------------------------------------------------------------
// Function: equipment_table_get_worn
// Purpose:  Reads what an actor wears in a slot.
// Params:   table - table to read
//           row   - row of the actor
//           slot  - slot to read
// Returns:  The item, or NULL when the slot is empty.
// Reads:    table.is_worn, table.item
// Writes:   nothing
// ----------------------------------------------------------------------------
const Item *equipment_table_get_worn(const EquipmentTable *table,
                                     s32 row,
                                     EquipmentSlot slot);

// ----------------------------------------------------------------------------
// Function: equipment_table_init
// Purpose:  Sets up an empty equipment table with room for a number of rows, its columns
//           taken from an arena. The table is released with the arena.
// Params:   table    - table to set up
//           arena    - arena of the table's database
//           capacity - most rows the table will ever hold
// Returns:  nothing
// Reads:    nothing
// Writes:   table: every column, row_capacity; arena.used
// ----------------------------------------------------------------------------
void equipment_table_init(EquipmentTable *table,
                          MemoryArena *arena,
                          s32 capacity);

// ----------------------------------------------------------------------------
// Function: equipment_table_delete_row
// Purpose:  Removes one row, the actor's equipment, keeping the order of the rest.
// Params:   table - table to edit
//           row   - row to remove, 0 <= row < row_count
// Returns:  nothing
// Reads:    table.row_count
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
void equipment_table_delete_row(EquipmentTable *table,
                                s32 row);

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

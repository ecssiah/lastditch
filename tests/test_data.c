// ============================================================================
// File:    tests/test_data.c
// Layer:   test
// Purpose: Checks of the data layer: the runtime tables and their indexes,
//          and the integrity of the reference tables.
// ============================================================================

#include "test.h"

#include <stdio.h>
#include <string.h>

#include "app/action.h"
#include "app/data/actor.h"
#include "app/data/area.h"
#include "app/culture.h"
#include "app/data/blueprint.h"
#include "app/data/design.h"
#include "app/data/direction.h"
#include "app/data/nation.h"
#include "app/data/item.h"
#include "app/data/ladder.h"
#include "app/data/message.h"
#include "app/data/task.h"
#include "app/item.h"

// ----------------------------------------------------------------------------
// Function: test_data_messages
// Purpose:  Checks the message table: messages arrive newest last, scroll into place,
//           disappear when their time is up, and the oldest is dropped when it is full.
// Params:   none
// Returns:  nothing
// Reads:    arguments only
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_messages(void)
{
    static MessageTable table;

    memset(&table, 0, sizeof(table));

    TEST_CHECK_F32(message_table_get_scroll(&table), 0.0f, 0.0f);

    message_table_send(&table, "first");
    TEST_CHECK_S32(table.row_count, 1);
    TEST_CHECK(strcmp(table.text[0], "first") == 0);

    // Just sent: a line below its place, then settling.
    TEST_CHECK_F32(message_table_get_scroll(&table), 1.0f, 0.0f);

    for (s32 step = 0; step < MESSAGE_SCROLL_STEPS; ++step)
    {
        const f32 scroll = message_table_get_scroll(&table);

        message_table_update(&table);

        TEST_CHECK(message_table_get_scroll(&table) < scroll);
    }

    TEST_CHECK_F32(message_table_get_scroll(&table), 0.0f, 0.0f);

    message_table_send(&table, "second");

    // Each stays until its time is up and then is gone, oldest first.
    while (table.age[0] < MESSAGE_LIFETIME_STEPS - 1)
    {
        message_table_update(&table);

        TEST_CHECK_S32(table.row_count, 2);
    }

    message_table_update(&table);

    TEST_CHECK_S32(table.row_count, 1);
    TEST_CHECK(strcmp(table.text[0], "second") == 0);

    // A full table drops the oldest, and long text is cut short and terminated.
    char longest[MESSAGE_TEXT_CAPACITY * 2];

    memset(longest, 'x', sizeof(longest) - 1);
    longest[sizeof(longest) - 1] = '\0';

    for (s32 row = 0; row < MESSAGE_CAPACITY; ++row)
    {
        message_table_send(&table, row == MESSAGE_CAPACITY - 1 ? longest : "filler");
    }

    TEST_CHECK_S32(table.row_count, MESSAGE_CAPACITY);
    TEST_CHECK(strcmp(table.text[0], "filler") == 0);
    TEST_CHECK_S32((s32)strlen(table.text[MESSAGE_CAPACITY - 1]), MESSAGE_TEXT_CAPACITY - 1);
}

// ----------------------------------------------------------------------------
// Function: test_data_make_area
// Purpose:  Builds an area record for the table checks.
// Params:   area_id      - key of the area
//           floor_number - floor of the area
//           min_x        - lower X of the bounds
//           min_y        - lower Y of the bounds
//           max_x        - upper X of the bounds
//           max_y        - upper Y of the bounds
// Returns:  A free area with the given key, floor and bounds.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static AreaRecord
test_data_make_area(const s32 area_id,
                    const s32 floor_number,
                    const s32 min_x,
                    const s32 min_y,
                    const s32 max_x,
                    const s32 max_y)
{
    AreaRecord record;

    record.area_id = area_id;
    record.area_type = AREA_TYPE_FREE;
    record.floor_number = floor_number;
    record.bounds = ibounds2_make(min_x, min_y, max_x, max_y);

    return record;
}

// ----------------------------------------------------------------------------
// Function: test_data_area_table
// Purpose:  Checks that the area table stays clustered on its key through
//           out-of-order inserts and deletes, and that its revision counts
//           every change.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_area_table(void)
{
    static const s32 insert_order[6] = { 5, 1, 9, 3, 7, 0 };

    AreaTable table;
    memset(&table, 0, sizeof(table));

    AreaRecord record;
    for (s32 index = 0; index < 6; ++index)
    {
        const s32 area_id = insert_order[index];

        record = test_data_make_area(area_id, area_id % 3, area_id, 2 * area_id, area_id + 4, 2 * area_id + 6);
        record.area_type = area_id == 9 ? AREA_TYPE_ROOM : AREA_TYPE_FREE;

        area_table_insert(&table, &record);
    }

    TEST_CHECK_S32(table.row_count, 6);

    for (s32 index = 1; index < table.row_count; ++index)
    {
        TEST_CHECK(table.area_id[index - 1] < table.area_id[index]);
    }

    // Every column moved together with its key.
    for (s32 index = 0; index < table.row_count; ++index)
    {
        const s32 area_id = table.area_id[index];

        record = area_table_get_record(&table, index);

        TEST_CHECK_S32(record.area_id, area_id);
        TEST_CHECK_S32(record.floor_number, area_id % 3);
        TEST_CHECK_S32(record.bounds.min.x, area_id);
        TEST_CHECK_S32(record.bounds.min.y, 2 * area_id);
        TEST_CHECK_S32(record.bounds.max.x, area_id + 4);
        TEST_CHECK_S32(record.bounds.max.y, 2 * area_id + 6);
        TEST_CHECK_S32(record.area_type, area_id == 9 ? AREA_TYPE_ROOM : AREA_TYPE_FREE);
        TEST_CHECK_S32(area_table_find_row(&table, area_id), index);
    }

    TEST_CHECK_S32(area_table_find_row(&table, 4), TABLE_ROW_NONE);

    u32 revision;
    revision = table.revision;
    area_table_delete(&table, 3);

    TEST_CHECK(table.revision != revision);
    TEST_CHECK_S32(table.row_count, 5);
    TEST_CHECK_S32(area_table_find_row(&table, 3), TABLE_ROW_NONE);
    TEST_CHECK_S32(area_table_find_row(&table, 5), 2);
    TEST_CHECK_S32(area_table_get_bounds(&table, 2).max.x, 9);
    TEST_CHECK_S32(table.area_id[4], 9);
    TEST_CHECK_S32(table.area_type[4], AREA_TYPE_ROOM);

    // Growing past the initial capacity keeps the rows.
    for (s32 index = 100; index < 100 + 3 * TABLE_CAPACITY_MIN; ++index)
    {
        record = test_data_make_area(index, 0, index, index, index + 1, index + 1);
        area_table_insert(&table, &record);
    }

    TEST_CHECK_S32(table.row_count, 5 + 3 * TABLE_CAPACITY_MIN);
    TEST_CHECK_S32(table.area_id[0], 0);
    TEST_CHECK_S32(table.area_id[4], 9);
    TEST_CHECK_S32(table.bounds_min[AXIS_X][table.row_count - 1], 100 + 3 * TABLE_CAPACITY_MIN - 1);

    area_table_clear(&table);

    TEST_CHECK_S32(table.row_count, 0);

    area_table_free(&table);

    TEST_CHECK(table.area_id == NULL);
    TEST_CHECK_S32(table.row_capacity, 0);
}

// ----------------------------------------------------------------------------
// Function: test_data_change_set
// Purpose:  Checks that a change set applies its deletes and inserts as one
//           batch and is empty afterwards.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_change_set(void)
{
    AreaTable table;
    memset(&table, 0, sizeof(table));
    AreaChangeSet change_set;
    memset(&change_set, 0, sizeof(change_set));

    AreaRecord record;
    s32 area_id;
    for (area_id = 0; area_id < 4; ++area_id)
    {
        record = test_data_make_area(area_id, 0, area_id, 0, area_id + 1, 1);
        area_table_insert(&table, &record);
    }

    record = test_data_make_area(11, 0, 20, 0, 21, 1);
    area_change_set_stage_insert(&change_set, &record);
    area_change_set_stage_delete(&change_set, 2);
    record = test_data_make_area(10, 0, 30, 0, 31, 1);
    area_change_set_stage_insert(&change_set, &record);
    area_change_set_stage_delete(&change_set, 0);

    // Nothing changes until the batch is applied.
    TEST_CHECK_S32(table.row_count, 4);

    area_change_set_apply(&change_set, &table);

    TEST_CHECK_S32(table.row_count, 4);
    TEST_CHECK_S32(table.area_id[0], 1);
    TEST_CHECK_S32(table.area_id[1], 3);
    TEST_CHECK_S32(table.area_id[2], 10);
    TEST_CHECK_S32(table.area_id[3], 11);
    TEST_CHECK_S32(table.bounds_min[AXIS_X][2], 30);
    TEST_CHECK_S32(change_set.delete_count, 0);
    TEST_CHECK_S32(change_set.insert.row_count, 0);

    area_change_set_free(&change_set);
    area_table_free(&table);
}

// ----------------------------------------------------------------------------
// Function: test_data_link_table_and_indexes
// Purpose:  Checks the link table and both indexes on a small layout:
//           three areas on floor 2 joined in a chain and one area on
//           floor 5.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_link_table_and_indexes(void)
{
    AreaTable area;
    memset(&area, 0, sizeof(area));
    LinkTable link;
    memset(&link, 0, sizeof(link));
    AreaFloorIndex floor_index;
    memset(&floor_index, 0, sizeof(floor_index));
    AreaLinkIndex link_index;
    memset(&link_index, 0, sizeof(link_index));

    AreaRecord area_record = test_data_make_area(40, 5, 0, 0, 8, 8);
    area_table_insert(&area, &area_record);
    area_record = test_data_make_area(10, 2, 0, 0, 8, 8);
    area_table_insert(&area, &area_record);
    area_record = test_data_make_area(30, 2, 16, 0, 24, 8);
    area_table_insert(&area, &area_record);
    area_record = test_data_make_area(20, 2, 8, 0, 16, 8);
    area_table_insert(&area, &area_record);

    area_floor_index_build(&floor_index, &area);

    s32 row_count;
    const s32 *row_array = area_floor_index_get_rows(&floor_index, &area, 2, &row_count);

    TEST_CHECK_S32(row_count, 3);
    TEST_CHECK_S32(area.area_id[row_array[0]], 10);
    TEST_CHECK_S32(area.area_id[row_array[1]], 20);
    TEST_CHECK_S32(area.area_id[row_array[2]], 30);

    row_array = area_floor_index_get_rows(&floor_index, &area, 5, &row_count);

    TEST_CHECK_S32(row_count, 1);
    TEST_CHECK_S32(area.area_id[row_array[0]], 40);

    area_floor_index_get_rows(&floor_index, &area, 0, &row_count);

    TEST_CHECK_S32(row_count, 0);

    area_floor_index_get_rows(&floor_index, &area, FLOOR_COUNT - 1, &row_count);

    TEST_CHECK_S32(row_count, 0);

    LinkRecord link_record;
    // Links 1 (areas 20-30) and 0 (areas 10-20), inserted out of key order.
    link_record.link_type = LINK_TYPE_WALK;
    link_record.link_id = 1;
    link_record.area_1_id = 20;
    link_record.area_2_id = 30;
    link_record.axis = AXIS_Y;
    link_record.position = ivec2_make(15, 4);
    link_table_insert(&link, &link_record);

    link_record.link_id = 0;
    link_record.area_1_id = 10;
    link_record.area_2_id = 20;
    link_record.position = ivec2_make(7, 4);
    link_table_insert(&link, &link_record);

    TEST_CHECK_S32(link.row_count, 2);
    TEST_CHECK_S32(link.link_id[0], 0);
    TEST_CHECK_S32(link.link_id[1], 1);
    TEST_CHECK_S32(link_table_find_row(&link, 1), 1);
    TEST_CHECK_S32(link_table_find_row(&link, 2), TABLE_ROW_NONE);
    TEST_CHECK_S32(link_table_get_record(&link, 1).area_2_id, 30);
    TEST_CHECK_S32(link_table_get_record(&link, 0).position.x, 7);
    TEST_CHECK_S32(link_table_get_record(&link, 0).axis, AXIS_Y);

    area_link_index_build(&link_index, &area, &link);

    // Area 20 (row 1) touches both links; its neighbours touch one each;
    // the area on the other floor touches none.
    row_array = area_link_index_get_rows(&link_index, &area, &link, area_table_find_row(&area, 20), &row_count);

    TEST_CHECK_S32(row_count, 2);
    TEST_CHECK_S32(link.link_id[row_array[0]], 0);
    TEST_CHECK_S32(link.link_id[row_array[1]], 1);

    row_array = area_link_index_get_rows(&link_index, &area, &link, area_table_find_row(&area, 10), &row_count);

    TEST_CHECK_S32(row_count, 1);
    TEST_CHECK_S32(link.link_id[row_array[0]], 0);

    row_array = area_link_index_get_rows(&link_index, &area, &link, area_table_find_row(&area, 30), &row_count);

    TEST_CHECK_S32(row_count, 1);
    TEST_CHECK_S32(link.link_id[row_array[0]], 1);

    area_link_index_get_rows(&link_index, &area, &link, area_table_find_row(&area, 40), &row_count);

    TEST_CHECK_S32(row_count, 0);

    // Deleting a link and rebuilding removes it from the index.
    link_table_delete(&link, 0);

    TEST_CHECK_S32(link.row_count, 1);
    TEST_CHECK_S32(link.link_id[0], 1);
    TEST_CHECK(link_index.link_revision != link.revision);

    area_link_index_build(&link_index, &area, &link);
    area_link_index_get_rows(&link_index, &area, &link, area_table_find_row(&area, 10), &row_count);

    TEST_CHECK_S32(row_count, 0);

    area_link_index_free(&link_index);
    area_floor_index_free(&floor_index);
    link_table_free(&link);
    area_table_free(&area);
}

// ----------------------------------------------------------------------------
// Function: test_data_item_tables
// Purpose:  Checks items moving from the world into an inventory: keys and order
//           survive a delete, an inventory holds INVENTORY_CAPACITY items and no
//           more, a refused item stays in the world, and the logged text says
//           what an agent carries, a line per item.
// Params:   none
// Returns:  nothing
// Reads:    ITEM_TYPE_NAME
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_item_tables(void)
{
    ItemTable items;
    memset(&items, 0, sizeof(items));
    InventoryTable inventory;
    memset(&inventory, 0, sizeof(inventory));
    Item item;
    memset(&item, 0, sizeof(item));

    TEST_CHECK_S32(INVENTORY_CAPACITY, 4);
    TEST_CHECK_S32(ITEM_TYPE_COUNT, 10);
    TEST_CHECK(strcmp(ITEM_TYPE_NAME[ITEM_TYPE_RATION], "ration") == 0);
    TEST_CHECK(strcmp(ITEM_TYPE_NAME[ITEM_TYPE_WATER], "water") == 0);
    TEST_CHECK(strcmp(ITEM_TYPE_NAME[ITEM_TYPE_FUEL], "fuel") == 0);

    // A made item has every stat, and amount and quality stay in their range.
    item = item_make(ITEM_TYPE_FUEL, 0.25f, 0.75f);

    TEST_CHECK_S32(item.type, ITEM_TYPE_FUEL);
    TEST_CHECK(strcmp(item.name, "Fuel") == 0);
    TEST_CHECK(strcmp(item.description, ITEM_DESCRIPTION[ITEM_TYPE_FUEL]) == 0);
    TEST_CHECK_F32(item.amount, 0.25f, 0.0f);
    TEST_CHECK_F32(item.quality, 0.75f, 0.0f);

    item = item_make(ITEM_TYPE_WATER, 1.5f, -0.5f);

    TEST_CHECK_F32(item.amount, 1.0f, 0.0f);
    TEST_CHECK_F32(item.quality, 0.0f, 0.0f);

    item = item_make(ITEM_TYPE_WATER, -0.5f, 1.5f);

    TEST_CHECK_F32(item.amount, 0.0f, 0.0f);
    TEST_CHECK_F32(item.quality, 1.0f, 0.0f);

    for (s32 row = 0; row < ITEM_TYPE_COUNT; ++row)
    {
        TEST_CHECK(strlen(ITEM_DISPLAY_NAME[row]) > 0);
        TEST_CHECK(strlen(ITEM_DESCRIPTION[row]) > 0);
    }

    // Six items lie in the world, off the block grid.
    for (s32 row = 0; row < 6; ++row)
    {
        item = item_make((ItemType)(row % 3), 0.1f + 0.1f * (f32)row, 1.0f);

        TEST_CHECK_S32(item_table_insert(&items, item, vec3_make((f32)row + 0.25f, 20.75f, 30.0f)), row);
        TEST_CHECK_S32(items.item_id[row], row);
    }

    TEST_CHECK_S32(item_table_find_row(&items, 3), 3);
    TEST_CHECK_S32(item_table_find_row(&items, 6), TABLE_ROW_NONE);
    TEST_CHECK_F32(item_table_get_position(&items, 3).x, 3.25f, 0.0f);
    TEST_CHECK_F32(item_table_get_position(&items, 3).y, 20.75f, 0.0f);
    TEST_CHECK_F32(item_table_get_position(&items, 3).z, 30.0f, 0.0f);

    item_table_delete_row(&items, 1);

    TEST_CHECK_S32(items.row_count, 5);
    TEST_CHECK_S32(items.item_id[1], 2);
    TEST_CHECK_F32(items.position[AXIS_X][1], 2.25f, 0.0f);
    TEST_CHECK_F32(items.item[1].amount, 0.3f, 1e-5f);

    // A taken item can no longer be found by its key, and rows moved are found.
    TEST_CHECK_S32(item_table_find_row(&items, 1), TABLE_ROW_NONE);
    TEST_CHECK_S32(item_table_find_row(&items, 2), 1);

    // A new key is never one that was used before.
    item = item_make(ITEM_TYPE_WATER, 1.0f, 1.0f);
    TEST_CHECK_S32(item_table_insert(&items, item, vec3_make(40.5f, 20.5f, 30.0f)), 5);
    TEST_CHECK_S32(items.item_id[5], 6);
    item_table_delete_row(&items, 5);

    s32 other_row = inventory_table_insert(&inventory, 3);
    s32 agent_row = inventory_table_insert(&inventory, 17);

    TEST_CHECK_S32(inventory_table_find_row(&inventory, 17), agent_row);
    TEST_CHECK_S32(inventory_table_find_row(&inventory, 4), TABLE_ROW_NONE);

    char line[320];
    item_format_inventory(&inventory, agent_row, line, sizeof(line));
    TEST_CHECK(strcmp(line, "Agent 17 inventory (0/4)") == 0);

    // Picking up moves the item by value, in order. What is left is {0, 2, 3, 4, 5}.
    TEST_CHECK(item_pick_up(&items, &inventory, agent_row, 0));
    TEST_CHECK_S32(items.row_count, 4);
    TEST_CHECK_S32(items.item_id[0], 2);

    item_format_inventory(&inventory, agent_row, line, sizeof(line));
    TEST_CHECK(strcmp(line, "Agent 17 inventory (1/4)\n    Ration: amount 0.10, quality 1.00") == 0);

    TEST_CHECK(item_pick_up(&items, &inventory, agent_row, 0));

    item_format_inventory(&inventory, agent_row, line, sizeof(line));
    TEST_CHECK(strcmp(line, "Agent 17 inventory (2/4)\n    Ration: amount 0.10, quality 1.00\n    Fuel: amount 0.30, quality 1.00") == 0);

    TEST_CHECK(item_pick_up(&items, &inventory, agent_row, 0));
    TEST_CHECK(item_pick_up(&items, &inventory, agent_row, 0));
    TEST_CHECK_S32(inventory.item_count[agent_row], INVENTORY_CAPACITY);
    TEST_CHECK_S32(items.row_count, 1);

    // A fifth item has no room and stays where it is.
    TEST_CHECK(!item_pick_up(&items, &inventory, agent_row, 0));
    TEST_CHECK_S32(items.row_count, 1);
    TEST_CHECK_S32(items.item_id[0], 5);
    TEST_CHECK_S32(inventory.item_count[agent_row], INVENTORY_CAPACITY);

    item_format_inventory(&inventory, agent_row, line, sizeof(line));
    TEST_CHECK(strcmp(line, "Agent 17 inventory (4/4)\n    Ration: amount 0.10, quality 1.00\n    Fuel: amount 0.30, quality 1.00\n    Ration: amount 0.40, quality 1.00\n    Water: amount 0.50, quality 1.00") == 0);

    // Two of a kind with different stats stay apart, each with an entry of its own.
    TEST_CHECK_S32(inventory.item[agent_row * INVENTORY_CAPACITY].type, ITEM_TYPE_RATION);
    TEST_CHECK_S32(inventory.item[agent_row * INVENTORY_CAPACITY + 2].type, ITEM_TYPE_RATION);
    TEST_CHECK_F32(inventory.item[agent_row * INVENTORY_CAPACITY].amount, 0.1f, 1e-5f);
    TEST_CHECK_F32(inventory.item[agent_row * INVENTORY_CAPACITY + 2].amount, 0.4f, 1e-5f);

    // Items alike stack, in one entry, however many there are, and show how many.
    {
        s32 stack_row = inventory_table_insert(&inventory, 900);
        Item plating = item_make(ITEM_TYPE_PLATING, 1.0f, 1.0f);

        TEST_CHECK_S32(plating.quantity, 1);

        plating.quantity = 5;

        TEST_CHECK(inventory_table_add(&inventory, stack_row, plating));
        TEST_CHECK(inventory_table_add(&inventory, stack_row, item_make(ITEM_TYPE_PLATING, 1.0f, 1.0f)));
        TEST_CHECK(inventory_table_add(&inventory, stack_row, item_make(ITEM_TYPE_RATION, 1.0f, 1.0f)));
        TEST_CHECK_S32(inventory.item_count[stack_row], 2);
        TEST_CHECK_S32(inventory_table_find_type(&inventory, stack_row, ITEM_TYPE_PLATING), 0);
        TEST_CHECK_S32(inventory_table_find_type(&inventory, stack_row, ITEM_TYPE_WATER), TABLE_ROW_NONE);
        TEST_CHECK_S32(inventory.item[stack_row * INVENTORY_CAPACITY].quantity, 6);
        TEST_CHECK_S32(inventory_table_count_quantity(&inventory, stack_row), 7);

        // What is worn never stacks: each one is put on by itself.
        TEST_CHECK(inventory_table_add(&inventory, stack_row, item_make(ITEM_TYPE_MERCHANT_CAP, 1.0f, 1.0f)));
        TEST_CHECK(inventory_table_add(&inventory, stack_row, item_make(ITEM_TYPE_MERCHANT_CAP, 1.0f, 1.0f)));
        TEST_CHECK_S32(inventory.item_count[stack_row], 4);
        TEST_CHECK_S32(inventory.item[stack_row * INVENTORY_CAPACITY + 2].quantity, 1);

        inventory_table_remove(&inventory, stack_row, 3);
        inventory_table_remove(&inventory, stack_row, 2);

        item_format_inventory(&inventory, stack_row, line, sizeof(line));
        TEST_CHECK(strcmp(line, "Agent 900 inventory (2/4)\n    Metal Plating x6: amount 1.00, quality 1.00\n    Ration: amount 1.00, quality 1.00") == 0);
    }

    // The neighbouring row's inventory is untouched, and a short buffer is safe.
    TEST_CHECK_S32(inventory.item_count[other_row], 0);

    char short_line[12];
    item_format_inventory(&inventory, agent_row, short_line, sizeof(short_line));
    TEST_CHECK(strlen(short_line) < sizeof(short_line));

    item_table_free(&items);
    inventory_table_free(&inventory);

    TEST_CHECK_S32(items.row_count, 0);
    TEST_CHECK_S32(inventory.row_count, 0);
}

// ----------------------------------------------------------------------------
// Function: test_data_equipment
// Purpose:  Checks equipment: which items are equipment, the color of a judge's
//           crown, a slot holding one item at a time, taking an item off, and an
//           item moving from an inventory onto the body, which frees its inventory
//           entry.
// Params:   none
// Returns:  nothing
// Reads:    ITEM_CATEGORY, ITEM_EQUIPMENT_SLOT, ITEM_TEXTURE_NAME
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_equipment(void)
{
    InventoryTable inventory;
    memset(&inventory, 0, sizeof(inventory));
    EquipmentTable equipment;
    memset(&equipment, 0, sizeof(equipment));

    // A type is equipment exactly when it has a slot, and only the headwear is.
    for (s32 row = 0; row < ITEM_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(ITEM_CATEGORY[row], row < ITEM_USABLE_TYPE_COUNT ? ITEM_CATEGORY_USABLE : ITEM_CATEGORY_EQUIPMENT);
        TEST_CHECK_S32(ITEM_CATEGORY[row] == ITEM_CATEGORY_EQUIPMENT, ITEM_EQUIPMENT_SLOT[row] != EQUIPMENT_SLOT_NONE);
    }

    TEST_CHECK_S32(ITEM_EQUIPMENT_SLOT[ITEM_TYPE_JUDGE_CROWN], EQUIPMENT_SLOT_HEAD);
    TEST_CHECK(strcmp(ITEM_DISPLAY_NAME[ITEM_TYPE_JUDGE_CROWN], "Judge's Crown") == 0);

    // Each class has a hat of its own, worn on the head.
    for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
    {
        TEST_CHECK_S32(ITEM_EQUIPMENT_SLOT[SPECIALIZATION_HAT[kind]], EQUIPMENT_SLOT_HEAD);
        TEST_CHECK(SPECIALIZATION_HAT[kind] != ITEM_TYPE_JUDGE_CROWN);

        for (s32 other = kind + 1; other < SPECIALIZATION_COUNT; ++other)
        {
            TEST_CHECK(SPECIALIZATION_HAT[kind] != SPECIALIZATION_HAT[other]);
        }
    }

    TEST_CHECK_S32(SPECIALIZATION_HAT[SPECIALIZATION_MILITARY], ITEM_TYPE_MILITARY_CAP);
    TEST_CHECK_S32(SPECIALIZATION_HAT[SPECIALIZATION_RELIGIOUS], ITEM_TYPE_HEAD_WRAP);
    TEST_CHECK_S32(SPECIALIZATION_HAT[SPECIALIZATION_ECONOMIC], ITEM_TYPE_MERCHANT_CAP);

    Item hat;
    // Other items keep the layer of their type, and each nation's crown has its own.
    for (s32 row = 0; row < ITEM_TYPE_JUDGE_CROWN; ++row)
    {
        hat = item_make((ItemType)row, 1.0f, 1.0f);

        TEST_CHECK_S32(item_get_texture_layer(&hat), row);
        TEST_CHECK(strcmp(ITEM_TEXTURE_NAME[row], ITEM_TYPE_NAME[row]) == 0);
    }

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        hat = item_make_judge_crown((NationType)nation);

        TEST_CHECK_S32(hat.type, ITEM_TYPE_JUDGE_CROWN);
        TEST_CHECK_S32(hat.nation_type, nation);
        TEST_CHECK_S32(item_get_texture_layer(&hat), ITEM_TYPE_JUDGE_CROWN + nation);

        char name[32];
        snprintf(name, sizeof(name), "judge_crown_%s", NATION_TYPE_NAME[nation]);

        TEST_CHECK(strcmp(ITEM_TEXTURE_NAME[item_get_texture_layer(&hat)], name) == 0);
    }

    s32 inventory_row = inventory_table_insert(&inventory, 17);
    s32 equipment_row = equipment_table_insert(&equipment, 17);
    s32 other_row = equipment_table_insert(&equipment, 18);

    TEST_CHECK_S32(equipment_table_find_row(&equipment, 18), other_row);
    TEST_CHECK_S32(equipment_table_find_row(&equipment, 19), TABLE_ROW_NONE);
    TEST_CHECK(equipment_table_get_worn(&equipment, equipment_row, EQUIPMENT_SLOT_HEAD) == NULL);

    // A usable item cannot be worn: it stays where it is.
    TEST_CHECK(!equipment_table_wear(&equipment, equipment_row, item_make(ITEM_TYPE_RATION, 1.0f, 1.0f)));
    TEST_CHECK(equipment_table_get_worn(&equipment, equipment_row, EQUIPMENT_SLOT_HEAD) == NULL);

    TEST_CHECK(inventory_table_add(&inventory, inventory_row, item_make(ITEM_TYPE_RATION, 0.1f, 1.0f)));
    TEST_CHECK(inventory_table_add(&inventory, inventory_row, item_make_judge_crown(NATION_TYPE_WOLF)));
    TEST_CHECK(inventory_table_add(&inventory, inventory_row, item_make(ITEM_TYPE_FUEL, 0.3f, 1.0f)));
    TEST_CHECK(inventory_table_add(&inventory, inventory_row, item_make_judge_crown(NATION_TYPE_BEAR)));

    TEST_CHECK(!item_equip(&inventory, inventory_row, 0, &equipment, equipment_row));
    TEST_CHECK_S32(inventory.item_count[inventory_row], 4);

    // Wearing the hat frees its entry and keeps the order of the rest.
    TEST_CHECK(item_equip(&inventory, inventory_row, 1, &equipment, equipment_row));
    TEST_CHECK_S32(inventory.item_count[inventory_row], 3);
    TEST_CHECK_S32(inventory.item[inventory_row * INVENTORY_CAPACITY].type, ITEM_TYPE_RATION);
    TEST_CHECK_S32(inventory.item[inventory_row * INVENTORY_CAPACITY + 1].type, ITEM_TYPE_FUEL);
    TEST_CHECK_S32(inventory.item[inventory_row * INVENTORY_CAPACITY + 2].type, ITEM_TYPE_JUDGE_CROWN);

    const Item *worn = equipment_table_get_worn(&equipment, equipment_row, EQUIPMENT_SLOT_HEAD);

    TEST_CHECK(worn != NULL);

    if (worn != NULL)
    {
        TEST_CHECK_S32(worn->type, ITEM_TYPE_JUDGE_CROWN);
        TEST_CHECK_S32(worn->nation_type, NATION_TYPE_WOLF);
    }

    // The slot is taken, so a second hat stays in the inventory, and the first stays on.
    TEST_CHECK(!item_equip(&inventory, inventory_row, 2, &equipment, equipment_row));
    TEST_CHECK_S32(inventory.item_count[inventory_row], 3);
    TEST_CHECK_S32(equipment_table_get_worn(&equipment, equipment_row, EQUIPMENT_SLOT_HEAD)->nation_type, NATION_TYPE_WOLF);

    // The neighbouring actor wears nothing.
    TEST_CHECK(equipment_table_get_worn(&equipment, other_row, EQUIPMENT_SLOT_HEAD) == NULL);

    // Taking it off empties the slot, so another can go on.
    equipment_table_take_off(&equipment, equipment_row, EQUIPMENT_SLOT_HEAD);
    TEST_CHECK(equipment_table_get_worn(&equipment, equipment_row, EQUIPMENT_SLOT_HEAD) == NULL);
    TEST_CHECK(equipment_table_wear(&equipment, equipment_row, item_make(ITEM_TYPE_HEAD_WRAP, 1.0f, 1.0f)));
    TEST_CHECK_S32(equipment_table_get_worn(&equipment, equipment_row, EQUIPMENT_SLOT_HEAD)->type, ITEM_TYPE_HEAD_WRAP);

    inventory_table_free(&inventory);
    equipment_table_free(&equipment);

    TEST_CHECK_S32(equipment.row_count, 0);
}

// ----------------------------------------------------------------------------
// Function: test_data_ladder_table
// Purpose:  Checks ladders: spans that meet in a column make one ladder, others
//           make their own, and a box touches a ladder only by overlapping it.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_ladder_table(void)
{
    LadderTable table;

    memset(&table, 0, sizeof(table));

    TEST_CHECK_S32(ladder_table_find_touching(&table, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f), TABLE_ROW_NONE);

    TEST_CHECK_S32(ladder_table_add_span(&table, 5, 6, 10, 20, DIRECTION_SOUTH), 0);

    // Touching spans and overlapping spans grow it, in either direction.
    TEST_CHECK_S32(ladder_table_add_span(&table, 5, 6, 20, 30, DIRECTION_SOUTH), 0);
    TEST_CHECK_S32(ladder_table_add_span(&table, 5, 6, 8, 12, DIRECTION_SOUTH), 0);
    TEST_CHECK_S32(table.row_count, 1);
    TEST_CHECK_S32(table.z_min[0], 8);
    TEST_CHECK_S32(table.z_max[0], 30);

    // A gap, or another column, is another ladder.
    TEST_CHECK_S32(ladder_table_add_span(&table, 5, 6, 40, 50, DIRECTION_SOUTH), 1);
    TEST_CHECK_S32(ladder_table_add_span(&table, 6, 6, 10, 20, DIRECTION_EAST), 2);
    TEST_CHECK_S32(table.row_count, 3);
    TEST_CHECK_S32(table.direction[0], DIRECTION_SOUTH);
    TEST_CHECK_S32(table.direction[2], DIRECTION_EAST);

    TEST_CHECK_S32(ladder_table_find_touching(&table, 5.2f, 5.8f, 6.2f, 6.8f, 9.0f, 11.0f), 0);
    TEST_CHECK_S32(ladder_table_find_touching(&table, 4.8f, 5.1f, 6.2f, 6.8f, 9.0f, 11.0f), 0);
    TEST_CHECK_S32(ladder_table_find_touching(&table, 5.2f, 5.8f, 6.2f, 6.8f, 45.0f, 46.0f), 1);

    // Against a face is not overlapping; nor is above or below it.
    TEST_CHECK_S32(ladder_table_find_touching(&table, 4.0f, 5.0f, 6.2f, 6.8f, 9.0f, 11.0f), TABLE_ROW_NONE);
    TEST_CHECK_S32(ladder_table_find_touching(&table, 5.2f, 5.8f, 6.2f, 6.8f, 30.0f, 32.0f), TABLE_ROW_NONE);
    TEST_CHECK_S32(ladder_table_find_touching(&table, 5.2f, 5.8f, 6.2f, 6.8f, 6.0f, 8.0f), TABLE_ROW_NONE);

    ladder_table_free(&table);

    TEST_CHECK_S32(table.row_count, 0);
}

// ----------------------------------------------------------------------------
// Function: test_data_task_table
// Purpose:  Checks the order of an agent's list of tasks as they are added and
//           removed at both ends, and that agents' lists stay separate.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_task_table(void)
{
    TaskTable tasks;
    memset(&tasks, 0, sizeof(tasks));

    s32 row;
    for (row = 0; row < 20; ++row)
    {
        TEST_CHECK_S32(task_table_insert(&tasks, row * 2 + 1), row);
    }

    row = task_table_find_row(&tasks, 11);
    s32 other = task_table_find_row(&tasks, 13);

    TEST_CHECK_S32(row, 5);
    TEST_CHECK_S32(other, 6);
    TEST_CHECK_S32(task_table_find_row(&tasks, 12), TABLE_ROW_NONE);
    TEST_CHECK_S32(tasks.task_count[row], 0);

    task_table_append(&tasks, row, TASK_TYPE_WALK, 1, 2, 3, 4);
    task_table_append(&tasks, row, TASK_TYPE_PAUSE, 5, 6, 7, 8);
    task_table_append(&tasks, other, TASK_TYPE_STASH_BLOCK, 9, 9, 9, 9);

    // A task pushed in front becomes current, ahead of the rest.
    task_table_push_front(&tasks, row, TASK_TYPE_GATHER_BLOCK, 10, 11, 12, 13);

    TEST_CHECK_S32(tasks.task_count[row], 3);
    TEST_CHECK_S32(tasks.type[row * TASK_CAPACITY], TASK_TYPE_GATHER_BLOCK);
    TEST_CHECK_S32(tasks.x[row * TASK_CAPACITY], 10);
    TEST_CHECK_S32(tasks.phase[row * TASK_CAPACITY], 0);
    TEST_CHECK_S32(tasks.type[row * TASK_CAPACITY + 1], TASK_TYPE_WALK);
    TEST_CHECK_S32(tasks.counter[row * TASK_CAPACITY + 1], 4);
    TEST_CHECK_S32(tasks.type[row * TASK_CAPACITY + 2], TASK_TYPE_PAUSE);
    TEST_CHECK_S32(tasks.floor_number[row * TASK_CAPACITY + 2], 7);

    // Removing the current task brings up the next, keeping its progress.
    tasks.phase[row * TASK_CAPACITY + 1] = 1;
    task_table_pop_front(&tasks, row);

    TEST_CHECK_S32(tasks.task_count[row], 2);
    TEST_CHECK_S32(tasks.type[row * TASK_CAPACITY], TASK_TYPE_WALK);
    TEST_CHECK_S32(tasks.phase[row * TASK_CAPACITY], 1);
    TEST_CHECK_S32(tasks.y[row * TASK_CAPACITY + 1], 6);

    // The other agent's list was never touched.
    TEST_CHECK_S32(tasks.task_count[other], 1);
    TEST_CHECK_S32(tasks.type[other * TASK_CAPACITY], TASK_TYPE_STASH_BLOCK);

    task_table_free(&tasks);

    TEST_CHECK_S32(tasks.row_count, 0);
    TEST_CHECK(tasks.actor_id == NULL);
}

// ----------------------------------------------------------------------------
// Function: test_data_actor_tables
// Purpose:  Checks that the actor table stores every attribute of a record
//           in its own column.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_actor_tables(void)
{
    ActorTable actor;
    memset(&actor, 0, sizeof(actor));
    ActorRecord record;
    memset(&record, 0, sizeof(record));

    for (s32 actor_id = 0; actor_id < 40; ++actor_id)
    {
        const f32 base = (f32)actor_id;

        record.actor_id = sequence_next(&actor.id_sequence);
        record.actor_type = actor_id == 0 ? ACTOR_TYPE_JUDGE : ACTOR_TYPE_AGENT;
        record.nation_type = (NationType)(actor_id % NATION_TYPE_COUNT);
        record.move_speed = base + 0.25f;
        record.turn_speed = base + 0.5f;
        record.position = vec3_make(base + 1.0f, base + 2.0f, base + 3.0f);
        record.position_target = vec3_make(base + 4.0f, base + 5.0f, base + 6.0f);
        record.orientation = quaternion_make(0.0f, 0.0f, 0.0f, 1.0f);
        record.rotation_target = vec3_make(base + 7.0f, base + 8.0f, base + 9.0f);
        record.movement_yaw = base + 10.0f;
        record.velocity = vec3_make(base + 11.0f, base + 12.0f, base + 13.0f);
        record.collision_enabled = actor_id % 2 == 0;
        record.collider_radius = vec3_make(0.3f, 0.4f, 0.9f);
        record.is_grounded = actor_id % 3 == 0;

        TEST_CHECK_S32(actor_table_insert(&actor, &record), actor_id);
    }

    TEST_CHECK_S32(actor.row_count, 40);
    TEST_CHECK_S32(actor_table_find_row(&actor, 17), 17);
    TEST_CHECK_S32(actor_table_find_row(&actor, 40), TABLE_ROW_NONE);
    TEST_CHECK_S32(actor.actor_type[0], ACTOR_TYPE_JUDGE);
    TEST_CHECK_S32(actor.actor_type[17], ACTOR_TYPE_AGENT);
    TEST_CHECK_S32(actor.nation_type[17], 17 % NATION_TYPE_COUNT);
    TEST_CHECK_F32(actor.move_speed[17], 17.25f, 0.0f);
    TEST_CHECK_F32(actor.turn_speed[17], 17.5f, 0.0f);
    TEST_CHECK_F32(actor.position[AXIS_X][17], 18.0f, 0.0f);
    TEST_CHECK_F32(actor.position[AXIS_Y][17], 19.0f, 0.0f);
    TEST_CHECK_F32(actor.position[AXIS_Z][17], 20.0f, 0.0f);
    TEST_CHECK_F32(actor.position_target[AXIS_Z][17], 23.0f, 0.0f);
    TEST_CHECK_F32(actor.rotation_target[AXIS_X][17], 24.0f, 0.0f);
    TEST_CHECK_F32(actor.rotation_target[AXIS_Z][17], 26.0f, 0.0f);
    TEST_CHECK_F32(actor.movement_yaw[17], 27.0f, 0.0f);
    TEST_CHECK_F32(actor.velocity[AXIS_Y][17], 29.0f, 0.0f);
    TEST_CHECK_F32(actor.collider_radius[AXIS_Y][17], 0.4f, 0.0f);
    TEST_CHECK_F32(actor.orientation[17].w, 1.0f, 0.0f);
    TEST_CHECK_S32(actor.collision_enabled[17], 0);
    TEST_CHECK_S32(actor.collision_enabled[18], 1);
    TEST_CHECK_S32(actor.is_grounded[18], 1);
    TEST_CHECK_F32(actor_table_get_position(&actor, 5).y, 7.0f, 0.0f);
    TEST_CHECK_F32(actor_table_get_rotation_target(&actor, 5).z, 14.0f, 0.0f);
    TEST_CHECK_S32(actor.held_block[17], BLOCK_TYPE_NONE);
    TEST_CHECK_S32(actor.technical_ability[17], AGENT_TECHNICAL_ABILITY);

    actor_table_free(&actor);

    TEST_CHECK(actor.position[AXIS_X] == NULL);
}

// ----------------------------------------------------------------------------
// Function: test_data_reference_tables
// Purpose:  Checks the integrity of the reference tables: key order,
//           mutual consistency and foreign keys.
// Params:   none
// Returns:  nothing
// Reads:    every reference table
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_reference_tables(void)
{
    static u8 covered[TOWER_SIZE][TOWER_SIZE];
    s32 previous_level = 0;

    // Directions: opposites are mutual and normals and strides agree.
    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        const s32 opposite = DIRECTION_OPPOSITE[direction];
        const s32 *normal = DIRECTION_NORMAL[direction];

        TEST_CHECK_S32(DIRECTION_OPPOSITE[opposite], direction);
        TEST_CHECK_S32(DIRECTION_NORMAL[opposite][AXIS_X], -normal[AXIS_X]);
        TEST_CHECK_S32(DIRECTION_NORMAL[opposite][AXIS_Y], -normal[AXIS_Y]);
        TEST_CHECK_S32(DIRECTION_NORMAL[opposite][AXIS_Z], -normal[AXIS_Z]);
        TEST_CHECK_S32(DIRECTION_STRIDE[direction], world_cell_coordinate_to_index(normal[AXIS_X], normal[AXIS_Y], normal[AXIS_Z]));
        TEST_CHECK_S32(direction_from_mask((u8)(1u << direction)), direction);
    }

    TEST_CHECK(strcmp(DIRECTION_NAME[DIRECTION_EAST], "East") == 0);
    TEST_CHECK(strcmp(DIRECTION_NAME[DIRECTION_DOWN], "Down") == 0);
    TEST_CHECK_S32(direction_from_mask(0x28u), DIRECTION_SOUTH);
    s32 y;
    TEST_CHECK_F32(direction_from_angle(90.0f).y, 1.0f, 1e-6f);
    TEST_CHECK_S32(direction_rotate_point(ivec2_make(3, 0), ivec2_make(0, 0), DIRECTION_WEST).y, 3);
    s32 x;
    TEST_CHECK_S32(direction_rotate_point(ivec2_make(3, 0), ivec2_make(0, 0), DIRECTION_SOUTH).x, -3);
    TEST_CHECK_S32(direction_rotate_point(ivec2_make(3, 1), ivec2_make(1, 1), DIRECTION_EAST).y, -1);
    TEST_CHECK_S32(direction_rotate_point(ivec2_make(3, 1), ivec2_make(1, 1), DIRECTION_NORTH).x, 3);

    // Generated block tables: every face type is valid and only the empty
    // block has faces without a texture.
    TEST_CHECK_S32(BLOCK_FACE_COUNT, DIRECTION_COUNT);
    TEST_CHECK(strcmp(BLOCK_TYPE_NAME[BLOCK_TYPE_NONE], "none") == 0);
    TEST_CHECK(strcmp(FACE_TYPE_NAME[FACE_TYPE_NONE], "none") == 0);
    TEST_CHECK_S32(world_face_type_index_from_string("smooth4"), FACE_TYPE_SMOOTH4);
    TEST_CHECK_S32(world_face_type_index_from_string("no_such_face"), -1);

    s32 block_type;
    for (block_type = 0; block_type < BLOCK_TYPE_COUNT; ++block_type)
    {
        for (s32 direction = 0; direction < BLOCK_FACE_COUNT; ++direction)
        {
            const s32 face_type = BLOCK_FACE_TYPE[block_type][direction];

            TEST_CHECK(face_type >= 0 && face_type < FACE_TYPE_COUNT);
            TEST_CHECK((face_type == FACE_TYPE_NONE) == (block_type == BLOCK_TYPE_NONE));
        }
    }

    TEST_CHECK_S32(BLOCK_FACE_TYPE[BLOCK_TYPE_COMPASS][DIRECTION_EAST], FACE_TYPE_DIRECTION_EAST);
    TEST_CHECK_S32(BLOCK_FACE_TYPE[BLOCK_TYPE_COMPASS][DIRECTION_DOWN], FACE_TYPE_DIRECTION_DOWN);
    TEST_CHECK_S32(BLOCK_FACE_TYPE[BLOCK_TYPE_SYMBOL_WOLF][DIRECTION_NORTH], FACE_TYPE_SYMBOL_WOLF);
    TEST_CHECK_S32(BLOCK_FACE_TYPE[BLOCK_TYPE_SYMBOL_WOLF][DIRECTION_UP], FACE_TYPE_STONE_WOLF);

    s32 other;
    // Nations: every nation has a name and is spawned exactly once.
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        s32 spawn_count = 0;

        for (other = 0; other < NATION_TYPE_COUNT; ++other)
        {
            spawn_count += NATION_SPAWN_ORDER[other] == row;
        }

        TEST_CHECK_S32(spawn_count, 1);
        TEST_CHECK(NATION_TYPE_NAME[row][0] != '\0');
        TEST_CHECK(NATION_TEXTURE_NAME[row][0] != '\0');
    }

    TEST_CHECK_S32(NATION_SPAWN_ORDER[0], NATION_TYPE_WOLF);

    // The canonical directions, the source of every position below.
    TEST_CHECK_S32(NATION_DIRECTION[NATION_TYPE_BEAR], DIRECTION_NORTH);
    TEST_CHECK_S32(NATION_DIRECTION[NATION_TYPE_LION], DIRECTION_SOUTH);
    TEST_CHECK_S32(NATION_DIRECTION[NATION_TYPE_WOLF], DIRECTION_EAST);
    TEST_CHECK_S32(NATION_DIRECTION[NATION_TYPE_EAGLE], DIRECTION_WEST);

    // A nation's home, temple and platform all lie on its side of the tower,
    // and its home is inside its own temple.
    for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
    {
        const s32 *normal = DIRECTION_NORMAL[NATION_DIRECTION[row]];
        const IVec3 home = nation_get_home((NationType)row);
        const IBounds2 temple = nation_get_temple_bounds((NationType)row);
        const IBounds2 platform = nation_get_platform_bounds((NationType)row);
        const IVec2 temple_size = ibounds2_size(temple);
        const IVec2 platform_size = ibounds2_size(platform);
        const s32 outward = normal[AXIS_X] != 0 ? AXIS_X : AXIS_Y;
        const s32 home_axis = outward == AXIS_X ? home.x : home.y;
        const s32 home_across = outward == AXIS_X ? home.y : home.x;
        const s32 sign = normal[outward];

        TEST_CHECK(home.x >= temple.min.x && home.x < temple.max.x);
        TEST_CHECK(home.y >= temple.min.y && home.y < temple.max.y);
        TEST_CHECK_S32(home_across, WORLD_CENTER_S32);
        TEST_CHECK_S32(sign * (home_axis - WORLD_CENTER_S32), NATION_HOME_OFFSET);
        TEST_CHECK_S32(home.z, ROOF_Z + 3);

        TEST_CHECK_S32(outward == AXIS_X ? temple_size.x : temple_size.y, TEMPLE_SIZE_Y);
        TEST_CHECK_S32(outward == AXIS_X ? temple_size.y : temple_size.x, TEMPLE_SIZE_X);
        TEST_CHECK_S32(outward == AXIS_X ? platform_size.x : platform_size.y, PLATFORM_SIZE_Y);
        TEST_CHECK_S32(outward == AXIS_X ? platform_size.y : platform_size.x, PLATFORM_SIZE_X);

        if (outward == AXIS_X)
        {
            TEST_CHECK(sign * (temple.min.x + temple.max.x - 2 * WORLD_CENTER_S32) > 0);
            TEST_CHECK_S32(sign > 0 ? platform.min.x : platform.max.x, sign > 0 ? TOWER_BORDER + TOWER_SIZE : TOWER_BORDER);
            TEST_CHECK_S32(sign > 0 ? TOWER_BORDER + TOWER_SIZE - temple.max.x : temple.min.x - TOWER_BORDER, TEMPLE_BORDER_OFFSET);
        }
        else
        {
            TEST_CHECK(sign * (temple.min.y + temple.max.y - 2 * WORLD_CENTER_S32) > 0);
            TEST_CHECK_S32(sign > 0 ? platform.min.y : platform.max.y, sign > 0 ? TOWER_BORDER + TOWER_SIZE : TOWER_BORDER);
            TEST_CHECK_S32(sign > 0 ? TOWER_BORDER + TOWER_SIZE - temple.max.y : temple.min.y - TOWER_BORDER, TEMPLE_BORDER_OFFSET);
        }
    }

    // Sections: the 25 sections tile a tower floor exactly, and the four
    // room sections are the quadrants.
    memset(covered, 0, sizeof(covered));

    for (s32 row = 0; row < SECTION_TYPE_COUNT; ++row)
    {
        const SectionRecord *section = &SECTION_TABLE[row];
        const int is_quadrant = row >= SECTION_TYPE_QUADRANT_1 && row <= SECTION_TYPE_QUADRANT_4;

        TEST_CHECK((section->area_type == AREA_TYPE_ROOM) == is_quadrant);

        for (y = section->origin.y; y < section->origin.y + section->size.y; ++y)
        {
            for (x = section->origin.x; x < section->origin.x + section->size.x; ++x)
            {
                covered[y - TOWER_BORDER][x - TOWER_BORDER]++;
            }
        }
    }

    other = 0;

    for (y = 0; y < TOWER_SIZE; ++y)
    {
        for (x = 0; x < TOWER_SIZE; ++x)
        {
            other += covered[y][x] != 1;
        }
    }

    TEST_CHECK_S32(other, 0);

    // Structures: rows are grouped by area type and use valid keys.
    for (s32 row = 0; row < AREA_STRUCTURE_COUNT; ++row)
    {
        const AreaStructureRecord *structure = &AREA_STRUCTURE_TABLE[row];

        TEST_CHECK(structure->area_type > AREA_TYPE_FREE && structure->area_type < AREA_TYPE_COUNT);
        TEST_CHECK(structure->shape < STRUCTURE_SHAPE_COUNT);
        TEST_CHECK(structure->block_type < BLOCK_TYPE_COUNT);
        TEST_CHECK(structure->extent_z > 0 && structure->offset_z + structure->extent_z <= FLOOR_SIZE_Z + 1);

        for (other = row + 2; other < AREA_STRUCTURE_COUNT; ++other)
        {
            if (AREA_STRUCTURE_TABLE[other].area_type == structure->area_type)
            {
                TEST_CHECK(AREA_STRUCTURE_TABLE[other - 1].area_type == structure->area_type);
            }
        }
    }

    // Territories: one per nation.
    for (s32 row = 0; row < TERRITORY_COUNT; ++row)
    {
        for (other = row + 1; other < TERRITORY_COUNT; ++other)
        {
            TEST_CHECK(TERRITORY_TABLE[row].nation_type != TERRITORY_TABLE[other].nation_type);
        }
    }

    // Content blocks are grouped by ascending level.
    for (s32 row = 0; row < CONTENT_BLOCK_COUNT; ++row)
    {
        TEST_CHECK(CONTENT_BLOCK_TABLE[row].content_level >= previous_level);
        TEST_CHECK(CONTENT_BLOCK_TABLE[row].content_level >= 1);

        previous_level = CONTENT_BLOCK_TABLE[row].content_level;
    }

    // The work schedule has valid frequencies and systems.
    for (s32 row = 0; row < WORK_COUNT; ++row)
    {
        TEST_CHECK(WORK_TABLE[row].frequency >= 1);
        TEST_CHECK(WORK_TABLE[row].phase >= 0);
        TEST_CHECK(WORK_TABLE[row].work_function != NULL);
    }
}

// ----------------------------------------------------------------------------
// Function: test_data_voxel_designs
// Purpose:  Checks voxel designs: filling and emptying voxels, the volume and the
//           wearer's head that bound them, the table of colors and how it makes
//           room, and a file written and read back.
// Params:   none
// Returns:  nothing
// Reads:    DESIGN_HEAD_BOX; writes and removes a scratch file in the working
//           directory
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_voxel_designs(void)
{
    static const char scratch_path[] = "lastditch_test_design.ldv";
    static const u8 gold[3] = { 198, 156, 54 };
    static const u8 red[3] = { 204, 64, 76 };
    static VoxelDesign design;
    static VoxelDesign loaded;

    voxel_design_clear(&design);
    TEST_CHECK_S32(voxel_design_count(&design), 0);
    TEST_CHECK_S32(design.color_count, 0);

    // The volume is centered on the slot and reaches a little below it.
    TEST_CHECK(voxel_design_contains(VOXEL_DESIGN_MIN_X, VOXEL_DESIGN_MIN_Y, VOXEL_DESIGN_MIN_Z));
    TEST_CHECK(!voxel_design_contains(VOXEL_DESIGN_MIN_X - 1, 0, 0));
    TEST_CHECK(!voxel_design_contains(0, VOXEL_DESIGN_MIN_Y + VOXEL_DESIGN_SIZE_Y, 0));
    TEST_CHECK(!voxel_design_contains(0, 0, VOXEL_DESIGN_MIN_Z + VOXEL_DESIGN_SIZE_Z));
    TEST_CHECK_S32(VOXEL_DESIGN_MIN_X + VOXEL_DESIGN_SIZE_X / 2, 0);

    // The head fills the middle up to its crown, 21 pixels above the slot.
    TEST_CHECK(voxel_design_is_head(0, 0, 0));
    TEST_CHECK(voxel_design_is_head(0, 0, 20));
    TEST_CHECK(!voxel_design_is_head(0, 0, 21));
    TEST_CHECK(!voxel_design_is_head(18, 0, 0));
    TEST_CHECK(voxel_design_is_head(17, 0, 8));
    TEST_CHECK(!voxel_design_is_head(17, 0, 9));

    // Nothing goes inside the head or outside the volume.
    TEST_CHECK(!voxel_design_paint(&design, 0, 0, 0, gold));
    TEST_CHECK(!voxel_design_paint(&design, VOXEL_DESIGN_MIN_X - 1, 0, 0, gold));
    TEST_CHECK_S32(design.color_count, 0);

    // A color is added once, however many voxels use it.
    TEST_CHECK(voxel_design_paint(&design, 18, 0, 0, gold));
    TEST_CHECK(voxel_design_paint(&design, 19, 0, 0, gold));
    TEST_CHECK(voxel_design_paint(&design, 20, 0, 0, red));
    TEST_CHECK_S32(design.color_count, 2);
    TEST_CHECK_S32(voxel_design_get(&design, 18, 0, 0), 1);
    TEST_CHECK_S32(voxel_design_get(&design, 19, 0, 0), 1);
    TEST_CHECK_S32(voxel_design_get(&design, 20, 0, 0), 2);
    TEST_CHECK_S32(voxel_design_get(&design, 21, 0, 0), 0);
    TEST_CHECK_S32(voxel_design_get(&design, 1000, 0, 0), 0);
    TEST_CHECK_S32(voxel_design_count(&design), 3);

    // Painting over a voxel recolors it.
    TEST_CHECK(voxel_design_paint(&design, 19, 0, 0, red));
    TEST_CHECK_S32(voxel_design_get(&design, 19, 0, 0), 2);

    TEST_CHECK(voxel_design_erase(&design, 18, 0, 0));
    TEST_CHECK(!voxel_design_erase(&design, 18, 0, 0));
    TEST_CHECK_S32(voxel_design_count(&design), 2);

    // Gold is no longer used: compacting drops it and renumbers red.
    voxel_design_compact(&design);
    TEST_CHECK_S32(design.color_count, 1);
    TEST_CHECK(memcmp(design.color[0], red, 3) == 0);
    TEST_CHECK_S32(voxel_design_get(&design, 19, 0, 0), 1);
    TEST_CHECK_S32(voxel_design_get(&design, 20, 0, 0), 1);

    // A full table makes room by dropping the colors no voxel uses.
    for (s32 row = design.color_count; row < VOXEL_DESIGN_COLOR_CAPACITY; ++row)
    {
        design.color[row][0] = (u8)row;
        design.color[row][1] = 1;
        design.color[row][2] = 2;
    }

    design.color_count = VOXEL_DESIGN_COLOR_CAPACITY;
    TEST_CHECK(voxel_design_paint(&design, 21, 0, 0, gold));
    TEST_CHECK_S32(design.color_count, 2);
    TEST_CHECK_S32(voxel_design_get(&design, 21, 0, 0), 2);

    // A file holds the design exactly.
    TEST_CHECK(voxel_design_paint(&design, VOXEL_DESIGN_MIN_X, VOXEL_DESIGN_MIN_Y, VOXEL_DESIGN_MIN_Z, gold));
    TEST_CHECK(voxel_design_paint(&design, VOXEL_DESIGN_MIN_X + VOXEL_DESIGN_SIZE_X - 1, 5, 30, red));
    TEST_CHECK(voxel_design_save(&design, scratch_path));
    TEST_CHECK(voxel_design_load(&loaded, scratch_path));
    TEST_CHECK(memcmp(loaded.voxel, design.voxel, sizeof(design.voxel)) == 0);
    TEST_CHECK_S32(loaded.color_count, design.color_count);
    TEST_CHECK(memcmp(loaded.color, design.color, (size_t)design.color_count * 3) == 0);

    remove(scratch_path);

    // A file that does not say what it is is not read, and a run that strays into
    // the head or out of the volume, or names an unknown color, is cut.
    {
        FILE *file = fopen(scratch_path, "wb");

        TEST_CHECK(file != NULL);

        if (file != NULL)
        {
            fputs("color 1 2 3\nrun 18 0 0 2 1\n", file);
            fclose(file);
        }

        TEST_CHECK(!voxel_design_load(&loaded, scratch_path));
        TEST_CHECK_S32(voxel_design_count(&loaded), 0);

        file = fopen(scratch_path, "wb");

        if (file != NULL)
        {
            fputs("# test\nldv 1\ncolor 1 2 3\nrun 16 0 0 4 1\nrun 26 0 0 4 1\nrun 18 1 0 2 2\nnot a record\n", file);
            fclose(file);
        }

        TEST_CHECK(voxel_design_load(&loaded, scratch_path));
        TEST_CHECK_S32(loaded.color_count, 1);
        TEST_CHECK_S32(voxel_design_count(&loaded), 4);
        TEST_CHECK_S32(voxel_design_get(&loaded, 17, 0, 0), 0);
        TEST_CHECK_S32(voxel_design_get(&loaded, 18, 0, 0), 1);
        TEST_CHECK_S32(voxel_design_get(&loaded, 19, 0, 0), 1);
        TEST_CHECK_S32(VOXEL_DESIGN_MIN_X + VOXEL_DESIGN_SIZE_X - 1, 27);
        TEST_CHECK_S32(voxel_design_get(&loaded, 26, 0, 0), 1);
        TEST_CHECK_S32(voxel_design_get(&loaded, 27, 0, 0), 1);
        TEST_CHECK_S32(voxel_design_get(&loaded, 18, 1, 0), 0);

        remove(scratch_path);
    }

    TEST_CHECK(!voxel_design_load(&loaded, "no_such_directory/no_such_design.ldv"));
}

// ----------------------------------------------------------------------------
// Function: test_data_pattern_designs
// Purpose:  Checks patterns: painting pixels and an image written and read back.
// Params:   none
// Returns:  nothing
// Reads:    writes and removes a scratch file in the working directory
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_pattern_designs(void)
{
    static const char scratch_path[] = "lastditch_test_pattern.png";
    static const u8 bone[3] = { 214, 204, 178 };
    static PatternDesign pattern;
    static PatternDesign loaded;

    memset(&pattern, 0, sizeof(pattern));

    TEST_CHECK(pattern_design_get(&pattern, -1, 0) == NULL);
    TEST_CHECK(pattern_design_get(&pattern, 0, PATTERN_DESIGN_SIZE) == NULL);
    TEST_CHECK(!pattern_design_paint(&pattern, PATTERN_DESIGN_SIZE, 0, bone));

    // A painted pixel is opaque; painting it again the same changes nothing.
    TEST_CHECK(pattern_design_paint(&pattern, 3, 5, bone));
    TEST_CHECK(!pattern_design_paint(&pattern, 3, 5, bone));
    TEST_CHECK(memcmp(pattern_design_get(&pattern, 3, 5), bone, 3) == 0);
    TEST_CHECK_S32(pattern_design_get(&pattern, 3, 5)[3], 255);
    TEST_CHECK_S32(pattern.pixel[(5 * PATTERN_DESIGN_SIZE + 3) * PATTERN_DESIGN_BYTES_PER_PIXEL], bone[0]);

    for (s32 x = 0; x < PATTERN_DESIGN_SIZE; ++x)
    {
        const u8 color[3] = { (u8)(x * 4), 7, (u8)(255 - x) };

        pattern_design_paint(&pattern, x, PATTERN_DESIGN_SIZE - 1, color);
    }

    TEST_CHECK(pattern_design_save(&pattern, scratch_path));

    memset(&loaded, 0, sizeof(loaded));
    TEST_CHECK(pattern_design_load(&loaded, scratch_path));
    TEST_CHECK(memcmp(loaded.pixel, pattern.pixel, sizeof(pattern.pixel)) == 0);

    remove(scratch_path);

    TEST_CHECK(!pattern_design_load(&loaded, "no_such_directory/no_such_pattern.png"));
}

// ----------------------------------------------------------------------------
// Function: test_data_culture
// Purpose:  Checks the tribes' cultures: every nation starts from the templates
//           shipped with the game, the crown's template is the crown the judges
//           wore before, in each nation's color, adopting a design counts up its
//           revision, and a saved design is adopted again in a later game.
// Params:   none
// Returns:  nothing
// Reads:    the asset directory, DESIGN_TARGET_TABLE, NATION_TYPE_NAME,
//           FACE_TYPE_NAME, BLOCK_TYPE_NAME, BLOCK_FACE_TYPE; writes and removes
//           scratch files in the working directory
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_culture(void)
{
    static Culture culture;
    static Culture later;
    static VoxelDesign voxel;
    static const u8 gold[3] = { 198, 156, 54 };
    static const u8 nation_color[NATION_TYPE_COUNT][3] =
    {
        { 60, 160, 96 }, { 64, 116, 204 }, { 136, 82, 204 }, { 204, 64, 76 }
    };

    TEST_CHECK_S32(DESIGN_TARGET_TABLE[DESIGN_TARGET_JUDGE_CROWN].kind, DESIGN_KIND_VOXEL);
    TEST_CHECK_S32(DESIGN_TARGET_TABLE[DESIGN_TARGET_INSIGNIA].kind, DESIGN_KIND_PATTERN);

    // The corner post is a pattern of its own, with generations of its own blocks and
    // faces, apart from the insignia's, each nation's together.
    TEST_CHECK_S32(DESIGN_TARGET_TABLE[DESIGN_TARGET_CORNER_POST].kind, DESIGN_KIND_PATTERN);
    TEST_CHECK(DESIGN_TARGET_TABLE[DESIGN_TARGET_CORNER_POST].slot != DESIGN_TARGET_TABLE[DESIGN_TARGET_INSIGNIA].slot);

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        for (s32 generation = 0; generation < DESIGN_GENERATION_CAPACITY; ++generation)
        {
            const BlockType post = design_get_generation_block(DESIGN_TARGET_CORNER_POST, (NationType)nation, generation);
            const BlockType insignia = design_get_generation_block(DESIGN_TARGET_INSIGNIA, (NationType)nation, generation);

            TEST_CHECK(post != insignia);
            TEST_CHECK_S32(insignia, design_get_generation_block(DESIGN_TARGET_INSIGNIA, (NationType)nation, generation));
            TEST_CHECK_S32(post, BLOCK_TYPE_CORNER_POST_BEAR_G01 + nation * DESIGN_GENERATION_CAPACITY + generation);
            TEST_CHECK_S32(design_get_generation_face(DESIGN_TARGET_CORNER_POST, (NationType)nation, generation), FACE_TYPE_CORNER_POST_BEAR_G01 + nation * DESIGN_GENERATION_CAPACITY + generation);
        }

        TEST_CHECK_S32(design_get_pattern_face(DESIGN_TARGET_CORNER_POST, (NationType)nation), FACE_TYPE_CORNER_POST_BEAR + nation);
    }
    TEST_CHECK_S32(PATTERN_DESIGN_SIZE, FACE_TEXTURE_SIZE);

    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        TEST_CHECK(SDL_strlen(DESIGN_TARGET_TABLE[target].purpose) > 0);

        for (s32 other = target + 1; other < DESIGN_TARGET_COUNT; ++other)
        {
            TEST_CHECK(strcmp(DESIGN_TARGET_TABLE[target].save_name, DESIGN_TARGET_TABLE[other].save_name) != 0);
        }
    }

    // Each nation's insignia has a face of its own, on the four sides of a block of
    // its own with the nation's stone above and below.
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        char name[64];
        const FaceType face_type = design_get_pattern_face(DESIGN_TARGET_INSIGNIA, (NationType)nation);
        const BlockType block_type = culture_get_insignia_block_type((NationType)nation);

        snprintf(name, sizeof(name), "insignia_%s", NATION_TYPE_NAME[nation]);

        TEST_CHECK(strcmp(FACE_TYPE_NAME[face_type], name) == 0);
        TEST_CHECK(strcmp(BLOCK_TYPE_NAME[block_type], name) == 0);

        for (s32 direction = 0; direction < DIRECTION_UP; ++direction)
        {
            TEST_CHECK_S32(BLOCK_FACE_TYPE[block_type][direction], face_type);
        }

        TEST_CHECK(BLOCK_FACE_TYPE[block_type][DIRECTION_UP] != face_type);
        TEST_CHECK(BLOCK_FACE_TYPE[block_type][DIRECTION_DOWN] != face_type);
    }

    TEST_CHECK(culture_init(&culture, test_get_asset_directory()));

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const VoxelDesign *crown = culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, (NationType)nation);
        const PatternDesign *insignia = culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, (NationType)nation);

        TEST_CHECK(crown != NULL);
        TEST_CHECK(insignia != NULL);
        TEST_CHECK(culture_get_pattern_design(&culture, DESIGN_TARGET_JUDGE_CROWN, (NationType)nation) == NULL);
        TEST_CHECK(culture_get_voxel_design(&culture, DESIGN_TARGET_INSIGNIA, (NationType)nation) == NULL);
        TEST_CHECK_S32(culture.revision[DESIGN_TARGET_JUDGE_CROWN][nation], 1);

        // The band, its points and a stone of the nation's color in front of it.
        TEST_CHECK_S32(crown->color_count, 2);
        TEST_CHECK(memcmp(crown->color[0], gold, 3) == 0);
        TEST_CHECK(memcmp(crown->color[1], nation_color[nation], 3) == 0);
        TEST_CHECK_S32(voxel_design_get(crown, 18, 0, 0), 1);
        TEST_CHECK_S32(voxel_design_get(crown, 20, 0, 3), 2);
        TEST_CHECK_S32(voxel_design_get(crown, 19, 0, 10), 1);
        TEST_CHECK_S32(voxel_design_get(crown, 19, 0, 11), 0);
        TEST_CHECK_S32(voxel_design_get(crown, 0, 0, 25), 0);
        TEST_CHECK(voxel_design_count(crown) > 1000);

        // The insignia is opaque throughout, as every block face is.
        s32 clear_count = 0;

        for (s32 index = 0; index < PATTERN_DESIGN_SIZE * PATTERN_DESIGN_SIZE; ++index)
        {
            clear_count += insignia->pixel[index * PATTERN_DESIGN_BYTES_PER_PIXEL + 3] != 255;
        }

        TEST_CHECK_S32(clear_count, 0);
    }

    // A tribe that adopts a design wears it; the others keep theirs.
    memcpy(&voxel, &(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)), sizeof(voxel));
    TEST_CHECK(voxel_design_erase(&voxel, 20, 0, 3));
    TEST_CHECK(voxel_design_paint(&voxel, 0, 0, 22, gold));

    culture_adopt(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION, &voxel, NULL);
    TEST_CHECK_S32(culture.revision[DESIGN_TARGET_JUDGE_CROWN][NATION_TYPE_LION], 2);
    TEST_CHECK_S32(culture.revision[DESIGN_TARGET_JUDGE_CROWN][NATION_TYPE_BEAR], 1);
    TEST_CHECK_S32(voxel_design_get(&(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)), 0, 0, 22), 1);
    TEST_CHECK_S32(voxel_design_get(&(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_BEAR)), 0, 0, 22), 0);

    (*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION)).pixel[0] = 1;
    culture_adopt(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION, NULL, &(*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION)));
    TEST_CHECK_S32(culture.revision[DESIGN_TARGET_INSIGNIA][NATION_TYPE_LION], 2);

    // A later game starts from the templates and takes the saved designs back on.
    TEST_CHECK(culture_save(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION, ""));
    TEST_CHECK(culture_save(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION, ""));

    culture_init(&later, test_get_asset_directory());
    TEST_CHECK_S32(voxel_design_get(&(*culture_get_voxel_design(&later, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)), 0, 0, 22), 0);
    TEST_CHECK(culture_load_saved(&later, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION, ""));
    TEST_CHECK(culture_load_saved(&later, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION, ""));
    TEST_CHECK(memcmp(&(*culture_get_voxel_design(&later, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)), &(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)), sizeof(VoxelDesign)) == 0);
    TEST_CHECK(memcmp(&(*culture_get_pattern_design(&later, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION)), &(*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION)), sizeof(PatternDesign)) == 0);
    TEST_CHECK_S32(later.revision[DESIGN_TARGET_JUDGE_CROWN][NATION_TYPE_LION], 2);

    remove(DESIGN_TARGET_TABLE[DESIGN_TARGET_JUDGE_CROWN].save_name);
    remove(DESIGN_TARGET_TABLE[DESIGN_TARGET_INSIGNIA].save_name);

    // With nothing saved, a tribe keeps what it has.
    TEST_CHECK(!culture_load_saved(&later, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION, "no_such_directory/"));
    TEST_CHECK_S32(later.revision[DESIGN_TARGET_JUDGE_CROWN][NATION_TYPE_LION], 2);
}

// ----------------------------------------------------------------------------
// Function: test_data_class_hat_designs
// Purpose:  Checks that the class hats are designs of each tribe's own: every
//           nation starts from the hat its agents wore before, a worn hat is
//           found by the wearer's nation, and a hat one tribe adopts, or saves and
//           takes on again in a later game, changes no other tribe's.
// Params:   none
// Returns:  nothing
// Reads:    the asset directory, DESIGN_TARGET_TABLE, SPECIALIZATION_HAT; writes
//           and removes scratch files in the working directory
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_data_class_hat_designs(void)
{
    static Culture culture;
    static Culture later;
    static VoxelDesign hat;
    static const u8 red[3] = { 204, 64, 76 };
    s32 slot_used[DESIGN_VOXEL_SLOT_COUNT + DESIGN_PATTERN_SLOT_COUNT];

    memset(slot_used, 0, sizeof(slot_used));

    // Each design has a slot of its own among those of its kind.
    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        const DesignTargetRecord *record = &DESIGN_TARGET_TABLE[target];
        const s32 base = record->kind == DESIGN_KIND_VOXEL ? 0 : DESIGN_VOXEL_SLOT_COUNT;

        TEST_CHECK(record->slot >= 0);
        TEST_CHECK(record->slot < (record->kind == DESIGN_KIND_VOXEL ? DESIGN_VOXEL_SLOT_COUNT : DESIGN_PATTERN_SLOT_COUNT));
        TEST_CHECK(SDL_strlen(record->adopted_message) > 0);

        slot_used[base + record->slot] += 1;
    }

    for (s32 slot = 0; slot < DESIGN_VOXEL_SLOT_COUNT + DESIGN_PATTERN_SLOT_COUNT; ++slot)
    {
        TEST_CHECK_S32(slot_used[slot], 1);
    }

    // The crown and every class's hat have a design; what is used up has none.
    TEST_CHECK_S32(design_get_item_target(ITEM_TYPE_JUDGE_CROWN), DESIGN_TARGET_JUDGE_CROWN);
    TEST_CHECK_S32(design_get_item_target(ITEM_TYPE_RATION), DESIGN_TARGET_COUNT);

    for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
    {
        const DesignTarget target = design_get_item_target(SPECIALIZATION_HAT[kind]);

        TEST_CHECK(target != DESIGN_TARGET_COUNT);
        TEST_CHECK_S32(DESIGN_TARGET_TABLE[target].kind, DESIGN_KIND_VOXEL);
        TEST_CHECK_S32(DESIGN_TARGET_TABLE[target].item_type, SPECIALIZATION_HAT[kind]);
    }

    TEST_CHECK(culture_init(&culture, test_get_asset_directory()));

    // Every nation starts with the same hats, each its own copy, the shape of the
    // hat's model: the military cap's peak reaches 24 pixels in front of the brow.
    for (s32 target = DESIGN_TARGET_MILITARY_CAP; target <= DESIGN_TARGET_HEAD_WRAP; ++target)
    {
        const VoxelDesign *bear = culture_get_voxel_design(&culture, (DesignTarget)target, NATION_TYPE_BEAR);

        TEST_CHECK(voxel_design_count(bear) > 1000);

        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            const VoxelDesign *own = culture_get_voxel_design(&culture, (DesignTarget)target, (NationType)nation);

            TEST_CHECK(nation == NATION_TYPE_BEAR || own != bear);
            TEST_CHECK(memcmp(own, bear, sizeof(*own)) == 0);
        }
    }

    TEST_CHECK(voxel_design_get(culture_get_voxel_design(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION), 24, 0, 0) != 0);
    TEST_CHECK_S32(voxel_design_get(culture_get_voxel_design(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION), 25, 0, 0), 0);

    // The Lion tribe redesigns its soldiers' cap: only its cap changes.
    memcpy(&hat, culture_get_voxel_design(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION), sizeof(hat));
    TEST_CHECK(voxel_design_paint(&hat, 0, 0, 30, red));

    culture_adopt(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION, &hat, NULL);

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const VoxelDesign *own = culture_get_voxel_design(&culture, DESIGN_TARGET_MILITARY_CAP, (NationType)nation);
        const int is_lion = nation == NATION_TYPE_LION;

        TEST_CHECK_S32(voxel_design_get(own, 0, 0, 30) != 0, is_lion);
        TEST_CHECK_S32(culture.revision[DESIGN_TARGET_MILITARY_CAP][nation], is_lion ? 2 : 1);
    }

    // Nor do the other designs of the Lion tribe change.
    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        if (target != DESIGN_TARGET_MILITARY_CAP)
        {
            TEST_CHECK_S32(culture.revision[target][NATION_TYPE_LION], 1);
        }
    }

    TEST_CHECK_S32(voxel_design_get(culture_get_voxel_design(&culture, DESIGN_TARGET_MERCHANT_CAP, NATION_TYPE_LION), 0, 0, 30), 0);

    // A later game takes the saved cap on for the Lion tribe alone.
    TEST_CHECK(culture_save(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION, ""));

    culture_init(&later, test_get_asset_directory());
    TEST_CHECK(culture_load_saved(&later, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION, ""));

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        TEST_CHECK_S32(
            voxel_design_get(culture_get_voxel_design(&later, DESIGN_TARGET_MILITARY_CAP, (NationType)nation), 0, 0, 30) != 0,
            nation == NATION_TYPE_LION
        );
    }

    // Each design is saved in a file of its own.
    TEST_CHECK(!culture_load_saved(&later, DESIGN_TARGET_MERCHANT_CAP, NATION_TYPE_LION, ""));

    remove(DESIGN_TARGET_TABLE[DESIGN_TARGET_MILITARY_CAP].save_name);
}

// Documented in tests/test.h.
void
test_data_run(void)
{
    test_data_messages();
    test_data_area_table();
    test_data_change_set();
    test_data_link_table_and_indexes();
    test_data_item_tables();
    test_data_equipment();
    test_data_ladder_table();
    test_data_task_table();
    test_data_actor_tables();
    test_data_reference_tables();
    test_data_voxel_designs();
    test_data_pattern_designs();
    test_data_culture();
    test_data_class_hat_designs();
}

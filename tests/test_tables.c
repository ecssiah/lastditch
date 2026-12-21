// ============================================================================
// File:    tests/test_tables.c
// Layer:   test
// Purpose: Checks of the tables: the runtime tables and their indexes, and the
//          integrity of the reference tables.
// ============================================================================

#include <stdio.h>
#include <string.h>

#include "app/action.h"
#include "app/agent.h"
#include "app/actor_grid.h"
#include "app/area.h"
#include "app/blueprint.h"
#include "app/construction.h"
#include "app/culture.h"
#include "app/design.h"
#include "app/direction.h"
#include "app/item.h"
#include "app/ladder.h"
#include "app/message.h"
#include "app/nation.h"
#include "app/task.h"

#include "test.h"

// How much the table tests of this file put in.

// Areas the area table test adds, three times over, after its first few.
#define TEST_DATA_AREA_BATCH 16

// Checks the message log: messages arrive newest last, scroll into place, disappear when their
// time is up, and the oldest is dropped when it is full.
static void
test_tables_messages(void)
{
    static MessageLog log;

    memset(&log, 0, sizeof(log));

    TEST_CHECK_F32(message_log_get_scroll(&log), 0.0f, 0.0f);

    message_log_send(&log, "first");
    TEST_CHECK_S32(log.count, 1);
    TEST_CHECK(strcmp(log.message[0].text, "first") == 0);

    // Just sent: a line below its place, then settling.
    TEST_CHECK_F32(message_log_get_scroll(&log), 1.0f, 0.0f);

    TEST_TALLY_BEGIN();
    for (s32 step = 0; step < MESSAGE_SCROLL_STEPS; ++step)
    {
        const f32 scroll = message_log_get_scroll(&log);

        message_log_update(&log);

        TEST_CHECK(message_log_get_scroll(&log) < scroll);
    }
    TEST_TALLY_END();

    TEST_CHECK_F32(message_log_get_scroll(&log), 0.0f, 0.0f);

    message_log_send(&log, "second");

    TEST_TALLY_BEGIN();
    // Each stays until its time is up and then is gone, oldest first.
    while (log.message[0].age < MESSAGE_LIFETIME_STEPS - 1)
    {
        message_log_update(&log);

        TEST_CHECK_S32(log.count, 2);
    }
    TEST_TALLY_END();

    message_log_update(&log);

    TEST_CHECK_S32(log.count, 1);
    TEST_CHECK(strcmp(log.message[0].text, "second") == 0);

    // A full log drops the oldest, and long text is cut short and terminated.
    char longest[MESSAGE_TEXT_CAPACITY * 2];

    memset(longest, 'x', sizeof(longest) - 1);
    longest[sizeof(longest) - 1] = '\0';

    for (s32 row = 0; row < MESSAGE_CAPACITY; ++row)
    {
        message_log_send(&log, row == MESSAGE_CAPACITY - 1 ? longest : "filler");
    }

    TEST_CHECK_S32(log.count, MESSAGE_CAPACITY);
    TEST_CHECK(strcmp(log.message[0].text, "filler") == 0);
    TEST_CHECK_S32((s32)strlen(log.message[MESSAGE_CAPACITY - 1].text), MESSAGE_TEXT_CAPACITY - 1);
}

// Builds an area record for the table checks.
static Area
test_tables_make_area(const s32 area_id,
                    const s32 floor_number,
                    const s32 min_x,
                    const s32 min_y,
                    const s32 max_x,
                    const s32 max_y)
{
    Area record;

    record.area_id = area_id;
    record.area_type = AREA_TYPE_FREE;
    record.floor_number = floor_number;
    record.bounds = ibounds2_make(min_x, min_y, max_x, max_y);

    return record;
}

// Checks that the area list stays in the order of its key through out-of-order inserts and
// deletes, and that its revision counts every change.
static void
test_tables_area_list(void)
{
    static const s32 insert_order[6] = { 5, 1, 9, 3, 7, 0 };

    MemoryArena *arena = test_get_arena();
    AreaList table;
    area_list_init(&table, arena, 5 + 3 * TEST_DATA_AREA_BATCH);

    Area record;
    for (s32 index = 0; index < 6; ++index)
    {
        const s32 area_id = insert_order[index];

        record = test_tables_make_area(
            area_id,
            area_id % 3,
            area_id,
            2 * area_id,
            area_id + 4,
            2 * area_id + 6);
        record.area_type = area_id == 9 ? AREA_TYPE_ROOM : AREA_TYPE_FREE;

        area_list_insert(&table, &record);
    }

    TEST_CHECK_S32(table.count, 6);

    TEST_TALLY_BEGIN();
    for (s32 index = 1; index < table.count; ++index)
    {
        TEST_CHECK(table.area[index - 1].area_id < table.area[index].area_id);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Every member moved together with its key.
    for (s32 index = 0; index < table.count; ++index)
    {
        const s32 area_id = table.area[index].area_id;

        record = table.area[index];

        TEST_CHECK_S32(record.area_id, area_id);
        TEST_CHECK_S32(record.floor_number, area_id % 3);
        TEST_CHECK_S32(record.bounds.min.x, area_id);
        TEST_CHECK_S32(record.bounds.min.y, 2 * area_id);
        TEST_CHECK_S32(record.bounds.max.x, area_id + 4);
        TEST_CHECK_S32(record.bounds.max.y, 2 * area_id + 6);
        TEST_CHECK_S32(record.area_type, area_id == 9 ? AREA_TYPE_ROOM : AREA_TYPE_FREE);
        TEST_CHECK(area_list_find(&table, area_id) == &table.area[index]);
        TEST_CHECK_S32(area_list_get_index(&table, area_list_find(&table, area_id)), index);
    }
    TEST_TALLY_END();

    TEST_CHECK(area_list_find(&table, 4) == NULL);

    u32 revision;
    revision = table.revision;
    area_list_delete(&table, 3);

    TEST_CHECK(table.revision != revision);
    TEST_CHECK_S32(table.count, 5);
    TEST_CHECK(area_list_find(&table, 3) == NULL);
    TEST_CHECK_S32(area_list_get_index(&table, area_list_find(&table, 5)), 2);
    TEST_CHECK_S32(table.area[2].bounds.max.x, 9);
    TEST_CHECK_S32(table.area[4].area_id, 9);
    TEST_CHECK_S32(table.area[4].area_type, AREA_TYPE_ROOM);

    // Growing past the initial capacity keeps the rows.
    for (s32 index = 100; index < 100 + 3 * TEST_DATA_AREA_BATCH; ++index)
    {
        record = test_tables_make_area(index, 0, index, index, index + 1, index + 1);
        area_list_insert(&table, &record);
    }

    TEST_CHECK_S32(table.count, 5 + 3 * TEST_DATA_AREA_BATCH);
    TEST_CHECK_S32(table.area[0].area_id, 0);
    TEST_CHECK_S32(table.area[4].area_id, 9);
    TEST_CHECK_S32(
        table.area[table.count - 1].bounds.min.x,
        100 + 3 * TEST_DATA_AREA_BATCH - 1);

    area_list_clear(&table);

    TEST_CHECK_S32(table.count, 0);
}

// Checks that a change set applies its deletes and inserts as one batch and is empty afterwards.
static void
test_tables_change_set(void)
{
    MemoryArena *arena = test_get_arena();
    AreaList table;
    area_list_init(&table, arena, 64);
    AreaChangeSet change_set;
    area_change_set_init(&change_set, arena, 64);

    Area record;
    s32 area_id;
    for (area_id = 0; area_id < 4; ++area_id)
    {
        record = test_tables_make_area(area_id, 0, area_id, 0, area_id + 1, 1);
        area_list_insert(&table, &record);
    }

    record = test_tables_make_area(11, 0, 20, 0, 21, 1);
    area_change_set_stage_insert(&change_set, &record);
    area_change_set_stage_delete(&change_set, 2);
    record = test_tables_make_area(10, 0, 30, 0, 31, 1);
    area_change_set_stage_insert(&change_set, &record);
    area_change_set_stage_delete(&change_set, 0);

    // Nothing changes until the batch is applied.
    TEST_CHECK_S32(table.count, 4);

    area_change_set_apply(&change_set, &table);

    TEST_CHECK_S32(table.count, 4);
    TEST_CHECK_S32(table.area[0].area_id, 1);
    TEST_CHECK_S32(table.area[1].area_id, 3);
    TEST_CHECK_S32(table.area[2].area_id, 10);
    TEST_CHECK_S32(table.area[3].area_id, 11);
    TEST_CHECK_S32(table.area[2].bounds.min.x, 30);
    TEST_CHECK_S32(change_set.delete_count, 0);
    TEST_CHECK_S32(change_set.insert.count, 0);

}

// Checks the link list and both indexes on a small layout: three areas on floor 2 joined in a
// chain and one area on floor 5.
static void
test_tables_link_list_and_indexes(void)
{
    MemoryArena *arena = test_get_arena();
    AreaList area;
    area_list_init(&area, arena, 64);
    LinkList link;
    link_list_init(&link, arena, 64);
    AreaFloorIndex floor_index;
    area_floor_index_init(&floor_index, arena, 64);
    AreaLinkIndex link_index;
    area_link_index_init(&link_index, arena, 64, 64);

    Area area_record = test_tables_make_area(40, 5, 0, 0, 8, 8);
    area_list_insert(&area, &area_record);
    area_record = test_tables_make_area(10, 2, 0, 0, 8, 8);
    area_list_insert(&area, &area_record);
    area_record = test_tables_make_area(30, 2, 16, 0, 24, 8);
    area_list_insert(&area, &area_record);
    area_record = test_tables_make_area(20, 2, 8, 0, 16, 8);
    area_list_insert(&area, &area_record);
    // An area on floor 3 reaching into six squares.
    area_record = test_tables_make_area(50, 3, 4, 4, 20, 12);
    area_list_insert(&area, &area_record);

    area_floor_index_build(&floor_index, &area);

    s32 row_count;
    const s32 *row_array = area_floor_index_get_indices(&floor_index, &area, 2, &row_count);

    TEST_CHECK_S32(row_count, 3);
    TEST_CHECK_S32(area.area[row_array[0]].area_id, 10);
    TEST_CHECK_S32(area.area[row_array[1]].area_id, 20);
    TEST_CHECK_S32(area.area[row_array[2]].area_id, 30);

    row_array = area_floor_index_get_indices(&floor_index, &area, 5, &row_count);

    TEST_CHECK_S32(row_count, 1);
    TEST_CHECK_S32(area.area[row_array[0]].area_id, 40);

    area_floor_index_get_indices(&floor_index, &area, 0, &row_count);

    TEST_CHECK_S32(row_count, 0);

    area_floor_index_get_indices(&floor_index, &area, FLOOR_COUNT - 1, &row_count);

    TEST_CHECK_S32(row_count, 0);

    // The areas a rectangle overlaps, in ascending order: across a border, the two on
    // either side of it; within one area, that one alone; and an area reaching into
    // many squares, once.
    {
        Area *overlap[8];
        s32 count = area_floor_index_find_overlapping(
            &floor_index,
            &area,
            ibounds2_make(6, 2, 10, 4),
            2,
            overlap,
            8);

        TEST_CHECK_S32(count, 2);
        TEST_CHECK_S32(overlap[0]->area_id, 10);
        TEST_CHECK_S32(overlap[1]->area_id, 20);

        count = area_floor_index_find_overlapping(
            &floor_index,
            &area,
            ibounds2_make(17, 1, 18, 2),
            2,
            overlap,
            8);
        TEST_CHECK_S32(count, 1);
        TEST_CHECK_S32(overlap[0]->area_id, 30);

        // A rectangle that only touches an area's edge does not overlap it.
        count = area_floor_index_find_overlapping(
            &floor_index,
            &area,
            ibounds2_make(-8, 0, 0, 8),
            2,
            overlap,
            8);
        TEST_CHECK_S32(count, 0);

        count = area_floor_index_find_overlapping(
            &floor_index,
            &area,
            ibounds2_make(0, 0, 64, 64),
            3,
            overlap,
            8);
        TEST_CHECK_S32(count, 1);
        TEST_CHECK_S32(overlap[0]->area_id, 50);
    }

    Link link_record;
    // Links 1 (areas 20-30) and 0 (areas 10-20), inserted out of key order.
    link_record.link_type = LINK_TYPE_WALK;
    link_record.link_id = 1;
    link_record.area_1_id = 20;
    link_record.area_2_id = 30;
    link_record.axis = AXIS_Y;
    link_record.position = ivec2_make(15, 4);
    link_list_insert(&link, &link_record);

    link_record.link_id = 0;
    link_record.area_1_id = 10;
    link_record.area_2_id = 20;
    link_record.position = ivec2_make(7, 4);
    link_list_insert(&link, &link_record);

    TEST_CHECK_S32(link.count, 2);
    TEST_CHECK_S32(link.link[0].link_id, 0);
    TEST_CHECK_S32(link.link[1].link_id, 1);
    TEST_CHECK_S32(link_list_get_index(&link, link_list_find(&link, 1)), 1);
    TEST_CHECK(link_list_find(&link, 2) == NULL);
    TEST_CHECK_S32(link.link[1].area_2_id, 30);
    TEST_CHECK_S32(link.link[0].position.x, 7);
    TEST_CHECK_S32(link.link[0].axis, AXIS_Y);

    area_link_index_build(&link_index, &area, &link);

    // Area 20 (row 1) touches both links; its neighbours touch one each;
    // the area on the other floor touches none.
    row_array = area_link_index_get_indices(
        &link_index,
        &area,
        &link,
        area_list_find(&area, 20),
        &row_count);

    TEST_CHECK_S32(row_count, 2);
    TEST_CHECK_S32(link.link[row_array[0]].link_id, 0);
    TEST_CHECK_S32(link.link[row_array[1]].link_id, 1);

    row_array = area_link_index_get_indices(
        &link_index,
        &area,
        &link,
        area_list_find(&area, 10),
        &row_count);

    TEST_CHECK_S32(row_count, 1);
    TEST_CHECK_S32(link.link[row_array[0]].link_id, 0);

    row_array = area_link_index_get_indices(
        &link_index,
        &area,
        &link,
        area_list_find(&area, 30),
        &row_count);

    TEST_CHECK_S32(row_count, 1);
    TEST_CHECK_S32(link.link[row_array[0]].link_id, 1);

    area_link_index_get_indices(&link_index, &area, &link, area_list_find(&area, 40), &row_count);

    TEST_CHECK_S32(row_count, 0);

    // Deleting a link and rebuilding removes it from the index.
    link_list_delete(&link, 0);

    TEST_CHECK_S32(link.count, 1);
    TEST_CHECK_S32(link.link[0].link_id, 1);
    TEST_CHECK(link_index.link_revision != link.revision);

    area_link_index_build(&link_index, &area, &link);
    area_link_index_get_indices(&link_index, &area, &link, area_list_find(&area, 10), &row_count);

    TEST_CHECK_S32(row_count, 0);

}

// Adds an agent with no particular attributes to a list, as most tests of what an agent carries
// need.
static Agent *
test_tables_add_bare_agent(AgentList *list)
{
    AgentRecord record;

    memset(&record, 0, sizeof(record));
    record.role = AGENT_ROLE_MEMBER;

    return agent_list_add(list, &record);
}

// Checks that what item_format_inventory says of an agent is the text given for its items: the
// header with the agent's id and count, then one line per item.
static void
test_tables_check_inventory_text(const Agent *agent,
                                 const char *item_lines)
{
    char expected[320];
    char line[320];

    snprintf(
        expected,
        sizeof(expected),
        "Agent %d inventory (%d/4)%s",
        agent->id,
        agent->item_count,
        item_lines);
    item_format_inventory(agent, line, sizeof(line));

    TEST_CHECK(strcmp(line, expected) == 0);
}

// Checks items moving from the world into an inventory: keys and order survive a delete, an
// inventory holds INVENTORY_CAPACITY items and no more, a refused item stays in the world, and the
// logged text says what an agent carries, a line per item.
static void
test_tables_item_tables(void)
{
    MemoryArena *arena = test_get_arena();
    WorldItemList items;
    world_item_list_init(&items, arena, 64);
    AgentList agents;
    agent_list_init(&agents, arena, 8);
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

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < ITEM_TYPE_COUNT; ++row)
    {
        TEST_CHECK(strlen(ITEM_DISPLAY_NAME[row]) > 0);
        TEST_CHECK(strlen(ITEM_DESCRIPTION[row]) > 0);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Six items lie in the world, off the block grid.
    for (s32 row = 0; row < 6; ++row)
    {
        item = item_make((ItemType)(row % 3), 0.1f + 0.1f * (f32)row, 1.0f);

        WorldItem *added = world_item_list_add(
            &items,
            item,
            vec3_make((f32)row + 0.25f, 20.75f, 30.0f));

        TEST_CHECK(added == &items.entry[row]);
        TEST_CHECK_S32(items.entry[row].item_id, row);
    }
    TEST_TALLY_END();

    TEST_CHECK(world_item_list_find(&items, 3) == &items.entry[3]);
    TEST_CHECK(world_item_list_find(&items, 6) == NULL);
    TEST_CHECK_F32(world_item_list_find(&items, 3)->position.x, 3.25f, 0.0f);
    TEST_CHECK_F32(world_item_list_find(&items, 3)->position.y, 20.75f, 0.0f);
    TEST_CHECK_F32(world_item_list_find(&items, 3)->position.z, 30.0f, 0.0f);

    world_item_list_remove(&items, &items.entry[1]);

    TEST_CHECK_S32(items.count, 5);
    TEST_CHECK_S32(items.entry[1].item_id, 2);
    TEST_CHECK_F32(items.entry[1].position.x, 2.25f, 0.0f);
    TEST_CHECK_F32(items.entry[1].item.amount, 0.3f, 1e-5f);

    // A taken item can no longer be found by its id, and those moved are found.
    TEST_CHECK(world_item_list_find(&items, 1) == NULL);
    TEST_CHECK(world_item_list_find(&items, 2) == &items.entry[1]);

    // A new id is never one that was used before.
    item = item_make(ITEM_TYPE_WATER, 1.0f, 1.0f);
    TEST_CHECK(
        world_item_list_add(&items, item, vec3_make(40.5f, 20.5f, 30.0f)) == &items.entry[5]);
    TEST_CHECK_S32(items.entry[5].item_id, 6);
    world_item_list_remove(&items, &items.entry[5]);

    Agent *other = test_tables_add_bare_agent(&agents);
    Agent *agent = test_tables_add_bare_agent(&agents);

    TEST_CHECK(agent_list_find(&agents, agent->id) == agent);
    TEST_CHECK(agent_list_find(&agents, agent->id + 5) == NULL);

    test_tables_check_inventory_text(agent, "");

    // Picking up moves the item by value, in order. What is left is {0, 2, 3, 4, 5}.
    TEST_CHECK(item_pick_up(&items, agent, &items.entry[0]));
    TEST_CHECK_S32(items.count, 4);
    TEST_CHECK_S32(items.entry[0].item_id, 2);

    test_tables_check_inventory_text(agent, "\n    Ration: amount 0.10, quality 1.00");

    TEST_CHECK(item_pick_up(&items, agent, &items.entry[0]));

    test_tables_check_inventory_text(
        agent,
        "\n    Ration: amount 0.10, quality 1.00\n    Fuel: amount 0.30, quality 1.00");

    TEST_CHECK(item_pick_up(&items, agent, &items.entry[0]));
    TEST_CHECK(item_pick_up(&items, agent, &items.entry[0]));
    TEST_CHECK_S32(agent->item_count, INVENTORY_CAPACITY);
    TEST_CHECK_S32(items.count, 1);

    // A fifth item has no room and stays where it is.
    TEST_CHECK(!item_pick_up(&items, agent, &items.entry[0]));
    TEST_CHECK_S32(items.count, 1);
    TEST_CHECK_S32(items.entry[0].item_id, 5);
    TEST_CHECK_S32(agent->item_count, INVENTORY_CAPACITY);

    test_tables_check_inventory_text(
        agent,
        "\n    Ration: amount 0.10, quality 1.00\n    Fuel: amount 0.30, quality 1.00"
        "\n    Ration: amount 0.40, quality 1.00\n    Water: amount 0.50, quality 1.00");

    // Two of a kind with different stats stay apart, each with an entry of its own.
    TEST_CHECK_S32(agent->item[0].type, ITEM_TYPE_RATION);
    TEST_CHECK_S32(agent->item[2].type, ITEM_TYPE_RATION);
    TEST_CHECK_F32(agent->item[0].amount, 0.1f, 1e-5f);
    TEST_CHECK_F32(agent->item[2].amount, 0.4f, 1e-5f);

    // Items alike stack, in one entry, however many there are, and show how many.
    {
        Agent *stack = test_tables_add_bare_agent(&agents);
        Item plating = item_make(ITEM_TYPE_PLATING, 1.0f, 1.0f);

        TEST_CHECK_S32(plating.quantity, 1);

        plating.quantity = 5;

        TEST_CHECK(inventory_add(stack, plating));
        TEST_CHECK(inventory_add(stack, item_make(ITEM_TYPE_PLATING, 1.0f, 1.0f)));
        TEST_CHECK(inventory_add(stack, item_make(ITEM_TYPE_RATION, 1.0f, 1.0f)));
        TEST_CHECK_S32(stack->item_count, 2);
        TEST_CHECK_S32(inventory_find_type(stack, ITEM_TYPE_PLATING), 0);
        TEST_CHECK_S32(inventory_find_type(stack, ITEM_TYPE_WATER), INDEX_NONE);
        TEST_CHECK_S32(stack->item[0].quantity, 6);
        TEST_CHECK_S32(inventory_count_quantity(stack), 7);

        // What is worn never stacks: each one is put on by itself.
        TEST_CHECK(inventory_add(stack, item_make(ITEM_TYPE_MERCHANT_CAP, 1.0f, 1.0f)));
        TEST_CHECK(inventory_add(stack, item_make(ITEM_TYPE_MERCHANT_CAP, 1.0f, 1.0f)));
        TEST_CHECK_S32(stack->item_count, 4);
        TEST_CHECK_S32(stack->item[2].quantity, 1);

        inventory_remove(stack, 3);
        inventory_remove(stack, 2);

        test_tables_check_inventory_text(
            stack,
            "\n    Metal Plating x6: amount 1.00, quality 1.00"
            "\n    Ration: amount 1.00, quality 1.00");
    }

    // The neighbouring agent's inventory is untouched, and a short buffer is safe.
    TEST_CHECK_S32(other->item_count, 0);

    char short_line[12];
    item_format_inventory(agent, short_line, sizeof(short_line));
    TEST_CHECK(strlen(short_line) < sizeof(short_line));
}

// Checks equipment: which items are equipment, the color of a judge's crown, a slot holding one
// item at a time, taking an item off, and an item moving from an inventory onto the body, which
// frees its inventory entry.
static void
test_tables_equipment(void)
{
    AgentList agents;
    agent_list_init(&agents, test_get_arena(), 8);

    TEST_TALLY_BEGIN();
    // A type is equipment exactly when it has a slot, and only the headwear is.
    for (s32 row = 0; row < ITEM_TYPE_COUNT; ++row)
    {
        TEST_CHECK_S32(
            ITEM_CATEGORY[row],
            row < ITEM_USABLE_TYPE_COUNT ? ITEM_CATEGORY_USABLE : ITEM_CATEGORY_EQUIPMENT);
        TEST_CHECK_S32(
            ITEM_CATEGORY[row] == ITEM_CATEGORY_EQUIPMENT,
            ITEM_EQUIPMENT_SLOT[row] != EQUIPMENT_SLOT_NONE);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(ITEM_EQUIPMENT_SLOT[ITEM_TYPE_JUDGE_CROWN], EQUIPMENT_SLOT_HEAD);
    TEST_CHECK(strcmp(ITEM_DISPLAY_NAME[ITEM_TYPE_JUDGE_CROWN], "Judge's Crown") == 0);

    TEST_TALLY_BEGIN();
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
    TEST_TALLY_END();

    TEST_CHECK_S32(SPECIALIZATION_HAT[SPECIALIZATION_MILITARY], ITEM_TYPE_MILITARY_CAP);
    TEST_CHECK_S32(SPECIALIZATION_HAT[SPECIALIZATION_RELIGIOUS], ITEM_TYPE_HEAD_WRAP);
    TEST_CHECK_S32(SPECIALIZATION_HAT[SPECIALIZATION_ECONOMIC], ITEM_TYPE_MERCHANT_CAP);

    Item hat;
    TEST_TALLY_BEGIN();
    // Other items keep the layer of their type, and each nation's crown has its own.
    for (s32 row = 0; row < ITEM_TYPE_JUDGE_CROWN; ++row)
    {
        hat = item_make((ItemType)row, 1.0f, 1.0f);

        TEST_CHECK_S32(item_get_texture_layer(&hat), row);
        TEST_CHECK(strcmp(ITEM_TEXTURE_NAME[row], ITEM_TYPE_NAME[row]) == 0);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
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
    TEST_TALLY_END();

    Agent *agent = test_tables_add_bare_agent(&agents);
    Agent *other = test_tables_add_bare_agent(&agents);

    TEST_CHECK(agent_list_find(&agents, other->id) == other);
    TEST_CHECK(agent_list_find(&agents, other->id + 1) == NULL);
    TEST_CHECK(equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD) == NULL);

    // A usable item cannot be worn: it stays where it is.
    TEST_CHECK(!equipment_wear(agent, item_make(ITEM_TYPE_RATION, 1.0f, 1.0f)));
    TEST_CHECK(equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD) == NULL);

    TEST_CHECK(inventory_add(agent, item_make(ITEM_TYPE_RATION, 0.1f, 1.0f)));
    TEST_CHECK(inventory_add(agent, item_make_judge_crown(NATION_TYPE_WOLF)));
    TEST_CHECK(inventory_add(agent, item_make(ITEM_TYPE_FUEL, 0.3f, 1.0f)));
    TEST_CHECK(inventory_add(agent, item_make_judge_crown(NATION_TYPE_BEAR)));

    TEST_CHECK(!item_equip(agent, 0));
    TEST_CHECK_S32(agent->item_count, 4);

    // Wearing the hat frees its entry and keeps the order of the rest.
    TEST_CHECK(item_equip(agent, 1));
    TEST_CHECK_S32(agent->item_count, 3);
    TEST_CHECK_S32(agent->item[0].type, ITEM_TYPE_RATION);
    TEST_CHECK_S32(agent->item[1].type, ITEM_TYPE_FUEL);
    TEST_CHECK_S32(agent->item[2].type, ITEM_TYPE_JUDGE_CROWN);

    const Item *worn = equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD);

    TEST_CHECK(worn != NULL);

    if (worn != NULL)
    {
        TEST_CHECK_S32(worn->type, ITEM_TYPE_JUDGE_CROWN);
        TEST_CHECK_S32(worn->nation_type, NATION_TYPE_WOLF);
    }

    // The slot is taken, so a second hat stays in the inventory, and the first stays on.
    TEST_CHECK(!item_equip(agent, 2));
    TEST_CHECK_S32(agent->item_count, 3);
    TEST_CHECK_S32(
        equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD)->nation_type,
        NATION_TYPE_WOLF);

    // The neighbouring agent wears nothing.
    TEST_CHECK(equipment_get_worn(other, EQUIPMENT_SLOT_HEAD) == NULL);

    // Taking it off empties the slot, so another can go on.
    equipment_take_off(agent, EQUIPMENT_SLOT_HEAD);
    TEST_CHECK(equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD) == NULL);
    TEST_CHECK(equipment_wear(agent, item_make(ITEM_TYPE_HEAD_WRAP, 1.0f, 1.0f)));
    TEST_CHECK_S32(equipment_get_worn(agent, EQUIPMENT_SLOT_HEAD)->type, ITEM_TYPE_HEAD_WRAP);
}

// Checks ladders: spans that meet in a column make one ladder, others make their own, and a box
// touches a ladder only by overlapping it.
static void
test_tables_ladder_list(void)
{
    LadderList table;

    ladder_list_init(&table, test_get_arena(), 64);

    TEST_CHECK(ladder_list_find_touching(&table, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f) == NULL);

    TEST_CHECK(ladder_list_add_span(&table, 5, 6, 10, 20, DIRECTION_SOUTH) == &table.ladder[0]);

    // Touching spans and overlapping spans grow it, in either direction.
    TEST_CHECK(ladder_list_add_span(&table, 5, 6, 20, 30, DIRECTION_SOUTH) == &table.ladder[0]);
    TEST_CHECK(ladder_list_add_span(&table, 5, 6, 8, 12, DIRECTION_SOUTH) == &table.ladder[0]);
    TEST_CHECK_S32(table.count, 1);
    TEST_CHECK_S32(table.ladder[0].z_min, 8);
    TEST_CHECK_S32(table.ladder[0].z_max, 30);

    // A gap, or another column, is another ladder.
    TEST_CHECK(ladder_list_add_span(&table, 5, 6, 40, 50, DIRECTION_SOUTH) == &table.ladder[1]);
    TEST_CHECK(ladder_list_add_span(&table, 6, 6, 10, 20, DIRECTION_EAST) == &table.ladder[2]);
    TEST_CHECK_S32(table.count, 3);
    TEST_CHECK_S32(table.ladder[0].direction, DIRECTION_SOUTH);
    TEST_CHECK_S32(table.ladder[2].direction, DIRECTION_EAST);

    TEST_CHECK(
        ladder_list_find_touching(&table, 5.2f, 5.8f, 6.2f, 6.8f, 9.0f, 11.0f) ==
        &table.ladder[0]);
    TEST_CHECK(
        ladder_list_find_touching(&table, 4.8f, 5.1f, 6.2f, 6.8f, 9.0f, 11.0f) ==
        &table.ladder[0]);
    TEST_CHECK(
        ladder_list_find_touching(&table, 5.2f, 5.8f, 6.2f, 6.8f, 45.0f, 46.0f) ==
        &table.ladder[1]);

    // Against a face is not overlapping; nor is above or below it.
    TEST_CHECK(
        ladder_list_find_touching(&table, 4.0f, 5.0f, 6.2f, 6.8f, 9.0f, 11.0f) == NULL);
    TEST_CHECK(
        ladder_list_find_touching(&table, 5.2f, 5.8f, 6.2f, 6.8f, 30.0f, 32.0f) == NULL);
    TEST_CHECK(
        ladder_list_find_touching(&table, 5.2f, 5.8f, 6.2f, 6.8f, 6.0f, 8.0f) == NULL);
}

// Checks the order of an agent's list of tasks as they are added and removed at both ends, and that
// agents' lists stay separate.
static void
test_tables_task_list(void)
{
    AgentList agents;
    agent_list_init(&agents, test_get_arena(), 64);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < 20; ++index)
    {
        TEST_CHECK_S32(agent_list_get_index(&agents, test_tables_add_bare_agent(&agents)), index);
    }
    TEST_TALLY_END();

    Agent *agent = agent_list_find(&agents, 5);
    Agent *other = agent_list_find(&agents, 6);

    TEST_CHECK(agent != NULL && other != NULL);
    TEST_CHECK(agent_list_find(&agents, 20) == NULL);
    TEST_CHECK_S32(agent->task_count, 0);

    task_append(agent, TASK_TYPE_WALK, 1, 2, 3, 4);
    task_append(agent, TASK_TYPE_PAUSE, 5, 6, 7, 8);
    task_append(other, TASK_TYPE_STASH_BLOCK, 9, 9, 9, 9);

    // A task pushed in front becomes current, ahead of the rest.
    task_push_front(agent, TASK_TYPE_GATHER_BLOCK, 10, 11, 12, 13);

    TEST_CHECK_S32(agent->task_count, 3);
    TEST_CHECK_S32(agent->task[0].type, TASK_TYPE_GATHER_BLOCK);
    TEST_CHECK_S32(agent->task[0].x, 10);
    TEST_CHECK_S32(agent->task[0].phase, 0);
    TEST_CHECK_S32(agent->task[1].type, TASK_TYPE_WALK);
    TEST_CHECK_S32(agent->task[1].counter, 4);
    TEST_CHECK_S32(agent->task[2].type, TASK_TYPE_PAUSE);
    TEST_CHECK_S32(agent->task[2].floor_number, 7);

    // Removing the current task brings up the next, keeping its progress.
    agent->task[1].phase = 1;
    task_pop_front(agent);

    TEST_CHECK_S32(agent->task_count, 2);
    TEST_CHECK_S32(agent->task[0].type, TASK_TYPE_WALK);
    TEST_CHECK_S32(agent->task[0].phase, 1);
    TEST_CHECK_S32(agent->task[1].y, 6);

    // The other agent's list was never touched.
    TEST_CHECK_S32(other->task_count, 1);
    TEST_CHECK_S32(other->task[0].type, TASK_TYPE_STASH_BLOCK);
}

// Checks that the agent list stores every attribute of a record, finds agents by id, never reuses
// an id once issued, keeps the order of the rest when an agent is removed, and holds as many
// agents as its capacity.
static void
test_tables_agent_list(void)
{
    MemoryArena *arena = test_get_arena();
    AgentList agents;
    agent_list_init(&agents, arena, 64);
    AgentRecord record;
    memset(&record, 0, sizeof(record));

    TEST_CHECK_S32(agents.count, 0);
    TEST_CHECK_S32(agents.capacity, 64);
    TEST_CHECK(agent_list_find(&agents, 0) == NULL);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < 40; ++index)
    {
        const f32 base = (f32)index;

        record.role = index == 0 ? AGENT_ROLE_JUDGE : AGENT_ROLE_MEMBER;
        record.nation_type = (NationType)(index % NATION_TYPE_COUNT);
        record.move_speed = base + 0.25f;
        record.turn_speed = base + 0.5f;
        record.position = vec3_make(base + 1.0f, base + 2.0f, base + 3.0f);
        record.position_target = vec3_make(base + 4.0f, base + 5.0f, base + 6.0f);
        record.rotation_target = vec3_make(base + 7.0f, base + 8.0f, base + 9.0f);
        record.movement_yaw = base + 10.0f;
        record.velocity = vec3_make(base + 11.0f, base + 12.0f, base + 13.0f);
        record.collision_enabled = index % 2 == 0;
        record.collider_radius = vec3_make(0.3f, 0.4f, 0.9f);
        record.is_grounded = index % 3 == 0;

        const Agent *added = agent_list_add(&agents, &record);

        TEST_CHECK_S32(added->id, index);
        TEST_CHECK_S32(agent_list_get_index(&agents, added), index);
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(agents.count, 40);
    TEST_CHECK_S32(agents.next_id, 40);

    const Agent *agent = agent_list_find(&agents, 17);

    TEST_CHECK(agent != NULL);
    TEST_CHECK_S32(agent_list_get_index(&agents, agent), 17);
    TEST_CHECK(agent_list_find(&agents, 40) == NULL);
    TEST_CHECK(agent_list_find(&agents, AGENT_ID_NONE) == NULL);
    TEST_CHECK_S32(agents.agent[0].role, AGENT_ROLE_JUDGE);
    TEST_CHECK_S32(agent->role, AGENT_ROLE_MEMBER);
    TEST_CHECK_S32(agent->nation_type, 17 % NATION_TYPE_COUNT);
    TEST_CHECK_F32(agent->move_speed, 17.25f, 0.0f);
    TEST_CHECK_F32(agent->turn_speed, 17.5f, 0.0f);
    TEST_CHECK_F32(agent->position.x, 18.0f, 0.0f);
    TEST_CHECK_F32(agent->position.y, 19.0f, 0.0f);
    TEST_CHECK_F32(agent->position.z, 20.0f, 0.0f);
    TEST_CHECK_F32(agent->position_target.z, 23.0f, 0.0f);
    TEST_CHECK_F32(agent->rotation_target.x, 24.0f, 0.0f);
    TEST_CHECK_F32(agent->rotation_target.z, 26.0f, 0.0f);
    TEST_CHECK_F32(agent->movement_yaw, 27.0f, 0.0f);
    TEST_CHECK_F32(agent->velocity.y, 29.0f, 0.0f);
    TEST_CHECK_F32(agent->collider_radius.y, 0.4f, 0.0f);
    TEST_CHECK_S32(agent->collision_enabled, 0);
    TEST_CHECK_S32(agents.agent[18].collision_enabled, 1);
    TEST_CHECK_S32(agents.agent[18].is_grounded, 1);
    TEST_CHECK_F32(agents.agent[5].position.y, 7.0f, 0.0f);
    TEST_CHECK_F32(agents.agent[5].rotation_target.z, 14.0f, 0.0f);
    TEST_CHECK_S32(agent->held_block, BLOCK_TYPE_NONE);
    TEST_CHECK_S32(agent->technical_ability, AGENT_TECHNICAL_ABILITY);

    // A new agent starts at its position, with nothing carried, worn or planned.
    TEST_CHECK_F32(agent->previous_position.x, 18.0f, 0.0f);
    TEST_CHECK_S32(agent->item_count, 0);
    TEST_CHECK_S32(agent->task_count, 0);
    TEST_CHECK_S32(agent->target_id, AGENT_ID_NONE);

    // A removed agent is no longer found, the rest keep their order and their ids, and an id is
    // never issued twice.
    agent_list_remove(&agents, agent_list_find(&agents, 17));

    TEST_CHECK_S32(agents.count, 39);
    TEST_CHECK(agent_list_find(&agents, 17) == NULL);
    TEST_CHECK_S32(agents.agent[16].id, 16);
    TEST_CHECK_S32(agents.agent[17].id, 18);
    TEST_CHECK_S32(agent_list_get_index(&agents, agent_list_find(&agents, 18)), 17);
    TEST_CHECK_S32(agent_list_get_index(&agents, agent_list_find(&agents, 39)), 38);
    TEST_CHECK_F32(agent_list_find(&agents, 18)->move_speed, 18.25f, 0.0f);

    const Agent *added = agent_list_add(&agents, &record);

    TEST_CHECK_S32(added->id, 40);
    TEST_CHECK(agent_list_find(&agents, 17) == NULL);
    TEST_CHECK_S32(agent_list_get_index(&agents, added), 39);

    agent_list_remove(&agents, &agents.agent[0]);
    agent_list_remove(&agents, &agents.agent[agents.count - 1]);

    TEST_CHECK_S32(agents.count, 38);
    TEST_CHECK_S32(agents.agent[0].id, 1);
    TEST_CHECK(agent_list_find(&agents, 0) == NULL);
    TEST_CHECK(agent_list_find(&agents, 40) == NULL);
    TEST_CHECK_S32(agents.next_id, 41);

    // A list takes agents up to its capacity.
    AgentList small;
    agent_list_init(&small, arena, 4);

    for (s32 index = 0; index < 4; ++index)
    {
        agent_list_add(&small, &record);
    }

    TEST_CHECK_S32(small.count, small.capacity);
    TEST_CHECK_S32(agent_list_find(&small, 3)->id, 3);
    TEST_CHECK(agent_list_find(&small, 4) == NULL);
}

// Checks the integrity of the reference tables: key order, mutual consistency and foreign keys.
static void
test_tables_reference_tables(void)
{
    static u8 covered[TOWER_SIZE][TOWER_SIZE];
    s32 previous_level = 0;

    TEST_TALLY_BEGIN();
    // Directions: opposites are mutual and normals and strides agree.
    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        const s32 opposite = DIRECTION_OPPOSITE[direction];
        const s32 *normal = DIRECTION_NORMAL[direction];

        TEST_CHECK_S32(DIRECTION_OPPOSITE[opposite], direction);
        TEST_CHECK_S32(DIRECTION_NORMAL[opposite][AXIS_X], -normal[AXIS_X]);
        TEST_CHECK_S32(DIRECTION_NORMAL[opposite][AXIS_Y], -normal[AXIS_Y]);
        TEST_CHECK_S32(DIRECTION_NORMAL[opposite][AXIS_Z], -normal[AXIS_Z]);
        TEST_CHECK_S32(
            DIRECTION_STRIDE[direction],
            world_cell_coordinate_to_index(normal[AXIS_X], normal[AXIS_Y], normal[AXIS_Z]));
        TEST_CHECK_S32(direction_from_mask((u8)(1u << direction)), direction);
    }
    TEST_TALLY_END();

    TEST_CHECK(strcmp(DIRECTION_NAME[DIRECTION_EAST], "East") == 0);
    TEST_CHECK(strcmp(DIRECTION_NAME[DIRECTION_DOWN], "Down") == 0);
    TEST_CHECK_S32(direction_from_mask(0x28u), DIRECTION_SOUTH);
    s32 y;
    TEST_CHECK_F32(direction_from_angle(90.0f).y, 1.0f, 1e-6f);
    TEST_CHECK_S32(direction_rotate_point(ivec2_make(3, 0), ivec2_make(0, 0), DIRECTION_WEST).y, 3);
    s32 x;
    TEST_CHECK_S32(
        direction_rotate_point(ivec2_make(3, 0), ivec2_make(0, 0), DIRECTION_SOUTH).x,
        -3);
    TEST_CHECK_S32(
        direction_rotate_point(ivec2_make(3, 1), ivec2_make(1, 1), DIRECTION_EAST).y,
        -1);
    TEST_CHECK_S32(
        direction_rotate_point(ivec2_make(3, 1), ivec2_make(1, 1), DIRECTION_NORTH).x,
        3);

    // Generated block tables: every face type is valid and only the empty
    // block has faces without a texture.
    TEST_CHECK_S32(BLOCK_FACE_COUNT, DIRECTION_COUNT);
    TEST_CHECK(strcmp(BLOCK_TYPE_NAME[BLOCK_TYPE_NONE], "none") == 0);
    TEST_CHECK(strcmp(FACE_TYPE_NAME[FACE_TYPE_NONE], "none") == 0);
    TEST_CHECK_S32(world_face_type_index_from_string("smooth4"), FACE_TYPE_SMOOTH4);
    TEST_CHECK_S32(world_face_type_index_from_string("no_such_face"), -1);

    s32 block_type;
    TEST_TALLY_BEGIN();
    for (block_type = 0; block_type < BLOCK_TYPE_COUNT; ++block_type)
    {
        for (s32 direction = 0; direction < BLOCK_FACE_COUNT; ++direction)
        {
            const s32 face_type = BLOCK_FACE_TYPE[block_type][direction];

            TEST_CHECK(face_type >= 0 && face_type < FACE_TYPE_COUNT);
            TEST_CHECK((face_type == FACE_TYPE_NONE) == (block_type == BLOCK_TYPE_NONE));
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(BLOCK_FACE_TYPE[BLOCK_TYPE_COMPASS][DIRECTION_EAST], FACE_TYPE_DIRECTION_EAST);
    TEST_CHECK_S32(BLOCK_FACE_TYPE[BLOCK_TYPE_COMPASS][DIRECTION_DOWN], FACE_TYPE_DIRECTION_DOWN);
    TEST_CHECK_S32(BLOCK_FACE_TYPE[BLOCK_TYPE_SYMBOL_WOLF][DIRECTION_NORTH], FACE_TYPE_SYMBOL_WOLF);
    TEST_CHECK_S32(BLOCK_FACE_TYPE[BLOCK_TYPE_SYMBOL_WOLF][DIRECTION_UP], FACE_TYPE_STONE_WOLF);

    s32 other;
    TEST_TALLY_BEGIN();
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
    TEST_TALLY_END();

    TEST_CHECK_S32(NATION_SPAWN_ORDER[0], NATION_TYPE_WOLF);

    // The canonical directions, the source of every position below.
    TEST_CHECK_S32(NATION_DIRECTION[NATION_TYPE_BEAR], DIRECTION_NORTH);
    TEST_CHECK_S32(NATION_DIRECTION[NATION_TYPE_LION], DIRECTION_SOUTH);
    TEST_CHECK_S32(NATION_DIRECTION[NATION_TYPE_WOLF], DIRECTION_EAST);
    TEST_CHECK_S32(NATION_DIRECTION[NATION_TYPE_EAGLE], DIRECTION_WEST);

    TEST_TALLY_BEGIN();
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
            TEST_CHECK_S32(
                sign > 0 ? platform.min.x : platform.max.x,
                sign > 0 ? TOWER_BORDER + TOWER_SIZE : TOWER_BORDER);
            TEST_CHECK_S32(
                sign > 0 ? TOWER_BORDER + TOWER_SIZE - temple.max.x : temple.min.x - TOWER_BORDER,
                TEMPLE_BORDER_OFFSET);
        }
        else
        {
            TEST_CHECK(sign * (temple.min.y + temple.max.y - 2 * WORLD_CENTER_S32) > 0);
            TEST_CHECK_S32(
                sign > 0 ? platform.min.y : platform.max.y,
                sign > 0 ? TOWER_BORDER + TOWER_SIZE : TOWER_BORDER);
            TEST_CHECK_S32(
                sign > 0 ? TOWER_BORDER + TOWER_SIZE - temple.max.y : temple.min.y - TOWER_BORDER,
                TEMPLE_BORDER_OFFSET);
        }
    }
    TEST_TALLY_END();

    // Sections: the 25 sections tile a tower floor exactly, and the four
    // room sections are the quadrants.
    memset(covered, 0, sizeof(covered));

    TEST_TALLY_BEGIN();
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
    TEST_TALLY_END();

    other = 0;

    for (y = 0; y < TOWER_SIZE; ++y)
    {
        for (x = 0; x < TOWER_SIZE; ++x)
        {
            other += covered[y][x] != 1;
        }
    }

    TEST_CHECK_S32(other, 0);

    TEST_TALLY_BEGIN();
    // Structures: rows are grouped by area type and use valid keys.
    for (s32 row = 0; row < AREA_STRUCTURE_COUNT; ++row)
    {
        const AreaStructureRecord *structure = &AREA_STRUCTURE_TABLE[row];

        TEST_CHECK(structure->area_type > AREA_TYPE_FREE && structure->area_type < AREA_TYPE_COUNT);
        TEST_CHECK(structure->shape < STRUCTURE_SHAPE_COUNT);
        TEST_CHECK(structure->block_type < BLOCK_TYPE_COUNT);
        // A row stays within its area's storey. The elevator's top segment, with
        // nothing above it on the roof, also carries the cap over it.
        const s32 storeys = structure->area_type == AREA_TYPE_ELEVATOR_TOP ? 3 : 1;

        TEST_CHECK(
            (structure->extent_z > 0) &&
            (structure->offset_z + structure->extent_z <= storeys * FLOOR_SIZE_Z + 1));

        for (other = row + 2; other < AREA_STRUCTURE_COUNT; ++other)
        {
            if (AREA_STRUCTURE_TABLE[other].area_type == structure->area_type)
            {
                TEST_CHECK(AREA_STRUCTURE_TABLE[other - 1].area_type == structure->area_type);
            }
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Territories: one per nation.
    for (s32 row = 0; row < TERRITORY_COUNT; ++row)
    {
        for (other = row + 1; other < TERRITORY_COUNT; ++other)
        {
            TEST_CHECK(TERRITORY_TABLE[row].nation_type != TERRITORY_TABLE[other].nation_type);
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Content blocks are grouped by ascending level.
    for (s32 row = 0; row < CONTENT_BLOCK_COUNT; ++row)
    {
        TEST_CHECK(CONTENT_BLOCK_TABLE[row].content_level >= previous_level);
        TEST_CHECK(CONTENT_BLOCK_TABLE[row].content_level >= 1);

        previous_level = CONTENT_BLOCK_TABLE[row].content_level;
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // The work schedule has valid frequencies and systems.
    for (s32 row = 0; row < WORK_COUNT; ++row)
    {
        TEST_CHECK(WORK_TABLE[row].frequency >= 1);
        TEST_CHECK(WORK_TABLE[row].phase >= 0);
        TEST_CHECK(WORK_TABLE[row].work_function != NULL);
    }
    TEST_TALLY_END();
}

// Checks voxel designs: filling and emptying voxels, the volume and the wearer's head that bound
// them, the table of colors and how it makes room, and a file written and read back.
static void
test_tables_voxel_designs(void)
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
    TEST_CHECK(
        voxel_design_paint(
            &design,
            VOXEL_DESIGN_MIN_X,
            VOXEL_DESIGN_MIN_Y,
            VOXEL_DESIGN_MIN_Z,
            gold));
    TEST_CHECK(
        voxel_design_paint(&design, VOXEL_DESIGN_MIN_X + VOXEL_DESIGN_SIZE_X - 1, 5, 30, red));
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
            fputs(
                "# test\nldv 1\ncolor 1 2 3\nrun 16 0 0 4 1\nrun 26 0 0 4 1\nrun 18 1 0 2 2\n"
                "not a record\n",
                file);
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

// Checks patterns: painting pixels and an image written and read back.
static void
test_tables_pattern_designs(void)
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
    TEST_CHECK_S32(
        pattern.pixel[(5 * PATTERN_DESIGN_SIZE + 3) * PATTERN_DESIGN_BYTES_PER_PIXEL],
        bone[0]);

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

// Checks the tribes' cultures: every nation starts from the templates shipped with the game, the
// crown's template is the crown the judges wore before, in each nation's color, adopting a design
// counts up its revision, and a saved design is adopted again in a later game.
static void
test_tables_culture(void)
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
    TEST_CHECK(
        DESIGN_TARGET_TABLE[DESIGN_TARGET_CORNER_POST].slot !=
        DESIGN_TARGET_TABLE[DESIGN_TARGET_INSIGNIA].slot);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        for (s32 generation = 0; generation < DESIGN_GENERATION_CAPACITY; ++generation)
        {
            const BlockType post = design_get_generation_block(
                DESIGN_TARGET_CORNER_POST,
                (NationType)nation,
                generation);
            const BlockType insignia = design_get_generation_block(
                DESIGN_TARGET_INSIGNIA,
                (NationType)nation,
                generation);

            TEST_CHECK(post != insignia);
            TEST_CHECK_S32(
                insignia,
                design_get_generation_block(
                    DESIGN_TARGET_INSIGNIA,
                    (NationType)nation,
                    generation));
            TEST_CHECK_S32(
                post,
                BLOCK_TYPE_CORNER_POST_BEAR_G01 + nation * DESIGN_GENERATION_CAPACITY + generation);
            TEST_CHECK_S32(
                design_get_generation_face(
                    DESIGN_TARGET_CORNER_POST,
                    (NationType)nation,
                    generation),
                FACE_TYPE_CORNER_POST_BEAR_G01 + nation * DESIGN_GENERATION_CAPACITY + generation);
        }

        TEST_CHECK_S32(
            design_get_pattern_face(DESIGN_TARGET_CORNER_POST, (NationType)nation),
            FACE_TYPE_CORNER_POST_BEAR + nation);
    }
    TEST_TALLY_END();
    TEST_CHECK_S32(PATTERN_DESIGN_SIZE, FACE_TEXTURE_SIZE);

    TEST_TALLY_BEGIN();
    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        TEST_CHECK(SDL_strlen(DESIGN_TARGET_TABLE[target].purpose) > 0);

        for (s32 other = target + 1; other < DESIGN_TARGET_COUNT; ++other)
        {
            TEST_CHECK(
                strcmp(
                    DESIGN_TARGET_TABLE[target].save_name,
                    DESIGN_TARGET_TABLE[other].save_name) != 0);
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Each nation's insignia has a face of its own, on the four sides of a block of
    // its own with the nation's stone above and below.
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        char name[64];
        const FaceType face_type = design_get_pattern_face(
            DESIGN_TARGET_INSIGNIA,
            (NationType)nation);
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
    TEST_TALLY_END();

    TEST_CHECK(culture_init(&culture, test_get_asset_directory()));

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const VoxelDesign *crown = culture_get_voxel_design(
            &culture,
            DESIGN_TARGET_JUDGE_CROWN,
            (NationType)nation);
        const PatternDesign *insignia = culture_get_pattern_design(
            &culture,
            DESIGN_TARGET_INSIGNIA,
            (NationType)nation);

        TEST_CHECK(crown != NULL);
        TEST_CHECK(insignia != NULL);
        TEST_CHECK(
            culture_get_pattern_design(
                &culture,
                DESIGN_TARGET_JUDGE_CROWN,
                (NationType)nation) == NULL);
        TEST_CHECK(
            culture_get_voxel_design(&culture, DESIGN_TARGET_INSIGNIA, (NationType)nation) == NULL);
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
    TEST_TALLY_END();

    // A tribe that adopts a design wears it; the others keep theirs.
    memcpy(
        &voxel,
        &(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)),
        sizeof(voxel));
    TEST_CHECK(voxel_design_erase(&voxel, 20, 0, 3));
    TEST_CHECK(voxel_design_paint(&voxel, 0, 0, 22, gold));

    culture_adopt(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION, &voxel, NULL);
    TEST_CHECK_S32(culture.revision[DESIGN_TARGET_JUDGE_CROWN][NATION_TYPE_LION], 2);
    TEST_CHECK_S32(culture.revision[DESIGN_TARGET_JUDGE_CROWN][NATION_TYPE_BEAR], 1);
    TEST_CHECK_S32(
        voxel_design_get(
            &(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)),
            0,
            0,
            22),
        1);
    TEST_CHECK_S32(
        voxel_design_get(
            &(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_BEAR)),
            0,
            0,
            22),
        0);

    (*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION)).pixel[0] = 1;
    culture_adopt(
        &culture,
        DESIGN_TARGET_INSIGNIA,
        NATION_TYPE_LION,
        NULL,
        &(*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION)));
    TEST_CHECK_S32(culture.revision[DESIGN_TARGET_INSIGNIA][NATION_TYPE_LION], 2);

    // A later game starts from the templates and takes the saved designs back on.
    TEST_CHECK(culture_save(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION, ""));
    TEST_CHECK(culture_save(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION, ""));

    culture_init(&later, test_get_asset_directory());
    TEST_CHECK_S32(
        voxel_design_get(
            &(*culture_get_voxel_design(&later, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)),
            0,
            0,
            22),
        0);
    TEST_CHECK(culture_load_saved(&later, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION, ""));
    TEST_CHECK(culture_load_saved(&later, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION, ""));
    TEST_CHECK(
        memcmp(
            &(*culture_get_voxel_design(&later, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)),
            &(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, NATION_TYPE_LION)),
            sizeof(VoxelDesign)) == 0);
    TEST_CHECK(
        memcmp(
            &(*culture_get_pattern_design(&later, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION)),
            &(*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, NATION_TYPE_LION)),
            sizeof(PatternDesign)) == 0);
    TEST_CHECK_S32(later.revision[DESIGN_TARGET_JUDGE_CROWN][NATION_TYPE_LION], 2);

    remove(DESIGN_TARGET_TABLE[DESIGN_TARGET_JUDGE_CROWN].save_name);
    remove(DESIGN_TARGET_TABLE[DESIGN_TARGET_INSIGNIA].save_name);

    // With nothing saved, a tribe keeps what it has.
    TEST_CHECK(
        !culture_load_saved(
            &later,
            DESIGN_TARGET_JUDGE_CROWN,
            NATION_TYPE_LION,
            "no_such_directory/"));
    TEST_CHECK_S32(later.revision[DESIGN_TARGET_JUDGE_CROWN][NATION_TYPE_LION], 2);
}

// Checks that the class hats are designs of each tribe's own: every nation starts from the hat its
// agents wore before, a worn hat is found by the wearer's nation, and a hat one tribe adopts, or
// saves and takes on again in a later game, changes no other tribe's.
static void
test_tables_class_hat_designs(void)
{
    static Culture culture;
    static Culture later;
    static VoxelDesign hat;
    static const u8 red[3] = { 204, 64, 76 };
    s32 slot_used[DESIGN_VOXEL_SLOT_COUNT + DESIGN_PATTERN_SLOT_COUNT];

    memset(slot_used, 0, sizeof(slot_used));

    TEST_TALLY_BEGIN();
    // Each design has a slot of its own among those of its kind.
    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        const DesignTargetRecord *record = &DESIGN_TARGET_TABLE[target];
        const s32 base = record->kind == DESIGN_KIND_VOXEL ? 0 : DESIGN_VOXEL_SLOT_COUNT;

        TEST_CHECK(record->slot >= 0);
        TEST_CHECK(
            record->slot <
            (
                (
                    record->kind == DESIGN_KIND_VOXEL
                    ? DESIGN_VOXEL_SLOT_COUNT
                    : DESIGN_PATTERN_SLOT_COUNT
                )
            ));
        TEST_CHECK(SDL_strlen(record->adopted_message) > 0);

        slot_used[base + record->slot] += 1;
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 slot = 0; slot < DESIGN_VOXEL_SLOT_COUNT + DESIGN_PATTERN_SLOT_COUNT; ++slot)
    {
        TEST_CHECK_S32(slot_used[slot], 1);
    }
    TEST_TALLY_END();

    // The crown and every class's hat have a design; what is used up has none.
    TEST_CHECK_S32(design_get_item_target(ITEM_TYPE_JUDGE_CROWN), DESIGN_TARGET_JUDGE_CROWN);
    TEST_CHECK_S32(design_get_item_target(ITEM_TYPE_RATION), DESIGN_TARGET_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
    {
        const DesignTarget target = design_get_item_target(SPECIALIZATION_HAT[kind]);

        TEST_CHECK(target != DESIGN_TARGET_COUNT);
        TEST_CHECK_S32(DESIGN_TARGET_TABLE[target].kind, DESIGN_KIND_VOXEL);
        TEST_CHECK_S32(DESIGN_TARGET_TABLE[target].item_type, SPECIALIZATION_HAT[kind]);
    }
    TEST_TALLY_END();

    TEST_CHECK(culture_init(&culture, test_get_asset_directory()));

    TEST_TALLY_BEGIN();
    // Every nation starts with the same hats, each its own copy, the shape of the
    // hat's model: the military cap's peak reaches 24 pixels in front of the brow.
    for (s32 target = DESIGN_TARGET_MILITARY_CAP; target <= DESIGN_TARGET_HEAD_WRAP; ++target)
    {
        const VoxelDesign *bear = culture_get_voxel_design(
            &culture,
            (DesignTarget)target,
            NATION_TYPE_BEAR);

        TEST_CHECK(voxel_design_count(bear) > 1000);

        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            const VoxelDesign *own = culture_get_voxel_design(
                &culture,
                (DesignTarget)target,
                (NationType)nation);

            TEST_CHECK(nation == NATION_TYPE_BEAR || own != bear);
            TEST_CHECK(memcmp(own, bear, sizeof(*own)) == 0);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(
        voxel_design_get(
            culture_get_voxel_design(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION),
            24,
            0,
            0) != 0);
    TEST_CHECK_S32(
        voxel_design_get(
            culture_get_voxel_design(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION),
            25,
            0,
            0),
        0);

    // The Lion tribe redesigns its soldiers' cap: only its cap changes.
    memcpy(
        &hat,
        culture_get_voxel_design(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION),
        sizeof(hat));
    TEST_CHECK(voxel_design_paint(&hat, 0, 0, 30, red));

    culture_adopt(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION, &hat, NULL);

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const VoxelDesign *own = culture_get_voxel_design(
            &culture,
            DESIGN_TARGET_MILITARY_CAP,
            (NationType)nation);
        const int is_lion = nation == NATION_TYPE_LION;

        TEST_CHECK_S32(voxel_design_get(own, 0, 0, 30) != 0, is_lion);
        TEST_CHECK_S32(culture.revision[DESIGN_TARGET_MILITARY_CAP][nation], is_lion ? 2 : 1);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Nor do the other designs of the Lion tribe change.
    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        if (target != DESIGN_TARGET_MILITARY_CAP)
        {
            TEST_CHECK_S32(culture.revision[target][NATION_TYPE_LION], 1);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(
        voxel_design_get(
            culture_get_voxel_design(&culture, DESIGN_TARGET_MERCHANT_CAP, NATION_TYPE_LION),
            0,
            0,
            30),
        0);

    // A later game takes the saved cap on for the Lion tribe alone.
    TEST_CHECK(culture_save(&culture, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION, ""));

    culture_init(&later, test_get_asset_directory());
    TEST_CHECK(culture_load_saved(&later, DESIGN_TARGET_MILITARY_CAP, NATION_TYPE_LION, ""));

    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        TEST_CHECK_S32(
            voxel_design_get(
                culture_get_voxel_design(&later, DESIGN_TARGET_MILITARY_CAP, (NationType)nation),
                0,
                0,
                30) != 0,
            nation == NATION_TYPE_LION);
    }
    TEST_TALLY_END();

    // Each design is saved in a file of its own.
    TEST_CHECK(!culture_load_saved(&later, DESIGN_TARGET_MERCHANT_CAP, NATION_TYPE_LION, ""));

    remove(DESIGN_TARGET_TABLE[DESIGN_TARGET_MILITARY_CAP].save_name);
}

// Tests the structure grid: a search finds every project of its floor that a rectangle overlaps,
// however far back its corner lies, in ascending order, and none of another floor or far away.
static void
test_tables_structure_grid(void)
{
    MemoryArena *arena = test_get_arena();
    static StructureGridIndex grid;
    static StructureList list;
    Structure *found_list[STRUCTURE_CAPACITY];

    structure_grid_init(&grid, arena, 16);
    structure_list_init(&list, arena, 16, 16);

    // The grid names projects by id, so the list holds the five of them.
    for (s32 id = 0; id < 5; ++id)
    {
        structure_list_add(&list, NATION_TYPE_LION, 0);
    }

    // Added out of square order: a long hallway reaching far from its corner, two
    // rooms side by side, one on another floor and one far away.
    structure_grid_add(&grid, 0, ibounds2_make(40, 40, 49, 49), ROOF_FLOOR_NUMBER);
    structure_grid_add(&grid, 1, ibounds2_make(10, 40, 40, 44), ROOF_FLOOR_NUMBER);
    structure_grid_add(&grid, 2, ibounds2_make(49, 40, 57, 48), ROOF_FLOOR_NUMBER);
    structure_grid_add(&grid, 3, ibounds2_make(40, 40, 49, 49), ROOF_FLOOR_NUMBER + 1);
    structure_grid_add(&grid, 4, ibounds2_make(200, 200, 208, 208), ROOF_FLOOR_NUMBER);

    // Every project of the floor a rectangle about the first room may overlap, the
    // hallway too, though its corner lies thirty cells back, in ascending order.
    s32 count = structure_grid_find(
        &grid,
        &list,
        ROOF_FLOOR_NUMBER,
        ibounds2_make(38, 41, 44, 43),
        found_list,
        STRUCTURE_CAPACITY);
    s32 found = 0;

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < count; ++index)
    {
        found |= 1 << found_list[index]->id;

        if (index > 0)
        {
            TEST_CHECK(found_list[index - 1]->id < found_list[index]->id);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(found & (1 << 0));
    TEST_CHECK(found & (1 << 1));
    TEST_CHECK(!(found & (1 << 3)));
    TEST_CHECK(!(found & (1 << 4)));

    // The floor above holds only its own.
    count = structure_grid_find(
        &grid,
        &list,
        ROOF_FLOOR_NUMBER + 1,
        ibounds2_make(38, 41, 44, 43),
        found_list,
        STRUCTURE_CAPACITY);
    TEST_CHECK_S32(count, 1);
    TEST_CHECK_S32(found_list[0]->id, 3);

    // Far from them all, only the one there; and a floor outside the tower holds none.
    count = structure_grid_find(
        &grid,
        &list,
        ROOF_FLOOR_NUMBER,
        ibounds2_make(204, 204, 205, 205),
        found_list,
        STRUCTURE_CAPACITY);
    TEST_CHECK_S32(count, 1);
    TEST_CHECK_S32(found_list[0]->id, 4);
    TEST_CHECK_S32(
        structure_grid_find(
            &grid,
            &list,
            FLOOR_COUNT,
            ibounds2_make(0, 0, 64, 64),
            found_list,
            STRUCTURE_CAPACITY),
        0);
}

// Tests the actor grid: a search finds every actor near a place on its floor, square by square in
// ascending order, and none of another floor or far away; one below the first floor is put on it;
// and a build follows the actors where they have gone, emptying the squares they left. The ladder
// table's columns find the ladder of a cell without looking at others.
static void
test_tables_actor_grid(void)
{
    MemoryArena *arena = test_get_arena();
    static AgentList agents;
    static ActorGridIndex grid;
    Agent *found[AGENT_CAPACITY];

    agent_list_init(&agents, arena, 64);
    actor_grid_init(&grid, arena, 64);

    const f32 floor_two = (f32)(2 * FLOOR_SIZE_Z) + 1.9f;
    const Vec3 places[5] = {
        { 10.5f, 10.5f, floor_two },
        { 12.5f, 11.5f, floor_two },
        { 10.5f, 10.5f, floor_two + (f32)FLOOR_SIZE_Z },
        { 100.5f, 100.5f, floor_two },
        { 11.5f, 9.5f, -40.0f },
    };

    for (s32 index = 0; index < 5; ++index)
    {
        AgentRecord record;

        memset(&record, 0, sizeof(record));
        record.position = places[index];
        agent_list_add(&agents, &record);
    }

    actor_grid_build(&grid, &agents);

    // Near the first two on their floor: those two, in order, and not the one above,
    // the one far away or the one that fell out of the world.
    s32 count = actor_grid_find(&grid, &agents, 2, 8.0f, 8.0f, 14.0f, 14.0f, found, AGENT_CAPACITY);

    TEST_CHECK_S32(count, 2);
    TEST_CHECK_S32(found[0]->id, 0);
    TEST_CHECK_S32(found[1]->id, 1);

    count = actor_grid_find(&grid, &agents, 3, 8.0f, 8.0f, 14.0f, 14.0f, found, AGENT_CAPACITY);
    TEST_CHECK_S32(count, 1);
    TEST_CHECK_S32(found[0]->id, 2);

    // Below the first floor counts as on it.
    count = actor_grid_find(&grid, &agents, 0, 8.0f, 8.0f, 14.0f, 14.0f, found, AGENT_CAPACITY);
    TEST_CHECK_S32(count, 1);
    TEST_CHECK_S32(found[0]->id, 4);

    // A rectangle off the edge of the world is held to it.
    count = actor_grid_find(&grid, &agents, 2, -50.0f, -50.0f, 14.0f, 14.0f, found, AGENT_CAPACITY);
    TEST_CHECK_S32(count, 2);

    // Moved, and built again, the first is found where it went and not where it was.
    agents.agent[0].position.x = 101.5f;
    agents.agent[0].position.y = 99.5f;
    actor_grid_build(&grid, &agents);

    count = actor_grid_find(&grid, &agents, 2, 8.0f, 8.0f, 14.0f, 14.0f, found, AGENT_CAPACITY);
    TEST_CHECK_S32(count, 1);
    TEST_CHECK_S32(found[0]->id, 1);

    count = actor_grid_find(&grid, &agents, 2, 96.0f, 96.0f, 104.0f, 104.0f, found, AGENT_CAPACITY);
    TEST_CHECK_S32(count, 2);
    TEST_CHECK_S32(found[0]->id, 0);
    TEST_CHECK_S32(found[1]->id, 3);

    // The ladder of a cell is found among many in other columns.
    {
        LadderList ladder;

        ladder_list_init(&ladder, test_get_arena(), 512);

        for (s32 index = 0; index < 400; ++index)
        {
            ladder_list_add_span(&ladder, index % 200, index / 200 * 3, 10, 20, DIRECTION_SOUTH);
        }

        TEST_CHECK(ladder_list_find_at(&ladder, 150, 3, 12) == &ladder.ladder[350]);
        TEST_CHECK(ladder_list_find_at(&ladder, 150, 3, 20) == NULL);
        TEST_CHECK(ladder_list_find_at(&ladder, 150, 4, 12) == NULL);
        TEST_CHECK(
            ladder_list_find_touching(&ladder, 149.8f, 150.2f, 2.5f, 3.5f, 11.0f, 12.0f) ==
            &ladder.ladder[349]);
    }
}

// Checks each nation's list of personal names: a long list, with many of both men's and women's
// names, every name a single capitalised word of plain letters short enough to fit the dialog, and
// no name twice in a list. Names past the end of a list, and of no nation, are none.
static void
test_tables_personal_names(void)
{
    TEST_TALLY_BEGIN();
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        const s32 count = NATION_PERSONAL_NAME_COUNT[nation];
        s32 of_gender[GENDER_COUNT] = { 0 };

        for (s32 row = 0; row < count; ++row)
        {
            TEST_CHECK(NATION_PERSONAL_NAME_GENDER[nation][row] < GENDER_COUNT);
            ++of_gender[NATION_PERSONAL_NAME_GENDER[nation][row] % GENDER_COUNT];
        }

        TEST_CHECK(of_gender[GENDER_MALE] >= 20 && of_gender[GENDER_FEMALE] >= 20);
        TEST_CHECK(count >= 100);
        TEST_CHECK(count < ACTOR_NAME_NONE);
        TEST_CHECK(nation_get_personal_name((NationType)nation, (u16)count) == NULL);
        TEST_CHECK(nation_get_personal_name((NationType)nation, ACTOR_NAME_NONE) == NULL);

        for (s32 row = 0; row < count; ++row)
        {
            const char *name = nation_get_personal_name((NationType)nation, (u16)row);
            const size_t length = strlen(name);

            TEST_CHECK(length >= 2 && length <= 16);
            TEST_CHECK(name[0] >= 'A' && name[0] <= 'Z');

            for (size_t index = 1; index < length; ++index)
            {
                TEST_CHECK(name[index] >= 'a' && name[index] <= 'z');
            }

            for (s32 other = row + 1; other < count; ++other)
            {
                TEST_CHECK(strcmp(name, NATION_PERSONAL_NAME[nation][other]) != 0);
            }
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(nation_get_personal_name(NATION_TYPE_NONE, 0) == NULL);
}

// Runs the checks of the tables: the runtime tables, their indexes and the reference tables.
void
test_tables_run(void)
{
    test_tables_messages();
    test_tables_area_list();
    test_tables_change_set();
    test_tables_link_list_and_indexes();
    test_tables_item_tables();
    test_tables_equipment();
    test_tables_ladder_list();
    test_tables_actor_grid();
    test_tables_structure_grid();
    test_tables_task_list();
    test_tables_agent_list();
    test_tables_reference_tables();
    test_tables_personal_names();
    test_tables_voxel_designs();
    test_tables_pattern_designs();
    test_tables_culture();
    test_tables_class_hat_designs();
}

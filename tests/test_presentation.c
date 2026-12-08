// ============================================================================
// File:    tests/test_presentation.c
// Layer:   test
// Purpose: Checks of the CPU side of presentation: the heads-up display
//          labels, the debug overlay, sector meshing and model loading.
// ============================================================================

#include "test.h"

#include <stdio.h>
#include <string.h>

#include "app/control.h"
#include "app/debug.h"
#include "app/mesh.h"
#include "app/menu.h"
#include "app/screen.h"

// ----------------------------------------------------------------------------
// Constants: recorded presentation values
// Purpose:   Properties of the geometry generated from the world of
//            WORLD_SEED and from the shipped assets. Like the recorded
//            world values they are platform independent.
// ----------------------------------------------------------------------------
// Vertices of all sector meshes together.
#define TEST_MESH_VERTEX_COUNT 10923648
// Lines of the debug overlay.
#define TEST_DEBUG_LINE_COUNT 73908
// Vertices of assets/model/actor.obj.
#define TEST_MODEL_VERTEX_COUNT 228
#define TEST_PATH_SIZE 1100                 // Size of the buffers that hold asset paths.

// ----------------------------------------------------------------------------
// Function: test_presentation_press
// Purpose:  Advances a fake platform by one frame with one button held.
// Params:   platform - platform state to advance
//           button   - button held this frame, or BUTTON_TYPE_NONE
// Returns:  nothing
// Reads:    arguments only
// Writes:   platform.button_current, platform.button_previous
// ----------------------------------------------------------------------------
static void
test_presentation_press(Platform *platform,
                        const ButtonType button)
{
    memcpy(platform->button_previous, platform->button_current, sizeof(platform->button_current));
    memset(platform->button_current, 0, sizeof(platform->button_current));

    if (button != BUTTON_TYPE_NONE)
    {
        platform->button_current[button] = 1;
    }
}

// ----------------------------------------------------------------------------
// Function: test_presentation_block_mesh
// Purpose:  Checks the cube drawn for a block outside the world: six faces with
//           the block's textures, all inside the unit cell at the origin.
// Params:   none
// Returns:  nothing
// Reads:    BLOCK_FACE_TYPE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_block_mesh(void)
{
    SectorQuadTable quad;
    memset(&quad, 0, sizeof(quad));
    VoxelVertexTable vertex;
    memset(&vertex, 0, sizeof(vertex));

    mesh_build_block_quads(BLOCK_TYPE_SYMBOL_WOLF, &quad);
    TEST_CHECK_S32(quad.row_count, DIRECTION_COUNT);

    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        TEST_CHECK_S32(quad.direction[direction], direction);
        TEST_CHECK_S32(quad.face_type[direction], BLOCK_FACE_TYPE[BLOCK_TYPE_SYMBOL_WOLF][direction]);
    }

    mesh_build_sector_vertices(&quad, &vertex);
    TEST_CHECK_S32(vertex.row_count, DIRECTION_COUNT * SECTOR_VERTEX_COUNT_PER_QUAD);

    for (s32 row = 0; row < vertex.row_count; ++row)
    {
        TEST_CHECK((vertex.vertex[row].vertex & 63u) <= 1u);
        TEST_CHECK(((vertex.vertex[row].vertex >> 6u) & 63u) <= 1u);
        TEST_CHECK(((vertex.vertex[row].vertex >> 12u) & 255u) <= 1u);
    }

    sector_quad_table_free(&quad);
    voxel_vertex_table_free(&vertex);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_menu
// Purpose:  Checks the primary menu: Tab opens and closes it once per press,
//           the page buttons work only while it is open, it reopens on the page
//           it was left on, it draws its tabs and page instead of the heads-up
//           display, all inside the screen, and a button fires only on a whole
//           click on the page that shows it.
// Params:   none
// Returns:  nothing
// Reads:    MENU_PAGE_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_menu(void)
{
    static Screen screen;
    static Control control;
    static Platform platform;
    static Population population;
    const f32 width = 1000.0f;
    const f32 height = 800.0f;

    memset(&screen, 0, sizeof(screen));
    memset(&control, 0, sizeof(control));
    memset(&platform, 0, sizeof(platform));
    memset(&population, 0, sizeof(population));
    population_init(&population);
    Menu menu;
    menu_init(&menu);

    s32 page;
    for (page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        for (s32 other = page + 1; other < MENU_PAGE_COUNT; ++other)
        {
            TEST_CHECK(MENU_PAGE_TABLE[page].button != MENU_PAGE_TABLE[other].button);
        }
    }

    TEST_CHECK(strcmp(MENU_PAGE_TABLE[MENU_PAGE_JUDGE].name, "Judge") == 0);
    TEST_CHECK(strcmp(MENU_PAGE_TABLE[MENU_PAGE_RULE].name, "Rule") == 0);
    TEST_CHECK(strcmp(MENU_PAGE_TABLE[MENU_PAGE_SYSTEM].name, "System") == 0);

    // Closed: it starts that way, shows nothing, and the page keys do nothing.
    TEST_CHECK(!menu.is_open);
    TEST_CHECK_S32(menu.page, MENU_PAGE_JUDGE);

    screen_update(&screen, &control, &menu, &population, width, height, true);
    TEST_CHECK_S32(screen.panel.row_count, 0);
    TEST_CHECK_S32(screen.label.row_count, 4);

    test_presentation_press(&platform, BUTTON_TYPE_2);
    menu_update(&menu, &platform);
    TEST_CHECK_S32(menu.page, MENU_PAGE_JUDGE);

    // Tab toggles once per press, however long the key is held.
    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(menu.is_open);

    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(menu.is_open);

    // Each number selects its page.
    for (page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, MENU_PAGE_TABLE[page].button);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.page, page);

        // Frame, page, one panel per tab, one per button; every tab, the page's
        // name, a hint, the text of each button, and what the page itself reports.
        {
            s32 button_count = 0;

            for (s32 other = 0; other < MENU_BUTTON_COUNT; ++other)
            {
                button_count += (s32)MENU_BUTTON_TABLE[other].page == page;
            }

            screen_update(&screen, &control, &menu, &population, width, height, true);
            TEST_CHECK_S32(screen.panel.row_count, 2 + MENU_PAGE_COUNT + button_count);
            TEST_CHECK_S32(
                screen.label.row_count,
                MENU_PAGE_COUNT + 2 + button_count +
                (page == MENU_PAGE_RULE ? 1 + 1 + SPECIALIZATION_COUNT + 5 + NATION_TYPE_COUNT - 1 : 0) +
                (page == MENU_PAGE_JUDGE ? 2 + EQUIPMENT_SLOT_COUNT + INVENTORY_CAPACITY : 0)
            );
        }

        for (s32 other = 0; other < MENU_PAGE_COUNT; ++other)
        {
            TEST_CHECK(strcmp(screen.label.text[other], MENU_PAGE_TABLE[other].tab_text) == 0);
        }

        TEST_CHECK(strcmp(screen.label.text[MENU_PAGE_COUNT], MENU_PAGE_TABLE[page].name) == 0);

        // Only the current tab has the color of the page below it.
        for (s32 other = 0; other < MENU_PAGE_COUNT; ++other)
        {
            const Color tab = screen.panel.color[2 + other];
            const Color body = screen.panel.color[1];

            TEST_CHECK_S32(tab.r == body.r && tab.g == body.g && tab.b == body.b, other == page);
        }

        for (s32 row = 0; row < screen.panel.row_count; ++row)
        {
            TEST_CHECK(screen.panel.x[row] >= 0.0f && screen.panel.x[row] + screen.panel.width[row] <= width);
            TEST_CHECK(screen.panel.y[row] >= 0.0f && screen.panel.y[row] + screen.panel.height[row] <= height);
            TEST_CHECK(screen.panel.width[row] > 0.0f && screen.panel.height[row] > 0.0f);
        }

        for (s32 row = 0; row < screen.label.row_count; ++row)
        {
            TEST_CHECK(screen.label.x[row] >= 0.0f && screen.label.x[row] < width);
            TEST_CHECK(screen.label.y[row] >= 0.0f && screen.label.y[row] < height);
        }
    }

    // Closing hides it, and it reopens on the page it was left on.
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    menu_update(&menu, &platform);
    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(!menu.is_open);

    screen_update(&screen, &control, &menu, &population, width, height, true);
    TEST_CHECK_S32(screen.panel.row_count, 0);
    TEST_CHECK_S32(screen.label.row_count, 4);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    menu_update(&menu, &platform);
    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(menu.is_open);
    TEST_CHECK_S32(menu.page, MENU_PAGE_SYSTEM);

    // The Rule page offers every rule and names the current one, which is
    // Rest until the judge says otherwise.
    TEST_CHECK_S32(MENU_BUTTON_TABLE[1].page, MENU_PAGE_RULE);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[1].action, MENU_ACTION_RULE_REST);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[2].page, MENU_PAGE_RULE);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[2].action, MENU_ACTION_RULE_SCAVENGE);
    TEST_CHECK(menu_get_button_rect(2, width, height).y > menu_get_button_rect(1, width, height).y);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[3].page, MENU_PAGE_RULE);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[3].action, MENU_ACTION_RULE_TRADE);
    TEST_CHECK(menu_get_button_rect(3, width, height).y > menu_get_button_rect(2, width, height).y);

    // A pair of buttons shares a row, side by side, and no two buttons overlap.
    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        const MenuRect rect = menu_get_button_rect(button, width, height);

        if (MENU_BUTTON_TABLE[button].slot == MENU_BUTTON_SLOT_RIGHT)
        {
            const MenuRect left = menu_get_button_rect(button - 1, width, height);

            TEST_CHECK_S32(MENU_BUTTON_TABLE[button - 1].slot, MENU_BUTTON_SLOT_LEFT);
            TEST_CHECK_F32(rect.y, left.y, 0.0f);
            TEST_CHECK(rect.x >= left.x + left.width);
        }

        for (s32 other = 0; other < button; ++other)
        {
            const MenuRect second = menu_get_button_rect(other, width, height);

            if (MENU_BUTTON_TABLE[other].page == MENU_BUTTON_TABLE[button].page)
            {
                TEST_CHECK(rect.x + rect.width <= second.x || second.x + second.width <= rect.x ||
                           rect.y + rect.height <= second.y || second.y + second.height <= rect.y);
            }
        }
    }

    menu.page = MENU_PAGE_RULE;
    screen_update(&screen, &control, &menu, &population, width, height, true);
    TEST_CHECK(strcmp(screen.label.text[MENU_PAGE_COUNT + 2], "Current rule: Rest") == 0);

    // Messages sit at the bottom right whatever else is on screen, newest lowest, after
    // everything else.
    {
        const s32 labels_before = (screen_update(&screen, &control, &menu, &population, width, height, true), screen.label.row_count);

        message_table_send(&population.message, "older");

        for (s32 step = 0; step < MESSAGE_SCROLL_STEPS; ++step)
        {
            message_table_update(&population.message);
        }

        message_table_send(&population.message, "newer");

        for (s32 step = 0; step < MESSAGE_SCROLL_STEPS; ++step)
        {
            message_table_update(&population.message);
        }

        screen_update(&screen, &control, &menu, &population, width, height, true);

        TEST_CHECK_S32(screen.label.row_count, labels_before + 2);

        const s32 older = labels_before;
        const s32 newer = labels_before + 1;

        TEST_CHECK(strcmp(screen.label.text[older], "older") == 0);
        TEST_CHECK(strcmp(screen.label.text[newer], "newer") == 0);
        TEST_CHECK(screen.label.is_right_aligned[newer]);
        TEST_CHECK(!screen.label.is_right_aligned[0]);
        TEST_CHECK(screen.label.x[newer] > width / 2.0f && screen.label.x[newer] < width);
        TEST_CHECK(screen.label.y[newer] > height / 2.0f && screen.label.y[newer] < height);
        TEST_CHECK(screen.label.y[older] < screen.label.y[newer]);

        population.message.row_count = 0;
    }

    // The Judge page shows what the player's judge wears and carries, empty
    // places included, and follows them as they change.
    {
        const s32 first = MENU_PAGE_COUNT + 2;
        const s32 judge_row = inventory_table_find_row(&population.inventory, population.judge_id);

        menu.page = MENU_PAGE_JUDGE;
        screen_update(&screen, &control, &menu, &population, width, height, true);

        TEST_CHECK(strcmp(screen.label.text[first], "Equipment") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 1], "Head: Judge Hat") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 2], "Inventory (0/4)") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 3], "1: Empty") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 6], "4: Empty") == 0);

        // Lines read downwards, and all of them lie on the page, above its hint.
        {
            const MenuLayout layout = menu_get_layout(width, height);

            for (s32 row = first + 1; row < first + 7; ++row)
            {
                TEST_CHECK(screen.label.y[row] > screen.label.y[row - 1]);
                TEST_CHECK(screen.label.y[row] < layout.page.y + layout.page.height - layout.tabs.height);
            }
        }

        TEST_CHECK(inventory_table_add(&population.inventory, judge_row, item_make(ITEM_TYPE_RATION, 0.5f, 0.25f)));
        TEST_CHECK(inventory_table_add(&population.inventory, judge_row, item_make(ITEM_TYPE_FUEL, 1.0f, 1.0f)));

        population.equipment.is_worn[equipment_table_find_row(&population.equipment, population.judge_id) * EQUIPMENT_SLOT_COUNT + EQUIPMENT_SLOT_HEAD] = 0;

        screen_update(&screen, &control, &menu, &population, width, height, true);

        TEST_CHECK(strcmp(screen.label.text[first + 1], "Head: Empty") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 2], "Inventory (2/4)") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 3], "1: Ration, amount 0.50, quality 0.25") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 4], "2: Fuel, amount 1.00, quality 1.00") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 5], "3: Empty") == 0);
    }

    menu.page = MENU_PAGE_SYSTEM;

    // Everything below works the quit button on the System page.
    TEST_CHECK_S32(MENU_BUTTON_TABLE[0].page, MENU_PAGE_SYSTEM);
    TEST_CHECK(strcmp(MENU_BUTTON_TABLE[0].text, "Quit") == 0);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[0].action, MENU_ACTION_QUIT);

    platform.window_width = (s32)width;
    platform.window_height = (s32)height;

    {
        const MenuRect rect = menu_get_button_rect(0, width, height);
        const MenuLayout layout = menu_get_layout(width, height);
        const f32 inside_x = rect.x + rect.width / 2.0f;
        const f32 inside_y = rect.y + rect.height / 2.0f;
        const f32 outside_x = rect.x + rect.width + 10.0f;

        TEST_CHECK(rect.x >= layout.page.x && rect.x + rect.width <= layout.page.x + layout.page.width);
        TEST_CHECK(rect.y >= layout.page.y && rect.y + rect.height <= layout.page.y + layout.page.height);

        // Away from the button nothing is lit.
        platform.pointer_x = outside_x;
        platform.pointer_y = inside_y;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, TABLE_ROW_NONE);

        screen_update(&screen, &control, &menu, &population, width, height, true);
        Color idle_color = screen.panel.color[screen.panel.row_count - 1];

        // Over it, it lights up; held, it changes again; neither fires it.
        platform.pointer_x = inside_x;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, 0);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        screen_update(&screen, &control, &menu, &population, width, height, true);
        TEST_CHECK(screen.panel.color[screen.panel.row_count - 1].r != idle_color.r);

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.pressed_button, 0);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        // Moving off before releasing abandons the press.
        platform.pointer_x = outside_x;
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);
        TEST_CHECK_S32(menu.pressed_button, TABLE_ROW_NONE);

        // A press that began elsewhere does not fire it either.
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        platform.pointer_x = inside_x;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        // A whole click fires it, for that one frame.
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_QUIT);

        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        // On another page the same spot holds no button.
        test_presentation_press(&platform, BUTTON_TYPE_1);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, TABLE_ROW_NONE);
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        // Nor does it do anything with the menu closed.
        test_presentation_press(&platform, BUTTON_TYPE_3);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_TAB);
        menu_update(&menu, &platform);
        TEST_CHECK(!menu.is_open);
        TEST_CHECK_S32(menu.hover_button, TABLE_ROW_NONE);
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);
    }
}

// ----------------------------------------------------------------------------
// Function: test_presentation_screen
// Purpose:  Checks the heads-up display labels for camera positions on the
//           roof, inside the tower and outside the world.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_screen(void)
{
    static Screen screen;
    static Control control;
    static Population population;

    memset(&screen, 0, sizeof(screen));
    memset(&control, 0, sizeof(control));
    memset(&population, 0, sizeof(population));
    Menu menu;
    menu_init(&menu);

    control.position = vec3_make(128.0f, 116.0f, 98.6f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, true);

    TEST_CHECK_S32(screen.label.row_count, 4);
    TEST_CHECK(strcmp(screen.label.text[0], "Position 128.0 116.0 98.6") == 0);
    TEST_CHECK(strcmp(screen.label.text[1], "Cell 128 116 98") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector 4 3") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor R-6") == 0);
    TEST_CHECK_F32(screen.label.x[0], 20.0f, 0.0f);
    TEST_CHECK_F32(screen.label.y[0], 20.0f, 0.0f);
    TEST_CHECK_F32(screen.label.y[1], 42.0f, 0.0f);
    TEST_CHECK_F32(screen.label.y[2], 64.0f, 0.0f);
    TEST_CHECK_F32(screen.label.y[3], 86.0f, 0.0f);

    control.position = vec3_make(40.25f, 200.75f, 50.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, true);

    TEST_CHECK_S32(screen.label.row_count, 4);
    TEST_CHECK(strcmp(screen.label.text[0], "Position 40.2 200.8 50.0") == 0 || strcmp(screen.label.text[0], "Position 40.3 200.8 50.0") == 0);
    TEST_CHECK(strcmp(screen.label.text[1], "Cell 40 200 50") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector 1 6") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor T-3") == 0);

    // Outside the world the labels fall back to placeholders.
    control.position = vec3_make(-5.0f, 300.0f, -1.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, true);

    TEST_CHECK(strcmp(screen.label.text[1], "Cell - - -") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector - -") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor -") == 0);

    control.position = vec3_make(10.0f, 10.0f, 300.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, true);

    TEST_CHECK(strcmp(screen.label.text[1], "Cell - - -") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector 0 0") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor -") == 0);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_debug
// Purpose:  Checks the debug overlay built from the generated world: its
//           size, its two colors and that every line lies inside the world.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world.area, world.link and their indexes
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_debug(const World *world)
{
    static Debug debug;
    s32 red_count = 0;
    s32 cyan_count = 0;
    s32 outside_count = 0;
    s32 box_count = 0;

    memset(&debug, 0, sizeof(debug));

    debug_init(&debug, world);

    TEST_CHECK_S32(debug.line.row_count, 2 * TEST_DEBUG_LINE_COUNT);

    for (s32 row = 0; row < debug.line.row_count; ++row)
    {
        const DebugVertex *vertex = &debug.line.vertex[row];
        const int is_red = vertex->color[0] == 1.0f && vertex->color[1] == 0.0f && vertex->color[2] == 0.0f;
        const int is_cyan = vertex->color[0] == 0.0f && vertex->color[1] == 1.0f && vertex->color[2] == 1.0f;

        red_count += is_red;
        cyan_count += is_cyan;

        outside_count +=
            vertex->position[0] < 0.0f || vertex->position[0] > (f32)WORLD_SIZE_IN_CELLS ||
            vertex->position[1] < 0.0f || vertex->position[1] > (f32)WORLD_SIZE_IN_CELLS ||
            vertex->position[2] < 0.0f || vertex->position[2] > (f32)SECTOR_HEIGHT_IN_CELLS;
    }

    TEST_CHECK_S32(outside_count, 0);
    TEST_CHECK_S32(red_count + cyan_count, debug.line.row_count);

    // One box (twelve lines) per area and one per end of each link; every
    // area and link lies on a floor that the overlay shows.
    for (s32 floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        s32 row_count;

        area_floor_index_get_rows(&world->area_floor_index, &world->area, floor_number, &row_count);

        box_count += row_count;
    }

    TEST_CHECK_S32(red_count, 24 * box_count);
    TEST_CHECK_S32(cyan_count, 24 * 2 * world->link.row_count);

    // With no routes in progress, the frame's update leaves only the fixed lines.
    {
        static Population population;
        const s32 static_row_count = debug.line.row_count;

        memset(&population, 0, sizeof(population));

        debug_update(&debug, &population);

        TEST_CHECK_S32(debug.line.row_count, static_row_count);
    }

    debug_quit(&debug);

    TEST_CHECK(debug.line.vertex == NULL);
    TEST_CHECK_S32(debug.line.row_count, 0);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_mesh_block
// Purpose:  Checks sector meshing on a hand-built world with known faces:
//           a lone compass block, which shows a different face type in
//           every direction, and two adjacent blocks, which hide the faces
//           between them.
// Params:   none
// Returns:  nothing
// Reads:    BLOCK_FACE_TYPE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_mesh_block(void)
{
    static World world;
    const s32 sector_index = world_cell_coordinate_to_sector_index(70, 40);

    memset(&world, 0, sizeof(world));
    SectorQuadTable quad;
    memset(&quad, 0, sizeof(quad));
    VoxelVertexTable vertex;
    memset(&vertex, 0, sizeof(vertex));
    cell_table_init(&world.cell);

    // Sector (2, 1) starts at cell (64, 32).
    world_set_block(&world, 70, 40, 200, BLOCK_TYPE_COMPASS);
    world_set_block(&world, 64, 32, 0, BLOCK_TYPE_METAL1);
    world_set_block(&world, 65, 32, 0, BLOCK_TYPE_METAL1);
    world_calculate_direction_masks(&world);

    mesh_build_sector_quads(&world, sector_index, &quad);

    // Two blocks share one pair of faces: 2 * 6 - 2 visible, plus the six
    // faces of the compass. Rows are ordered by cell, then by direction.
    TEST_CHECK_S32(quad.row_count, 10 + 6);

    for (s32 row = 0; row < 6 && quad.row_count == 16; ++row)
    {
        const s32 compass_row = 10 + row;

        TEST_CHECK_S32(quad.local_x[compass_row], 6);
        TEST_CHECK_S32(quad.local_y[compass_row], 8);
        TEST_CHECK_S32(quad.local_z[compass_row], 200);
        TEST_CHECK_S32(quad.direction[compass_row], row);
        TEST_CHECK_S32(quad.face_type[compass_row], BLOCK_FACE_TYPE[BLOCK_TYPE_COMPASS][row]);
    }

    if (quad.row_count == 16)
    {
        // The first block shows every face but the east one.
        TEST_CHECK_S32(quad.direction[0], DIRECTION_WEST);
        TEST_CHECK_S32(quad.direction[4], DIRECTION_DOWN);
        TEST_CHECK_S32(quad.local_x[5], 1);
        TEST_CHECK_S32(quad.direction[5], DIRECTION_EAST);
    }

    mesh_build_sector_vertices(&quad, &vertex);

    TEST_CHECK_S32(vertex.row_count, 16 * SECTOR_VERTEX_COUNT_PER_QUAD);

    if (vertex.row_count == 16 * SECTOR_VERTEX_COUNT_PER_QUAD)
    {
        // The compass's east face: first corner at local (7, 8, 200).
        const VoxelVertex *east = &vertex.vertex[10 * SECTOR_VERTEX_COUNT_PER_QUAD];
        const u32 layer_plus_one = mesh_encode_face_texture_index(FACE_TYPE_DIRECTION_EAST);

        TEST_CHECK(east[0].vertex == (7u | (8u << 6) | (200u << 12)));
        TEST_CHECK(east[1].vertex == (7u | (9u << 6) | (200u << 12)));
        TEST_CHECK(east[2].vertex == (7u | (9u << 6) | (201u << 12)));
        TEST_CHECK(east[3].vertex == east[0].vertex);
        TEST_CHECK(east[4].vertex == east[2].vertex);
        TEST_CHECK(east[5].vertex == (7u | (8u << 6) | (201u << 12)));
        TEST_CHECK(east[0].face_type == (layer_plus_one | ((u32)DIRECTION_EAST << 8)));
    }

    // Face types before FACE_TYPE_NONE keep their index as texture layer;
    // the ones after it move down by one. The stored value is one-based.
    TEST_CHECK(mesh_encode_face_texture_index(FACE_TYPE_CARVED1) == 1u);
    TEST_CHECK(mesh_encode_face_texture_index((FaceType)(FACE_TYPE_NONE - 1)) == (u32)FACE_TYPE_NONE);
    TEST_CHECK(mesh_encode_face_texture_index((FaceType)(FACE_TYPE_NONE + 1)) == (u32)FACE_TYPE_NONE + 1u);
    TEST_CHECK(mesh_encode_face_texture_index((FaceType)(FACE_TYPE_COUNT - 1)) == (u32)FACE_TYPE_COUNT - 1u);

    // Every other sector is empty.
    mesh_build_sector_quads(&world, 0, &quad);
    mesh_build_sector_vertices(&quad, &vertex);

    TEST_CHECK_S32(quad.row_count, 0);
    TEST_CHECK_S32(vertex.row_count, 0);

    sector_quad_table_free(&quad);
    voxel_vertex_table_free(&vertex);
    world_quit(&world);

    TEST_CHECK(quad.local_x == NULL);
    TEST_CHECK(vertex.vertex == NULL);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_mesh_world
// Purpose:  Checks the sector meshes of the generated world: every vertex
//           decodes to a position inside its sector, a valid direction and
//           an existing texture layer, and the total matches the record.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    world.cell
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_mesh_world(const World *world)
{
    s32 total_vertex_count = 0;
    s32 invalid_count = 0;

    SectorQuadTable quad;
    memset(&quad, 0, sizeof(quad));
    VoxelVertexTable vertex;
    memset(&vertex, 0, sizeof(vertex));

    for (s32 sector_index = 0; sector_index < WORLD_AREA_IN_SECTORS; ++sector_index)
    {
        mesh_build_sector_quads(world, sector_index, &quad);
        mesh_build_sector_vertices(&quad, &vertex);

        TEST_CHECK_S32(vertex.row_count, quad.row_count * SECTOR_VERTEX_COUNT_PER_QUAD);

        for (s32 row = 0; row < vertex.row_count; ++row)
        {
            const u32 packed = vertex.vertex[row].vertex;
            const u32 face = vertex.vertex[row].face_type;
            const u32 x = packed & 63u;
            const u32 y = (packed >> 6) & 63u;
            const u32 direction = (face >> 8) & 7u;
            const u32 layer_plus_one = face & 255u;

            invalid_count +=
                x > SECTOR_SIZE_IN_CELLS ||
                y > SECTOR_SIZE_IN_CELLS ||
                (packed >> 20) != 0 ||
                direction >= DIRECTION_COUNT ||
                layer_plus_one < 1 ||
                layer_plus_one > FACE_TYPE_COUNT - 1 ||
                (face >> 11) != 0;
        }

        total_vertex_count += vertex.row_count;
    }

    TEST_CHECK_S32(invalid_count, 0);
    TEST_CHECK_S32(total_vertex_count, TEST_MESH_VERTEX_COUNT);

    sector_quad_table_free(&quad);
    voxel_vertex_table_free(&vertex);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_pixel_grid
// Purpose:  Checks that a model lies on the pixel grid of the blocks: its corners
//           and texture coordinates fall on whole pixels, its faces are axis
//           aligned, and every pixel of surface has exactly one texel, so that its
//           pixels render at the size of a block's.
// Params:   vertex       - the loaded model
//           texture_size - edge length of the model's texture, in texels
// Returns:  nothing
// Reads:    vertex
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_pixel_grid(const ModelVertexTable *vertex,
                             const s32 texture_size)
{
    const f32 pixels_per_cell = (f32)CELL_SIZE_IN_PIXELS;
    const f32 texels = (f32)texture_size;

    for (s32 row = 0; row < vertex->row_count; ++row)
    {
        const ModelVertex *corner = &vertex->vertex[row];

        for (s32 axis = 0; axis < 3; ++axis)
        {
            const f32 pixels = corner->position[axis] * pixels_per_cell;

            TEST_CHECK_F32(pixels, f32_floor(pixels + 0.5f), 1e-3f);
            TEST_CHECK(corner->normal[axis] == 0.0f || f32_abs(corner->normal[axis]) == 1.0f);
        }

        for (s32 axis = 0; axis < 2; ++axis)
        {
            const f32 pixels = corner->uv[axis] * texels;

            TEST_CHECK_F32(pixels, f32_floor(pixels + 0.5f), 1e-3f);
        }

        if (row % 3 == 2)
        {
            const ModelVertex *a = &vertex->vertex[row - 2];
            const ModelVertex *b = &vertex->vertex[row - 1];
            const f32 e0[3] = { (b->position[0] - a->position[0]) * pixels_per_cell, (b->position[1] - a->position[1]) * pixels_per_cell, (b->position[2] - a->position[2]) * pixels_per_cell };
            const f32 e1[3] = { (corner->position[0] - a->position[0]) * pixels_per_cell, (corner->position[1] - a->position[1]) * pixels_per_cell, (corner->position[2] - a->position[2]) * pixels_per_cell };
            const f32 cross_x = e0[1] * e1[2] - e0[2] * e1[1];
            const f32 cross_y = e0[2] * e1[0] - e0[0] * e1[2];
            const f32 cross_z = e0[0] * e1[1] - e0[1] * e1[0];
            const f32 surface = f32_abs(cross_x) + f32_abs(cross_y) + f32_abs(cross_z);
            const f32 texture = f32_abs(
                ((b->uv[0] - a->uv[0]) * (corner->uv[1] - a->uv[1]) - (b->uv[1] - a->uv[1]) * (corner->uv[0] - a->uv[0])) * texels * texels
            );

            TEST_CHECK_F32(texture, surface, 1e-2f);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: test_presentation_model
// Purpose:  Checks the model loader on a small file written by the test
//           and on the actor model shipped with the game.
// Params:   none
// Returns:  nothing
// Reads:    the asset directory; writes and removes a scratch file in the
//           working directory
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_model(void)
{
    static const char scratch_path[] = "lastditch_test_model.obj";

    static const char scratch_text[] =
        "# comment\n"
        "o Triangle\n"
        "v 0.0 0.0 0.0\n"
        "v 1.0 0.0 0.5\n"
        "v 0.0 2.0 -1.5\r\n"
        "vn 0.0 0.0 1.0\n"
        "vt 0.25 0.75\n"
        "vt 1.0 0.0\n"
        "s 0\n"
        "f 1/1/1 2/2/1 3/1/1\n"
        "f 3/2/1 2/1/1 1/1/1\n"
        "f 1/1/1 2/2/1 9/1/1\n"
        "f 1 2 3\n"
        "v 5.0 5.0";

    ModelVertexTable vertex;
    memset(&vertex, 0, sizeof(vertex));

    TEST_CHECK(!mesh_load_model("no_such_directory/no_such_model.obj", &vertex));
    TEST_CHECK_S32(vertex.row_count, 0);

    FILE *file = fopen(scratch_path, "wb");

    TEST_CHECK(file != NULL);

    if (file != NULL)
    {
        fwrite(scratch_text, 1, sizeof(scratch_text) - 1, file);
        fclose(file);

        TEST_CHECK(mesh_load_model(scratch_path, &vertex));

        // Two complete faces; the face with an undefined position, the face
        // without texture coordinates and the incomplete vertex are skipped.
        TEST_CHECK_S32(vertex.row_count, 6);

        if (vertex.row_count == 6)
        {
            TEST_CHECK_F32(vertex.vertex[0].position[0], 0.0f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[1].position[0], 1.0f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[1].position[2], 0.5f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[2].position[1], 2.0f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[2].position[2], -1.5f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[0].normal[2], 1.0f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[0].uv[0], 0.25f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[0].uv[1], 0.75f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[1].uv[0], 1.0f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[3].position[1], 2.0f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[3].uv[0], 1.0f, 0.0f);
            TEST_CHECK_F32(vertex.vertex[5].position[0], 0.0f, 0.0f);
        }

        remove(scratch_path);
    }

    char path[TEST_PATH_SIZE];
    SDL_snprintf(path, sizeof(path), "%smodel/actor.obj", test_get_asset_directory());

    TEST_CHECK(mesh_load_model(path, &vertex));
    TEST_CHECK_S32(vertex.row_count, TEST_MODEL_VERTEX_COUNT);

    test_presentation_pixel_grid(&vertex, ACTOR_TEXTURE_SIZE);

    // What is worn stands a whole number of pixels above the actor's center, and
    // shares its center and heading, so their pixels line up.
    {
        for (s32 slot = 0; slot < EQUIPMENT_SLOT_COUNT; ++slot)
        {
            const f32 pixels = EQUIPMENT_SLOT_HEIGHT[slot] * (f32)CELL_SIZE_IN_PIXELS;

            TEST_CHECK_F32(pixels, f32_floor(pixels), 0.0f);
        }
    }

    // The actor model fits inside the actors' colliders, give or take.
    for (s32 row = 0; row < vertex.row_count; ++row)
    {
        const ModelVertex *model_vertex = &vertex.vertex[row];
        const f32 normal_length_squared =
            model_vertex->normal[0] * model_vertex->normal[0] +
            model_vertex->normal[1] * model_vertex->normal[1] +
            model_vertex->normal[2] * model_vertex->normal[2];

        TEST_CHECK(f32_abs(model_vertex->position[0]) <= 1.0f);
        TEST_CHECK(f32_abs(model_vertex->position[1]) <= 1.0f);
        TEST_CHECK(f32_abs(model_vertex->position[2]) <= 1.0f);
        TEST_CHECK_F32(normal_length_squared, 1.0f, 1e-2f);
        TEST_CHECK(model_vertex->uv[0] >= 0.0f && model_vertex->uv[0] <= 1.0f);
        TEST_CHECK(model_vertex->uv[1] >= 0.0f && model_vertex->uv[1] <= 1.0f);
    }

    // One cell of ladder: it fills its cell's height exactly, so that cells stacked
    // up the column join, stays inside the cell and faces outward.
    {
        f32 signed_volume = 0.0f;
        f32 lowest = f32_infinity();
        f32 highest = -f32_infinity();

        SDL_snprintf(path, sizeof(path), "%smodel/ladder.obj", test_get_asset_directory());

        TEST_CHECK(mesh_load_model(path, &vertex));
        TEST_CHECK(vertex.row_count > 0);
        TEST_CHECK_S32(vertex.row_count % 3, 0);

        for (s32 row = 0; row < vertex.row_count; ++row)
        {
            const f32 *position = vertex.vertex[row].position;

            TEST_CHECK(f32_abs(position[0]) <= 0.5f);
            TEST_CHECK(f32_abs(position[1]) <= 0.5f);

            lowest = f32_min(lowest, position[2]);
            highest = f32_max(highest, position[2]);

            if (row % 3 == 2)
            {
                const f32 *a = vertex.vertex[row - 2].position;
                const f32 *b = vertex.vertex[row - 1].position;
                const f32 *c = position;

                signed_volume +=
                    a[0] * (b[1] * c[2] - b[2] * c[1]) -
                    a[1] * (b[0] * c[2] - b[2] * c[0]) +
                    a[2] * (b[0] * c[1] - b[1] * c[0]);
            }
        }

        TEST_CHECK_F32(lowest, 0.0f, 1e-4f);
        TEST_CHECK_F32(highest, 1.0f, 1e-4f);
        TEST_CHECK(signed_volume > 0.0f);

        test_presentation_pixel_grid(&vertex, LADDER_TEXTURE_SIZE);

        // The ship lies on the same grid of pixels, whole cells of them.
        SDL_snprintf(path, sizeof(path), "%smodel/ship.obj", test_get_asset_directory());

        TEST_CHECK(mesh_load_model(path, &vertex));
        TEST_CHECK(vertex.row_count > 0);

        test_presentation_pixel_grid(&vertex, SHIP_TEXTURE_SIZE);

        // The ship is hollow: it has a deck to stand on, one cell above its bottom, and
        // nothing stands in the doorway or in the hold that the trader walks through.
        // The trader's path runs down the middle of the ship along its X axis.
        s32 deck_vertex_count = 0;
        s32 in_the_way_count = 0;

        for (s32 row = 0; row < vertex.row_count; ++row)
        {
            const f32 x = vertex.vertex[row].position[0];
            const f32 y = vertex.vertex[row].position[1];
            const f32 z = vertex.vertex[row].position[2];

            deck_vertex_count += z == 1.0f && vertex.vertex[row].normal[2] > 0.5f && x >= -2.0f && x <= 2.0f;

            in_the_way_count += x > -4.0f && x < 2.0f && y > -1.0f && y < 1.0f && z > 1.0f && z < 3.0f;
        }

        TEST_CHECK(deck_vertex_count > 0);
        TEST_CHECK_S32(in_the_way_count, 0);
    }

    // Each item has a model of its own. It stands on the ground, faces outward, as
    // culling requires, and is small enough to pass for something carried, or to
    // sit on the body if it is equipment.
    {
        // The renderer stops the game over a missing or misshapen texture: it must
        // be a PNG of the size of the item texture array.
        for (s32 layer = 0; layer < ITEM_TEXTURE_LAYER_COUNT; ++layer)
        {
            SDL_snprintf(path, sizeof(path), "%stextures/item/%s.png", test_get_asset_directory(), ITEM_TEXTURE_NAME[layer]);

            {
                FILE *texture = fopen(path, "rb");
                unsigned char header[24];

                TEST_CHECK(texture != NULL);

                if (texture != NULL)
                {
                    TEST_CHECK(fread(header, 1, sizeof(header), texture) == sizeof(header));
                    TEST_CHECK(memcmp(header, "\x89PNG", 4) == 0);
                    TEST_CHECK_S32((header[16] << 24) | (header[17] << 16) | (header[18] << 8) | header[19], ITEM_TEXTURE_SIZE);
                    TEST_CHECK_S32((header[20] << 24) | (header[21] << 16) | (header[22] << 8) | header[23], ITEM_TEXTURE_SIZE);

                    fclose(texture);
                }
            }
        }

        for (s32 item_type = 0; item_type < ITEM_TYPE_COUNT; ++item_type)
        {
            const int is_equipment = ITEM_CATEGORY[item_type] == ITEM_CATEGORY_EQUIPMENT;
            const f32 radius_max = is_equipment ? EQUIPMENT_FOOTPRINT_RADIUS : ITEM_FOOTPRINT_RADIUS;
            const f32 height_max = is_equipment ? EQUIPMENT_MODEL_HEIGHT_MAX : ITEM_MODEL_HEIGHT_MAX;
            f32 signed_volume = 0.0f;
            f32 lowest = f32_infinity();

            SDL_snprintf(path, sizeof(path), "%smodel/%s.obj", test_get_asset_directory(), ITEM_TYPE_NAME[item_type]);

            TEST_CHECK(mesh_load_model(path, &vertex));
            TEST_CHECK(vertex.row_count > 0);
            TEST_CHECK_S32(vertex.row_count % 3, 0);

            test_presentation_pixel_grid(&vertex, ITEM_TEXTURE_SIZE);

            for (s32 row = 0; row < vertex.row_count; ++row)
            {
                const f32 *position = vertex.vertex[row].position;

                TEST_CHECK(f32_abs(position[0]) <= radius_max);
                TEST_CHECK(f32_abs(position[1]) <= radius_max);
                TEST_CHECK(position[2] >= 0.0f && position[2] <= height_max);

                if (position[2] < lowest)
                {
                    lowest = position[2];
                }

                if (row % 3 == 2)
                {
                    const f32 *a = vertex.vertex[row - 2].position;
                    const f32 *b = vertex.vertex[row - 1].position;
                    const f32 *c = position;

                    signed_volume +=
                        a[0] * (b[1] * c[2] - b[2] * c[1]) -
                        a[1] * (b[0] * c[2] - b[2] * c[0]) +
                        a[2] * (b[0] * c[1] - b[1] * c[0]);
                }
            }

            TEST_CHECK_F32(lowest, 0.0f, 1e-4f);
            TEST_CHECK(signed_volume > 0.0f);
        }
    }

    model_vertex_table_free(&vertex);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_debug_toggle
// Purpose:  Checks the ~ key: it is bound, one press changes whether the debug
//           text and lines are shown however long it is held, they start hidden,
//           and hiding the text leaves the menu as it was.
// Params:   none
// Returns:  nothing
// Reads:    PLATFORM_KEY_BINDING_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_debug_toggle(void)
{
    static Platform platform;
    static Screen screen;
    static Control control;
    static Menu menu;
    static Population population;
    s32 bound_count = 0;

    memset(&platform, 0, sizeof(platform));
    memset(&screen, 0, sizeof(screen));
    memset(&control, 0, sizeof(control));
    memset(&population, 0, sizeof(population));
    Debug debug;
    memset(&debug, 0, sizeof(debug));

    for (s32 row = 0; row < PLATFORM_KEY_BINDING_COUNT; ++row)
    {
        bound_count += PLATFORM_KEY_BINDING_TABLE[row].scancode == SDL_SCANCODE_GRAVE && PLATFORM_KEY_BINDING_TABLE[row].button == BUTTON_TYPE_GRAVE;
    }

    TEST_CHECK_S32(bound_count, 1);

    debug_init(&debug, test_get_world());

    TEST_CHECK(!debug.is_visible);
    TEST_CHECK(debug.line.row_count > 0);

    debug_update_visibility(&debug, &platform);
    TEST_CHECK(!debug.is_visible);

    // A press shows them; holding the key does not hide them again.
    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_visibility(&debug, &platform);
    TEST_CHECK(debug.is_visible);

    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_visibility(&debug, &platform);
    TEST_CHECK(debug.is_visible);

    // Letting go changes nothing; the next press hides them.
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    debug_update_visibility(&debug, &platform);
    TEST_CHECK(debug.is_visible);

    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_visibility(&debug, &platform);
    TEST_CHECK(!debug.is_visible);

    // Other keys leave them alone.
    test_presentation_press(&platform, BUTTON_TYPE_F);
    debug_update_visibility(&debug, &platform);
    TEST_CHECK(!debug.is_visible);

    debug_quit(&debug);

    // The text follows the flag, and the menu shows whatever the flag says.
    menu_init(&menu);
    control.position = vec3_make(1.0f, 2.0f, 3.0f);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, false);
    TEST_CHECK_S32(screen.label.row_count, 0);
    TEST_CHECK_S32(screen.panel.row_count, 0);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, true);
    TEST_CHECK(screen.label.row_count > 0);

    menu.is_open = true;
    menu.page = MENU_PAGE_SYSTEM;

    {
        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, false);
        s32 hidden_labels = screen.label.row_count;

        TEST_CHECK(hidden_labels > 0);

        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, true);
        TEST_CHECK_S32(screen.label.row_count, hidden_labels);
    }
}

// Documented in tests/test.h.
void
test_presentation_run(void)
{
    const World *world = test_get_world();

    test_presentation_screen();
    test_presentation_menu();
    test_presentation_debug_toggle();
    test_presentation_block_mesh();
    test_presentation_debug(world);
    test_presentation_mesh_block();
    test_presentation_mesh_world(world);
    test_presentation_model();
}

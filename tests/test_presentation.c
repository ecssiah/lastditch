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
#include "app/interact.h"
#include "app/mesh.h"
#include "app/menu.h"
#include "app/rule.h"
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

    screen_update(&screen, &control, &menu, &population, width, height, NULL);
    TEST_CHECK_S32(screen.panel.row_count, 0);
    TEST_CHECK_S32(screen.label.row_count, 0);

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

            screen_update(&screen, &control, &menu, &population, width, height, NULL);
            TEST_CHECK_S32(screen.panel.row_count, 2 + MENU_PAGE_COUNT + button_count);
            TEST_CHECK_S32(
                screen.label.row_count,
                MENU_PAGE_COUNT + 2 + button_count +
                (page == MENU_PAGE_RULE ? 1 + 1 + SPECIALIZATION_COUNT + 4 : 0) +
                (page == MENU_PAGE_JUDGE ? 2 + EQUIPMENT_SLOT_COUNT + INVENTORY_CAPACITY : 0)
            );
        }

        // The menu reports nothing of another nation, nor how the judge's own agents
        // are doing: the player learns those in the world.
        {
            const NationType nation = rule_get_judge_nation(&population);

            for (s32 row = 0; row < screen.label.row_count; ++row)
            {
                for (s32 other = 0; other < NATION_TYPE_COUNT; ++other)
                {
                    if (other != (s32)nation)
                    {
                        TEST_CHECK(SDL_strcasestr(screen.label.text[row], NATION_TYPE_NAME[other]) == NULL);
                    }
                }

                TEST_CHECK(SDL_strcasestr(screen.label.text[row], "food") == NULL);
                TEST_CHECK(SDL_strcasestr(screen.label.text[row], "rest ") == NULL);
            }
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

    screen_update(&screen, &control, &menu, &population, width, height, NULL);
    TEST_CHECK_S32(screen.panel.row_count, 0);
    TEST_CHECK_S32(screen.label.row_count, 0);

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
    screen_update(&screen, &control, &menu, &population, width, height, NULL);
    TEST_CHECK(strcmp(screen.label.text[MENU_PAGE_COUNT + 2], "Current rule: Rest") == 0);

    // Messages sit at the bottom right whatever else is on screen, newest lowest, after
    // everything else.
    {
        const s32 labels_before = (screen_update(&screen, &control, &menu, &population, width, height, NULL), screen.label.row_count);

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

        screen_update(&screen, &control, &menu, &population, width, height, NULL);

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
        screen_update(&screen, &control, &menu, &population, width, height, NULL);

        TEST_CHECK(strcmp(screen.label.text[first], "Equipment") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 1], "Head: Judge's Crown") == 0);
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

        screen_update(&screen, &control, &menu, &population, width, height, NULL);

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

        screen_update(&screen, &control, &menu, &population, width, height, NULL);
        Color idle_color = screen.panel.color[screen.panel.row_count - 1];

        // Over it, it lights up; held, it changes again; neither fires it.
        platform.pointer_x = inside_x;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, 0);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        screen_update(&screen, &control, &menu, &population, width, height, NULL);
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
    static Debug debug;

    memset(&screen, 0, sizeof(screen));
    memset(&debug, 0, sizeof(debug));

    // In debug mode with the info option on; the command line, one line while
    // nothing has been answered, follows the info.
    debug.is_visible = true;
    debug.option[DEBUG_OPTION_INFO] = true;
    memset(&control, 0, sizeof(control));
    memset(&population, 0, sizeof(population));
    Menu menu;
    menu_init(&menu);

    control.position = vec3_make(128.0f, 116.0f, 98.6f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);

    TEST_CHECK_S32(screen.label.row_count, 4 + 1);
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
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);

    TEST_CHECK_S32(screen.label.row_count, 4 + 1);
    TEST_CHECK(strcmp(screen.label.text[0], "Position 40.2 200.8 50.0") == 0 || strcmp(screen.label.text[0], "Position 40.3 200.8 50.0") == 0);
    TEST_CHECK(strcmp(screen.label.text[1], "Cell 40 200 50") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector 1 6") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor T-3") == 0);

    // Outside the world the labels fall back to placeholders.
    control.position = vec3_make(-5.0f, 300.0f, -1.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);

    TEST_CHECK(strcmp(screen.label.text[1], "Cell - - -") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector - -") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor -") == 0);

    control.position = vec3_make(10.0f, 10.0f, 300.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);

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
// Function: test_presentation_debug_type
// Purpose:  Advances a fake platform by one frame with one button held and some
//           text typed.
// Params:   platform        - platform state to advance
//           button          - button held this frame, or BUTTON_TYPE_NONE
//           text            - text typed this frame
//           backspace_count - times Backspace went down this frame
// Returns:  nothing
// Reads:    arguments only
// Writes:   platform: buttons, text, text_backspace_count
// ----------------------------------------------------------------------------
static void
test_presentation_debug_type(Platform *platform,
                             const ButtonType button,
                             const char *text,
                             const s32 backspace_count)
{
    test_presentation_press(platform, button);

    SDL_strlcpy(platform->text, text, PLATFORM_TEXT_CAPACITY);
    platform->text_backspace_count = backspace_count;
}

// ----------------------------------------------------------------------------
// Function: test_presentation_debug_toggle
// Purpose:  Checks debug mode: the ~ key is bound and one press enters or leaves
//           it however long it is held; it starts left with the options as
//           DEBUG_OPTION_TABLE says, which act only in it; Enter starts typing a
//           command, which takes text and backspaces without ~ or `, runs on Enter
//           and is dropped on Escape or on leaving debug mode; and the screen shows
//           the command line in debug mode and the info only with its option on.
// Params:   none
// Returns:  nothing
// Reads:    PLATFORM_KEY_BINDING_TABLE, DEBUG_OPTION_TABLE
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
        bound_count += PLATFORM_KEY_BINDING_TABLE[row].scancode == SDL_SCANCODE_RETURN && PLATFORM_KEY_BINDING_TABLE[row].button == BUTTON_TYPE_RETURN;
    }

    TEST_CHECK_S32(bound_count, 2);

    debug_init(&debug, test_get_world());

    TEST_CHECK(!debug.is_visible);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(debug.line.row_count > 0);

    for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
    {
        TEST_CHECK_S32(debug.option[option], DEBUG_OPTION_TABLE[option].is_on_at_start);

        // Out of debug mode no option acts, whatever its setting.
        TEST_CHECK(!debug_option_is_active(&debug, (DebugOption)option));
    }

    // The free camera is off at the start: entering debug mode keeps the judge.
    TEST_CHECK(!debug.option[DEBUG_OPTION_FLYING]);

    // Out of debug mode Enter does nothing.
    test_presentation_press(&platform, BUTTON_TYPE_RETURN);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_typing);

    // A press enters debug mode; holding the key does not leave it again.
    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(debug.is_visible);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(debug_option_is_active(&debug, DEBUG_OPTION_INFO));
    TEST_CHECK(!debug_option_is_active(&debug, DEBUG_OPTION_FLYING));

    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(debug.is_visible);

    // Other keys leave it alone.
    test_presentation_press(&platform, BUTTON_TYPE_E);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(debug.is_visible);

    // Enter starts typing; text and backspaces build the command, leaving out the
    // key of debug mode; Enter runs it.
    test_presentation_press(&platform, BUTTON_TYPE_RETURN);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(debug.is_typing);
    TEST_CHECK(strcmp(debug.command, "") == 0);

    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "set fly`~x", 0);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(strcmp(debug.command, "set flyx") == 0);

    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "ing 1", 1);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(strcmp(debug.command, "set flying 1") == 0);
    TEST_CHECK(!debug.option[DEBUG_OPTION_FLYING]);

    test_presentation_debug_type(&platform, BUTTON_TYPE_RETURN, "", 0);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(strcmp(debug.command, "") == 0);
    TEST_CHECK(strcmp(debug.reply, "flying 1") == 0);
    TEST_CHECK(debug_option_is_active(&debug, DEBUG_OPTION_FLYING));

    // Backspacing past the start leaves the command empty.
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_RETURN);
    debug_update_input(&debug, &platform, true);
    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "ab", 0);
    debug_update_input(&debug, &platform, true);
    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "", 5);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(strcmp(debug.command, "") == 0);

    // Escape drops the command without running it.
    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "set flying 0", 0);
    debug_update_input(&debug, &platform, true);
    test_presentation_debug_type(&platform, BUTTON_TYPE_ESCAPE, "", 0);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(debug.option[DEBUG_OPTION_FLYING]);

    // Leaving debug mode while typing drops the command; the options keep their
    // settings but stop acting, and act again on coming back.
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_RETURN);
    debug_update_input(&debug, &platform, true);
    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "set info 0", 0);
    debug_update_input(&debug, &platform, true);
    test_presentation_debug_type(&platform, BUTTON_TYPE_GRAVE, "", 0);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_visible);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(strcmp(debug.command, "") == 0);
    TEST_CHECK(debug.option[DEBUG_OPTION_INFO]);
    TEST_CHECK(debug.option[DEBUG_OPTION_FLYING]);
    TEST_CHECK(!debug_option_is_active(&debug, DEBUG_OPTION_FLYING));

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(debug_option_is_active(&debug, DEBUG_OPTION_FLYING));

    // The commands and their answers.
    debug_run_command(&debug, "  SET   Flying   0 ");
    TEST_CHECK(strcmp(debug.reply, "flying 0") == 0);
    TEST_CHECK(!debug.option[DEBUG_OPTION_FLYING]);

    debug_run_command(&debug, "set routes 0");
    TEST_CHECK(!debug.option[DEBUG_OPTION_ROUTES]);

    debug_run_command(&debug, "list");
    TEST_CHECK(strcmp(debug.reply, "flying 0  areas 1  routes 0  info 1") == 0);

    debug_run_command(&debug, "set speed 1");
    TEST_CHECK(strcmp(debug.reply, "Unknown option: speed") == 0);

    debug_run_command(&debug, "set areas 2");
    TEST_CHECK(strcmp(debug.reply, "Use 0 or 1: set areas 1") == 0);
    TEST_CHECK(debug.option[DEBUG_OPTION_AREAS]);

    debug_run_command(&debug, "set areas");
    TEST_CHECK(strcmp(debug.reply, "Usage: set <option> 0|1") == 0);

    debug_run_command(&debug, "set areas 0 now");
    TEST_CHECK(strcmp(debug.reply, "Usage: set <option> 0|1") == 0);

    debug_run_command(&debug, "fly");
    TEST_CHECK(strcmp(debug.reply, "Unknown command: fly") == 0);

    debug_run_command(&debug, "help");
    TEST_CHECK(strcmp(debug.reply, "Commands: set <option> 0|1, list, help") == 0);

    // An empty command leaves the last answer.
    debug_run_command(&debug, "   ");
    TEST_CHECK(strcmp(debug.reply, "Commands: set <option> 0|1, list, help") == 0);

    // The lines of the areas are drawn only with their option on.
    TEST_CHECK_S32(debug_get_first_line_row(&debug), 0);

    debug_run_command(&debug, "set areas 0");
    TEST_CHECK_S32(debug_get_first_line_row(&debug), debug.static_row_count);

    debug_run_command(&debug, "set areas 1");

    // The routes are drawn only with their option on.
    debug_run_command(&debug, "set routes 0");
    debug_update(&debug, &population);
    TEST_CHECK_S32(debug.line.row_count, debug.static_row_count);

    // The screen: in debug mode a panel with the last answer above how to start
    // typing, after the info; the info goes with its option; and nothing of debug
    // mode out of it.
    menu_init(&menu);
    control.position = vec3_make(1.0f, 2.0f, 3.0f);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);
    TEST_CHECK_S32(screen.panel.row_count, 1);
    TEST_CHECK_S32(screen.label.row_count, 4 + 2);
    TEST_CHECK(strcmp(screen.label.text[4], debug.reply) == 0);
    TEST_CHECK(strncmp(screen.label.text[5], "Enter", 5) == 0);
    TEST_CHECK(screen.panel.x[0] >= 0.0f && screen.panel.x[0] + screen.panel.width[0] <= 1000.0f);
    TEST_CHECK(screen.panel.y[0] >= 0.0f && screen.panel.y[0] + screen.panel.height[0] <= 800.0f);

    debug.is_typing = true;
    SDL_strlcpy(debug.command, "set info", sizeof(debug.command));
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);
    TEST_CHECK(strcmp(screen.label.text[5], "> set info_") == 0);
    debug.is_typing = false;

    debug_run_command(&debug, "set info 0");
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);
    TEST_CHECK_S32(screen.label.row_count, 2);

    // With the menu open the command line is hidden, and Enter does not start a
    // command, but one already being typed stays shown.
    menu.is_open = true;
    menu.page = MENU_PAGE_SYSTEM;

    {
        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL);
        const s32 menu_labels = screen.label.row_count;
        const s32 menu_panels = screen.panel.row_count;

        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);
        TEST_CHECK_S32(screen.label.row_count, menu_labels);
        TEST_CHECK_S32(screen.panel.row_count, menu_panels);

        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        test_presentation_press(&platform, BUTTON_TYPE_RETURN);
        debug_update_input(&debug, &platform, false);
        TEST_CHECK(!debug.is_typing);

        debug.is_typing = true;
        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);
        TEST_CHECK_S32(screen.label.row_count, menu_labels + 2);
        debug.is_typing = false;
    }

    menu.is_open = false;
    debug_run_command(&debug, "set info 1");
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_visible);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug);
    TEST_CHECK_S32(screen.label.row_count, 0);
    TEST_CHECK_S32(screen.panel.row_count, 0);

    debug_quit(&debug);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_interact_needs
// Purpose:  Checks what an agent says of its needs: that it is well while every
//           need is high, else its lowest need, worse the lower it is, with ties
//           going to the need named first.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_interact_needs(void)
{
    TEST_CHECK(strcmp(interact_describe_needs(1.0f, 1.0f, 1.0f), "I'm well, judge, and nothing troubles me.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(NEED_CONSUME_BELOW, 0.9f, 0.9f), "I'm well, judge, and nothing troubles me.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.5f, 0.9f, 0.9f), "I could do with a ration soon.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.9f, 0.2f, 0.5f), "I'm thirsty, judge, and I need water.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.5f, 0.5f, 0.05f), "I can hardly stand and need rest now.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.3f, 0.3f, 0.3f), "I'm hungry, judge, and I need a ration.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.9f, 0.0f, 0.9f), "I'm parched and won't last without water.") == 0);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_interact_place
// Purpose:  Puts an actor a distance straight along where the camera looks, level
//           with the camera, and every other agent far out of reach.
// Params:   population - population database
//           control    - the camera
//           row        - row of the actor to place
//           distance   - how far ahead to put it
// Returns:  nothing
// Reads:    control.position, control.orientation
// Writes:   actor.position
// ----------------------------------------------------------------------------
static void
test_presentation_interact_place(Population *population,
                                 const Control *control,
                                 const s32 row,
                                 const f32 distance)
{
    ActorTable *actor = &population->actor;
    const Vec3 forward = quaternion_get_forward(control->orientation);
    const Vec3 position = vec3_add(control->position, vec3_scale(distance, forward));

    for (s32 other = 0; other < actor->row_count; ++other)
    {
        if (actor->actor_type[other] == ACTOR_TYPE_AGENT)
        {
            actor->position[AXIS_Z][other] = control->position.z + 50.0f;
        }
    }

    actor->position[AXIS_X][row] = position.x;
    actor->position[AXIS_Y][row] = position.y;
    actor->position[AXIS_Z][row] = position.z;
}

// ----------------------------------------------------------------------------
// Function: test_presentation_interact
// Purpose:  Checks talking to agents: the interact key opens the dialog with what
//           the agent ahead says and the screen shows it; the key again closes it,
//           and so does walking off; nobody behind the judge, behind a wall or out
//           of reach answers; an agent of another nation refuses; and nothing
//           happens with the free camera or while the menu is open.
// Params:   world - the generated world
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_interact(const World *world)
{
    static Population population;
    static Platform platform;
    static Control control;
    static Screen screen;
    Menu menu;

    memset(&population, 0, sizeof(population));
    memset(&platform, 0, sizeof(platform));
    memset(&control, 0, sizeof(control));
    memset(&screen, 0, sizeof(screen));
    menu_init(&menu);
    population_init(&population);

    ActorTable *actor = &population.actor;
    NeedTable *need = &population.need;
    const s32 judge_row = actor_table_find_row(actor, population.judge_id);
    const NationType nation = actor->nation_type[judge_row];
    s32 friend_row = TABLE_ROW_NONE;
    s32 stranger_row = TABLE_ROW_NONE;

    for (s32 row = 0; row < actor->row_count; ++row)
    {
        if (actor->actor_type[row] == ACTOR_TYPE_AGENT)
        {
            if (actor->nation_type[row] == nation && friend_row == TABLE_ROW_NONE)
            {
                friend_row = row;
            }

            if (actor->nation_type[row] != nation && stranger_row == TABLE_ROW_NONE)
            {
                stranger_row = row;
            }
        }
    }

    TEST_CHECK(friend_row != TABLE_ROW_NONE && stranger_row != TABLE_ROW_NONE);

    // The judge's eyes, a little above its center, looking out level.
    control.actor_id = population.judge_id;
    control.position = vec3_add(actor_table_get_position(actor, judge_row), vec3_make(0.0f, 0.0f, 0.7f));
    control.orientation = quaternion_from_euler_degrees(0.0f, 0.0f, 0.0f);

    const s32 need_row = need_table_find_row(need, actor->actor_id[friend_row]);
    need->food[need_row] = 0.9f;
    need->water[need_row] = 0.2f;
    need->energy[need_row] = 0.8f;

    // Nobody near: the key does nothing.
    test_presentation_interact_place(&population, &control, friend_row, INTERACT_RANGE + 1.0f);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    // An agent right ahead answers with what it needs most.
    test_presentation_interact_place(&population, &control, friend_row, 1.5f);
    TEST_CHECK_S32(interact_find_target(world, &population, control.position, quaternion_get_forward(control.orientation)), friend_row);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);
    TEST_CHECK_S32(population.dialog.speaker_id, actor->actor_id[friend_row]);
    TEST_CHECK(strcmp(population.dialog.text, "I'm thirsty, judge, and I need water.") == 0);
    TEST_CHECK(SDL_strcasestr(population.dialog.speaker, NATION_TYPE_NAME[nation]) == population.dialog.speaker);
    TEST_CHECK(population.dialog.speaker[0] >= 'A' && population.dialog.speaker[0] <= 'Z');

    // What it said stays as it was said, however it fares after.
    need->water[need_row] = 1.0f;
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(strcmp(population.dialog.text, "I'm thirsty, judge, and I need water.") == 0);

    // The screen shows the speaker and the line on one panel, and the menu hides it.
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL);
    TEST_CHECK_S32(screen.panel.row_count, 1);
    TEST_CHECK_S32(screen.label.row_count, 2);
    TEST_CHECK(strcmp(screen.label.text[0], population.dialog.speaker) == 0);
    TEST_CHECK(strcmp(screen.label.text[1], population.dialog.text) == 0);
    TEST_CHECK(screen.panel.x[0] >= 0.0f && screen.panel.x[0] + screen.panel.width[0] <= 1000.0f);
    TEST_CHECK(screen.panel.y[0] >= 0.0f && screen.panel.y[0] + screen.panel.height[0] <= 800.0f);

    screen_update(&screen, &control, &menu, &population, 300.0f, 800.0f, NULL);
    TEST_CHECK(screen.panel.x[0] >= 0.0f && screen.panel.x[0] + screen.panel.width[0] <= 300.0f);

    menu.is_open = true;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL);

    for (s32 row = 0; row < screen.label.row_count; ++row)
    {
        TEST_CHECK(strcmp(screen.label.text[row], population.dialog.text) != 0);
    }

    menu.is_open = false;

    // The key again ends the conversation.
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    // Walking off ends it too, but not before the speaker is out of earshot.
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);
    TEST_CHECK(strcmp(population.dialog.text, "I'm well, judge, and nothing troubles me.") == 0);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_interact_place(&population, &control, friend_row, INTERACT_CLOSE_RANGE - 0.5f);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);

    test_presentation_interact_place(&population, &control, friend_row, INTERACT_CLOSE_RANGE + 0.5f);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    // Only what the line of sight meets counts, not what is merely near: an agent
    // behind the judge, or close but beside where it looks, is not the one it looks
    // at, while one the ray still passes through, off center, is.
    {
        const Vec3 forward = quaternion_get_forward(control.orientation);
        const Vec3 right = quaternion_get_right(control.orientation);
        const f32 radius = actor->collider_radius[AXIS_Y][friend_row];

        test_presentation_interact_place(&population, &control, friend_row, -1.5f);
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward), TABLE_ROW_NONE);

        test_presentation_interact_place(&population, &control, friend_row, 1.0f);
        actor->position[AXIS_X][friend_row] += (radius + 0.1f) * right.x;
        actor->position[AXIS_Y][friend_row] += (radius + 0.1f) * right.y;
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward), TABLE_ROW_NONE);

        test_presentation_interact_place(&population, &control, friend_row, 1.0f);
        actor->position[AXIS_X][friend_row] += (radius - 0.1f) * right.x;
        actor->position[AXIS_Y][friend_row] += (radius - 0.1f) * right.y;
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward), friend_row);

        // Looking down past an agent's feet misses it.
        test_presentation_interact_place(&population, &control, friend_row, 1.5f);
        TEST_CHECK_S32(
            interact_find_target(world, &population, control.position, vec3_normalize(vec3_add(forward, vec3_make(0.0f, 0.0f, -3.0f)))),
            TABLE_ROW_NONE
        );

        // The ray reaches an agent whose near side is in range though its center is
        // not, but not one wholly out of range.
        test_presentation_interact_place(&population, &control, friend_row, INTERACT_RANGE + radius - 0.1f);
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward), friend_row);

        test_presentation_interact_place(&population, &control, friend_row, INTERACT_RANGE + radius + 0.1f);
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward), TABLE_ROW_NONE);

        // Of two agents in line, the nearer one hides the farther.
        test_presentation_interact_place(&population, &control, friend_row, 2.2f);
        actor->position[AXIS_X][stranger_row] = control.position.x + 1.0f * forward.x;
        actor->position[AXIS_Y][stranger_row] = control.position.y + 1.0f * forward.y;
        actor->position[AXIS_Z][stranger_row] = control.position.z;
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward), stranger_row);
    }

    // An agent of another nation will not tell another judge how it is.
    test_presentation_interact_place(&population, &control, stranger_row, 1.5f);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);
    TEST_CHECK(strcmp(population.dialog.text, "You are not my judge.") == 0);

    // The free camera is nobody in the world: the conversation ends and none starts.
    control.actor_id = TABLE_KEY_NONE;
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    // While the menu holds the input, the key does nothing.
    control.actor_id = population.judge_id;
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, false);
    TEST_CHECK(!population.dialog.is_open);

    // A wall in between hides an agent: find a block at the judge's eye level with
    // open cells on both sides of it, stand on one side and put the agent on the
    // other.
    {
        s32 found = 0;

        for (s32 x = 2; x < WORLD_SIZE_IN_CELLS - 2 && !found; ++x)
        {
            for (s32 y = 2; y < WORLD_SIZE_IN_CELLS - 2 && !found; ++y)
            {
                const s32 z = (s32)f32_floor(control.position.z);

                if (world_is_solid(world, x, y, z) &&
                    !world_is_solid(world, x - 1, y, z) && !world_is_solid(world, x + 1, y, z))
                {
                    control.position = vec3_make((f32)x - 0.5f, (f32)y + 0.5f, (f32)z + 0.5f);
                    control.orientation = quaternion_from_euler_degrees(0.0f, 0.0f, 0.0f);
                    test_presentation_interact_place(&population, &control, friend_row, 2.0f);
                    found = 1;
                }
            }
        }

        TEST_CHECK(found);
        TEST_CHECK_F32(world_cast_ray(world, control.position, quaternion_get_forward(control.orientation), INTERACT_RANGE), 0.5f, 1e-4f);
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, quaternion_get_forward(control.orientation)), TABLE_ROW_NONE);

        // Turned away from the block, the ray runs its full length.
        TEST_CHECK_F32(world_cast_ray(world, control.position, vec3_make(-1.0f, 0.0f, 0.0f), 0.9f), 0.9f, 1e-4f);

        // Inside a block, the ray stops at once.
        TEST_CHECK_F32(world_cast_ray(world, vec3_add(control.position, vec3_make(1.0f, 0.0f, 0.0f)), vec3_make(1.0f, 0.0f, 0.0f), INTERACT_RANGE), 0.0f, 0.0f);
    }

    population_quit(&population);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_measure_text
// Purpose:  Stands in for the renderer's font: a fixed width per byte and a fixed
//           line height, both larger than the estimate's, so that a panel that
//           only fit the estimate would be caught.
// Params:   context - not used
//           text    - the label text
//           width   - receives the width, in pixels
//           height  - receives the height of a line, in pixels
// Returns:  nothing
// Reads:    text
// Writes:   width, height
// ----------------------------------------------------------------------------
static void
test_presentation_measure_text(const void *context,
                               const char *text,
                               f32 *width,
                               f32 *height)
{
    (void)context;

    *width = (f32)strlen(text) * 17.0f;
    *height = 41.0f;
}

// ----------------------------------------------------------------------------
// Function: test_presentation_check_text_panel
// Purpose:  Checks that a panel holds a run of labels: every label, as measured,
//           lies inside the panel and below the one before it, and the panel lies
//           inside the screen.
// Params:   screen      - screen state, after screen_update
//           panel_row   - row of the panel
//           first_label - row of the panel's first label
//           label_count - number of the panel's labels
//           width       - width of the screen, in pixels
//           height      - height of the screen, in pixels
// Returns:  nothing
// Reads:    screen
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_check_text_panel(const Screen *screen,
                                   const s32 panel_row,
                                   const s32 first_label,
                                   const s32 label_count,
                                   const f32 width,
                                   const f32 height)
{
    const ScreenPanelTable *panel = &screen->panel;
    const ScreenLabelTable *label = &screen->label;
    const f32 left = panel->x[panel_row];
    const f32 top = panel->y[panel_row];
    const f32 right = left + panel->width[panel_row];
    const f32 bottom = top + panel->height[panel_row];
    f32 previous_bottom = top;

    TEST_CHECK(left >= 0.0f && right <= width);
    TEST_CHECK(top >= 0.0f && bottom <= height);

    for (s32 row = first_label; row < first_label + label_count; ++row)
    {
        f32 text_width = 0.0f;
        f32 text_height = 0.0f;

        screen_measure_text(screen, label->text[row], &text_width, &text_height);

        TEST_CHECK(label->x[row] > left && label->x[row] + text_width < right);
        TEST_CHECK(label->y[row] > previous_bottom || (row == first_label && label->y[row] > top));
        TEST_CHECK(label->y[row] + text_height < bottom);

        previous_bottom = label->y[row] + text_height;
    }
}

// ----------------------------------------------------------------------------
// Function: test_presentation_text_panels
// Purpose:  Checks that the panels of debug mode's command line and of the dialog
//           hold their text however long it is and however narrow the screen,
//           shortening the command from its start so the end being typed stays,
//           and that the command line sits at the bottom left.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_text_panels(void)
{
    static Screen screen;
    static Control control;
    static Population population;
    static Debug debug;
    static const f32 widths[3] = { 1024.0f, 600.0f, 320.0f };
    Menu menu;

    memset(&screen, 0, sizeof(screen));
    memset(&control, 0, sizeof(control));
    memset(&population, 0, sizeof(population));
    memset(&debug, 0, sizeof(debug));
    menu_init(&menu);

    screen.measure_text = test_presentation_measure_text;
    debug.is_visible = true;

    for (s32 index = 0; index < 3; ++index)
    {
        const f32 width = widths[index];
        const f32 height = 768.0f;

        // How to start typing, with no answer yet.
        debug.reply[0] = '\0';
        debug.is_typing = false;
        screen_update(&screen, &control, &menu, &population, width, height, &debug);
        TEST_CHECK_S32(screen.panel.row_count, 1);
        TEST_CHECK_S32(screen.label.row_count, 1);
        test_presentation_check_text_panel(&screen, 0, 0, 1, width, height);
        TEST_CHECK_F32(screen.panel.y[0] + screen.panel.height[0], height - 16.0f, 1e-3f);
        TEST_CHECK_F32(screen.panel.x[0], 16.0f, 0.0f);

        // A long answer above a long command.
        debug_run_command(&debug, "list");
        debug.is_typing = true;
        SDL_strlcpy(debug.command, "set routes 0 and then a great deal more typed past the edge", sizeof(debug.command));
        screen_update(&screen, &control, &menu, &population, width, height, &debug);
        TEST_CHECK_S32(screen.label.row_count, 2);
        test_presentation_check_text_panel(&screen, 0, 0, 2, width, height);

        {
            const char *text = screen.label.text[1];
            const size_t length = strlen(text);

            TEST_CHECK(length >= 2 && strcmp(text + length - 2, "e_") == 0);
        }

        // The dialog, with the longest line an agent says.
        dialog_open(&population.dialog, 1, "Eagle agent, Religious", "I'm parched and won't last without water.");
        debug.is_visible = false;
        screen_update(&screen, &control, &menu, &population, width, height, &debug);
        TEST_CHECK_S32(screen.panel.row_count, 1);
        TEST_CHECK_S32(screen.label.row_count, 2);
        test_presentation_check_text_panel(&screen, 0, 0, 2, width, height);
        TEST_CHECK_F32(screen.panel.x[0] + screen.panel.width[0] / 2.0f, width / 2.0f, 1e-3f);

        dialog_close(&population.dialog);
        debug.is_visible = true;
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
    test_presentation_text_panels();
    test_presentation_interact_needs();
    test_presentation_interact(world);
    test_presentation_block_mesh();
    test_presentation_debug(world);
    test_presentation_mesh_block();
    test_presentation_mesh_world(world);
    test_presentation_model();
}

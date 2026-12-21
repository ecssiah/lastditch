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
#include "app/culture.h"
#include "app/debug.h"
#include "app/editor.h"
#include "app/interact.h"
#include "app/mesh.h"
#include "app/menu.h"
#include "app/rule.h"
#include "app/screen.h"
#include "app/skyline.h"
#include "app/title.h"

// ----------------------------------------------------------------------------
// Constants: recorded presentation values
// Purpose:   Properties of the geometry generated from the world of
//            WORLD_SEED and from the shipped assets. Like the recorded
//            world values they are platform independent.
// ----------------------------------------------------------------------------
// Vertices of all sector meshes together.
#define TEST_MESH_VERTEX_COUNT 17559144
// Lines of the debug overlay.
#define TEST_DEBUG_LINE_COUNT 187956
// Size of the buffers that hold asset paths.
#define TEST_PATH_SIZE 1100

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
// Function: test_presentation_click_title
// Purpose:  Clicks the middle of an element of the title window, a frame for the
//           pointer to arrive, one to press and one to release.
// Params:   title    - title state
//           platform - fake platform, its window size set
//           element  - row of TITLE_ELEMENT_TABLE
// Returns:  nothing
// Reads:    TITLE_ELEMENT_TABLE
// Writes:   title, platform
// ----------------------------------------------------------------------------
static void
test_presentation_click_title(Title *title,
                              Platform *platform,
                              const s32 element)
{
    const MenuRect rect = title_get_element_rect(element,
                                                 (f32)platform->window_width,
                                                 (f32)platform->window_height);

    platform->pointer_x = rect.x + rect.width / 2.0f;
    platform->pointer_y = rect.y + rect.height / 2.0f;

    test_presentation_press(platform, BUTTON_TYPE_NONE);
    title_update(title, platform);
    test_presentation_press(platform, BUTTON_TYPE_MOUSE_1);
    title_update(title, platform);
    test_presentation_press(platform, BUTTON_TYPE_NONE);
    title_update(title, platform);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_find_title_element
// Purpose:  Finds the element of the title window that asks for something.
// Params:   action - the TitleAction
//           index  - its index: the tribe, or the row of the save list
// Returns:  The row of TITLE_ELEMENT_TABLE, or TABLE_ROW_NONE.
// Reads:    TITLE_ELEMENT_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
static s32
test_presentation_find_title_element(const TitleAction action,
                                     const s32 index)
{
    for (s32 element = 0; element < TITLE_ELEMENT_COUNT; ++element)
    {
        if (TITLE_ELEMENT_TABLE[element].action == (u8)action &&
            TITLE_ELEMENT_TABLE[element].index == index)
        {
            return element;
        }
    }

    return TABLE_ROW_NONE;
}

// ----------------------------------------------------------------------------
// Function: test_presentation_title
// Purpose:  Checks the window at the start of a session: its elements lie in its
//           frame without overlapping; New Game waits for a tribe; a tribe's symbol
//           chooses it; Load Game and a saved game ask the application for what
//           they do; Back goes back, or out of the window in play. Drawn, it stands
//           alone, with every tribe's symbol, and names the tribe chosen and the
//           saved games. The view behind it looks across the roof at its middle.
// Params:   none
// Returns:  nothing
// Reads:    TITLE_ELEMENT_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_title(void)
{
    static Screen screen;
    static Control control;
    static Platform platform;
    static Population population;
    static SaveList saves;
    static Title title;
    Menu menu;
    const f32 width = 1280.0f;
    const f32 height = 900.0f;

    memset(&screen, 0, sizeof(screen));
    memset(&control, 0, sizeof(control));
    memset(&platform, 0, sizeof(platform));
    memset(&population, 0, sizeof(population));
    memset(&saves, 0, sizeof(saves));
    menu_init(&menu);
    title_init(&title);

    platform.window_width = (s32)width;
    platform.window_height = (s32)height;
    platform.aspect_ratio = width / height;

    TEST_CHECK(title.is_open);
    TEST_CHECK_S32(title.view, TITLE_VIEW_MAIN);
    TEST_CHECK_S32(title.tribe, NATION_TYPE_BEAR);

    TEST_TALLY_BEGIN();
    // Every element lies inside its view's window, and none overlaps another of the
    // same view.
    for (s32 element = 0; element < TITLE_ELEMENT_COUNT; ++element)
    {
        const MenuRect rect = title_get_element_rect(element, width, height);
        const MenuRect frame = title_get_frame((TitleView)TITLE_ELEMENT_TABLE[element].view,
                                               width,
                                               height);

        TEST_CHECK(rect.x >= frame.x && rect.x + rect.width <= frame.x + frame.width);
        TEST_CHECK(rect.y >= frame.y && rect.y + rect.height <= frame.y + frame.height);

        for (s32 other = element + 1; other < TITLE_ELEMENT_COUNT; ++other)
        {
            const MenuRect next = title_get_element_rect(other, width, height);

            if (TITLE_ELEMENT_TABLE[other].view == TITLE_ELEMENT_TABLE[element].view)
            {
                TEST_CHECK(rect.x + rect.width <= next.x || next.x + next.width <= rect.x ||
                           rect.y + rect.height <= next.y || next.y + next.height <= rect.y);
            }
        }
    }
    TEST_TALLY_END();

    const s32 new_game = test_presentation_find_title_element(TITLE_ACTION_NEW_GAME, 0);
    const s32 lion = test_presentation_find_title_element(
        TITLE_ACTION_CHOOSE_TRIBE,
        NATION_TYPE_LION);
    const s32 load_game = test_presentation_find_title_element(TITLE_ACTION_SHOW_SAVES, 0);
    const s32 back = test_presentation_find_title_element(TITLE_ACTION_BACK, 0);
    const s32 second_save = test_presentation_find_title_element(TITLE_ACTION_LOAD_SAVE, 1);
    const s32 third_save = test_presentation_find_title_element(TITLE_ACTION_LOAD_SAVE, 2);

    TEST_CHECK(new_game != TABLE_ROW_NONE && lion != TABLE_ROW_NONE && load_game != TABLE_ROW_NONE);
    TEST_CHECK(back != TABLE_ROW_NONE &&
               second_save != TABLE_ROW_NONE &&
               third_save != TABLE_ROW_NONE);

    // The Bear is chosen from the start, so New Game is ready at once.
    TEST_CHECK(title_element_is_enabled(&title, new_game));

    // With no tribe chosen, New Game would wait for one.
    title.tribe = NATION_TYPE_COUNT;
    TEST_CHECK(!title_element_is_enabled(&title, new_game));
    test_presentation_click_title(&title, &platform, new_game);
    TEST_CHECK_S32(title.action, TITLE_ACTION_NONE);
    TEST_CHECK_S32(title.hover_element, TABLE_ROW_NONE);

    test_presentation_click_title(&title, &platform, lion);
    TEST_CHECK_S32(title.action, TITLE_ACTION_CHOOSE_TRIBE);
    TEST_CHECK_S32(title.tribe, NATION_TYPE_LION);

    test_presentation_click_title(&title, &platform, new_game);
    TEST_CHECK_S32(title.action, TITLE_ACTION_NEW_GAME);

    // Load Game asks for the list; the application lists the games and shows it.
    test_presentation_click_title(&title, &platform, load_game);
    TEST_CHECK_S32(title.action, TITLE_ACTION_SHOW_SAVES);

    title_show_saves(&title, 0, false);
    TEST_CHECK_S32(title.view, TITLE_VIEW_LOAD);
    TEST_CHECK(!title_element_is_shown(&title, second_save));

    test_presentation_click_title(&title, &platform, back);
    TEST_CHECK_S32(title.action, TITLE_ACTION_BACK);
    TEST_CHECK_S32(title.view, TITLE_VIEW_MAIN);
    TEST_CHECK(title.is_open);

    // In play the list stands over the game: a saved game asks to be loaded, and Back
    // leaves the window.
    title_show_saves(&title, 2, true);
    TEST_CHECK(title_element_is_shown(&title, second_save));
    TEST_CHECK(!title_element_is_shown(&title, third_save));

    test_presentation_click_title(&title, &platform, second_save);
    TEST_CHECK_S32(title.action, TITLE_ACTION_LOAD_SAVE);
    TEST_CHECK_S32(title.action_index, 1);

    test_presentation_click_title(&title, &platform, back);
    TEST_CHECK(!title.is_open);

    // Drawn, the window stands alone, with every tribe's symbol, naming the one chosen.
    title_init(&title);
    title.tribe = NATION_TYPE_LION;
    screen.title = &title;
    screen.saves = &saves;

    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.symbol.row_count, NATION_TYPE_COUNT);

    {
        int names_tribe = false;
        int has_heading = false;

        for (s32 row = 0; row < screen.label.row_count; ++row)
        {
            names_tribe = names_tribe || strcmp(screen.label.text[row], "The Lion tribe") == 0;
            has_heading = has_heading || strcmp(screen.label.text[row], "Last Ditch") == 0;
        }

        TEST_CHECK(names_tribe);
        TEST_CHECK(has_heading);
    }

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < screen.symbol.row_count; ++row)
    {
        TEST_CHECK(screen.symbol.size[row] > 0.0f);
        TEST_CHECK(screen.symbol.x[row] >= 0.0f &&
                   screen.symbol.x[row] + screen.symbol.size[row] <= width);
        TEST_CHECK(screen.symbol.y[row] >= 0.0f &&
                   screen.symbol.y[row] + screen.symbol.size[row] <= height);
    }
    TEST_TALLY_END();

    // The list names each saved game's tribe and date, or says there are none.
    title_show_saves(&title, 0, false);
    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.symbol.row_count, 0);

    {
        int says_none = false;

        for (s32 row = 0; row < screen.label.row_count; ++row)
        {
            says_none = says_none || strcmp(screen.label.text[row], "No saved games") == 0;
        }

        TEST_CHECK(says_none);
    }

    saves.row_count = 1;
    saves.nation[0] = NATION_TYPE_BEAR;
    SDL_strlcpy(saves.date[0], "Day 1 of Thaw, Year 1, 06:00", sizeof(saves.date[0]));
    title_show_saves(&title, saves.row_count, false);
    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

    {
        int names_save = false;

        for (s32 row = 0; row < screen.label.row_count; ++row)
        {
            names_save = (
                names_save ||
                (SDL_strstr(screen.label.text[row], "Bear") != NULL &&
                 SDL_strstr(screen.label.text[row], "Year 1") != NULL)
            );
        }

        TEST_CHECK(names_save);
    }

    // Closed, the window draws nothing of itself.
    title.is_open = false;
    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.symbol.row_count, 0);
    TEST_CHECK_S32(screen.panel.row_count, SCREEN_CROSSHAIR_PANEL_COUNT);

    TEST_TALLY_BEGIN();
    // The view behind it is high above the roof, looking down across it at its middle,
    // wherever it is on its circle.
    for (s32 second = 0; second < 120; second += 30)
    {
        control_view_overview(&control, &platform, (f64)second);

        const Vec3 to_middle = vec3_normalize(vec3_subtract(
            vec3_make(WORLD_CENTER_F32, WORLD_CENTER_F32, (f32)ROOF_Z),
            control.position));

        TEST_CHECK_S32(control.actor_id, TABLE_KEY_NONE);
        TEST_CHECK(control.position.z > (f32)ROOF_Z);
        TEST_CHECK(vec3_dot(quaternion_get_forward(control.orientation), to_middle) > 0.999f);
    }
    TEST_TALLY_END();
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
    MemoryArena *arena = test_get_arena();
    SectorQuadTable quad;
    sector_quad_table_init(&quad, arena, MESH_SECTOR_QUAD_CAPACITY);
    VoxelVertexTable vertex;
    voxel_vertex_table_init(&vertex,
                            arena,
                            MESH_SECTOR_QUAD_CAPACITY * SECTOR_VERTEX_COUNT_PER_QUAD);

    mesh_build_block_quads(BLOCK_TYPE_SYMBOL_WOLF, &quad);
    TEST_CHECK_S32(quad.row_count, DIRECTION_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        TEST_CHECK_S32(quad.direction[direction], direction);
        TEST_CHECK_S32(quad.face_type[direction],
                       BLOCK_FACE_TYPE[BLOCK_TYPE_SYMBOL_WOLF][direction]);
    }
    TEST_TALLY_END();

    mesh_build_sector_vertices(&quad, &vertex);
    TEST_CHECK_S32(vertex.row_count, DIRECTION_COUNT * SECTOR_VERTEX_COUNT_PER_QUAD);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < vertex.row_count; ++row)
    {
        TEST_CHECK((vertex.vertex[row].vertex & 63u) <= 1u);
        TEST_CHECK(((vertex.vertex[row].vertex >> 6u) & 63u) <= 1u);
        TEST_CHECK(((vertex.vertex[row].vertex >> 12u) & 255u) <= 1u);
    }
    TEST_TALLY_END();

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
    test_init_population(&population);
    Menu menu;
    menu_init(&menu);

    s32 page;
    TEST_TALLY_BEGIN();
    for (page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        for (s32 other = page + 1; other < MENU_PAGE_COUNT; ++other)
        {
            TEST_CHECK(MENU_PAGE_TABLE[page].button != MENU_PAGE_TABLE[other].button);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(strcmp(MENU_PAGE_TABLE[MENU_PAGE_JUDGE].name, "Judge") == 0);
    TEST_CHECK(strcmp(MENU_PAGE_TABLE[MENU_PAGE_RULE].name, "Rule") == 0);
    TEST_CHECK(strcmp(MENU_PAGE_TABLE[MENU_PAGE_SYSTEM].name, "System") == 0);
    TEST_CHECK(strcmp(MENU_PAGE_TABLE[MENU_PAGE_DESIGN].name, "Design") == 0);

    // Design is the third tab, and System is always the final tab.
    TEST_CHECK_S32(MENU_PAGE_DESIGN, 2);
    TEST_CHECK_S32(MENU_PAGE_SYSTEM, MENU_PAGE_COUNT - 1);
    TEST_CHECK_S32(MENU_PAGE_TABLE[MENU_PAGE_DESIGN].button, BUTTON_TYPE_3);
    TEST_CHECK_S32(MENU_PAGE_TABLE[MENU_PAGE_TIME].button, BUTTON_TYPE_4);
    TEST_CHECK_S32(MENU_PAGE_TABLE[MENU_PAGE_SYSTEM].button, BUTTON_TYPE_5);
    TEST_CHECK(strcmp(MENU_PAGE_TABLE[MENU_PAGE_TIME].name, "Time") == 0);

    // Every target button of the Time page moves a field, and pairs go both ways.
    s32 time_field_button_count = 0;
    s32 fast_forward_button_count = 0;

    TEST_TALLY_BEGIN();
    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        s32 change = 0;
        const FastForwardField field = menu_get_target_change(
            MENU_BUTTON_TABLE[button].action,
            &change);

        if (field != FAST_FORWARD_FIELD_COUNT)
        {
            TEST_CHECK_S32(MENU_BUTTON_TABLE[button].page, MENU_PAGE_TIME);
            TEST_CHECK(change ==
                       (MENU_BUTTON_TABLE[button].slot == MENU_BUTTON_SLOT_LEFT ? -1 : 1));
            ++time_field_button_count;
        }

        fast_forward_button_count += MENU_BUTTON_TABLE[button].action == MENU_ACTION_FAST_FORWARD;
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(time_field_button_count, 2 * FAST_FORWARD_FIELD_COUNT);
    TEST_CHECK_S32(fast_forward_button_count, 1);

    TEST_TALLY_BEGIN();
    // The Design page opens every design, each from one button.
    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        s32 button_count = 0;

        for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
        {
            if (menu_get_design_target(MENU_BUTTON_TABLE[button].action) == (DesignTarget)target)
            {
                TEST_CHECK_S32(MENU_BUTTON_TABLE[button].page, MENU_PAGE_DESIGN);
                ++button_count;
            }
        }

        TEST_CHECK_S32(button_count, 1);
    }
    TEST_TALLY_END();

    // Closed: it starts that way, shows nothing, and the page keys do nothing.
    TEST_CHECK(!menu.is_open);
    TEST_CHECK_S32(menu.page, MENU_PAGE_JUDGE);

    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.panel.row_count, SCREEN_CROSSHAIR_PANEL_COUNT);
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

    TEST_TALLY_BEGIN();
    // Each number selects its page.
    for (page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, MENU_PAGE_TABLE[page].button);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.page, page);

        // Frame, page, one panel per tab, one per button and one per bar of each
        // sign; every tab, a hint, the text of each button without a sign, and what
        // the page itself reports. The page's name is on its tab alone.
        {
            s32 button_count = 0;
            s32 text_count = 0;
            s32 bar_count = 0;

            for (s32 other = 0; other < MENU_BUTTON_COUNT; ++other)
            {
                const char *text = MENU_BUTTON_TABLE[other].text;
                const int is_sign = (text[0] == '+' || text[0] == '-') && text[1] == '\0';

                if ((s32)MENU_BUTTON_TABLE[other].page != page)
                {
                    continue;
                }

                ++button_count;
                text_count += !is_sign;
                bar_count += is_sign ? (text[0] == '+' ? 2 : 1) : 0;
            }

            screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
            TEST_CHECK_S32(screen.panel.row_count, 2 + MENU_PAGE_COUNT + button_count + bar_count);
            TEST_CHECK_S32(
                screen.label.row_count,
                MENU_PAGE_COUNT + text_count +
                (page == MENU_PAGE_RULE ? 1 : 0) +
                (page == MENU_PAGE_JUDGE ? 2 + EQUIPMENT_SLOT_COUNT + INVENTORY_CAPACITY : 0) +
                (page == MENU_PAGE_DESIGN ? DESIGN_TARGET_COUNT : 0)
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
                        TEST_CHECK(SDL_strcasestr(screen.label.text[row],
                                                  NATION_TYPE_NAME[other]) == NULL);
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

        for (s32 row = MENU_PAGE_COUNT; row < screen.label.row_count; ++row)
        {
            TEST_CHECK(strcmp(screen.label.text[row], MENU_PAGE_TABLE[page].name) != 0);
        }

        // Only the current tab has the color of the page below it.
        for (s32 other = 0; other < MENU_PAGE_COUNT; ++other)
        {
            const Color tab = screen.panel.color[2 + other];
            const Color body = screen.panel.color[1];

            TEST_CHECK_S32(tab.r == body.r && tab.g == body.g && tab.b == body.b, other == page);
        }

        for (s32 row = 0; row < screen.panel.row_count; ++row)
        {
            TEST_CHECK(screen.panel.x[row] >= 0.0f &&
                       screen.panel.x[row] + screen.panel.width[row] <= width);
            TEST_CHECK(screen.panel.y[row] >= 0.0f &&
                       screen.panel.y[row] + screen.panel.height[row] <= height);
            TEST_CHECK(screen.panel.width[row] > 0.0f && screen.panel.height[row] > 0.0f);
        }

        for (s32 row = 0; row < screen.label.row_count; ++row)
        {
            TEST_CHECK(screen.label.x[row] >= 0.0f && screen.label.x[row] < width);
            TEST_CHECK(screen.label.y[row] >= 0.0f && screen.label.y[row] < height);
        }
    }
    TEST_TALLY_END();

    // Closing hides it, and it reopens on the page it was left on.
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    menu_update(&menu, &platform);
    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(!menu.is_open);

    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.panel.row_count, SCREEN_CROSSHAIR_PANEL_COUNT);

    // In play the crosshair marks the middle of the screen, where the camera looks:
    // its arms reach out evenly from an open center, each drawn over its backing.
    {
        f32 min_x = width;
        f32 max_x = 0.0f;
        f32 min_y = height;
        f32 max_y = 0.0f;

        TEST_TALLY_BEGIN();
        for (s32 row = 0; row < SCREEN_CROSSHAIR_PANEL_COUNT; ++row)
        {
            const f32 x = screen.panel.x[row];
            const f32 y = screen.panel.y[row];

            min_x = f32_min(min_x, x);
            max_x = f32_max(max_x, x + screen.panel.width[row]);
            min_y = f32_min(min_y, y);
            max_y = f32_max(max_y, y + screen.panel.height[row]);

            // Nothing covers the very middle, so what is aimed at shows.
            TEST_CHECK(!(x <= width / 2.0f && x + screen.panel.width[row] > width / 2.0f &&
                         y <= height / 2.0f && y + screen.panel.height[row] > height / 2.0f));

            // The arms are light, over darker backings drawn first.
            TEST_CHECK(row < SCREEN_CROSSHAIR_PANEL_COUNT / 2
                           ? screen.panel.color[row].r < 0.5f
                           : screen.panel.color[row].r >
                       0.5f);
        }
        TEST_TALLY_END();

        TEST_CHECK_F32((min_x + max_x) / 2.0f, f32_floor(width / 2.0f), 0.0f);
        TEST_CHECK_F32((min_y + max_y) / 2.0f, f32_floor(height / 2.0f), 0.0f);

        // Small and subtle.
        TEST_CHECK(max_x - min_x < 24.0f && max_y - min_y < 24.0f);
    }
    TEST_CHECK_S32(screen.label.row_count, 0);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    menu_update(&menu, &platform);
    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(menu.is_open);
    TEST_CHECK_S32(menu.page, MENU_PAGE_COUNT - 1);

    // The Rule page has one rule, the focus: its three buttons stand side by side on
    // the first row, to the right of the rule's name, and nothing else is set there.
    {
        s32 rule_button_count = 0;
        MenuRect first;
        MenuRect second;
        MenuRect third;

        for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
        {
            rule_button_count += MENU_BUTTON_TABLE[button].page == MENU_PAGE_RULE;
        }

        TEST_CHECK_S32(rule_button_count, FOCUS_COUNT);
        TEST_CHECK_S32(MENU_BUTTON_TABLE[3].page, MENU_PAGE_RULE);
        TEST_CHECK_S32(MENU_BUTTON_TABLE[3].action, MENU_ACTION_FOCUS_EXPANSION);
        TEST_CHECK_S32(MENU_BUTTON_TABLE[4].action, MENU_ACTION_FOCUS_DEVOTION);
        TEST_CHECK_S32(MENU_BUTTON_TABLE[5].action, MENU_ACTION_FOCUS_STABILITY);

        first = menu_get_button_rect(3, width, height);
        second = menu_get_button_rect(4, width, height);
        third = menu_get_button_rect(5, width, height);

        TEST_CHECK_F32(second.y, first.y, 0.0f);
        TEST_CHECK_F32(third.y, first.y, 0.0f);
        TEST_CHECK(second.x >= first.x + first.width);
        TEST_CHECK(third.x >= second.x + second.width);

        // The rule's name has room to the left of its first button.
        TEST_CHECK(first.x - MENU_RULE_NAME_WIDTH >= menu_get_layout(width, height).page.x);
    }

    TEST_TALLY_BEGIN();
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

            // Both are squares.
            TEST_CHECK_F32(rect.width, rect.height, 0.0f);
            TEST_CHECK_F32(left.width, left.height, 0.0f);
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
    TEST_TALLY_END();

    // The Rule page names its rule and reports nothing of the tribe: no split of its
    // agents, stores, credit or ship. The judge learns those by watching.
    menu.page = MENU_PAGE_RULE;
    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

    {
        static const char *const FORBIDDEN[] = {
            "Military",
            "Religious",
            "Economic",
            "Unassigned",
            "Store",
            "Components",
            "Ship"
        };
        int has_rule_name = false;

        TEST_TALLY_BEGIN();
        for (s32 row = 0; row < screen.label.row_count; ++row)
        {
            for (s32 word = 0; word < (s32)(sizeof(FORBIDDEN) / sizeof(FORBIDDEN[0])); ++word)
            {
                TEST_CHECK(strncmp(screen.label.text[row],
                                   FORBIDDEN[word],
                                   strlen(FORBIDDEN[word])) != 0);
            }

            has_rule_name = has_rule_name || strcmp(screen.label.text[row], "Set Focus") == 0;
            TEST_CHECK(strncmp(screen.label.text[row], "Current rule", 12) != 0);
        }
        TEST_TALLY_END();

        TEST_CHECK(has_rule_name);
    }

    // Messages sit at the bottom right whatever else is on screen, newest lowest, after
    // everything else.
    {
        const s32 labels_before = (
            screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL),
            screen.label.row_count
        );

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

        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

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
        // After the tabs.
        const s32 first = MENU_PAGE_COUNT;
        const s32 judge_row = inventory_table_find_row(&population.inventory, population.judge_id);

        menu.page = MENU_PAGE_JUDGE;
        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

        TEST_CHECK(strcmp(screen.label.text[first], "Equipment") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 1], "Head: Judge's Crown") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 2], "Hand: Empty") == 0);

        // The judge's shield shows the charge it has left.
        TEST_CHECK(strcmp(screen.label.text[first + 3], "Waist: Personal Shield (100%)") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 4], "Inventory (0/4)") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 5], "1: Empty") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 8], "4: Empty") == 0);

        // Lines read downwards, and all of them lie on the page, above its hint.
        {
            const MenuLayout layout = menu_get_layout(width, height);

            TEST_TALLY_BEGIN();
            for (s32 row = first + 1; row < first + 9; ++row)
            {
                TEST_CHECK(screen.label.y[row] > screen.label.y[row - 1]);
                TEST_CHECK(screen.label.y[row] <
                           layout.page.y + layout.page.height - layout.tabs.height);
            }
            TEST_TALLY_END();
        }

        TEST_CHECK(inventory_table_add(&population.inventory,
                                       judge_row,
                                       item_make(ITEM_TYPE_RATION, 0.5f, 0.25f)));
        TEST_CHECK(inventory_table_add(&population.inventory,
                                       judge_row,
                                       item_make(ITEM_TYPE_FUEL, 1.0f, 1.0f)));

        const s32 equipment_row = equipment_table_find_row(
            &population.equipment,
            population.judge_id);

        population.equipment.is_worn[equipment_row * EQUIPMENT_SLOT_COUNT +
                                     EQUIPMENT_SLOT_HEAD] = 0;
        population.equipment.item[equipment_row * EQUIPMENT_SLOT_COUNT +
                                  EQUIPMENT_SLOT_WAIST].amount = 0.375f;

        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

        TEST_CHECK(strcmp(screen.label.text[first + 1], "Head: Empty") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 3], "Waist: Personal Shield (38%)") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 4], "Inventory (2/4)") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 5],
                          "1: Ration, amount 0.50, quality 0.25") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 6], "2: Fuel, amount 1.00, quality 1.00") == 0);
        TEST_CHECK(strcmp(screen.label.text[first + 7], "3: Empty") == 0);
    }

    menu.page = MENU_PAGE_SYSTEM;

    // Everything below works the Exit button on the System page, below Save Game and
    // Load Game.
    const s32 exit_button = 2;

    TEST_CHECK_S32(MENU_BUTTON_TABLE[0].action, MENU_ACTION_SAVE_GAME);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[1].action, MENU_ACTION_SHOW_SAVES);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[exit_button].page, MENU_PAGE_SYSTEM);
    TEST_CHECK(strcmp(MENU_BUTTON_TABLE[exit_button].text, "Exit") == 0);
    TEST_CHECK_S32(MENU_BUTTON_TABLE[exit_button].action, MENU_ACTION_QUIT);

    platform.window_width = (s32)width;
    platform.window_height = (s32)height;

    // A click on a tab selects its page as soon as it is pressed, and the tab under the
    // pointer is lit while it is not the current page's.
    {
        TEST_TALLY_BEGIN();
        for (s32 page = MENU_PAGE_COUNT - 1; page >= 0; --page)
        {
            const MenuRect tab = menu_get_tab_rect(page, width, height);

            platform.pointer_x = tab.x + tab.width / 2.0f;
            platform.pointer_y = tab.y + tab.height / 2.0f;

            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            menu_update(&menu, &platform);
            TEST_CHECK_S32(menu.hover_tab, page);

            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            menu_update(&menu, &platform);
            TEST_CHECK_S32(menu.page, page);
            TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            menu_update(&menu, &platform);
        }
        TEST_TALLY_END();

        // The tabs lie side by side across the row, each with its page's text.
        const MenuLayout layout = menu_get_layout(width, height);

        TEST_CHECK_F32(menu_get_tab_rect(0, width, height).x, layout.tabs.x, 1e-3f);
        TEST_CHECK_F32(
            menu_get_tab_rect(MENU_PAGE_COUNT - 1, width, height).x +
            menu_get_tab_rect(MENU_PAGE_COUNT - 1, width, height).width,
            layout.tabs.x + layout.tabs.width,
            1e-3f);

        // Off the tabs, none is lit, and a click there changes nothing.
        platform.pointer_x = layout.page.x + layout.page.width - 2.0f;
        platform.pointer_y = layout.page.y + layout.page.height - 2.0f;

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_tab, TABLE_ROW_NONE);
        TEST_CHECK_S32(menu.page, MENU_PAGE_JUDGE);

        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);

        menu.page = MENU_PAGE_SYSTEM;
    }

    {
        const MenuRect rect = menu_get_button_rect(exit_button, width, height);
        const MenuLayout layout = menu_get_layout(width, height);
        const f32 inside_x = rect.x + rect.width / 2.0f;
        const f32 inside_y = rect.y + rect.height / 2.0f;
        const f32 outside_x = rect.x + rect.width + 10.0f;

        TEST_CHECK(rect.x >= layout.page.x &&
                   rect.x + rect.width <= layout.page.x + layout.page.width);
        TEST_CHECK(rect.y >= layout.page.y &&
                   rect.y + rect.height <= layout.page.y + layout.page.height);

        // Away from the button nothing is lit.
        platform.pointer_x = outside_x;
        platform.pointer_y = inside_y;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, TABLE_ROW_NONE);

        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
        Color idle_color = screen.panel.color[screen.panel.row_count - 1];

        // Over it, it lights up; held, it changes again; neither fires it.
        platform.pointer_x = inside_x;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, exit_button);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
        TEST_CHECK(screen.panel.color[screen.panel.row_count - 1].r != idle_color.r);

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.pressed_button, exit_button);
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
        test_presentation_press(&platform, BUTTON_TYPE_4);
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
    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    Menu menu;
    menu_init(&menu);

    control.position = vec3_make(128.0f, 116.0f, (f32)ROOF_Z + 2.6f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK_S32(screen.label.row_count, 4 + 1);
    TEST_CHECK(strcmp(screen.label.text[0], "Position 128.0 116.0 98.6") == 0);
    TEST_CHECK(strcmp(screen.label.text[1], "Cell 128 116 98") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector 4 3") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor R-16") == 0);
    TEST_CHECK_F32(screen.label.x[0], 20.0f, 0.0f);
    TEST_CHECK_F32(screen.label.y[0], 20.0f, 0.0f);
    TEST_CHECK_F32(screen.label.y[1], 42.0f, 0.0f);
    TEST_CHECK_F32(screen.label.y[2], 64.0f, 0.0f);
    TEST_CHECK_F32(screen.label.y[3], 86.0f, 0.0f);

    control.position = vec3_make(40.25f, 200.75f, 20.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK_S32(screen.label.row_count, 4 + 1);
    TEST_CHECK(strcmp(screen.label.text[0], "Position 40.2 200.8 20.0") == 0 ||
               strcmp(screen.label.text[0], "Position 40.3 200.8 20.0") == 0);
    TEST_CHECK(strcmp(screen.label.text[1], "Cell 40 200 20") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector 1 6") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor T-3") == 0);

    // Outside the world the labels fall back to placeholders.
    control.position = vec3_make(-5.0f, 300.0f, -1.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK(strcmp(screen.label.text[1], "Cell - - -") == 0);
    TEST_CHECK(strcmp(screen.label.text[2], "Sector - -") == 0);
    TEST_CHECK(strcmp(screen.label.text[3], "Floor -") == 0);

    control.position = vec3_make(10.0f, 10.0f, 300.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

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

    debug_init(&debug, test_get_arena(), world);

    TEST_CHECK_S32(debug.line.row_count, 2 * TEST_DEBUG_LINE_COUNT);

    for (s32 row = 0; row < debug.line.row_count; ++row)
    {
        const DebugVertex *vertex = &debug.line.vertex[row];
        const int is_red = (
            vertex->color[0] == 1.0f &&
            vertex->color[1] == 0.0f &&
            vertex->color[2] == 0.0f
        );
        const int is_cyan = (
            vertex->color[0] == 0.0f &&
            vertex->color[1] == 1.0f &&
            vertex->color[2] == 1.0f
        );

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

        population_quit(&population);
        memset(&population, 0, sizeof(population));
        population_init_tables(&population);

        debug_update(&debug, test_get_world(), &population);

        TEST_CHECK_S32(debug.line.row_count, static_row_count);
    }

    debug_quit(&debug);

    TEST_CHECK(debug.line.vertex == NULL);
    TEST_CHECK_S32(debug.line.row_count, 0);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_time
// Purpose:  Checks what is drawn of time: the Time page shows the date now, each
//           field of the target and the whole target, and a fast forward run
//           shows its status alone on the screen.
// Params:   none
// Returns:  nothing
// Reads:    screen_update, screen_update_fast_forward
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_time(void)
{
    static Screen screen;
    static Population population;
    Control control;
    Menu menu;
    Clock clock;
    FastForward fast_forward;

    memset(&screen, 0, sizeof(screen));
    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    memset(&control, 0, sizeof(control));
    menu_init(&menu);
    clock_init(&clock);
    fast_forward_init(&fast_forward, &clock);

    menu.is_open = true;
    menu.page = MENU_PAGE_TIME;
    screen.clock = &clock;
    screen.fast_forward = &fast_forward;

    screen_update(&screen, &control, &menu, &population, 1600.0f, 1000.0f, NULL, NULL);

    int has_now = false;
    int has_target_line = false;
    int has_year = false;
    int has_hour = false;

    for (s32 row = 0; row < screen.label.row_count; ++row)
    {
        has_now = (
            has_now ||
            strcmp(screen.label.text[row], "Now: Week Day 1, Day 1 of Month 1, Year 1, 07:00") == 0
        );
        has_target_line = has_target_line || strncmp(screen.label.text[row], "Target", 6) == 0;
        has_year = has_year || strcmp(screen.label.text[row], "Year 1") == 0;
        has_hour = has_hour || strcmp(screen.label.text[row], "07:00") == 0;
    }

    // The target is shown by the fields beside its buttons, and not again below them.
    TEST_CHECK(has_now);
    TEST_CHECK(!has_target_line);
    TEST_CHECK(has_year);
    TEST_CHECK(has_hour);

    TEST_CHECK(fast_forward_start(&fast_forward, &clock));
    screen_update_fast_forward(&screen, &fast_forward, &clock, 1600.0f, 1000.0f);

    // The date now leads, alone and large, and the rest of the run stands below it.
    TEST_CHECK_S32(screen.label.row_count, FAST_FORWARD_STATUS_LINE_COUNT);
    TEST_CHECK_S32(screen.panel.row_count, 0);
    TEST_CHECK(strcmp(screen.label.text[0], "Day 1 of Month 1, Year 1") == 0);
    TEST_CHECK_S32(screen.label.is_large[0], 1);
    TEST_CHECK(strncmp(screen.label.text[1], "Target:", 7) == 0);

    TEST_TALLY_BEGIN();
    for (s32 row = 1; row < screen.label.row_count; ++row)
    {
        TEST_CHECK_S32(screen.label.is_large[row], 0);
        TEST_CHECK(screen.label.y[row] > screen.label.y[row - 1]);
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_presentation_skyline
// Purpose:  Checks the skyline: the towers around the tower stand clear of it,
//           of one another and of the streets the ships fly along, rise far
//           above the roof and fall far below it, and the base of the tower
//           stands under it alone. Also checks that the mesh of every box faces
//           out, so that back-face culling keeps the sides that are seen.
// Params:   none
// Returns:  nothing
// Reads:    skyline_get_box, mesh_build_skyline
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_skyline(void)
{
    // Half the length of a ship, which it never exceeds along any axis whichever way it
    // faces.
    const f32 ship_reach = 8.0f;
    const f32 tower_min = WORLD_CENTER_F32 - (f32)(TOWER_SIZE / 2);
    const f32 tower_max = WORLD_CENTER_F32 + (f32)(TOWER_SIZE / 2);
    const f32 dock = (f32)(TOWER_SIZE / 2 + SHIP_DOCK_DEPTH);

    Vec3 min[SKYLINE_BOX_COUNT];
    Vec3 max[SKYLINE_BOX_COUNT];

    TEST_TALLY_BEGIN();
    for (s32 box = 0; box < SKYLINE_BOX_COUNT; ++box)
    {
        Color tone;
        skyline_get_box(box, &min[box], &max[box], &tone);

        TEST_CHECK(min[box].x < max[box].x && min[box].y < max[box].y && min[box].z < max[box].z);
        TEST_CHECK(min[box].z <= (f32)SKYLINE_BOTTOM_Z);
    }
    TEST_TALLY_END();

    const s32 base = SKYLINE_BOX_COUNT - 1;

    TEST_CHECK_F32(min[base].x, tower_min, EPSILON);
    TEST_CHECK_F32(max[base].x, tower_max, EPSILON);
    TEST_CHECK_F32(min[base].y, tower_min, EPSILON);
    TEST_CHECK_F32(max[base].y, tower_max, EPSILON);
    TEST_CHECK(max[base].z <= 0.0f);

    TEST_TALLY_BEGIN();
    for (s32 box = 0; box < SKYLINE_TOWER_COUNT; ++box)
    {
        const Vec3 center = vec3_scale(0.5f, vec3_add(min[box], max[box]));
        const f32 offset_x = center.x - WORLD_CENTER_F32;
        const f32 offset_y = center.y - WORLD_CENTER_F32;
        const f32 street_x = f32_max(tower_min - max[box].x, min[box].x - tower_max);
        const f32 street_y = f32_max(tower_min - max[box].y, min[box].y - tower_max);

        // Every tower rises hundreds of cells above the roof.
        TEST_CHECK(max[box].z >= (f32)ROOF_Z + 300.0f);

        // It stands a street away from the tower, at the least.
        TEST_CHECK(f32_max(street_x, street_y) >= (f32)SKYLINE_STREET_WIDTH - EPSILON);

        for (s32 other = 0; other < SKYLINE_TOWER_COUNT; ++other)
        {
            if (other == box)
            {
                continue;
            }

            const f32 gap_x = f32_max(min[other].x - max[box].x, min[box].x - max[other].x);
            const f32 gap_y = f32_max(min[other].y - max[box].y, min[box].y - max[other].y);

            // Towers next to one another have a street between them.
            TEST_CHECK(f32_max(gap_x, gap_y) >= (f32)SKYLINE_STREET_WIDTH - EPSILON);
        }

        // No tower reaches into the strip along any side of the tower that a ship flies
        // down, for the whole length of the street.
        for (s32 side = -1; side <= 1; side += 2)
        {
            const f32 strip_min = WORLD_CENTER_F32 + (f32)side * dock - ship_reach;
            const f32 strip_max = WORLD_CENTER_F32 + (f32)side * dock + ship_reach;

            TEST_CHECK(max[box].x <= strip_min || min[box].x >= strip_max);
            TEST_CHECK(max[box].y <= strip_min || min[box].y >= strip_max);
        }

        // The towers stand on the eight squares around the tower, one on each.
        TEST_CHECK(f32_abs(offset_x) > 1.0f || f32_abs(offset_y) > 1.0f);
    }
    TEST_TALLY_END();

    static SkylineVertex vertex[MESH_SKYLINE_VERTEX_COUNT];
    mesh_build_skyline(vertex);

    s32 outward_count = 0;

    for (s32 triangle = 0; triangle < MESH_SKYLINE_VERTEX_COUNT / 3; ++triangle)
    {
        const SkylineVertex *corner = &vertex[triangle * 3];
        const Vec3 a = vec3_make(corner[0].position[0],
                                 corner[0].position[1],
                                 corner[0].position[2]);
        const Vec3 b = vec3_make(corner[1].position[0],
                                 corner[1].position[1],
                                 corner[1].position[2]);
        const Vec3 c = vec3_make(corner[2].position[0],
                                 corner[2].position[1],
                                 corner[2].position[2]);
        const Vec3 normal = vec3_make(corner[0].normal[0],
                                      corner[0].normal[1],
                                      corner[0].normal[2]);
        const Vec3 winding = vec3_cross(vec3_subtract(b, a), vec3_subtract(c, a));

        // Counter-clockwise as seen from outside: the winding points along the normal.
        if (vec3_dot(winding, normal) > 0.0f && normal.z > -0.5f)
        {
            ++outward_count;
        }
    }

    TEST_CHECK_S32(outward_count, MESH_SKYLINE_VERTEX_COUNT / 3);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_clouds
// Purpose:  Checks the cloud texture: it is gray and opaque, spans most of the
//           range from shadow to light, and tiles without a seam.
// Params:   none
// Returns:  nothing
// Reads:    mesh_build_cloud_texels
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_clouds(void)
{
    static u8 texels[MESH_CLOUD_TEXTURE_SIZE * MESH_CLOUD_TEXTURE_SIZE * 4];
    mesh_build_cloud_texels(texels);

    const s32 last = MESH_CLOUD_TEXTURE_SIZE - 1;
    s32 lowest = 255;
    s32 highest = 0;
    s32 gray_count = 0;
    s32 seam_step_max = 0;

    for (s32 y = 0; y < MESH_CLOUD_TEXTURE_SIZE; ++y)
    {
        for (s32 x = 0; x < MESH_CLOUD_TEXTURE_SIZE; ++x)
        {
            const u8 *texel = &texels[(y * MESH_CLOUD_TEXTURE_SIZE + x) * 4];

            if (texel[0] == texel[1] && texel[1] == texel[2] && texel[3] == 255)
            {
                ++gray_count;
            }

            lowest = texel[0] < lowest ? texel[0] : lowest;
            highest = texel[0] > highest ? texel[0] : highest;
        }
    }

    // Across the edges, neighbours differ no more than neighbours inside do.
    for (s32 index = 0; index < MESH_CLOUD_TEXTURE_SIZE; ++index)
    {
        const s32 across_x = (
            texels[(index * MESH_CLOUD_TEXTURE_SIZE + last) * 4] -
            texels[(index * MESH_CLOUD_TEXTURE_SIZE) * 4]
        );
        const s32 across_y = (
            texels[(last * MESH_CLOUD_TEXTURE_SIZE + index) * 4] -
            texels[index * 4]
        );
        const s32 step = s32_max(across_x < 0 ? -across_x : across_x,
                                 across_y < 0 ? -across_y : across_y);

        seam_step_max = s32_max(seam_step_max, step);
    }

    TEST_CHECK_S32(gray_count, MESH_CLOUD_TEXTURE_SIZE * MESH_CLOUD_TEXTURE_SIZE);
    TEST_CHECK(highest - lowest >= 160);
    TEST_CHECK(seam_step_max <= 24);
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
    MemoryArena *arena = test_get_arena();
    SectorQuadTable quad;
    sector_quad_table_init(&quad, arena, MESH_SECTOR_QUAD_CAPACITY);
    VoxelVertexTable vertex;
    voxel_vertex_table_init(&vertex,
                            arena,
                            MESH_SECTOR_QUAD_CAPACITY * SECTOR_VERTEX_COUNT_PER_QUAD);
    world_init_tables(&world);

    // Sector (2, 1) starts at cell (64, 32).
    world_set_block(&world, 70, 40, 200, BLOCK_TYPE_COMPASS);
    world_set_block(&world, 64, 32, 0, BLOCK_TYPE_METAL1);
    world_set_block(&world, 65, 32, 0, BLOCK_TYPE_METAL1);
    world_calculate_direction_masks(&world);

    mesh_build_sector_quads(&world, sector_index, &quad);

    // Two blocks share one pair of faces: 2 * 6 - 2 visible, plus the six
    // faces of the compass. Rows are ordered by cell, then by direction.
    TEST_CHECK_S32(quad.row_count, 10 + 6);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < 6 && quad.row_count == 16; ++row)
    {
        const s32 compass_row = 10 + row;

        TEST_CHECK_S32(quad.local_x[compass_row], 6);
        TEST_CHECK_S32(quad.local_y[compass_row], 8);
        TEST_CHECK_S32(quad.local_z[compass_row], 200);
        TEST_CHECK_S32(quad.direction[compass_row], row);
        TEST_CHECK_S32(quad.face_type[compass_row], BLOCK_FACE_TYPE[BLOCK_TYPE_COMPASS][row]);
    }
    TEST_TALLY_END();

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
    TEST_CHECK(mesh_encode_face_texture_index(
        (FaceType)(FACE_TYPE_NONE - 1)) == (u32)FACE_TYPE_NONE);
    TEST_CHECK(mesh_encode_face_texture_index(
        (FaceType)(FACE_TYPE_NONE + 1)) == (u32)FACE_TYPE_NONE + 1u);
    TEST_CHECK(mesh_encode_face_texture_index((FaceType)(FACE_TYPE_COUNT - 1)) ==
               (u32)FACE_TYPE_COUNT - 1u);

    // Every other sector is empty.
    mesh_build_sector_quads(&world, 0, &quad);
    mesh_build_sector_vertices(&quad, &vertex);

    TEST_CHECK_S32(quad.row_count, 0);
    TEST_CHECK_S32(vertex.row_count, 0);

    world_quit(&world);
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

    MemoryArena *arena = test_get_arena();
    SectorQuadTable quad;
    sector_quad_table_init(&quad, arena, MESH_SECTOR_QUAD_CAPACITY);
    VoxelVertexTable vertex;
    voxel_vertex_table_init(&vertex,
                            arena,
                            MESH_SECTOR_QUAD_CAPACITY * SECTOR_VERTEX_COUNT_PER_QUAD);

    TEST_TALLY_BEGIN();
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
    TEST_TALLY_END();

    TEST_CHECK_S32(invalid_count, 0);
    TEST_CHECK_S32(total_vertex_count, TEST_MESH_VERTEX_COUNT);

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

    TEST_TALLY_BEGIN();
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
            const f32 e0[3] = {
                (b->position[0] - a->position[0]) * pixels_per_cell,
                (b->position[1] - a->position[1]) * pixels_per_cell,
                (b->position[2] - a->position[2]) * pixels_per_cell
            };
            const f32 e1[3] = {
                (corner->position[0] - a->position[0]) * pixels_per_cell,
                (corner->position[1] - a->position[1]) * pixels_per_cell,
                (corner->position[2] - a->position[2]) * pixels_per_cell
            };
            const f32 cross_x = e0[1] * e1[2] - e0[2] * e1[1];
            const f32 cross_y = e0[2] * e1[0] - e0[0] * e1[2];
            const f32 cross_z = e0[0] * e1[1] - e0[1] * e1[0];
            const f32 surface = f32_abs(cross_x) + f32_abs(cross_y) + f32_abs(cross_z);
            const f32 texture = f32_abs(
                (((b->uv[0] - a->uv[0]) * (corner->uv[1] - a->uv[1]) -
                  (b->uv[1] - a->uv[1]) * (corner->uv[0] - a->uv[0])) *
                 texels *
                 texels)
            );

            TEST_CHECK_F32(texture, surface, 1e-2f);
        }
    }
    TEST_TALLY_END();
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
    model_vertex_table_init(&vertex,
                            test_get_arena(),
                            MESH_MODEL_VERTEX_CAPACITY,
                            MESH_MODEL_SOURCE_CAPACITY);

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

    // Every actor model's texture is there, one for each look and gender.
    TEST_TALLY_BEGIN();
    for (s32 model_index = 0; model_index < ACTOR_MODEL_COUNT; ++model_index)
    {
        SDL_snprintf(path,
                     sizeof(path),
                     "%stextures/actor/%s.png",
                     test_get_asset_directory(),
                     ACTOR_TEXTURE_NAME[model_index]);

        FILE *texture_file = fopen(path, "rb");

        TEST_CHECK(texture_file != NULL);

        if (texture_file != NULL)
        {
            fclose(texture_file);
        }
    }
    TEST_TALLY_END();

    // The bodies of men, women, boys and girls: on the pixel grid, within the
    // actors' colliders. Grown bodies share one head and height, so that what is worn
    // on the head fits either; children, who wear nothing, are smaller, with a head of
    // their own, and fit a child's collider. A man's or boy's shoulders stand out past
    // the head; a woman or girl is slimmer below the head throughout, no part broader
    // than the head.
    f32 body_width[ACTOR_BODY_COUNT] = { 0.0f, 0.0f, 0.0f, 0.0f };

    TEST_TALLY_BEGIN();
    for (s32 body = 0; body < ACTOR_BODY_COUNT; ++body)
    {
        const s32 gender = body % GENDER_COUNT;
        const int is_child = body >= GENDER_COUNT;
        // The top of the shoulders, the bottom of the head a little above it, and the
        // top of the body and half its width.
        const f32 shoulder_top = (is_child ? 2.0f : 14.0f) / (f32)CELL_SIZE_IN_PIXELS;
        const f32 head_bottom = shoulder_top + 6.0f / (f32)CELL_SIZE_IN_PIXELS;
        const f32 expected_top = (
            is_child
            ? LIFE_CHILD_HALF_HEIGHT
            : 58.0f / (f32)CELL_SIZE_IN_PIXELS
        );
        const f32 expected_head = (is_child ? 14.0f : 18.0f) / (f32)CELL_SIZE_IN_PIXELS;
        f32 widest = 0.0f;
        f32 widest_low = f32_infinity();
        f32 widest_high = -f32_infinity();
        f32 head_width = 0.0f;
        f32 top = -f32_infinity();

        SDL_snprintf(path,
                     sizeof(path),
                     "%smodel/actor_%s.obj",
                     test_get_asset_directory(),
                     ACTOR_BODY_FILE_NAME[body]);

        TEST_CHECK(mesh_load_model(path, &vertex));
        TEST_CHECK(vertex.row_count > 0);

        test_presentation_pixel_grid(&vertex, ACTOR_TEXTURE_SIZE);

        for (s32 row = 0; row < vertex.row_count; ++row)
        {
            const ModelVertex *model_vertex = &vertex.vertex[row];
            const f32 *position = model_vertex->position;
            const f32 side = f32_abs(position[1]);
            const f32 normal_length_squared =
                model_vertex->normal[0] * model_vertex->normal[0] +
                model_vertex->normal[1] * model_vertex->normal[1] +
                model_vertex->normal[2] * model_vertex->normal[2];

            // It fits inside the actors' colliders, give or take.
            TEST_CHECK(f32_abs(position[0]) <= 1.0f);
            TEST_CHECK(f32_abs(position[1]) <= 1.0f);
            TEST_CHECK(f32_abs(position[2]) <= 1.0f);
            TEST_CHECK_F32(normal_length_squared, 1.0f, 1e-2f);
            TEST_CHECK(model_vertex->uv[0] >= 0.0f && model_vertex->uv[0] <= 1.0f);
            TEST_CHECK(model_vertex->uv[1] >= 0.0f && model_vertex->uv[1] <= 1.0f);

            top = f32_max(top, position[2]);
            head_width = position[2] >= head_bottom ? f32_max(head_width, side) : head_width;

            // A child fits a child's collider.
            if (is_child)
            {
                TEST_CHECK(f32_abs(position[0]) <= LIFE_CHILD_RADIUS && side <= LIFE_CHILD_RADIUS);
                TEST_CHECK(f32_abs(position[2]) <= LIFE_CHILD_HALF_HEIGHT);
            }

            // Below the top of the shoulders is the body.
            if (position[2] < shoulder_top)
            {
                body_width[body] = f32_max(body_width[body], side);
            }

            if (side > widest)
            {
                widest = side;
                widest_low = position[2];
                widest_high = position[2];
            }
            else if (side == widest)
            {
                widest_low = f32_min(widest_low, position[2]);
                widest_high = f32_max(widest_high, position[2]);
            }
        }

        TEST_CHECK_F32(top, expected_top, 0.0f);
        TEST_CHECK_F32(head_width, expected_head, 0.0f);

        if (gender == GENDER_MALE)
        {
            TEST_CHECK(widest > head_width);
            TEST_CHECK(widest_high > 0.0f);
        }
        else
        {
            TEST_CHECK_F32(widest, head_width, 0.0f);
            TEST_CHECK(widest_low >= head_bottom - 6.0f / (f32)CELL_SIZE_IN_PIXELS);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(body_width[ACTOR_BODY_FEMALE] < body_width[ACTOR_BODY_MALE]);
    TEST_CHECK(body_width[ACTOR_BODY_GIRL] < body_width[ACTOR_BODY_BOY]);
    TEST_CHECK(body_width[ACTOR_BODY_BOY] < body_width[ACTOR_BODY_MALE]);

    // What is worn stands a whole number of pixels above the actor's center, and
    // shares its center and heading, so their pixels line up.
    {
        TEST_TALLY_BEGIN();
        for (s32 slot = 0; slot < EQUIPMENT_SLOT_COUNT; ++slot)
        {
            const f32 pixels = EQUIPMENT_SLOT_HEIGHT[slot] * (f32)CELL_SIZE_IN_PIXELS;

            TEST_CHECK_F32(pixels, f32_floor(pixels), 0.0f);
        }
        TEST_TALLY_END();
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

        TEST_TALLY_BEGIN();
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
        TEST_TALLY_END();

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

            deck_vertex_count += (
                z == 1.0f &&
                vertex.vertex[row].normal[2] > 0.5f &&
                x >= -2.0f &&
                x <= 2.0f
            );

            in_the_way_count += (
                x > -4.0f &&
                x < 2.0f &&
                y > -1.0f &&
                y < 1.0f &&
                z > 1.0f &&
                z < 3.0f
            );
        }

        TEST_CHECK(deck_vertex_count > 0);
        TEST_CHECK_S32(in_the_way_count, 0);

        // A hoverbike rests on its bottom on the same grid of pixels. Its raider rides
        // standing in its cabin: it has a deck HOVERBIKE_DECK_HEIGHT above its
        // bottom, and nothing stands where the rider stands, HOVERBIKE_CABIN_OFFSET
        // ahead of its center, or on the way from there out through the hatch in its
        // left side, at +Y. Hanging HOVERBIKE_STANDOFF out from the cell inside a
        // breach, its left side to it, that side reaches to within a quarter of a cell
        // of the wall, the half cell out to the cell's edge and the cell of the wall
        // beyond, and no further; and the right side reaches no further than the left.
        SDL_snprintf(path, sizeof(path), "%smodel/hoverbike.obj", test_get_asset_directory());

        TEST_CHECK(mesh_load_model(path, &vertex));
        TEST_CHECK(vertex.row_count > 0);

        test_presentation_pixel_grid(&vertex, HOVERBIKE_TEXTURE_SIZE);

        // Room the rider takes, about the middle of the cabin, up from the deck.
        const f32 rider_half_width = 0.40f;
        const f32 rider_height = RAIDER_CENTER_HEIGHT * 2.0f;
        f32 bike_lowest = f32_infinity();
        f32 bike_left = -f32_infinity();
        f32 bike_right = f32_infinity();
        // Reach of the deck under the cabin, either side of where the rider stands
        // along the hoverbike, and out towards the hatch.
        f32 bike_deck_back = f32_infinity();
        f32 bike_deck_front = -f32_infinity();
        f32 bike_deck_left = -f32_infinity();
        s32 bike_in_the_way_count = 0;

        for (s32 row = 0; row < vertex.row_count; ++row)
        {
            const f32 x = vertex.vertex[row].position[0];
            const f32 y = vertex.vertex[row].position[1];
            const f32 z = vertex.vertex[row].position[2];

            bike_lowest = f32_min(bike_lowest, z);
            bike_left = f32_max(bike_left, y);
            bike_right = f32_min(bike_right, y);

            if (z == HOVERBIKE_DECK_HEIGHT &&
                vertex.vertex[row].normal[2] > 0.5f &&
                f32_abs(x - HOVERBIKE_CABIN_OFFSET) <= rider_half_width * 2.0f)
            {
                bike_deck_back = f32_min(bike_deck_back, x);
                bike_deck_front = f32_max(bike_deck_front, x);
                bike_deck_left = f32_max(bike_deck_left, y);
            }

            bike_in_the_way_count += (
                y > -rider_half_width &&
                x > HOVERBIKE_CABIN_OFFSET - rider_half_width &&
                x < HOVERBIKE_CABIN_OFFSET + rider_half_width &&
                z > HOVERBIKE_DECK_HEIGHT &&
                z < HOVERBIKE_DECK_HEIGHT + rider_height
            );
        }

        TEST_CHECK_F32(bike_lowest, 0.0f, 1e-4f);
        TEST_CHECK(bike_deck_back < HOVERBIKE_CABIN_OFFSET - rider_half_width);
        TEST_CHECK(bike_deck_front > HOVERBIKE_CABIN_OFFSET + rider_half_width);
        TEST_CHECK(bike_deck_left > rider_half_width);
        TEST_CHECK_S32(bike_in_the_way_count, 0);
        TEST_CHECK(bike_left < HOVERBIKE_STANDOFF - 0.5f);
        TEST_CHECK(bike_left > HOVERBIKE_STANDOFF - 0.75f);
        TEST_CHECK(-bike_right <= bike_left);
    }

    // Each item has a model of its own. It stands on the ground, faces outward, as
    // culling requires, and is small enough to pass for something carried, or to
    // sit on the body if it is equipment.
    {
        TEST_TALLY_BEGIN();
        // The renderer stops the game over a missing or misshapen texture: it must
        // be a PNG of the size of the item texture array.
        for (s32 layer = 0; layer < ITEM_TEXTURE_LAYER_COUNT; ++layer)
        {
            SDL_snprintf(path,
                         sizeof(path),
                         "%stextures/item/%s.png",
                         test_get_asset_directory(),
                         ITEM_TEXTURE_NAME[layer]);

            {
                FILE *texture = fopen(path, "rb");
                unsigned char header[24];

                TEST_CHECK(texture != NULL);

                if (texture != NULL)
                {
                    TEST_CHECK(fread(header, 1, sizeof(header), texture) == sizeof(header));
                    TEST_CHECK(memcmp(header, "\x89PNG", 4) == 0);
                    TEST_CHECK_S32(
                        (header[16] << 24) | (header[17] << 16) | (header[18] << 8) | header[19],
                        ITEM_TEXTURE_SIZE);
                    TEST_CHECK_S32(
                        (header[20] << 24) | (header[21] << 16) | (header[22] << 8) | header[23],
                        ITEM_TEXTURE_SIZE);

                    fclose(texture);
                }
            }
        }
        TEST_TALLY_END();

        TEST_TALLY_BEGIN();
        for (s32 item_type = 0; item_type < ITEM_TYPE_COUNT; ++item_type)
        {
            const int is_equipment = ITEM_CATEGORY[item_type] == ITEM_CATEGORY_EQUIPMENT;
            const f32 radius_max = (
                is_equipment
                ? EQUIPMENT_FOOTPRINT_RADIUS
                : ITEM_FOOTPRINT_RADIUS
            );
            const f32 height_max = (
                is_equipment
                ? EQUIPMENT_MODEL_HEIGHT_MAX
                : ITEM_MODEL_HEIGHT_MAX
            );
            f32 signed_volume = 0.0f;
            f32 lowest = f32_infinity();

            SDL_snprintf(path,
                         sizeof(path),
                         "%smodel/%s.obj",
                         test_get_asset_directory(),
                         ITEM_TYPE_NAME[item_type]);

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
        TEST_TALLY_END();
    }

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
    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    Debug debug;
    memset(&debug, 0, sizeof(debug));

    for (s32 row = 0; row < PLATFORM_KEY_BINDING_COUNT; ++row)
    {
        bound_count += (
            PLATFORM_KEY_BINDING_TABLE[row].scancode == SDL_SCANCODE_GRAVE &&
            PLATFORM_KEY_BINDING_TABLE[row].button == BUTTON_TYPE_GRAVE
        );
        bound_count += (
            PLATFORM_KEY_BINDING_TABLE[row].scancode == SDL_SCANCODE_RETURN &&
            PLATFORM_KEY_BINDING_TABLE[row].button == BUTTON_TYPE_RETURN
        );
    }

    TEST_CHECK_S32(bound_count, 2);

    debug_init(&debug, test_get_arena(), test_get_world());

    TEST_CHECK(!debug.is_visible);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(debug.line.row_count > 0);

    TEST_TALLY_BEGIN();
    for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
    {
        TEST_CHECK_S32(debug.option[option], DEBUG_OPTION_TABLE[option].is_on_at_start);

        // Out of debug mode no option acts, whatever its setting.
        TEST_CHECK(!debug_option_is_active(&debug, (DebugOption)option));
    }
    TEST_TALLY_END();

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
    TEST_CHECK(strcmp(debug.reply, "flying 0  areas 1  routes 0  info 1  breaches 1") == 0);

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

    // The time command asks for a time of day, which waits for the application.
    TEST_CHECK(debug.time_request < 0.0f);
    debug_run_command(&debug, "time 0.7");
    TEST_CHECK_F32(debug.time_request, 0.7f, 1e-6f);
    debug.time_request = -1.0f;
    debug_run_command(&debug, "time 1.5");
    TEST_CHECK(debug.time_request < 0.0f);
    debug_run_command(&debug, "time dusk");
    TEST_CHECK(debug.time_request < 0.0f);

    debug_run_command(&debug, "help");
    TEST_CHECK(strcmp(
        debug.reply,
        "Commands: set <option> 0|1, list, time <share>, spawn <kind> ..., help") == 0);

    // An empty command leaves the last answer.
    debug_run_command(&debug, "   ");
    TEST_CHECK(strcmp(
        debug.reply,
        "Commands: set <option> 0|1, list, time <share>, spawn <kind> ..., help") == 0);

    // The lines of the areas are drawn only with their option on.
    TEST_CHECK_S32(debug_get_first_line_row(&debug), 0);

    debug_run_command(&debug, "set areas 0");
    TEST_CHECK_S32(debug_get_first_line_row(&debug), debug.static_row_count);

    debug_run_command(&debug, "set areas 1");

    // The routes are drawn only with their option on.
    debug_run_command(&debug, "set routes 0");
    debug_update(&debug, test_get_world(), &population);

    // The breaches are marked, a box each, and there are no hoverbikes in flight yet.
    TEST_CHECK_S32(debug.line.row_count,
                   debug.static_row_count + test_get_world()->breach.row_count * 24);

    debug_run_command(&debug, "set breaches 0");
    debug_update(&debug, test_get_world(), &population);
    TEST_CHECK_S32(debug.line.row_count, debug.static_row_count);

    // The screen: in debug mode a panel with the last answer above how to start
    // typing, after the info; the info goes with its option; and nothing of debug
    // mode out of it.
    menu_init(&menu);
    control.position = vec3_make(1.0f, 2.0f, 3.0f);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.panel.row_count, 1 + SCREEN_CROSSHAIR_PANEL_COUNT);
    TEST_CHECK_S32(screen.label.row_count, 4 + 2);
    TEST_CHECK(strcmp(screen.label.text[4], debug.reply) == 0);
    TEST_CHECK(strncmp(screen.label.text[5], "Enter", 5) == 0);
    TEST_CHECK(screen.panel.x[0] >= 0.0f && screen.panel.x[0] + screen.panel.width[0] <= 1000.0f);
    TEST_CHECK(screen.panel.y[0] >= 0.0f && screen.panel.y[0] + screen.panel.height[0] <= 800.0f);

    debug.is_typing = true;
    SDL_strlcpy(debug.command, "set info", sizeof(debug.command));
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK(strcmp(screen.label.text[5], "> set info_") == 0);
    debug.is_typing = false;

    debug_run_command(&debug, "set info 0");
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.label.row_count, 2);

    // With the menu open the command line is hidden, and Enter does not start a
    // command, but one already being typed stays shown.
    menu.is_open = true;
    menu.page = MENU_PAGE_SYSTEM;

    {
        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL, NULL);
        const s32 menu_labels = screen.label.row_count;
        const s32 menu_panels = screen.panel.row_count;

        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
        TEST_CHECK_S32(screen.label.row_count, menu_labels);
        TEST_CHECK_S32(screen.panel.row_count, menu_panels);

        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        test_presentation_press(&platform, BUTTON_TYPE_RETURN);
        debug_update_input(&debug, &platform, false);
        TEST_CHECK(!debug.is_typing);

        debug.is_typing = true;
        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
        TEST_CHECK_S32(screen.label.row_count, menu_labels + 2);
        debug.is_typing = false;
    }

    menu.is_open = false;
    debug_run_command(&debug, "set info 1");
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_visible);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.label.row_count, 0);
    TEST_CHECK_S32(screen.panel.row_count, SCREEN_CROSSHAIR_PANEL_COUNT);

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
    TEST_CHECK(strcmp(interact_describe_needs(1.0f, 1.0f, 1.0f),
                      "I'm well, judge, and nothing troubles me.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(NEED_CONSUME_BELOW, 0.9f, 0.9f),
                      "I'm well, judge, and nothing troubles me.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.5f, 0.9f, 0.9f),
                      "I could do with a ration soon.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.9f, 0.2f, 0.5f),
                      "I'm thirsty, judge, and I need water.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.5f, 0.5f, 0.05f),
                      "I can hardly stand and need rest now.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.3f, 0.3f, 0.3f),
                      "I'm hungry, judge, and I need a ration.") == 0);
    TEST_CHECK(strcmp(interact_describe_needs(0.9f, 0.0f, 0.9f),
                      "I'm parched and won't last without water.") == 0);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_interact_place
// Purpose:  Puts an actor a distance straight along where the camera looks, level
//           with the camera, and everyone else but the player's judge far out of
//           reach.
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
        if (actor->actor_id[other] != population->judge_id)
        {
            actor->position[AXIS_Z][other] = control->position.z + 50.0f;
        }
    }

    actor->position[AXIS_X][row] = position.x;
    actor->position[AXIS_Y][row] = position.y;
    actor->position[AXIS_Z][row] = position.z;

    // Searches for who is near look at the actor grid, which places it anew.
    actor_grid_build(&population->actor_grid, &population->actor);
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
    test_init_population(&population);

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
    control.position = vec3_add(actor_table_get_position(actor, judge_row),
                                vec3_make(0.0f, 0.0f, 0.7f));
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
    TEST_CHECK_S32(interact_find_target(world,
                                        &population,
                                        control.position,
                                        quaternion_get_forward(control.orientation)),
                   friend_row);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);
    TEST_CHECK_S32(population.dialog.speaker_id, actor->actor_id[friend_row]);
    TEST_CHECK(strcmp(population.dialog.text, "I'm thirsty, judge, and I need water.") == 0);
    // It speaks under its name, and then what it is.
    {
        const char *name = nation_get_personal_name(nation, actor->name[friend_row]);

        TEST_CHECK(name != NULL);
        TEST_CHECK(name != NULL && strncmp(population.dialog.speaker, name, strlen(name)) == 0);
        TEST_CHECK(SDL_strcasestr(population.dialog.speaker, NATION_TYPE_NAME[nation]) != NULL);
        TEST_CHECK(population.dialog.speaker[0] >= 'A' && population.dialog.speaker[0] <= 'Z');
    }

    // What it said stays as it was said, however it fares after.
    need->water[need_row] = 1.0f;
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(strcmp(population.dialog.text, "I'm thirsty, judge, and I need water.") == 0);

    // The screen shows the speaker and the line on one panel, under the crosshair, and
    // the menu hides it.
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL, NULL);
    TEST_CHECK_S32(screen.panel.row_count, 1 + SCREEN_CROSSHAIR_PANEL_COUNT);
    TEST_CHECK_S32(screen.label.row_count, 2);
    TEST_CHECK(strcmp(screen.label.text[0], population.dialog.speaker) == 0);
    TEST_CHECK(strcmp(screen.label.text[1], population.dialog.text) == 0);
    TEST_CHECK(screen.panel.x[0] >= 0.0f && screen.panel.x[0] + screen.panel.width[0] <= 1000.0f);
    TEST_CHECK(screen.panel.y[0] >= 0.0f && screen.panel.y[0] + screen.panel.height[0] <= 800.0f);

    screen_update(&screen, &control, &menu, &population, 300.0f, 800.0f, NULL, NULL);
    TEST_CHECK(screen.panel.x[0] >= 0.0f && screen.panel.x[0] + screen.panel.width[0] <= 300.0f);

    menu.is_open = true;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL, NULL);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < screen.label.row_count; ++row)
    {
        TEST_CHECK(strcmp(screen.label.text[row], population.dialog.text) != 0);
    }
    TEST_TALLY_END();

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
    test_presentation_interact_place(&population,
                                     &control,
                                     friend_row,
                                     INTERACT_CLOSE_RANGE - 0.5f);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);

    test_presentation_interact_place(&population,
                                     &control,
                                     friend_row,
                                     INTERACT_CLOSE_RANGE + 0.5f);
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
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward),
                       TABLE_ROW_NONE);

        test_presentation_interact_place(&population, &control, friend_row, 1.0f);
        actor->position[AXIS_X][friend_row] += (radius + 0.1f) * right.x;
        actor->position[AXIS_Y][friend_row] += (radius + 0.1f) * right.y;
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward),
                       TABLE_ROW_NONE);

        test_presentation_interact_place(&population, &control, friend_row, 1.0f);
        actor->position[AXIS_X][friend_row] += (radius - 0.1f) * right.x;
        actor->position[AXIS_Y][friend_row] += (radius - 0.1f) * right.y;
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward),
                       friend_row);

        // Looking down past an agent's feet misses it.
        test_presentation_interact_place(&population, &control, friend_row, 1.5f);
        TEST_CHECK_S32(interact_find_target(world,
                                            &population,
                                            control.position,
                                            vec3_normalize(
                                                vec3_add(forward, vec3_make(0.0f, 0.0f, -3.0f)))),
                       TABLE_ROW_NONE);

        // The ray reaches an agent whose near side is in range though its center is
        // not, but not one wholly out of range.
        test_presentation_interact_place(&population,
                                         &control,
                                         friend_row,
                                         INTERACT_RANGE + radius - 0.1f);
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward),
                       friend_row);

        test_presentation_interact_place(&population,
                                         &control,
                                         friend_row,
                                         INTERACT_RANGE + radius + 0.1f);
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward),
                       TABLE_ROW_NONE);

        // Of two agents in line, the nearer one hides the farther.
        test_presentation_interact_place(&population, &control, friend_row, 2.2f);
        actor->position[AXIS_X][stranger_row] = control.position.x + 1.0f * forward.x;
        actor->position[AXIS_Y][stranger_row] = control.position.y + 1.0f * forward.y;
        actor->position[AXIS_Z][stranger_row] = control.position.z;
        actor_grid_build(&population.actor_grid, &population.actor);
        TEST_CHECK_S32(interact_find_target(world, &population, control.position, forward),
                       stranger_row);
    }

    // An agent of another nation will not tell another judge how it is.
    test_presentation_interact_place(&population, &control, stranger_row, 1.5f);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);
    TEST_CHECK(strcmp(population.dialog.text, "You are not my judge.") == 0);

    // Judges and traders answer too, under their names and what they are. The judge's
    // own trader speaks of trade as its ship goes round; another nation's trader and
    // judge keep to their own.
    {
        const NationType other_nation = (NationType)((nation + 1) % NATION_TYPE_COUNT);
        const s32 own_trader = actor_table_find_row(actor, population.ship.trader_id[nation]);
        const s32 other_trader = actor_table_find_row(actor,
                                                      population.ship.trader_id[other_nation]);
        s32 other_judge = TABLE_ROW_NONE;

        for (s32 row = 0; row < actor->row_count; ++row)
        {
            if (actor->actor_type[row] == ACTOR_TYPE_JUDGE &&
                actor->nation_type[row] == other_nation)
            {
                other_judge = row;
            }
        }

        struct
        {
            s32 row;
            ShipPhase phase;
            s32 stock;
            const char *role;
            const char *line;
        } talk[] =
        {
            {
                own_trader, SHIP_PHASE_UNLOADING, SHIP_RATION_STOCK, "trader",
                "I'll be open for trade soon, judge."
            },
            {
                own_trader, SHIP_PHASE_OPEN, SHIP_RATION_STOCK, "trader",
                "Bring me server blocks, and I'll give you food and water."
            },
            { own_trader, SHIP_PHASE_OPEN, 0, "trader", "I've sold all I brought this time." },
            {
                own_trader, SHIP_PHASE_LEAVING, SHIP_RATION_STOCK, "trader",
                "I'm done trading until I come back."
            },
            {
                other_trader, SHIP_PHASE_OPEN, SHIP_RATION_STOCK, "trader",
                "I trade only with my own people."
            },
            {
                other_judge, SHIP_PHASE_OPEN, SHIP_RATION_STOCK, "judge",
                "I rule my own people, judge, as you rule yours."
            }
        };

        TEST_CHECK(own_trader != TABLE_ROW_NONE &&
                   other_trader != TABLE_ROW_NONE &&
                   other_judge != TABLE_ROW_NONE);

        TEST_TALLY_BEGIN();
        for (s32 index = 0; index < (s32)(sizeof(talk) / sizeof(talk[0])); ++index)
        {
            const s32 row = talk[index].row;
            const char *name = nation_get_personal_name(actor->nation_type[row], actor->name[row]);

            population.ship.phase[actor->nation_type[row]] = (u8)talk[index].phase;
            population.ship.ration_stock[actor->nation_type[row]] = talk[index].stock;
            population.ship.water_stock[actor->nation_type[row]] = talk[index].stock;

            // A conversation still open from before is ended first.
            if (population.dialog.is_open)
            {
                test_presentation_press(&platform, BUTTON_TYPE_NONE);
                test_presentation_press(&platform, BUTTON_TYPE_F);
                interact_update(world, &population, &control, &platform, true);
            }

            test_presentation_interact_place(&population, &control, row, 1.5f);
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            test_presentation_press(&platform, BUTTON_TYPE_F);
            interact_update(world, &population, &control, &platform, true);

            TEST_CHECK(population.dialog.is_open);
            TEST_CHECK_S32(population.dialog.speaker_id, actor->actor_id[row]);
            TEST_CHECK(name != NULL && strncmp(population.dialog.speaker, name, strlen(name)) == 0);
            TEST_CHECK(strstr(population.dialog.speaker, talk[index].role) != NULL);
            TEST_CHECK(strcmp(population.dialog.text, talk[index].line) == 0);
        }
        TEST_TALLY_END();

        // The player's own judge, whose eyes the ray starts from, is never the one it
        // looks at.
        test_presentation_interact_place(&population,
                                         &control,
                                         stranger_row,
                                         INTERACT_RANGE + 5.0f);
        TEST_CHECK_S32(interact_find_target(world,
                                            &population,
                                            control.position,
                                            quaternion_get_forward(control.orientation)),
                       TABLE_ROW_NONE);
    }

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
        TEST_CHECK_F32(world_cast_ray(world,
                                      control.position,
                                      quaternion_get_forward(control.orientation),
                                      INTERACT_RANGE),
                       0.5f,
                       1e-4f);
        TEST_CHECK_S32(interact_find_target(world,
                                            &population,
                                            control.position,
                                            quaternion_get_forward(control.orientation)),
                       TABLE_ROW_NONE);

        // Turned away from the block, the ray runs its full length.
        TEST_CHECK_F32(world_cast_ray(world, control.position, vec3_make(-1.0f, 0.0f, 0.0f), 0.9f),
                       0.9f,
                       1e-4f);

        // Inside a block, the ray stops at once.
        TEST_CHECK_F32(world_cast_ray(world,
                                      vec3_add(control.position, vec3_make(1.0f, 0.0f, 0.0f)),
                                      vec3_make(1.0f, 0.0f, 0.0f),
                                      INTERACT_RANGE),
                       0.0f,
                       0.0f);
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

    TEST_TALLY_BEGIN();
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
    TEST_TALLY_END();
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
    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_tables(&population);
    memset(&debug, 0, sizeof(debug));
    menu_init(&menu);

    screen.measure_text = test_presentation_measure_text;
    debug.is_visible = true;

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < 3; ++index)
    {
        const f32 width = widths[index];
        const f32 height = 768.0f;

        // How to start typing, with no answer yet.
        debug.reply[0] = '\0';
        debug.is_typing = false;
        screen_update(&screen, &control, &menu, &population, width, height, &debug, NULL);
        TEST_CHECK_S32(screen.panel.row_count, 1 + SCREEN_CROSSHAIR_PANEL_COUNT);
        TEST_CHECK_S32(screen.label.row_count, 1);
        test_presentation_check_text_panel(&screen, 0, 0, 1, width, height);
        TEST_CHECK_F32(screen.panel.y[0] + screen.panel.height[0], height - 16.0f, 1e-3f);
        TEST_CHECK_F32(screen.panel.x[0], 16.0f, 0.0f);

        // A long answer above a long command.
        debug_run_command(&debug, "list");
        debug.is_typing = true;
        SDL_strlcpy(debug.command,
                    "set routes 0 and then a great deal more typed past the edge",
                    sizeof(debug.command));
        screen_update(&screen, &control, &menu, &population, width, height, &debug, NULL);
        TEST_CHECK_S32(screen.label.row_count, 2);
        test_presentation_check_text_panel(&screen, 0, 0, 2, width, height);

        {
            const char *text = screen.label.text[1];
            const size_t length = strlen(text);

            TEST_CHECK(length >= 2 && strcmp(text + length - 2, "e_") == 0);
        }

        // The dialog, with the longest line an agent says.
        dialog_open(&population.dialog,
                    1,
                    "Eagle agent, Religious",
                    "I'm parched and won't last without water.");
        debug.is_visible = false;
        screen_update(&screen, &control, &menu, &population, width, height, &debug, NULL);
        TEST_CHECK_S32(screen.panel.row_count, 1 + SCREEN_CROSSHAIR_PANEL_COUNT);
        TEST_CHECK_S32(screen.label.row_count, 2);
        test_presentation_check_text_panel(&screen, 0, 0, 2, width, height);
        TEST_CHECK_F32(screen.panel.x[0] + screen.panel.width[0] / 2.0f, width / 2.0f, 1e-3f);

        dialog_close(&population.dialog);
        debug.is_visible = true;
    }
    TEST_TALLY_END();
}

// ----------------------------------------------------------------------------
// Function: test_presentation_voxel_design_mesh
// Purpose:  Checks the model of a voxel design: a face for every side of a voxel
//           that is seen and none for the sides voxels share or that lie against
//           the head, every corner on the pixel grid, every face on the middle of
//           the texel of its color and direction, and those texels shaded as the
//           faces look.
// Params:   none
// Returns:  nothing
// Reads:    DESIGN_FACE_SHADE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_voxel_design_mesh(void)
{
    static VoxelDesign design;
    static u8 texels[MESH_DESIGN_TEXTURE_WIDTH * MESH_DESIGN_TEXTURE_HEIGHT * 4];
    static const u8 gold[3] = { 198, 156, 54 };
    static const u8 gray[3] = { 100, 100, 100 };
    ModelVertexTable vertex;
    model_vertex_table_init(&vertex,
                            test_get_arena(),
                            MESH_MODEL_VERTEX_CAPACITY,
                            MESH_MODEL_SOURCE_CAPACITY);

    voxel_design_clear(&design);
    mesh_build_voxel_design(&design, &vertex);
    TEST_CHECK_S32(vertex.row_count, 0);

    // One voxel floating clear of the head: six faces.
    TEST_CHECK(voxel_design_paint(&design, 0, 0, 30, gold));
    mesh_build_voxel_design(&design, &vertex);
    TEST_CHECK_S32(vertex.row_count, 6 * SECTOR_VERTEX_COUNT_PER_QUAD);

    // A second beside it hides the side they share on each.
    TEST_CHECK(voxel_design_paint(&design, 1, 0, 30, gray));
    mesh_build_voxel_design(&design, &vertex);
    TEST_CHECK_S32(vertex.row_count, 10 * SECTOR_VERTEX_COUNT_PER_QUAD);

    TEST_TALLY_BEGIN();
    for (s32 row = 0; row < vertex.row_count; ++row)
    {
        const ModelVertex *corner = &vertex.vertex[row];

        for (s32 axis = 0; axis < 3; ++axis)
        {
            const f32 pixels = corner->position[axis] * (f32)CELL_SIZE_IN_PIXELS;

            TEST_CHECK_F32(pixels, f32_floor(pixels + 0.5f), 1e-4f);
        }

        // Gold is the first color, gray the second; the row is the direction.
        const f32 column = corner->uv[0] * (f32)MESH_DESIGN_TEXTURE_WIDTH - 0.5f;
        const f32 line = corner->uv[1] * (f32)MESH_DESIGN_TEXTURE_HEIGHT - 0.5f;
        const s32 direction = (s32)(line + 0.5f);

        TEST_CHECK(column == 0.0f || column == 1.0f);
        TEST_CHECK(direction >= 0 && direction < DIRECTION_COUNT);
        TEST_CHECK_F32(corner->normal[0], (f32)DIRECTION_NORMAL[direction][AXIS_X], 1e-6f);
        TEST_CHECK_F32(corner->normal[1], (f32)DIRECTION_NORMAL[direction][AXIS_Y], 1e-6f);
        TEST_CHECK_F32(corner->normal[2], (f32)DIRECTION_NORMAL[direction][AXIS_Z], 1e-6f);
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    // Each triangle winds counterclockwise seen from outside, as the model pipeline
    // culls.
    for (s32 row = 0; row + 2 < vertex.row_count; row += 3)
    {
        const ModelVertex *a = &vertex.vertex[row];
        const ModelVertex *b = &vertex.vertex[row + 1];
        const ModelVertex *c = &vertex.vertex[row + 2];
        const Vec3 edge_1 = vec3_make(b->position[0] - a->position[0],
                                      b->position[1] - a->position[1],
                                      b->position[2] - a->position[2]);
        const Vec3 edge_2 = vec3_make(c->position[0] - a->position[0],
                                      c->position[1] - a->position[1],
                                      c->position[2] - a->position[2]);
        const Vec3 normal = vec3_make(a->normal[0], a->normal[1], a->normal[2]);

        TEST_CHECK(vec3_dot(vec3_cross(edge_1, edge_2), normal) > 0.0f);
    }
    TEST_TALLY_END();

    // A voxel against the head shows no face to it.
    voxel_design_clear(&design);
    TEST_CHECK(voxel_design_paint(&design, 18, 0, 0, gold));
    mesh_build_voxel_design(&design, &vertex);
    TEST_CHECK_S32(vertex.row_count, 5 * SECTOR_VERTEX_COUNT_PER_QUAD);

    mesh_build_voxel_design_texels(&design, texels);

    TEST_TALLY_BEGIN();
    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        const u8 *texel = &texels[(direction * MESH_DESIGN_TEXTURE_WIDTH) * 4];

        TEST_CHECK_S32(
            texel[0],
            (s32)f32_clamp((f32)gold[0] * DESIGN_FACE_SHADE[direction] + 0.5f, 0.0f, 255.0f));
        TEST_CHECK_S32(texel[3], 255);
        TEST_CHECK_S32(texels[(direction * MESH_DESIGN_TEXTURE_WIDTH + 1) * 4 + 3], 0);
    }
    TEST_TALLY_END();

    // The highlight is one square on the side it marks, lifted off it, sampling the
    // highlight column.
    {
        ModelVertex face[SECTOR_VERTEX_COUNT_PER_QUAD];

        mesh_build_design_face(18,
                               0,
                               0,
                               DIRECTION_EAST,
                               0.25f,
                               MESH_DESIGN_HIGHLIGHT_COLUMN,
                               MESH_DESIGN_HIGHLIGHT_ERASE,
                               face);

        TEST_TALLY_BEGIN();
        for (s32 row = 0; row < SECTOR_VERTEX_COUNT_PER_QUAD; ++row)
        {
            TEST_CHECK_F32(face[row].position[0] * (f32)CELL_SIZE_IN_PIXELS, 19.25f, 1e-4f);
            TEST_CHECK_F32(face[row].uv[0] * (f32)MESH_DESIGN_TEXTURE_WIDTH,
                           (f32)MESH_DESIGN_HIGHLIGHT_COLUMN + 0.5f,
                           1e-4f);
        }
        TEST_TALLY_END();

        TEST_CHECK_S32(
            texels[(MESH_DESIGN_HIGHLIGHT_ERASE * MESH_DESIGN_TEXTURE_WIDTH +
                    MESH_DESIGN_HIGHLIGHT_COLUMN) * 4 + 3],
            255);
    }

    // Lightest on top, darkest below.
    TEST_CHECK(DESIGN_FACE_SHADE[DIRECTION_UP] > DESIGN_FACE_SHADE[DIRECTION_EAST]);
    TEST_CHECK(DESIGN_FACE_SHADE[DIRECTION_EAST] > DESIGN_FACE_SHADE[DIRECTION_NORTH]);
    TEST_CHECK(DESIGN_FACE_SHADE[DIRECTION_NORTH] > DESIGN_FACE_SHADE[DIRECTION_DOWN]);

}

// ----------------------------------------------------------------------------
// Function: test_presentation_editor_ray
// Purpose:  Checks the ray the editor follows from the camera: it meets the first
//           filled voxel and names the empty voxel before it, rests a new voxel on
//           the head where it meets the head, and meets nothing outside the volume.
// Params:   none
// Returns:  nothing
// Reads:    DESIGN_HEAD_BOX
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_editor_ray(void)
{
    static VoxelDesign design;
    static const u8 gold[3] = { 198, 156, 54 };

    voxel_design_clear(&design);

    // Straight at the brow from in front: the head, with the pixel against it.
    EditorRayHit hit = editor_cast_ray(&design,
                                       vec3_make(100.5f, 0.5f, 2.5f),
                                       vec3_make(-1.0f, 0.0f, 0.0f));

    TEST_CHECK(!hit.is_voxel);
    TEST_CHECK(hit.has_place);
    TEST_CHECK_S32(hit.place[AXIS_X], 18);
    TEST_CHECK_S32(hit.place[AXIS_Y], 0);
    TEST_CHECK_S32(hit.place[AXIS_Z], 2);

    // The side met is the head's front, which faces the place.
    TEST_CHECK_S32(hit.cell[AXIS_X], 17);
    TEST_CHECK_S32(hit.cell[AXIS_Z], 2);
    TEST_CHECK_S32(hit.face, DIRECTION_EAST);

    // Down onto the top of the head.
    hit = editor_cast_ray(&design, vec3_make(0.5f, 0.5f, 100.0f), vec3_make(0.0f, 0.0f, -1.0f));
    TEST_CHECK(hit.has_place);
    TEST_CHECK_S32(hit.place[AXIS_Z], 21);
    TEST_CHECK_S32(hit.cell[AXIS_Z], 20);
    TEST_CHECK_S32(hit.face, DIRECTION_UP);

    // A voxel in the way is met first.
    TEST_CHECK(voxel_design_paint(&design, 18, 0, 2, gold));

    hit = editor_cast_ray(&design, vec3_make(100.5f, 0.5f, 2.5f), vec3_make(-1.0f, 0.0f, 0.0f));
    TEST_CHECK(hit.is_voxel);
    TEST_CHECK_S32(hit.voxel[AXIS_X], 18);
    TEST_CHECK(hit.has_place);
    TEST_CHECK_S32(hit.place[AXIS_X], 19);
    TEST_CHECK_S32(hit.cell[AXIS_X], 18);
    TEST_CHECK_S32(hit.face, DIRECTION_EAST);

    // At an angle, the voxel against the face the ray crosses.
    hit = editor_cast_ray(&design,
                          vec3_make(18.5f, 0.5f, 50.0f),
                          vec3_normalize(vec3_make(0.0f, 0.0f, -1.0f)));
    TEST_CHECK(hit.is_voxel);
    TEST_CHECK_S32(hit.place[AXIS_Z], 3);
    TEST_CHECK_S32(hit.face, DIRECTION_UP);

    // Past the volume, and from outside it in a line that never enters it.
    hit = editor_cast_ray(&design, vec3_make(100.0f, 0.5f, 35.0f), vec3_make(-1.0f, 0.0f, 0.0f));
    TEST_CHECK(!hit.is_voxel && !hit.has_place);

    hit = editor_cast_ray(&design, vec3_make(100.0f, 100.0f, 0.0f), vec3_make(1.0f, 0.0f, 0.0f));
    TEST_CHECK(!hit.is_voxel && !hit.has_place);
}

// ----------------------------------------------------------------------------
// Function: test_presentation_editor
// Purpose:  Checks the design editor: its parts lie inside the screen and apart,
//           the palette and tools work, a stroke paints a pattern, a click builds
//           a voxel design, a right click erases and a right drag does not, Pick
//           takes a color, Template starts over,
//           Save is left to the application, Tab leaves, and what it draws names no
//           other nation.
// Params:   none
// Returns:  nothing
// Reads:    the asset directory, DESIGN_PALETTE, EDITOR_BUTTON_TABLE
// Writes:   the check counters
// ----------------------------------------------------------------------------
static void
test_presentation_editor(void)
{
    static Culture culture;
    static Editor editor;
    static Screen screen;
    static Control control;
    static Platform platform;
    static Population population;
    const f32 width = 1600.0f;
    const f32 height = 1000.0f;
    const NationType nation = NATION_TYPE_LION;
    Menu menu;

    memset(&screen, 0, sizeof(screen));
    memset(&control, 0, sizeof(control));
    memset(&platform, 0, sizeof(platform));
    memset(&population, 0, sizeof(population));
    test_init_population(&population);
    menu_init(&menu);
    culture_init(&culture, test_get_asset_directory());
    editor_init(&editor);

    platform.window_width = (s32)width;
    platform.window_height = (s32)height;
    platform.frame_time = FIXED_FRAME_TIME_64;

    TEST_CHECK(!editor.is_open);

    // The pattern: its canvas is a whole number of screen pixels to a pixel.
    editor_open(&editor, DESIGN_TARGET_INSIGNIA, nation, &culture);
    TEST_CHECK(editor.is_open);
    TEST_CHECK(!editor.is_modified);
    TEST_CHECK_S32(editor.tool, EDITOR_TOOL_PAINT);
    TEST_CHECK_S32(editor.swatch, 0);
    TEST_CHECK(memcmp(editor.pattern.pixel,
                      (*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation)).pixel,
                      sizeof(editor.pattern.pixel)) == 0);

    {
        const EditorLayout layout = editor_get_layout(width, height);
        const f32 scale = layout.canvas.width / (f32)PATTERN_DESIGN_SIZE;

        TEST_CHECK(scale >= 1.0f && scale == f32_floor(scale));
        TEST_CHECK(layout.canvas.x >= layout.work.x &&
                   layout.canvas.x + layout.canvas.width <= layout.work.x + layout.work.width);
        TEST_CHECK(layout.canvas.y >= layout.work.y &&
                   layout.canvas.y + layout.canvas.height <= layout.work.y + layout.work.height);
        TEST_CHECK(layout.side.x + layout.side.width <= layout.work.x);
        TEST_CHECK(layout.work.x + layout.work.width <= layout.picker.x);
        TEST_CHECK(layout.picker.x + layout.picker.width <= width);
        TEST_CHECK(layout.hue.y + layout.hue.height <= layout.picker.y + layout.picker.height);

        TEST_TALLY_BEGIN();
        // Every swatch and shown button lies in its band, clear of the others.
        for (s32 swatch = 0; swatch < DESIGN_PALETTE_COUNT; ++swatch)
        {
            const MenuRect rect = editor_get_swatch_rect(swatch, width, height);

            TEST_CHECK(rect.x >= layout.side.x &&
                       rect.x + rect.width <= layout.side.x + layout.side.width);
            TEST_CHECK(rect.y >= layout.side.y &&
                       rect.y + rect.height <= layout.side.y + layout.side.height);
        }
        TEST_TALLY_END();

        TEST_TALLY_BEGIN();
        for (s32 button = 0; button < EDITOR_BUTTON_COUNT; ++button)
        {
            const MenuRect rect = editor_get_button_rect(&editor, button, width, height);
            const EditorButtonPlace place = EDITOR_BUTTON_TABLE[button].place;
            const MenuRect band = (
                place == EDITOR_BUTTON_PLACE_TOOL
                ? layout.side
                : (place == EDITOR_BUTTON_PLACE_PICKER ? layout.picker : layout.footer)
            );

            TEST_CHECK(rect.x >= band.x && rect.x + rect.width <= band.x + band.width);
            TEST_CHECK(rect.y >= band.y && rect.y + rect.height <= band.y + band.height);

            for (s32 other = button + 1; other < EDITOR_BUTTON_COUNT; ++other)
            {
                const MenuRect next = editor_get_button_rect(&editor, other, width, height);

                if (editor_button_is_shown(&editor, button) &&
                    editor_button_is_shown(&editor, other))
                {
                    TEST_CHECK(rect.x + rect.width <= next.x || next.x + next.width <= rect.x ||
                               rect.y + rect.height <= next.y || next.y + next.height <= rect.y);
                }
            }
        }
        TEST_TALLY_END();

        TEST_CHECK_S32(EDITOR_BUTTON_TABLE[1].action, EDITOR_ACTION_TOOL_PICK);
        TEST_CHECK_S32(EDITOR_BUTTON_TABLE[2].action, EDITOR_ACTION_TOOL_FILL);

        // Choose a swatch, then drag across the top row of the canvas.
        {
            const MenuRect swatch = editor_get_swatch_rect(15, width, height);

            platform.pointer_x = swatch.x + 2.0f;
            platform.pointer_y = swatch.y + 2.0f;
            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());

            TEST_CHECK_S32(editor.swatch, 15);
            TEST_CHECK(memcmp(editor.color, DESIGN_PALETTE[15], 3) == 0);
            TEST_CHECK(!editor.is_modified);
        }

        TEST_TALLY_BEGIN();
        for (s32 x = 0; x < 4; ++x)
        {
            platform.pointer_x = layout.canvas.x + ((f32)x + 0.5f) * scale;
            platform.pointer_y = layout.canvas.y + 0.5f * scale;
            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());

            TEST_CHECK(editor.has_hover);
            TEST_CHECK_S32(editor.hover[AXIS_X], x);
            TEST_CHECK_S32(editor.hover[AXIS_Y], 0);
        }
        TEST_TALLY_END();

        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        editor_update(&editor, &platform, test_get_asset_directory());

        TEST_TALLY_BEGIN();
        for (s32 x = 0; x < 4; ++x)
        {
            TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, x, 0),
                              DESIGN_PALETTE[15],
                              3) == 0);
        }
        TEST_TALLY_END();

        TEST_CHECK(memcmp(
            pattern_design_get(&editor.pattern, 4, 0),
            pattern_design_get(
                &(*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation)),
                4,
                0),
            4) == 0);
        TEST_CHECK(editor.is_modified);

        // The whole stroke is one step: undo takes it all back, redo brings it all
        // back, and there is nothing to undo before the state it opened in.
        TEST_CHECK_S32(editor.history_count, 2);
        TEST_CHECK(editor_undo(&editor));
        TEST_CHECK(memcmp(
            editor.pattern.pixel,
            (*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation)).pixel,
            sizeof(editor.pattern.pixel)) == 0);
        TEST_CHECK(!editor_undo(&editor));
        TEST_CHECK(editor_redo(&editor));
        TEST_CHECK(!editor_redo(&editor));

        TEST_TALLY_BEGIN();
        for (s32 x = 0; x < 4; ++x)
        {
            TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, x, 0),
                              DESIGN_PALETTE[15],
                              3) == 0);
        }
        TEST_TALLY_END();

        // Control and Z undoes, with Shift redoes.
        platform.button_current[BUTTON_TYPE_CONTROL] = 1;
        platform.button_previous[BUTTON_TYPE_CONTROL] = 1;
        platform.button_current[BUTTON_TYPE_Z] = 1;
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK_S32(editor.action, EDITOR_ACTION_UNDO);
        TEST_CHECK_S32(editor.history_cursor, 0);

        platform.button_previous[BUTTON_TYPE_Z] = 0;
        platform.button_current[BUTTON_TYPE_SHIFT] = 1;
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK_S32(editor.action, EDITOR_ACTION_REDO);
        TEST_CHECK_S32(editor.history_cursor, 1);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);

        // A new change after an undo drops what was undone.
        TEST_CHECK(editor_undo(&editor));
        platform.pointer_x = layout.canvas.x + 10.5f * scale;
        platform.pointer_y = layout.canvas.y + 10.5f * scale;
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        editor_update(&editor, &platform, test_get_asset_directory());
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK_S32(editor.history_count, 2);
        TEST_CHECK(!editor_redo(&editor));
        TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, 0, 0), DESIGN_PALETTE[15], 3) != 0);

        // The history keeps its newest states when it fills.
        for (s32 step = 0; step < EDITOR_HISTORY_CAPACITY + 5; ++step)
        {
            const u8 color[3] = { (u8)step, 1, 2 };

            pattern_design_paint(&editor.pattern, 0, 1, color);
            editor.has_unkept_change = true;
            editor_update(&editor, &platform, test_get_asset_directory());
        }

        TEST_CHECK_S32(editor.history_count, EDITOR_HISTORY_CAPACITY);
        TEST_CHECK_S32(editor.history_cursor, EDITOR_HISTORY_CAPACITY - 1);

        TEST_TALLY_BEGIN();
        for (s32 step = 0; step < EDITOR_HISTORY_CAPACITY - 1; ++step)
        {
            TEST_CHECK(editor_undo(&editor));
        }
        TEST_TALLY_END();

        TEST_CHECK(!editor_undo(&editor));
        TEST_CHECK_S32(pattern_design_get(&editor.pattern, 0, 1)[0], 5);

        while (editor_redo(&editor))
        {
        }

        TEST_CHECK_S32(pattern_design_get(&editor.pattern, 0, 1)[0], EDITOR_HISTORY_CAPACITY + 4);

        // Mixing in the picker changes the color in hand and the swatch it came
        // from: the left edge of the shade square is white at the top, the bottom
        // is black, and the hue bar turns the color around the wheel.
        TEST_CHECK_S32(editor.swatch, 15);

        platform.pointer_x = layout.shade.x;
        platform.pointer_y = layout.shade.y;
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK_S32(editor.mix, EDITOR_MIX_SHADE);
        TEST_CHECK_S32(editor.color[0], 255);
        TEST_CHECK_S32(editor.color[1], 255);
        TEST_CHECK_S32(editor.color[2], 255);
        TEST_CHECK(memcmp(editor.palette[15], editor.color, 3) == 0);
        TEST_CHECK(editor.is_palette_modified);

        // Dragged off the square, the press keeps mixing, held to its edge.
        platform.pointer_x = layout.shade.x + layout.shade.width + 50.0f;
        platform.pointer_y = layout.shade.y + layout.shade.height + 50.0f;
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK_S32(editor.color[0] + editor.color[1] + editor.color[2], 0);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK_S32(editor.mix, EDITOR_MIX_NONE);

        editor_mix_color(&editor, 0.0f, 1.0f, 1.0f);
        TEST_CHECK_S32(editor.color[0], 255);
        TEST_CHECK_S32(editor.color[1], 0);
        TEST_CHECK_S32(editor.color[2], 0);

        platform.pointer_x = layout.hue.x + layout.hue.width / 3.0f;
        platform.pointer_y = layout.hue.y + 2.0f;
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        editor_update(&editor, &platform, test_get_asset_directory());
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK_S32(editor.color[0], 0);
        TEST_CHECK_S32(editor.color[1], 255);
        TEST_CHECK(editor.color[2] < 4);
        TEST_CHECK(memcmp(editor.palette[15], editor.color, 3) == 0);

        // Mixing is no change to the design.
        TEST_CHECK(!editor_redo(&editor));

        // The palette is written and read back; Reset Colors restores it.
        {
            static const char scratch_path[] = "lastditch_test_palette.txt";
            static Editor other;
            const u8 mixed[3] = {
                editor.palette[15][0],
                editor.palette[15][1],
                editor.palette[15][2]
            };

            editor_init(&other);
            TEST_CHECK(editor_save_palette(&editor, scratch_path));
            TEST_CHECK(!editor.is_palette_modified);
            TEST_CHECK(editor_load_palette(&other, scratch_path));
            TEST_CHECK(memcmp(other.palette, editor.palette, sizeof(other.palette)) == 0);
            remove(scratch_path);
            TEST_CHECK(!editor_load_palette(&other, "no_such_directory/no_such_palette.txt"));

            const MenuRect rect = editor_get_button_rect(&editor, 8, width, height);

            TEST_CHECK_S32(EDITOR_BUTTON_TABLE[8].action, EDITOR_ACTION_RESET_PALETTE);

            platform.pointer_x = rect.x + 2.0f;
            platform.pointer_y = rect.y + 2.0f;
            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());

            TEST_CHECK(memcmp(editor.palette, DESIGN_PALETTE, sizeof(editor.palette)) == 0);
            TEST_CHECK(memcmp(editor.color, DESIGN_PALETTE[15], 3) == 0);
            TEST_CHECK(memcmp(mixed, DESIGN_PALETTE[15], 3) != 0);
        }

        // The tribe's insignia is untouched until the design is saved.
        TEST_CHECK(memcmp(pattern_design_get(
            &(*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation)),
            0,
            0),
                          DESIGN_PALETTE[15],
                          3) != 0);

        // The editor is drawn instead of the menu, and only of the player's nation.
        menu.is_open = true;
        screen_update(&screen, &control, &menu, &population, width, height, NULL, &editor);
        TEST_CHECK(screen.panel.row_count > DESIGN_PALETTE_COUNT);
        TEST_CHECK(screen.panel.row_count < SCREEN_PANEL_CAPACITY);
        TEST_CHECK(strstr(screen.label.text[0],
                          DESIGN_TARGET_TABLE[DESIGN_TARGET_INSIGNIA].name) != NULL);
        TEST_CHECK(strstr(screen.label.text[0], "not saved") != NULL);
        TEST_CHECK(strcmp(screen.label.text[1],
                          DESIGN_TARGET_TABLE[DESIGN_TARGET_INSIGNIA].purpose) == 0);

        TEST_TALLY_BEGIN();
        for (s32 row = 0; row < screen.label.row_count; ++row)
        {
            for (s32 other = 0; other < NATION_TYPE_COUNT; ++other)
            {
                if (other != (s32)nation)
                {
                    TEST_CHECK(SDL_strcasestr(screen.label.text[row],
                                              NATION_TYPE_NAME[other]) == NULL);
                }
            }
        }
        TEST_TALLY_END();

        TEST_TALLY_BEGIN();
        for (s32 row = 0; row < screen.panel.row_count; ++row)
        {
            TEST_CHECK(screen.panel.x[row] >= 0.0f &&
                       screen.panel.x[row] + screen.panel.width[row] <= width);
            TEST_CHECK(screen.panel.y[row] >= 0.0f &&
                       screen.panel.y[row] + screen.panel.height[row] <= height);
        }
        TEST_TALLY_END();

        // Fill: a click floods the region of one color it lands in, in one step.
        {
            const MenuRect rect = editor_get_button_rect(&editor, 2, width, height);
            static const u8 dark[3] = { 24, 24, 28 };

            platform.pointer_x = rect.x + 2.0f;
            platform.pointer_y = rect.y + 2.0f;
            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());
            TEST_CHECK_S32(editor.tool, EDITOR_TOOL_FILL);

            // A square of one color, ringed by another, to fill.
            for (s32 y = 20; y < 30; ++y)
            {
                for (s32 x = 20; x < 30; ++x)
                {
                    const int is_ring = x == 20 || x == 29 || y == 20 || y == 29;

                    pattern_design_paint(&editor.pattern, x, y, is_ring ? dark : DESIGN_PALETTE[8]);
                }
            }

            // Kept as a step of its own, as a stroke would be.
            editor.has_unkept_change = true;
            editor_update(&editor, &platform, test_get_asset_directory());

            platform.pointer_x = layout.canvas.x + 25.5f * scale;
            platform.pointer_y = layout.canvas.y + 25.5f * scale;
            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());

            TEST_TALLY_BEGIN();
            for (s32 y = 21; y < 29; ++y)
            {
                for (s32 x = 21; x < 29; ++x)
                {
                    TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, x, y),
                                      editor.color,
                                      3) == 0);
                }
            }
            TEST_TALLY_END();

            TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, 20, 25), dark, 3) == 0);
            TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, 30, 25), editor.color, 3) != 0 ||
                       memcmp(pattern_design_get(
                           &(*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation)),
                           30,
                           25),
                              editor.color,
                              3) == 0);
            // One undo takes the whole fill back.
            TEST_CHECK(editor_undo(&editor));
            TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, 25, 25),
                              DESIGN_PALETTE[8],
                              3) == 0);
            TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, 21, 21),
                              DESIGN_PALETTE[8],
                              3) == 0);
            TEST_CHECK(editor_redo(&editor));
            TEST_CHECK(memcmp(pattern_design_get(&editor.pattern, 21, 21), editor.color, 3) == 0);

            editor.tool = EDITOR_TOOL_PAINT;
        }

        // Template starts over from the tribe's template.
        {
            const MenuRect rect = editor_get_button_rect(&editor, 4, width, height);

            TEST_CHECK_S32(EDITOR_BUTTON_TABLE[4].action, EDITOR_ACTION_TEMPLATE);

            platform.pointer_x = rect.x + 2.0f;
            platform.pointer_y = rect.y + 2.0f;
            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());

            TEST_CHECK(memcmp(
                editor.pattern.pixel,
                (*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation)).pixel,
                sizeof(editor.pattern.pixel)) == 0);
        }

        // Save is for the application; the editor stays open.
        {
            const MenuRect rect = editor_get_button_rect(&editor, 3, width, height);

            TEST_CHECK_S32(EDITOR_BUTTON_TABLE[3].action, EDITOR_ACTION_SAVE);

            platform.pointer_x = rect.x + 2.0f;
            platform.pointer_y = rect.y + 2.0f;
            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            TEST_CHECK_S32(editor.action, EDITOR_ACTION_NONE);
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());
            TEST_CHECK_S32(editor.action, EDITOR_ACTION_SAVE);
            TEST_CHECK(editor.is_open);
        }

        // Tab leaves.
        test_presentation_press(&platform, BUTTON_TYPE_TAB);
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK(!editor.is_open);
        TEST_CHECK_S32(editor.action, EDITOR_ACTION_BACK);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
    }

    // The crown: the camera looks at the front of the figure, and a click through
    // the middle of the view meets the crown's band.
    editor_open(&editor, DESIGN_TARGET_JUDGE_CROWN, nation, &culture);
    TEST_CHECK(memcmp(&editor.voxel,
                      &(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, nation)),
                      sizeof(editor.voxel)) == 0);

    {
        const EditorLayout layout = editor_get_layout(width, height);
        const s32 before = voxel_design_count(&editor.voxel);
        const s32 revision = editor.revision;

        // Look straight at the front of the band, level with it.
        editor.camera_yaw = 0.0f;
        editor.camera_pitch = 0.0f;
        platform.pointer_x = layout.work.x + layout.work.width / 2.0f;
        platform.pointer_y = layout.work.y + layout.work.height / 2.0f + 4.0f;

        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK(editor.camera_position.x > 0.0f);
        TEST_CHECK_F32(editor.camera_position.y, 0.0f, 1e-4f);
        TEST_CHECK(editor.has_hover);

        // The ray meets the gem, or the band beside it, from in front: Paint puts a
        // voxel on it, toward the camera.
        TEST_CHECK(editor.hover[AXIS_X] >= 20);

        const s32 placed[3] = { editor.hover[AXIS_X], editor.hover[AXIS_Y], editor.hover[AXIS_Z] };

        // The side shown is the one the new voxel goes against: the front of what
        // the pointer is on, next to the voxel Paint fills.
        TEST_CHECK(editor.has_face);
        TEST_CHECK_S32(editor.face_direction, DIRECTION_EAST);
        TEST_CHECK_S32(editor.face_cell[AXIS_X] + 1, placed[0]);
        TEST_CHECK_S32(editor.face_cell[AXIS_Y], placed[1]);
        TEST_CHECK_S32(editor.face_cell[AXIS_Z], placed[2]);

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        editor_update(&editor, &platform, test_get_asset_directory());
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        editor_update(&editor, &platform, test_get_asset_directory());
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        editor_update(&editor, &platform, test_get_asset_directory());

        // One voxel per press, however long it is held.
        TEST_CHECK_S32(voxel_design_count(&editor.voxel), before + 1);
        TEST_CHECK(voxel_design_get(&editor.voxel, placed[0], placed[1], placed[2]) != 0);
        TEST_CHECK(editor.revision > revision);
        TEST_CHECK(editor.is_modified);

        // The new voxel is what the pointer is on now. A right drag over it only
        // turns the camera; a right click erases it, without changing the tool.
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK(editor.has_erase_hover);
        TEST_CHECK_S32(editor.erase_hover[AXIS_X], placed[0]);
        TEST_CHECK_S32(editor.erase_hover[AXIS_Y], placed[1]);
        TEST_CHECK_S32(editor.erase_hover[AXIS_Z], placed[2]);

        {
            const f32 yaw = editor.camera_yaw;

            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_2);
            editor_update(&editor, &platform, test_get_asset_directory());
            TEST_CHECK(editor.is_erasing);

            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_2);
            platform.pointer_delta_x = 2.0f * EDITOR_CLICK_DRAG_LIMIT;
            editor_update(&editor, &platform, test_get_asset_directory());
            platform.pointer_delta_x = 0.0;
            TEST_CHECK(!editor.is_erasing);

            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());
            TEST_CHECK_S32(voxel_design_count(&editor.voxel), before + 1);
            TEST_CHECK(editor.camera_yaw != yaw);

            editor.camera_yaw = yaw;
        }

        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK(editor.has_erase_hover);
        TEST_CHECK_S32(editor.erase_hover[AXIS_X], placed[0]);

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_2);
        editor_update(&editor, &platform, test_get_asset_directory());
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK_S32(voxel_design_count(&editor.voxel), before);
        TEST_CHECK_S32(voxel_design_get(&editor.voxel, placed[0], placed[1], placed[2]), 0);
        TEST_CHECK_S32(editor.tool, EDITOR_TOOL_PAINT);

        // Undo brings the erased voxel back, and again takes away the one placed.
        TEST_CHECK(editor_undo(&editor));
        TEST_CHECK(voxel_design_get(&editor.voxel, placed[0], placed[1], placed[2]) != 0);
        TEST_CHECK(editor_undo(&editor));
        TEST_CHECK_S32(voxel_design_count(&editor.voxel), before);
        TEST_CHECK(editor_redo(&editor));
        TEST_CHECK(editor_redo(&editor));
        TEST_CHECK_S32(voxel_design_count(&editor.voxel), before);

        // Pick takes the color of what it points at and goes back to painting.
        {
            const MenuRect rect = editor_get_button_rect(&editor, 1, width, height);
            const f32 pointer_x = platform.pointer_x;
            const f32 pointer_y = platform.pointer_y;

            platform.pointer_x = rect.x + 2.0f;
            platform.pointer_y = rect.y + 2.0f;
            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());
            TEST_CHECK_S32(editor.tool, EDITOR_TOOL_PICK);

            platform.pointer_x = pointer_x;
            platform.pointer_y = pointer_y;
        }

        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK(editor.has_hover);

        {
            const s32 number = voxel_design_get(&editor.voxel,
                                                editor.hover[AXIS_X],
                                                editor.hover[AXIS_Y],
                                                editor.hover[AXIS_Z]);

            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());

            TEST_CHECK(number != 0);
            TEST_CHECK_S32(editor.tool, EDITOR_TOOL_PAINT);
            TEST_CHECK(number == 0 || memcmp(editor.color, editor.voxel.color[number - 1], 3) == 0);
        }

        // Fill recolors the voxel pointed at and all of its color joined to it: the
        // crown's gold, all one piece, and not its stone.
        {
            static const u8 green[3] = { 60, 160, 96 };
            const s32 gold = voxel_design_get(&editor.voxel, 18, 0, 0);
            const s32 stone = voxel_design_get(&editor.voxel, 20, 0, 3);
            s32 gold_count = 0;

            for (s32 index = 0; index < VOXEL_DESIGN_VOLUME; ++index)
            {
                gold_count += editor.voxel.voxel[index] == gold;
            }

            TEST_CHECK(gold != 0 && stone != 0 && gold != stone);
            TEST_CHECK_S32(voxel_design_fill(&editor.voxel, 18, 0, 0, editor.voxel.color[gold - 1]),
                           0);
            TEST_CHECK_S32(voxel_design_fill(&editor.voxel, 30, 0, 30, green), 0);
            TEST_CHECK_S32(voxel_design_fill(&editor.voxel, 18, 0, 0, green), gold_count);
            TEST_CHECK(memcmp(editor.voxel.color[voxel_design_get(&editor.voxel, -19, 5, 2) - 1],
                              green,
                              3) == 0);
            TEST_CHECK_S32(voxel_design_get(&editor.voxel, 20, 0, 3), stone);

            // Through the editor: Fill in hand, a click on the band undoes as one step.
            TEST_CHECK(editor_undo(&editor));
            TEST_CHECK_S32(voxel_design_get(&editor.voxel, 18, 0, 0), gold);

            editor.tool = EDITOR_TOOL_FILL;
            editor_mix_color(&editor, 0.6f, 1.0f, 1.0f);
            editor_update(&editor, &platform, test_get_asset_directory());
            TEST_CHECK(editor.has_hover);

            const s32 cursor_before = editor.history_cursor;
            const s32 pointed = voxel_design_get(&editor.voxel,
                                                 editor.hover[AXIS_X],
                                                 editor.hover[AXIS_Y],
                                                 editor.hover[AXIS_Z]);

            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
            editor_update(&editor, &platform, test_get_asset_directory());
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            editor_update(&editor, &platform, test_get_asset_directory());

            TEST_CHECK(pointed != 0);
            TEST_CHECK(memcmp(editor.voxel.color[voxel_design_get(&editor.voxel,
                                                                  editor.hover[AXIS_X],
                                                                  editor.hover[AXIS_Y],
                                                                  editor.hover[AXIS_Z]) - 1],
                              editor.color,
                              3) == 0);
            TEST_CHECK_S32(editor.history_cursor, cursor_before + 1);
            TEST_CHECK(editor_undo(&editor));
            TEST_CHECK_S32(voxel_design_get(&editor.voxel,
                                            editor.hover[AXIS_X],
                                            editor.hover[AXIS_Y],
                                            editor.hover[AXIS_Z]),
                           pointed);

            editor.tool = EDITOR_TOOL_PAINT;
        }

        // The right button dragged turns the camera; the wheel brings it nearer.
        {
            const f32 yaw = editor.camera_yaw;
            const f32 distance = editor.camera_distance;

            test_presentation_press(&platform, BUTTON_TYPE_MOUSE_2);
            platform.pointer_delta_x = 50.0;
            platform.wheel_delta = 2.0f;
            editor_update(&editor, &platform, test_get_asset_directory());
            platform.pointer_delta_x = 0.0;
            platform.wheel_delta = 0.0f;
            test_presentation_press(&platform, BUTTON_TYPE_NONE);

            TEST_CHECK_F32(editor.camera_yaw, yaw - 50.0f * EDITOR_CAMERA_DRAG_SPEED, 1e-3f);
            TEST_CHECK(editor.camera_distance < distance);
        }

        menu.is_open = true;
        screen_update(&screen, &control, &menu, &population, width, height, NULL, &editor);
        TEST_CHECK(strstr(screen.label.text[0],
                          DESIGN_TARGET_TABLE[DESIGN_TARGET_JUDGE_CROWN].name) != NULL);
        TEST_CHECK(screen.panel.row_count < SCREEN_PANEL_CAPACITY);
        TEST_CHECK(screen.label.row_count < SCREEN_LABEL_CAPACITY);

        TEST_TALLY_BEGIN();
        // Every label fits its text whole.
        for (s32 row = 0; row < screen.label.row_count; ++row)
        {
            TEST_CHECK(SDL_strlen(screen.label.text[row]) < SCREEN_LABEL_TEXT_CAPACITY - 1);
        }
        TEST_TALLY_END();

        TEST_TALLY_BEGIN();
        // The view of a voxel design is left open: no panel covers the work area.
        for (s32 row = 0; row < screen.panel.row_count; ++row)
        {
            TEST_CHECK(
                screen.panel.x[row] + screen.panel.width[row] <= layout.work.x ||
                screen.panel.x[row] >= layout.work.x + layout.work.width ||
                screen.panel.y[row] + screen.panel.height[row] <= layout.work.y ||
                screen.panel.y[row] >= layout.work.y + layout.work.height
            );
        }
        TEST_TALLY_END();
    }

    population_quit(&population);
}

// Documented in tests/test.h.
void
test_presentation_run(void)
{
    const World *world = test_get_world();

    test_presentation_screen();
    test_presentation_menu();
    test_presentation_title();
    test_presentation_debug_toggle();
    test_presentation_text_panels();
    test_presentation_interact_needs();
    test_presentation_interact(world);
    test_presentation_block_mesh();
    test_presentation_debug(world);
    test_presentation_mesh_block();
    test_presentation_skyline();
    test_presentation_time();
    test_presentation_clouds();
    test_presentation_mesh_world(world);
    test_presentation_model();
    test_presentation_voxel_design_mesh();
    test_presentation_editor_ray();
    test_presentation_editor();
}

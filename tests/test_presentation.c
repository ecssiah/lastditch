#include "test.h"

#include <stdio.h>
#include <string.h>

#include "app/agent.h"
#include "app/control.h"
#include "app/culture.h"
#include "app/debug.h"
#include "app/editor.h"
#include "app/interact.h"
#include "app/mesh.h"
#include "app/menu.h"
#include "app/judge.h"
#include "app/report.h"
#include "app/screen.h"
#include "app/skyline.h"
#include "app/title.h"

#define TEST_MESH_VERTEX_COUNT 17629668
#define TEST_DEBUG_LINE_COUNT 187956
#define TEST_PATH_SIZE 1100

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

static s32
test_presentation_find_title_element(const TitleAction action,
                                     const s32 index)
{
    for (s32 element = 0; element < TITLE_ELEMENT_COUNT; ++element)
    {
        if (TITLE_ELEMENT_RECORD[element].action == (u8)action &&
            TITLE_ELEMENT_RECORD[element].index == index)
        {
            return element;
        }
    }

    return INDEX_NONE;
}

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
    for (s32 element = 0; element < TITLE_ELEMENT_COUNT; ++element)
    {
        const MenuRect rect = title_get_element_rect(element, width, height);
        const MenuRect frame = title_get_frame((TitleView)TITLE_ELEMENT_RECORD[element].view,
                                               width,
                                               height);

        TEST_CHECK(rect.x >= frame.x && rect.x + rect.width <= frame.x + frame.width);
        TEST_CHECK(rect.y >= frame.y && rect.y + rect.height <= frame.y + frame.height);

        for (s32 other = element + 1; other < TITLE_ELEMENT_COUNT; ++other)
        {
            const MenuRect next = title_get_element_rect(other, width, height);

            if (TITLE_ELEMENT_RECORD[other].view == TITLE_ELEMENT_RECORD[element].view)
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

    TEST_CHECK(new_game != INDEX_NONE && lion != INDEX_NONE && load_game != INDEX_NONE);
    TEST_CHECK(back != INDEX_NONE &&
               second_save != INDEX_NONE &&
               third_save != INDEX_NONE);

    TEST_CHECK(title_element_is_enabled(&title, new_game));

    title.tribe = NATION_TYPE_COUNT;
    TEST_CHECK(!title_element_is_enabled(&title, new_game));
    test_presentation_click_title(&title, &platform, new_game);
    TEST_CHECK_S32(title.action, TITLE_ACTION_NONE);
    TEST_CHECK_S32(title.hover_element, INDEX_NONE);

    test_presentation_click_title(&title, &platform, lion);
    TEST_CHECK_S32(title.action, TITLE_ACTION_CHOOSE_TRIBE);
    TEST_CHECK_S32(title.tribe, NATION_TYPE_LION);

    test_presentation_click_title(&title, &platform, new_game);
    TEST_CHECK_S32(title.action, TITLE_ACTION_NEW_GAME);

    test_presentation_click_title(&title, &platform, load_game);
    TEST_CHECK_S32(title.action, TITLE_ACTION_SHOW_SAVES);

    title_show_saves(&title, 0, false);
    TEST_CHECK_S32(title.view, TITLE_VIEW_LOAD);
    TEST_CHECK(!title_element_is_shown(&title, second_save));

    test_presentation_click_title(&title, &platform, back);
    TEST_CHECK_S32(title.action, TITLE_ACTION_BACK);
    TEST_CHECK_S32(title.view, TITLE_VIEW_MAIN);
    TEST_CHECK(title.is_open);

    title_show_saves(&title, 2, true);
    TEST_CHECK(title_element_is_shown(&title, second_save));
    TEST_CHECK(!title_element_is_shown(&title, third_save));

    test_presentation_click_title(&title, &platform, second_save);
    TEST_CHECK_S32(title.action, TITLE_ACTION_LOAD_SAVE);
    TEST_CHECK_S32(title.action_index, 1);

    test_presentation_click_title(&title, &platform, back);
    TEST_CHECK(!title.is_open);

    title_init(&title);
    title.tribe = NATION_TYPE_LION;
    screen.title = &title;
    screen.saves = &saves;

    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.symbol_count, NATION_TYPE_COUNT);

    {
        int names_tribe = false;
        int has_heading = false;

        for (s32 i = 0; i < screen.label_count; ++i)
        {
            names_tribe = names_tribe || strcmp(screen.label[i].text, "The Lion tribe") == 0;
            has_heading = has_heading || strcmp(screen.label[i].text, "Last Ditch") == 0;
        }

        TEST_CHECK(names_tribe);
        TEST_CHECK(has_heading);
    }

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < screen.symbol_count; ++i)
    {
        TEST_CHECK(screen.symbol[i].size > 0.0f);
        TEST_CHECK(screen.symbol[i].x >= 0.0f &&
                   screen.symbol[i].x + screen.symbol[i].size <= width);
        TEST_CHECK(screen.symbol[i].y >= 0.0f &&
                   screen.symbol[i].y + screen.symbol[i].size <= height);
    }
    TEST_TALLY_END();

    title_show_saves(&title, 0, false);
    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.symbol_count, 0);

    {
        int says_none = false;

        for (s32 i = 0; i < screen.label_count; ++i)
        {
            says_none = says_none || strcmp(screen.label[i].text, "No saved games") == 0;
        }

        TEST_CHECK(says_none);
    }

    saves.count = 1;
    saves.save[0].nation = NATION_TYPE_BEAR;
    SDL_strlcpy(saves.save[0].date, "Day 1 of Thaw, Year 1, 06:00", sizeof(saves.save[0].date));
    title_show_saves(&title, saves.count, false);
    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

    {
        int names_save = false;

        for (s32 i = 0; i < screen.label_count; ++i)
        {
            names_save = (
                names_save ||
                (SDL_strstr(screen.label[i].text, "Bear") != NULL &&
                 SDL_strstr(screen.label[i].text, "Year 1") != NULL)
            );
        }

        TEST_CHECK(names_save);
    }

    title.is_open = false;
    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.symbol_count, 0);
    TEST_CHECK_S32(screen.panel_count, SCREEN_CROSSHAIR_PANEL_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 second = 0; second < 120; second += 30)
    {
        control_view_overview(&control, &platform, (f64)second);

        const Vec3 to_middle = vec3_normalize(vec3_subtract(
            vec3_make(WORLD_CENTER_F32, WORLD_CENTER_F32, (f32)ROOF_Z),
            control.position));

        TEST_CHECK_S32(control.actor_id, AGENT_ID_NONE);
        TEST_CHECK(control.position.z > (f32)ROOF_Z);
        TEST_CHECK(vec3_dot(quaternion_get_forward(control.orientation), to_middle) > 0.999f);
    }
    TEST_TALLY_END();
}

static void
test_presentation_block_mesh(void)
{
    MemoryArena *arena = test_get_arena();
    SectorQuadList quad;
    sector_quad_list_init(&quad, arena, MESH_SECTOR_QUAD_CAPACITY);
    VoxelVertexList vertex;
    voxel_vertex_list_init(&vertex,
                            arena,
                            MESH_SECTOR_QUAD_CAPACITY * SECTOR_VERTEX_COUNT_PER_QUAD);

    mesh_build_block_quads(BLOCK_TYPE_SYMBOL_WOLF, &quad);
    TEST_CHECK_S32(quad.count, DIRECTION_COUNT);

    TEST_TALLY_BEGIN();
    for (s32 direction = 0; direction < DIRECTION_COUNT; ++direction)
    {
        TEST_CHECK_S32(quad.quad[direction].direction, direction);
        TEST_CHECK_S32(quad.quad[direction].face_type,
                       BLOCK_FACE_TYPE[BLOCK_TYPE_SYMBOL_WOLF][direction]);
    }
    TEST_TALLY_END();

    mesh_build_sector_vertices(&quad, &vertex);
    TEST_CHECK_S32(vertex.count, DIRECTION_COUNT * SECTOR_VERTEX_COUNT_PER_QUAD);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < vertex.count; ++i)
    {
        TEST_CHECK((vertex.vertex[i].vertex & 63u) <= 1u);
        TEST_CHECK(((vertex.vertex[i].vertex >> 6u) & 63u) <= 1u);
        TEST_CHECK(((vertex.vertex[i].vertex >> 12u) & 255u) <= 1u);
    }
    TEST_TALLY_END();
}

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
            TEST_CHECK(MENU_PAGE_RECORD[page].button != MENU_PAGE_RECORD[other].button);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK(strcmp(MENU_PAGE_RECORD[MENU_PAGE_JUDGE].name, "Judge") == 0);
    TEST_CHECK(strcmp(MENU_PAGE_RECORD[MENU_PAGE_SYSTEM].name, "System") == 0);
    TEST_CHECK(strcmp(MENU_PAGE_RECORD[MENU_PAGE_CULTURE].name, "Culture") == 0);

    TEST_CHECK_S32(MENU_PAGE_CULTURE, 1);
    TEST_CHECK_S32(MENU_PAGE_SYSTEM, MENU_PAGE_COUNT - 1);
    TEST_CHECK_S32(MENU_PAGE_RECORD[MENU_PAGE_CULTURE].button, BUTTON_TYPE_2);
    TEST_CHECK_S32(MENU_PAGE_RECORD[MENU_PAGE_TIME].button, BUTTON_TYPE_3);
    TEST_CHECK_S32(MENU_PAGE_RECORD[MENU_PAGE_SYSTEM].button, BUTTON_TYPE_4);
    TEST_CHECK(strcmp(MENU_PAGE_RECORD[MENU_PAGE_TIME].name, "Time") == 0);

    s32 time_field_button_count = 0;
    s32 fast_forward_button_count = 0;

    TEST_TALLY_BEGIN();
    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        s32 change = 0;
        const FastForwardField field = menu_get_target_change(
            MENU_BUTTON_RECORD[button].action,
            &change);

        if (field != FAST_FORWARD_FIELD_COUNT)
        {
            TEST_CHECK_S32(MENU_BUTTON_RECORD[button].page, MENU_PAGE_TIME);
            TEST_CHECK(change ==
                       (MENU_BUTTON_RECORD[button].slot == MENU_BUTTON_SLOT_LEFT ? -1 : 1));
            ++time_field_button_count;
        }

        fast_forward_button_count += MENU_BUTTON_RECORD[button].action == MENU_ACTION_FAST_FORWARD;
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(time_field_button_count, 2 * FAST_FORWARD_FIELD_COUNT);
    TEST_CHECK_S32(fast_forward_button_count, 1);

    TEST_TALLY_BEGIN();
    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        s32 button_count = 0;

        for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
        {
            if (menu_get_design_target(MENU_BUTTON_RECORD[button].action) == (DesignTarget)target)
            {
                TEST_CHECK_S32(MENU_BUTTON_RECORD[button].page, MENU_PAGE_CULTURE);
                ++button_count;
            }
        }

        TEST_CHECK_S32(button_count, 1);
    }
    TEST_TALLY_END();

    TEST_CHECK(!menu.is_open);
    TEST_CHECK_S32(menu.page, MENU_PAGE_JUDGE);

    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.panel_count, SCREEN_CROSSHAIR_PANEL_COUNT);
    TEST_CHECK_S32(screen.label_count, 0);

    test_presentation_press(&platform, BUTTON_TYPE_2);
    menu_update(&menu, &platform);
    TEST_CHECK_S32(menu.page, MENU_PAGE_JUDGE);

    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(menu.is_open);

    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(menu.is_open);

    TEST_TALLY_BEGIN();
    for (page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, MENU_PAGE_RECORD[page].button);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.page, page);

        {
            s32 button_count = 0;
            s32 text_count = 0;
            s32 bar_count = 0;

            for (s32 other = 0; other < MENU_BUTTON_COUNT; ++other)
            {
                const char *text = MENU_BUTTON_RECORD[other].text;
                const int is_sign = (text[0] == '+' || text[0] == '-') && text[1] == '\0';

                if ((s32)MENU_BUTTON_RECORD[other].page != page)
                {
                    continue;
                }

                ++button_count;
                text_count += !is_sign;
                bar_count += is_sign ? (text[0] == '+' ? 2 : 1) : 0;
            }

            screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
            TEST_CHECK_S32(screen.panel_count, 2 + MENU_PAGE_COUNT + button_count + bar_count);
            TEST_CHECK_S32(
                screen.label_count,
                MENU_PAGE_COUNT + text_count +
                (page == MENU_PAGE_JUDGE ? 2 + EQUIPMENT_SLOT_COUNT + INVENTORY_CAPACITY : 0) +
                (page == MENU_PAGE_CULTURE ? DESIGN_TARGET_COUNT : 0)
            );
        }

        {
            const NationType nation = judge_get_nation(&population);

            for (s32 i = 0; i < screen.label_count; ++i)
            {
                for (s32 other = 0; other < NATION_TYPE_COUNT; ++other)
                {
                    if (other != (s32)nation)
                    {
                        TEST_CHECK(SDL_strcasestr(screen.label[i].text,
                                                  NATION_TYPE_NAME[other]) == NULL);
                    }
                }

                TEST_CHECK(SDL_strcasestr(screen.label[i].text, "food") == NULL);
                TEST_CHECK(SDL_strcasestr(screen.label[i].text, "rest ") == NULL);
            }
        }

        for (s32 other = 0; other < MENU_PAGE_COUNT; ++other)
        {
            TEST_CHECK(strcmp(screen.label[other].text, MENU_PAGE_RECORD[other].tab_text) == 0);
        }

        for (s32 i = MENU_PAGE_COUNT; i < screen.label_count; ++i)
        {
            TEST_CHECK(strcmp(screen.label[i].text, MENU_PAGE_RECORD[page].name) != 0);
        }

        for (s32 other = 0; other < MENU_PAGE_COUNT; ++other)
        {
            const Color tab = screen.panel[2 + other].color;
            const Color body = screen.panel[1].color;

            TEST_CHECK_S32(tab.r == body.r && tab.g == body.g && tab.b == body.b, other == page);
        }

        for (s32 i = 0; i < screen.panel_count; ++i)
        {
            TEST_CHECK(screen.panel[i].x >= 0.0f &&
                       screen.panel[i].x + screen.panel[i].width <= width);
            TEST_CHECK(screen.panel[i].y >= 0.0f &&
                       screen.panel[i].y + screen.panel[i].height <= height);
            TEST_CHECK(screen.panel[i].width > 0.0f && screen.panel[i].height > 0.0f);
        }

        for (s32 i = 0; i < screen.label_count; ++i)
        {
            TEST_CHECK(screen.label[i].x >= 0.0f && screen.label[i].x < width);
            TEST_CHECK(screen.label[i].y >= 0.0f && screen.label[i].y < height);
        }
    }
    TEST_TALLY_END();

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    menu_update(&menu, &platform);
    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(!menu.is_open);

    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
    TEST_CHECK_S32(screen.panel_count, SCREEN_CROSSHAIR_PANEL_COUNT);

    {
        f32 min_x = width;
        f32 max_x = 0.0f;
        f32 min_y = height;
        f32 max_y = 0.0f;

        TEST_TALLY_BEGIN();
        for (s32 i = 0; i < SCREEN_CROSSHAIR_PANEL_COUNT; ++i)
        {
            const f32 x = screen.panel[i].x;
            const f32 y = screen.panel[i].y;

            min_x = f32_min(min_x, x);
            max_x = f32_max(max_x, x + screen.panel[i].width);
            min_y = f32_min(min_y, y);
            max_y = f32_max(max_y, y + screen.panel[i].height);

            TEST_CHECK(!(x <= width / 2.0f && x + screen.panel[i].width > width / 2.0f &&
                         y <= height / 2.0f && y + screen.panel[i].height > height / 2.0f));

            TEST_CHECK(i < SCREEN_CROSSHAIR_PANEL_COUNT / 2
                           ? screen.panel[i].color.r < 0.5f
                           : screen.panel[i].color.r >
                       0.5f);
        }
        TEST_TALLY_END();

        TEST_CHECK_F32((min_x + max_x) / 2.0f, f32_floor(width / 2.0f), 0.0f);
        TEST_CHECK_F32((min_y + max_y) / 2.0f, f32_floor(height / 2.0f), 0.0f);

        TEST_CHECK(max_x - min_x < 24.0f && max_y - min_y < 24.0f);
    }
    TEST_CHECK_S32(screen.label_count, 0);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    menu_update(&menu, &platform);
    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    menu_update(&menu, &platform);
    TEST_CHECK(menu.is_open);
    TEST_CHECK_S32(menu.page, MENU_PAGE_COUNT - 1);

    TEST_TALLY_BEGIN();
    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        const MenuRect rect = menu_get_button_rect(button, width, height);

        if (MENU_BUTTON_RECORD[button].slot == MENU_BUTTON_SLOT_RIGHT)
        {
            const MenuRect left = menu_get_button_rect(button - 1, width, height);

            TEST_CHECK_S32(MENU_BUTTON_RECORD[button - 1].slot, MENU_BUTTON_SLOT_LEFT);
            TEST_CHECK_F32(rect.y, left.y, 0.0f);
            TEST_CHECK(rect.x >= left.x + left.width);

            TEST_CHECK_F32(rect.width, rect.height, 0.0f);
            TEST_CHECK_F32(left.width, left.height, 0.0f);
        }

        for (s32 other = 0; other < button; ++other)
        {
            const MenuRect second = menu_get_button_rect(other, width, height);

            if (MENU_BUTTON_RECORD[other].page == MENU_BUTTON_RECORD[button].page)
            {
                TEST_CHECK(rect.x + rect.width <= second.x || second.x + second.width <= rect.x ||
                           rect.y + rect.height <= second.y || second.y + second.height <= rect.y);
            }
        }
    }
    TEST_TALLY_END();

    menu.page = MENU_PAGE_JUDGE;
    screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

    {
        static const char *const FORBIDDEN[] = {
            "Warrior",
            "Prophet",
            "Craftsm",
            "Store",
            "Components",
            "Ship"
        };
        TEST_TALLY_BEGIN();
        for (s32 i = 0; i < screen.label_count; ++i)
        {
            for (s32 word = 0; word < (s32)(sizeof(FORBIDDEN) / sizeof(FORBIDDEN[0])); ++word)
            {
                TEST_CHECK(strncmp(screen.label[i].text,
                                   FORBIDDEN[word],
                                   strlen(FORBIDDEN[word])) != 0);
            }
        }
        TEST_TALLY_END();
    }

    {
        const s32 labels_before = (
            screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL),
            screen.label_count
        );

        message_log_send(&population.message, "older");

        for (s32 step = 0; step < MESSAGE_SCROLL_STEPS; ++step)
        {
            message_log_update(&population.message);
        }

        message_log_send(&population.message, "newer");

        for (s32 step = 0; step < MESSAGE_SCROLL_STEPS; ++step)
        {
            message_log_update(&population.message);
        }

        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

        TEST_CHECK_S32(screen.label_count, labels_before + 2);

        const s32 older = labels_before;
        const s32 newer = labels_before + 1;

        TEST_CHECK(strcmp(screen.label[older].text, "older") == 0);
        TEST_CHECK(strcmp(screen.label[newer].text, "newer") == 0);
        TEST_CHECK(screen.label[newer].is_right_aligned);
        TEST_CHECK(!screen.label[0].is_right_aligned);
        TEST_CHECK(screen.label[newer].x > width / 2.0f && screen.label[newer].x < width);
        TEST_CHECK(screen.label[newer].y > height / 2.0f && screen.label[newer].y < height);
        TEST_CHECK(screen.label[older].y < screen.label[newer].y);

        population.message.count = 0;
    }

    {
        const s32 first = MENU_PAGE_COUNT;
        Agent *judge = agent_list_find(&population.agents, population.judge_id);

        menu.page = MENU_PAGE_JUDGE;
        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

        TEST_CHECK(strcmp(screen.label[first].text, "Equipment") == 0);
        TEST_CHECK(strcmp(screen.label[first + 1].text, "Head: Judge's Crown") == 0);
        TEST_CHECK(strcmp(screen.label[first + 2].text, "Hand: Empty") == 0);

        TEST_CHECK(strcmp(screen.label[first + 3].text, "Waist: Personal Shield (100%)") == 0);
        TEST_CHECK(strcmp(screen.label[first + 4].text, "Inventory (0/4)") == 0);
        TEST_CHECK(strcmp(screen.label[first + 5].text, "1: Empty") == 0);
        TEST_CHECK(strcmp(screen.label[first + 8].text, "4: Empty") == 0);

        {
            const MenuLayout layout = menu_get_layout(width, height);

            TEST_TALLY_BEGIN();
            for (s32 i = first + 1; i < first + 9; ++i)
            {
                TEST_CHECK(screen.label[i].y > screen.label[i - 1].y);
                TEST_CHECK(screen.label[i].y <
                           layout.page.y + layout.page.height - layout.tabs.height);
            }
            TEST_TALLY_END();
        }

        TEST_CHECK(inventory_add(judge, item_make(ITEM_TYPE_RATION, 0.5f, 0.25f)));
        TEST_CHECK(inventory_add(judge, item_make(ITEM_TYPE_FUEL, 1.0f, 1.0f)));

        judge->is_worn[EQUIPMENT_SLOT_HEAD] = 0;
        judge->worn[EQUIPMENT_SLOT_WAIST].amount = 0.375f;

        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);

        TEST_CHECK(strcmp(screen.label[first + 1].text, "Head: Empty") == 0);
        TEST_CHECK(strcmp(screen.label[first + 3].text, "Waist: Personal Shield (38%)") == 0);
        TEST_CHECK(strcmp(screen.label[first + 4].text, "Inventory (2/4)") == 0);
        TEST_CHECK(strcmp(screen.label[first + 5].text,
                          "1: Ration, amount 0.50, quality 0.25") == 0);
        TEST_CHECK(strcmp(screen.label[first + 6].text, "2: Fuel, amount 1.00, quality 1.00") == 0);
        TEST_CHECK(strcmp(screen.label[first + 7].text, "3: Empty") == 0);
    }

    menu.page = MENU_PAGE_SYSTEM;

    const s32 exit_button = 2;

    TEST_CHECK_S32(MENU_BUTTON_RECORD[0].action, MENU_ACTION_SAVE_GAME);
    TEST_CHECK_S32(MENU_BUTTON_RECORD[1].action, MENU_ACTION_SHOW_SAVES);
    TEST_CHECK_S32(MENU_BUTTON_RECORD[exit_button].page, MENU_PAGE_SYSTEM);
    TEST_CHECK(strcmp(MENU_BUTTON_RECORD[exit_button].text, "Exit") == 0);
    TEST_CHECK_S32(MENU_BUTTON_RECORD[exit_button].action, MENU_ACTION_QUIT);

    platform.window_width = (s32)width;
    platform.window_height = (s32)height;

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

        const MenuLayout layout = menu_get_layout(width, height);

        TEST_CHECK_F32(menu_get_tab_rect(0, width, height).x, layout.tabs.x, 1e-3f);
        TEST_CHECK_F32(
            menu_get_tab_rect(MENU_PAGE_COUNT - 1, width, height).x +
            menu_get_tab_rect(MENU_PAGE_COUNT - 1, width, height).width,
            layout.tabs.x + layout.tabs.width,
            1e-3f);

        platform.pointer_x = layout.page.x + layout.page.width - 2.0f;
        platform.pointer_y = layout.page.y + layout.page.height - 2.0f;

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_tab, INDEX_NONE);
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

        platform.pointer_x = outside_x;
        platform.pointer_y = inside_y;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, INDEX_NONE);

        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
        Color idle_color = screen.panel[screen.panel_count - 1].color;

        platform.pointer_x = inside_x;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, exit_button);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        screen_update(&screen, &control, &menu, &population, width, height, NULL, NULL);
        TEST_CHECK(screen.panel[screen.panel_count - 1].color.r != idle_color.r);

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.pressed_button, exit_button);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        platform.pointer_x = outside_x;
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);
        TEST_CHECK_S32(menu.pressed_button, INDEX_NONE);

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        platform.pointer_x = inside_x;
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_QUIT);

        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        test_presentation_press(&platform, BUTTON_TYPE_1);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.hover_button, INDEX_NONE);
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);

        test_presentation_press(&platform, BUTTON_TYPE_4);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_TAB);
        menu_update(&menu, &platform);
        TEST_CHECK(!menu.is_open);
        TEST_CHECK_S32(menu.hover_button, INDEX_NONE);
        test_presentation_press(&platform, BUTTON_TYPE_MOUSE_1);
        menu_update(&menu, &platform);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        menu_update(&menu, &platform);
        TEST_CHECK_S32(menu.action, MENU_ACTION_NONE);
    }
}

static void
test_presentation_screen(void)
{
    static Screen screen;
    static Control control;
    static Population population;
    static Debug debug;

    memset(&screen, 0, sizeof(screen));
    memset(&debug, 0, sizeof(debug));

    debug.is_visible = true;
    debug.option[DEBUG_OPTION_INFO] = true;
    memset(&control, 0, sizeof(control));
    population_quit(&population);
    memset(&population, 0, sizeof(population));
    population_init_lists(&population);
    Menu menu;
    menu_init(&menu);

    control.position = vec3_make(128.0f, 116.0f, (f32)ROOF_Z + 2.6f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK_S32(screen.label_count, 4 + 1);
    TEST_CHECK(strcmp(screen.label[0].text, "Position 128.0 116.0 114.6") == 0);
    TEST_CHECK(strcmp(screen.label[1].text, "Cell 128 116 114") == 0);
    TEST_CHECK(strcmp(screen.label[2].text, "Sector 4 3") == 0);
    TEST_CHECK(strcmp(screen.label[3].text, "Floor R-16") == 0);
    TEST_CHECK_F32(screen.label[0].x, 20.0f, 0.0f);
    TEST_CHECK_F32(screen.label[0].y, 20.0f, 0.0f);
    TEST_CHECK_F32(screen.label[1].y, 42.0f, 0.0f);
    TEST_CHECK_F32(screen.label[2].y, 64.0f, 0.0f);
    TEST_CHECK_F32(screen.label[3].y, 86.0f, 0.0f);

    control.position = vec3_make(40.25f, 200.75f, 20.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK_S32(screen.label_count, 4 + 1);
    TEST_CHECK(strcmp(screen.label[0].text, "Position 40.2 200.8 20.0") == 0 ||
               strcmp(screen.label[0].text, "Position 40.3 200.8 20.0") == 0);
    TEST_CHECK(strcmp(screen.label[1].text, "Cell 40 200 20") == 0);
    TEST_CHECK(strcmp(screen.label[2].text, "Sector 1 6") == 0);
    TEST_CHECK(strcmp(screen.label[3].text, "Floor T-2") == 0);

    control.position = vec3_make(-5.0f, 300.0f, -1.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK(strcmp(screen.label[1].text, "Cell - - -") == 0);
    TEST_CHECK(strcmp(screen.label[2].text, "Sector - -") == 0);
    TEST_CHECK(strcmp(screen.label[3].text, "Floor -") == 0);

    control.position = vec3_make(10.0f, 10.0f, 300.0f);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK(strcmp(screen.label[1].text, "Cell - - -") == 0);
    TEST_CHECK(strcmp(screen.label[2].text, "Sector 0 0") == 0);
    TEST_CHECK(strcmp(screen.label[3].text, "Floor -") == 0);

    const Agent *agent = agent_list_add(
        &population.agents,
        AGENT_ROLE_MEMBER,
        NATION_TYPE_LION,
        control.position,
        0.0f);
    static Report report;

    report_fill(&report, &population, agent);
    TEST_CHECK(report.line_count[0] > 0 && report.line_count[1] > 0);
    TEST_CHECK(strncmp(report.line[0][0], "Id ", 3) == 0);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    const s32 label_count = screen.label_count;

    dialog_open(&population.dialog, agent->id, "Speaker", "Text");
    debug.has_inspected = true;
    debug.inspected_id = agent->id;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK_S32(
        screen.label_count,
        label_count + 2 + report.line_count[0] + report.line_count[1]);

    dialog_close(&population.dialog);
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    TEST_CHECK_S32(
        screen.label_count,
        label_count + report.line_count[0] + report.line_count[1]);

    debug.inspected_id = agent->id + 100;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.label_count, label_count);

    debug.inspected_id = agent->id;
    debug.option[DEBUG_OPTION_INFO] = false;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.label_count, label_count - 4);

    debug.option[DEBUG_OPTION_INFO] = true;
    debug.admin.is_open = true;
    debug.admin.page = NATION_TYPE_LION;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK(strncmp(screen.label[0].text, "ADMIN", 5) == 0);
    TEST_CHECK(strncmp(screen.label[1].text, "Lion: ", 6) == 0);
    TEST_CHECK(screen.panel_count < SCREEN_PANEL_CAPACITY);
    TEST_CHECK(screen.label_count < SCREEN_LABEL_CAPACITY);

    debug.admin.is_detail = true;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK(screen.label_count > report.line_count[0] + report.line_count[1]);
    TEST_CHECK(screen.label_count < SCREEN_LABEL_CAPACITY);

    debug.admin.is_open = false;

    debug.admin.is_detail = false;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);

    const s32 plain_count = screen.label_count;

    debug.is_help_open = true;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(
        screen.label_count,
        plain_count - report.line_count[0] - report.line_count[1] + debug_get_help_line_count()
    );
    debug.is_help_open = false;
}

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

    TEST_CHECK_S32(debug.line.count, 2 * TEST_DEBUG_LINE_COUNT);

    for (s32 i = 0; i < debug.line.count; ++i)
    {
        const DebugVertex *vertex = &debug.line.vertex[i];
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
    TEST_CHECK_S32(red_count + cyan_count, debug.line.count);

    for (s32 floor_number = 0; floor_number < FLOOR_COUNT; ++floor_number)
    {
        s32 area_count;

        area_floor_index_get_indices(
            &world->area_floor_index,
            &world->area,
            floor_number,
            &area_count);

        box_count += area_count;
    }

    TEST_CHECK_S32(red_count, 24 * box_count);
    TEST_CHECK_S32(cyan_count, 24 * 2 * world->link.count);

    {
        static Population population;
        const s32 static_vertex_count = debug.line.count;

        population_quit(&population);
        memset(&population, 0, sizeof(population));
        population_init_lists(&population);

        debug_update(&debug, test_get_world(), &population);

        TEST_CHECK_S32(debug.line.count, static_vertex_count);
    }

    debug_quit(&debug);

    TEST_CHECK(debug.line.vertex == NULL);
    TEST_CHECK_S32(debug.line.count, 0);
}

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
    population_init_lists(&population);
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

    for (s32 i = 0; i < screen.label_count; ++i)
    {
        has_now = (
            has_now ||
            strcmp(screen.label[i].text, "Now: Week Day 1, Day 1 of Month 1, Year 1, 07:00") == 0
        );
        has_target_line = has_target_line || strncmp(screen.label[i].text, "Target", 6) == 0;
        has_year = has_year || strcmp(screen.label[i].text, "Year 1") == 0;
        has_hour = has_hour || strcmp(screen.label[i].text, "07:00") == 0;
    }

    TEST_CHECK(has_now);
    TEST_CHECK(!has_target_line);
    TEST_CHECK(has_year);
    TEST_CHECK(has_hour);

    TEST_CHECK(fast_forward_start(&fast_forward, &clock));
    screen_update_fast_forward(&screen, &fast_forward, &clock, 1600.0f, 1000.0f);

    TEST_CHECK_S32(screen.label_count, FAST_FORWARD_STATUS_LINE_COUNT);
    TEST_CHECK_S32(screen.panel_count, 0);
    TEST_CHECK(strcmp(screen.label[0].text, "Day 1 of Month 1, Year 1") == 0);
    TEST_CHECK_S32(screen.label[0].is_large, 1);
    TEST_CHECK(strncmp(screen.label[1].text, "Target:", 7) == 0);

    TEST_TALLY_BEGIN();
    for (s32 i = 1; i < screen.label_count; ++i)
    {
        TEST_CHECK_S32(screen.label[i].is_large, 0);
        TEST_CHECK(screen.label[i].y > screen.label[i - 1].y);
    }
    TEST_TALLY_END();
}

static void
test_presentation_skyline(void)
{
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

        TEST_CHECK(max[box].z >= (f32)ROOF_Z + 300.0f);

        TEST_CHECK(f32_max(street_x, street_y) >= (f32)SKYLINE_STREET_WIDTH - EPSILON);

        for (s32 other = 0; other < SKYLINE_TOWER_COUNT; ++other)
        {
            if (other == box)
            {
                continue;
            }

            const f32 gap_x = f32_max(min[other].x - max[box].x, min[box].x - max[other].x);
            const f32 gap_y = f32_max(min[other].y - max[box].y, min[box].y - max[other].y);

            TEST_CHECK(f32_max(gap_x, gap_y) >= (f32)SKYLINE_STREET_WIDTH - EPSILON);
        }

        for (s32 side = -1; side <= 1; side += 2)
        {
            const f32 strip_min = WORLD_CENTER_F32 + (f32)side * dock - ship_reach;
            const f32 strip_max = WORLD_CENTER_F32 + (f32)side * dock + ship_reach;

            TEST_CHECK(max[box].x <= strip_min || min[box].x >= strip_max);
            TEST_CHECK(max[box].y <= strip_min || min[box].y >= strip_max);
        }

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

        if (vec3_dot(winding, normal) > 0.0f && normal.z > -0.5f)
        {
            ++outward_count;
        }
    }

    TEST_CHECK_S32(outward_count, MESH_SKYLINE_VERTEX_COUNT / 3);
}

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

static void
test_presentation_mesh_block(void)
{
    static World world;
    const s32 sector_index = world_cell_coordinate_to_sector_index(70, 40);

    memset(&world, 0, sizeof(world));
    MemoryArena *arena = test_get_arena();
    SectorQuadList quad;
    sector_quad_list_init(&quad, arena, MESH_SECTOR_QUAD_CAPACITY);
    VoxelVertexList vertex;
    voxel_vertex_list_init(&vertex,
                            arena,
                            MESH_SECTOR_QUAD_CAPACITY * SECTOR_VERTEX_COUNT_PER_QUAD);
    world_init_lists(&world);

    world_set_block(&world, 70, 40, 200, BLOCK_TYPE_COMPASS);
    world_set_block(&world, 64, 32, 0, BLOCK_TYPE_METAL1);
    world_set_block(&world, 65, 32, 0, BLOCK_TYPE_METAL1);
    world_calculate_direction_masks(&world);

    mesh_build_sector_quads(&world, sector_index, &quad);

    TEST_CHECK_S32(quad.count, 10 + 6);

    TEST_TALLY_BEGIN();
    for (s32 direction = 0; direction < 6 && quad.count == 16; ++direction)
    {
        const s32 compass_quad = 10 + direction;

        TEST_CHECK_S32(quad.quad[compass_quad].local_x, 6);
        TEST_CHECK_S32(quad.quad[compass_quad].local_y, 8);
        TEST_CHECK_S32(quad.quad[compass_quad].local_z, 200);
        TEST_CHECK_S32(quad.quad[compass_quad].direction, direction);
        TEST_CHECK_S32(
            quad.quad[compass_quad].face_type,
            BLOCK_FACE_TYPE[BLOCK_TYPE_COMPASS][direction]);
    }
    TEST_TALLY_END();

    if (quad.count == 16)
    {
        TEST_CHECK_S32(quad.quad[0].direction, DIRECTION_WEST);
        TEST_CHECK_S32(quad.quad[4].direction, DIRECTION_DOWN);
        TEST_CHECK_S32(quad.quad[5].local_x, 1);
        TEST_CHECK_S32(quad.quad[5].direction, DIRECTION_EAST);
    }

    mesh_build_sector_vertices(&quad, &vertex);

    TEST_CHECK_S32(vertex.count, 16 * SECTOR_VERTEX_COUNT_PER_QUAD);

    if (vertex.count == 16 * SECTOR_VERTEX_COUNT_PER_QUAD)
    {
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

    TEST_CHECK(mesh_encode_face_texture_index(FACE_TYPE_CARVED1) == 1u);
    TEST_CHECK(mesh_encode_face_texture_index(
        (FaceType)(FACE_TYPE_NONE - 1)) == (u32)FACE_TYPE_NONE);
    TEST_CHECK(mesh_encode_face_texture_index(
        (FaceType)(FACE_TYPE_NONE + 1)) == (u32)FACE_TYPE_NONE + 1u);
    TEST_CHECK(mesh_encode_face_texture_index((FaceType)(FACE_TYPE_COUNT - 1)) ==
               (u32)FACE_TYPE_COUNT - 1u);

    mesh_build_sector_quads(&world, 0, &quad);
    mesh_build_sector_vertices(&quad, &vertex);

    TEST_CHECK_S32(quad.count, 0);
    TEST_CHECK_S32(vertex.count, 0);

    world_quit(&world);
}

static void
test_presentation_mesh_world(const World *world)
{
    s32 total_vertex_count = 0;
    s32 invalid_count = 0;

    MemoryArena *arena = test_get_arena();
    SectorQuadList quad;
    sector_quad_list_init(&quad, arena, MESH_SECTOR_QUAD_CAPACITY);
    VoxelVertexList vertex;
    voxel_vertex_list_init(&vertex,
                            arena,
                            MESH_SECTOR_QUAD_CAPACITY * SECTOR_VERTEX_COUNT_PER_QUAD);

    TEST_TALLY_BEGIN();
    for (s32 sector_index = 0; sector_index < WORLD_AREA_IN_SECTORS; ++sector_index)
    {
        mesh_build_sector_quads(world, sector_index, &quad);
        mesh_build_sector_vertices(&quad, &vertex);

        TEST_CHECK_S32(vertex.count, quad.count * SECTOR_VERTEX_COUNT_PER_QUAD);

        for (s32 i = 0; i < vertex.count; ++i)
        {
            const u32 packed = vertex.vertex[i].vertex;
            const u32 face = vertex.vertex[i].face_type;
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

        total_vertex_count += vertex.count;
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(invalid_count, 0);
    TEST_CHECK_S32(total_vertex_count, TEST_MESH_VERTEX_COUNT);
}

static void
test_presentation_pixel_grid(const ModelVertexList *vertex,
                             const s32 texture_size)
{
    const f32 pixels_per_cell = (f32)CELL_SIZE_IN_PIXELS;
    const f32 texels = (f32)texture_size;

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < vertex->count; ++i)
    {
        const ModelVertex *corner = &vertex->vertex[i];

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

        if (i % 3 == 2)
        {
            const ModelVertex *a = &vertex->vertex[i - 2];
            const ModelVertex *b = &vertex->vertex[i - 1];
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

    ModelVertexList vertex;
    model_vertex_list_init(&vertex,
                            test_get_arena(),
                            MESH_MODEL_VERTEX_CAPACITY,
                            MESH_MODEL_SOURCE_CAPACITY);

    TEST_CHECK(!mesh_load_model("no_such_directory/no_such_model.obj", &vertex));
    TEST_CHECK_S32(vertex.count, 0);

    FILE *file = fopen(scratch_path, "wb");

    TEST_CHECK(file != NULL);

    if (file != NULL)
    {
        fwrite(scratch_text, 1, sizeof(scratch_text) - 1, file);
        fclose(file);

        TEST_CHECK(mesh_load_model(scratch_path, &vertex));

        TEST_CHECK_S32(vertex.count, 6);

        if (vertex.count == 6)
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

    f32 body_width[ACTOR_BODY_COUNT] = { 0.0f, 0.0f, 0.0f, 0.0f };

    TEST_TALLY_BEGIN();
    for (s32 body = 0; body < ACTOR_BODY_COUNT; ++body)
    {
        const s32 gender = body % GENDER_COUNT;
        const int is_child = body >= GENDER_COUNT;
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
        TEST_CHECK(vertex.count > 0);

        test_presentation_pixel_grid(&vertex, ACTOR_TEXTURE_SIZE);

        for (s32 i = 0; i < vertex.count; ++i)
        {
            const ModelVertex *model_vertex = &vertex.vertex[i];
            const f32 *position = model_vertex->position;
            const f32 side = f32_abs(position[1]);
            const f32 normal_length_squared =
                model_vertex->normal[0] * model_vertex->normal[0] +
                model_vertex->normal[1] * model_vertex->normal[1] +
                model_vertex->normal[2] * model_vertex->normal[2];

            TEST_CHECK(f32_abs(position[0]) <= 1.0f);
            TEST_CHECK(f32_abs(position[1]) <= 1.0f);
            TEST_CHECK(f32_abs(position[2]) <= 1.0f);
            TEST_CHECK_F32(normal_length_squared, 1.0f, 1e-2f);
            TEST_CHECK(model_vertex->uv[0] >= 0.0f && model_vertex->uv[0] <= 1.0f);
            TEST_CHECK(model_vertex->uv[1] >= 0.0f && model_vertex->uv[1] <= 1.0f);

            top = f32_max(top, position[2]);
            head_width = position[2] >= head_bottom ? f32_max(head_width, side) : head_width;

            if (is_child)
            {
                TEST_CHECK(f32_abs(position[0]) <= LIFE_CHILD_RADIUS && side <= LIFE_CHILD_RADIUS);
                TEST_CHECK(f32_abs(position[2]) <= LIFE_CHILD_HALF_HEIGHT);
            }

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

    {
        TEST_TALLY_BEGIN();
        for (s32 slot = 0; slot < EQUIPMENT_SLOT_COUNT; ++slot)
        {
            const f32 pixels = EQUIPMENT_SLOT_HEIGHT[slot] * (f32)CELL_SIZE_IN_PIXELS;

            TEST_CHECK_F32(pixels, f32_floor(pixels), 0.0f);
        }
        TEST_TALLY_END();
    }

    {
        f32 signed_volume = 0.0f;
        f32 lowest = f32_infinity();
        f32 highest = -f32_infinity();

        SDL_snprintf(path, sizeof(path), "%smodel/ladder.obj", test_get_asset_directory());

        TEST_CHECK(mesh_load_model(path, &vertex));
        TEST_CHECK(vertex.count > 0);
        TEST_CHECK_S32(vertex.count % 3, 0);

        TEST_TALLY_BEGIN();
        for (s32 i = 0; i < vertex.count; ++i)
        {
            const f32 *position = vertex.vertex[i].position;

            TEST_CHECK(f32_abs(position[0]) <= 0.5f);
            TEST_CHECK(f32_abs(position[1]) <= 0.5f);

            lowest = f32_min(lowest, position[2]);
            highest = f32_max(highest, position[2]);

            if (i % 3 == 2)
            {
                const f32 *a = vertex.vertex[i - 2].position;
                const f32 *b = vertex.vertex[i - 1].position;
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

        SDL_snprintf(path, sizeof(path), "%smodel/ship.obj", test_get_asset_directory());

        TEST_CHECK(mesh_load_model(path, &vertex));
        TEST_CHECK(vertex.count > 0);

        test_presentation_pixel_grid(&vertex, SHIP_TEXTURE_SIZE);

        s32 deck_vertex_count = 0;
        s32 in_the_way_count = 0;

        for (s32 i = 0; i < vertex.count; ++i)
        {
            const f32 x = vertex.vertex[i].position[0];
            const f32 y = vertex.vertex[i].position[1];
            const f32 z = vertex.vertex[i].position[2];

            deck_vertex_count += (
                z == 1.0f &&
                vertex.vertex[i].normal[2] > 0.5f &&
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

        SDL_snprintf(path, sizeof(path), "%smodel/shuttle.obj", test_get_asset_directory());

        TEST_CHECK(mesh_load_model(path, &vertex));
        TEST_CHECK(vertex.count > 0);

        test_presentation_pixel_grid(&vertex, SHUTTLE_TEXTURE_SIZE);

        const f32 rider_half_width = 0.40f;
        const f32 rider_height = RAIDER_CENTER_HEIGHT * 2.0f;
        f32 bike_lowest = f32_infinity();
        f32 bike_left = -f32_infinity();
        f32 bike_right = f32_infinity();
        f32 bike_deck_back = f32_infinity();
        f32 bike_deck_front = -f32_infinity();
        f32 bike_deck_left = -f32_infinity();
        s32 bike_in_the_way_count = 0;

        for (s32 i = 0; i < vertex.count; ++i)
        {
            const f32 x = vertex.vertex[i].position[0];
            const f32 y = vertex.vertex[i].position[1];
            const f32 z = vertex.vertex[i].position[2];

            bike_lowest = f32_min(bike_lowest, z);
            bike_left = f32_max(bike_left, y);
            bike_right = f32_min(bike_right, y);

            if (z == SHUTTLE_DECK_HEIGHT &&
                vertex.vertex[i].normal[2] > 0.5f &&
                f32_abs(x - SHUTTLE_CABIN_OFFSET) <= rider_half_width * 2.0f)
            {
                bike_deck_back = f32_min(bike_deck_back, x);
                bike_deck_front = f32_max(bike_deck_front, x);
                bike_deck_left = f32_max(bike_deck_left, y);
            }

            bike_in_the_way_count += (
                y > -rider_half_width &&
                x > SHUTTLE_CABIN_OFFSET - rider_half_width &&
                x < SHUTTLE_CABIN_OFFSET + rider_half_width &&
                z > SHUTTLE_DECK_HEIGHT &&
                z < SHUTTLE_DECK_HEIGHT + rider_height
            );
        }

        TEST_CHECK_F32(bike_lowest, 0.0f, 1e-4f);
        TEST_CHECK(bike_deck_back < SHUTTLE_CABIN_OFFSET - rider_half_width);
        TEST_CHECK(bike_deck_front > SHUTTLE_CABIN_OFFSET + rider_half_width);
        TEST_CHECK(bike_deck_left > rider_half_width);
        TEST_CHECK_S32(bike_in_the_way_count, 0);
        TEST_CHECK(bike_left < SHUTTLE_STANDOFF - 0.5f);
        TEST_CHECK(bike_left > SHUTTLE_STANDOFF - 0.75f);
        TEST_CHECK(-bike_right <= bike_left);
    }

    {
        TEST_TALLY_BEGIN();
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
            TEST_CHECK(vertex.count > 0);
            TEST_CHECK_S32(vertex.count % 3, 0);

            test_presentation_pixel_grid(&vertex, ITEM_TEXTURE_SIZE);

            for (s32 i = 0; i < vertex.count; ++i)
            {
                const f32 *position = vertex.vertex[i].position;

                TEST_CHECK(f32_abs(position[0]) <= radius_max);
                TEST_CHECK(f32_abs(position[1]) <= radius_max);
                TEST_CHECK(position[2] >= 0.0f && position[2] <= height_max);

                if (position[2] < lowest)
                {
                    lowest = position[2];
                }

                if (i % 3 == 2)
                {
                    const f32 *a = vertex.vertex[i - 2].position;
                    const f32 *b = vertex.vertex[i - 1].position;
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
    population_init_lists(&population);
    Debug debug;
    memset(&debug, 0, sizeof(debug));

    for (s32 i = 0; i < PLATFORM_KEY_BINDING_COUNT; ++i)
    {
        bound_count += (
            PLATFORM_KEY_BINDING_RECORD[i].scancode == SDL_SCANCODE_GRAVE &&
            PLATFORM_KEY_BINDING_RECORD[i].button == BUTTON_TYPE_GRAVE
        );
        bound_count += (
            PLATFORM_KEY_BINDING_RECORD[i].scancode == SDL_SCANCODE_RETURN &&
            PLATFORM_KEY_BINDING_RECORD[i].button == BUTTON_TYPE_RETURN
        );
    }

    TEST_CHECK_S32(bound_count, 2);

    debug_init(&debug, test_get_arena(), test_get_world());

    TEST_CHECK(!debug.is_visible);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(debug.line.count > 0);

    TEST_TALLY_BEGIN();
    for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
    {
        TEST_CHECK_S32(debug.option[option], DEBUG_OPTION_RECORD[option].is_on_at_start);

        TEST_CHECK(!debug_option_is_active(&debug, (DebugOption)option));
    }
    TEST_TALLY_END();

    TEST_CHECK(!debug.option[DEBUG_OPTION_FLYING]);

    test_presentation_press(&platform, BUTTON_TYPE_RETURN);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_typing);

    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(debug.is_visible);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(debug_option_is_active(&debug, DEBUG_OPTION_INFO));
    TEST_CHECK(!debug_option_is_active(&debug, DEBUG_OPTION_FLYING));

    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(debug.is_visible);

    test_presentation_press(&platform, BUTTON_TYPE_E);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(debug.is_visible);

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
    TEST_CHECK(strcmp(debug.reply, "flying on") == 0);
    TEST_CHECK(debug_option_is_active(&debug, DEBUG_OPTION_FLYING));

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_RETURN);
    debug_update_input(&debug, &platform, true);
    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "ab", 0);
    debug_update_input(&debug, &platform, true);
    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "", 5);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(strcmp(debug.command, "") == 0);

    test_presentation_debug_type(&platform, BUTTON_TYPE_NONE, "set flying 0", 0);
    debug_update_input(&debug, &platform, true);
    test_presentation_debug_type(&platform, BUTTON_TYPE_ESCAPE, "", 0);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_typing);
    TEST_CHECK(debug.option[DEBUG_OPTION_FLYING]);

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

    debug_run_command(&debug, "  SET   Flying   0 ");
    TEST_CHECK(strcmp(debug.reply, "flying off") == 0);
    TEST_CHECK(!debug.option[DEBUG_OPTION_FLYING]);

    debug_run_command(&debug, "set routes 0");
    TEST_CHECK(!debug.option[DEBUG_OPTION_ROUTES]);

    debug_run_command(&debug, "list");
    TEST_CHECK(strcmp(debug.reply, "flying off  areas on  routes off  info on  breaches on") == 0);

    debug_run_command(&debug, "set speed 1");
    TEST_CHECK(strcmp(debug.reply, "Unknown command: speed (help lists them)") == 0);

    debug_run_command(&debug, "set areas 2");
    TEST_CHECK(strcmp(debug.reply, "Usage: <option> [on|off]") == 0);
    TEST_CHECK(debug.option[DEBUG_OPTION_AREAS]);

    debug_run_command(&debug, "areas");
    TEST_CHECK(!debug.option[DEBUG_OPTION_AREAS]);
    TEST_CHECK(strcmp(debug.reply, "areas off") == 0);
    debug_run_command(&debug, "are on");
    TEST_CHECK(debug.option[DEBUG_OPTION_AREAS]);
    debug_run_command(&debug, "areas off");
    TEST_CHECK(!debug.option[DEBUG_OPTION_AREAS]);
    debug_run_command(&debug, "areas 1");
    TEST_CHECK(debug.option[DEBUG_OPTION_AREAS]);

    debug_run_command(&debug, "areas off now");
    TEST_CHECK(strcmp(debug.reply, "Usage: <option> [on|off]") == 0);
    TEST_CHECK(debug.option[DEBUG_OPTION_AREAS]);

    debug_run_command(&debug, "r");
    TEST_CHECK(strcmp(debug.reply, "Unknown command: r (help lists them)") == 0);

    TEST_CHECK(debug.time_request < 0.0f);
    debug_run_command(&debug, "time 0.7");
    TEST_CHECK_F32(debug.time_request, 0.7f, 1e-6f);
    debug.time_request = -1.0f;
    debug_run_command(&debug, "time 1.5");
    TEST_CHECK(debug.time_request < 0.0f);
    debug_run_command(&debug, "time later");
    TEST_CHECK(debug.time_request < 0.0f);
    debug_run_command(&debug, "time dusk");
    TEST_CHECK_F32(debug.time_request, 0.75f, 1e-6f);
    debug.time_request = -1.0f;
    debug_run_command(&debug, "time noon");
    TEST_CHECK_F32(debug.time_request, 0.5f, 1e-6f);
    debug.time_request = -1.0f;

    TEST_CHECK(!debug.is_help_open);
    debug_run_command(&debug, "help");
    TEST_CHECK(debug.is_help_open);
    TEST_CHECK(debug_get_help_line_count() > DEBUG_OPTION_COUNT);
    debug_run_command(&debug, "help");
    TEST_CHECK(!debug.is_help_open);

    debug_run_command(&debug, "help agent");
    TEST_CHECK(strncmp(debug.reply, "agent <nation> [class] [free]: ", 31) == 0);
    debug_run_command(&debug, "help areas");
    TEST_CHECK(strcmp(debug.reply, "Usage: <option> [on|off]") == 0);
    debug_run_command(&debug, "help nothing");
    TEST_CHECK(strcmp(debug.reply, "Usage: help [command]") == 0);

    {
        char line[SCREEN_LABEL_TEXT_CAPACITY];
        s32 listed = 0;

        for (s32 index = 0; index < debug_get_help_line_count(); ++index)
        {
            debug_format_help_line(index, line, sizeof(line));
            TEST_CHECK(line[0] != '\0');
            TEST_CHECK(strlen(line) < SCREEN_LABEL_TEXT_CAPACITY - 1);
            listed += strstr(line, "shuttle") != NULL;
        }

        TEST_CHECK_S32(listed, 1);
    }

    debug.is_typing = true;

    debug_run_command(&debug, "   ");
    TEST_CHECK(strcmp(debug.reply, "Usage: help [command]") == 0);

    strcpy(debug.command, "ag");
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "agent ") == 0);
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "agent bear") == 0);

    strcpy(debug.command, "ti");
    platform.text[0] = '\0';
    platform.text_backspace_count = 0;
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_TAB);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(strcmp(debug.command, "time ") == 0);
    test_presentation_press(&platform, BUTTON_TYPE_NONE);

    strcpy(debug.command, "agent l");
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "agent lion ") == 0);

    strcpy(debug.command, "agent lion ");
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "agent lion warrior") == 0);
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "agent lion prophet") == 0);
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "agent lion craftsman") == 0);
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "agent lion free") == 0);
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "agent lion warrior") == 0);

    strcpy(debug.command, "block ser");
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "block server") == 0);
    debug_complete(&debug);
    TEST_CHECK(strncmp(debug.command, "block server", 12) == 0 && strlen(debug.command) > 12);

    strcpy(debug.command, "set fl");
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "set flying ") == 0);
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "set flying o") == 0);
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "set flying on") == 0);
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "set flying off") == 0);

    strcpy(debug.command, "time d");
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "time d") == 0 || strncmp(debug.command, "time d", 6) == 0);

    strcpy(debug.command, "zzz");
    debug_complete(&debug);
    TEST_CHECK(strcmp(debug.command, "zzz") == 0);

    {
        char hint[SCREEN_LABEL_TEXT_CAPACITY];

        strcpy(debug.command, "agent ");
        debug_format_hint(&debug, hint, sizeof(hint));
        TEST_CHECK(strstr(hint, "agent <nation> [class] [free]") != NULL);
        TEST_CHECK(strstr(hint, "bear  eagle  lion  wolf") != NULL);

        strcpy(debug.command, "");
        debug_format_hint(&debug, hint, sizeof(hint));
        TEST_CHECK(strstr(hint, "help  list  time") != NULL && strstr(hint, "...") != NULL);
    }

    debug.is_typing = false;
    debug.command[0] = '\0';
    debug_run_command(&debug, "help areas");

    TEST_CHECK_S32(debug_get_first_line_vertex(&debug), 0);

    debug_run_command(&debug, "set areas 0");
    TEST_CHECK_S32(debug_get_first_line_vertex(&debug), debug.static_vertex_count);

    debug_run_command(&debug, "set areas 1");

    debug_run_command(&debug, "set routes 0");
    debug_update(&debug, test_get_world(), &population);

    TEST_CHECK_S32(debug.line.count,
                   debug.static_vertex_count + test_get_world()->breach_count * 24);

    debug_run_command(&debug, "set breaches 0");
    debug_update(&debug, test_get_world(), &population);
    TEST_CHECK_S32(debug.line.count, debug.static_vertex_count);

    menu_init(&menu);
    control.position = vec3_make(1.0f, 2.0f, 3.0f);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.panel_count, 1 + SCREEN_CROSSHAIR_PANEL_COUNT);
    TEST_CHECK_S32(screen.label_count, 4 + 2);
    TEST_CHECK(strcmp(screen.label[4].text, debug.reply) == 0);
    TEST_CHECK(strncmp(screen.label[5].text, "Enter", 5) == 0);
    TEST_CHECK(screen.panel[0].x >= 0.0f && screen.panel[0].x + screen.panel[0].width <= 1000.0f);
    TEST_CHECK(screen.panel[0].y >= 0.0f && screen.panel[0].y + screen.panel[0].height <= 800.0f);

    debug.is_typing = true;
    SDL_strlcpy(debug.command, "set info", sizeof(debug.command));
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.label_count, 4 + 3);
    TEST_CHECK(strcmp(screen.label[5].text, "info") == 0);
    TEST_CHECK(strcmp(screen.label[6].text, "> set info_") == 0);
    debug.is_typing = false;

    debug_run_command(&debug, "set info 0");
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.label_count, 2);

    menu.is_open = true;
    menu.page = MENU_PAGE_SYSTEM;

    {
        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL, NULL);
        const s32 menu_labels = screen.label_count;
        const s32 menu_panels = screen.panel_count;

        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
        TEST_CHECK_S32(screen.label_count, menu_labels);
        TEST_CHECK_S32(screen.panel_count, menu_panels);

        test_presentation_press(&platform, BUTTON_TYPE_NONE);
        test_presentation_press(&platform, BUTTON_TYPE_RETURN);
        debug_update_input(&debug, &platform, false);
        TEST_CHECK(!debug.is_typing);

        debug.is_typing = true;
        screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
        TEST_CHECK_S32(screen.label_count, menu_labels + 3);
        debug.is_typing = false;
    }

    menu.is_open = false;
    debug_run_command(&debug, "set info 1");
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_GRAVE);
    debug_update_input(&debug, &platform, true);
    TEST_CHECK(!debug.is_visible);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, &debug, NULL);
    TEST_CHECK_S32(screen.label_count, 0);
    TEST_CHECK_S32(screen.panel_count, SCREEN_CROSSHAIR_PANEL_COUNT);

    debug_quit(&debug);
}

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

static void
test_presentation_interact_place(Population *population,
                                 const Control *control,
                                 Agent *agent,
                                 const f32 distance)
{
    const Vec3 forward = quaternion_get_forward(control->orientation);
    const Vec3 position = vec3_add(control->position, vec3_scale(distance, forward));

    for (s32 other = 0; other < population->agents.count; ++other)
    {
        Agent *other_agent = &population->agents.agent[other];

        if (other_agent->id != population->judge_id)
        {
            other_agent->position.z = control->position.z + 50.0f;
        }
    }

    agent->position = position;

    actor_grid_build(&population->actor_grid, &population->agents);
}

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

    const Agent *judge = agent_list_find(&population.agents, population.judge_id);
    const NationType nation = judge->nation_type;
    Agent *friend_agent = NULL;
    Agent *stranger = NULL;

    for (s32 i = 0; i < population.agents.count; ++i)
    {
        Agent *agent = &population.agents.agent[i];

        if (agent->role == AGENT_ROLE_MEMBER)
        {
            if (agent->nation_type == nation && friend_agent == NULL)
            {
                friend_agent = agent;
            }

            if (agent->nation_type != nation && stranger == NULL)
            {
                stranger = agent;
            }
        }
    }

    TEST_CHECK(friend_agent != NULL && stranger != NULL);

    control.actor_id = population.judge_id;
    control.position = vec3_add(judge->position, vec3_make(0.0f, 0.0f, 0.7f));
    control.orientation = quaternion_from_euler_degrees(0.0f, 0.0f, 0.0f);

    friend_agent->food = 0.9f;
    friend_agent->water = 0.2f;
    friend_agent->energy = 0.8f;

    test_presentation_interact_place(&population, &control, friend_agent, INTERACT_RANGE + 1.0f);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    test_presentation_interact_place(&population, &control, friend_agent, 1.5f);
    TEST_CHECK(
        interact_find_target(
            world,
            &population,
            control.position,
            quaternion_get_forward(control.orientation)
        ) == friend_agent
    );

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);
    TEST_CHECK_S32(population.dialog.speaker_id, friend_agent->id);
    TEST_CHECK(strcmp(population.dialog.text, "I'm thirsty, judge, and I need water.") == 0);
    {
        const char *name = nation_get_personal_name(nation, friend_agent->name);

        TEST_CHECK(name != NULL);
        TEST_CHECK(name != NULL && strncmp(population.dialog.speaker, name, strlen(name)) == 0);
        TEST_CHECK(SDL_strcasestr(population.dialog.speaker, NATION_TYPE_NAME[nation]) != NULL);
        TEST_CHECK(population.dialog.speaker[0] >= 'A' && population.dialog.speaker[0] <= 'Z');
    }

    friend_agent->water = 1.0f;
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(strcmp(population.dialog.text, "I'm thirsty, judge, and I need water.") == 0);

    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL, NULL);
    TEST_CHECK_S32(screen.panel_count, 1 + SCREEN_CROSSHAIR_PANEL_COUNT);
    TEST_CHECK_S32(screen.label_count, 2);
    TEST_CHECK(strcmp(screen.label[0].text, population.dialog.speaker) == 0);
    TEST_CHECK(strcmp(screen.label[1].text, population.dialog.text) == 0);
    TEST_CHECK(screen.panel[0].x >= 0.0f && screen.panel[0].x + screen.panel[0].width <= 1000.0f);
    TEST_CHECK(screen.panel[0].y >= 0.0f && screen.panel[0].y + screen.panel[0].height <= 800.0f);

    screen_update(&screen, &control, &menu, &population, 300.0f, 800.0f, NULL, NULL);
    TEST_CHECK(screen.panel[0].x >= 0.0f && screen.panel[0].x + screen.panel[0].width <= 300.0f);

    menu.is_open = true;
    screen_update(&screen, &control, &menu, &population, 1000.0f, 800.0f, NULL, NULL);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < screen.label_count; ++i)
    {
        TEST_CHECK(strcmp(screen.label[i].text, population.dialog.text) != 0);
    }
    TEST_TALLY_END();

    menu.is_open = false;

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);
    TEST_CHECK(strcmp(population.dialog.text, "I'm well, judge, and nothing troubles me.") == 0);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_interact_place(&population,
                                     &control,
                                     friend_agent,
                                     INTERACT_CLOSE_RANGE - 0.5f);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);

    test_presentation_interact_place(&population,
                                     &control,
                                     friend_agent,
                                     INTERACT_CLOSE_RANGE + 0.5f);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    {
        const Vec3 forward = quaternion_get_forward(control.orientation);
        const Vec3 right = quaternion_get_right(control.orientation);
        const f32 radius = friend_agent->collider_radius.y;

        test_presentation_interact_place(&population, &control, friend_agent, -1.5f);
        TEST_CHECK(interact_find_target(world, &population, control.position, forward) == NULL);

        test_presentation_interact_place(&population, &control, friend_agent, 1.0f);
        friend_agent->position.x += (radius + 0.1f) * right.x;
        friend_agent->position.y += (radius + 0.1f) * right.y;
        TEST_CHECK(interact_find_target(world, &population, control.position, forward) == NULL);

        test_presentation_interact_place(&population, &control, friend_agent, 1.0f);
        friend_agent->position.x += (radius - 0.1f) * right.x;
        friend_agent->position.y += (radius - 0.1f) * right.y;
        TEST_CHECK(
            interact_find_target(world, &population, control.position, forward) == friend_agent
        );

        test_presentation_interact_place(&population, &control, friend_agent, 1.5f);
        TEST_CHECK(
            interact_find_target(
                world,
                &population,
                control.position,
                vec3_normalize(vec3_add(forward, vec3_make(0.0f, 0.0f, -3.0f)))
            ) == NULL
        );

        test_presentation_interact_place(&population,
                                         &control,
                                         friend_agent,
                                         INTERACT_RANGE + radius - 0.1f);
        TEST_CHECK(
            interact_find_target(world, &population, control.position, forward) == friend_agent
        );

        test_presentation_interact_place(&population,
                                         &control,
                                         friend_agent,
                                         INTERACT_RANGE + radius + 0.1f);
        TEST_CHECK(interact_find_target(world, &population, control.position, forward) == NULL);

        test_presentation_interact_place(&population, &control, friend_agent, 2.2f);
        stranger->position.x = control.position.x + 1.0f * forward.x;
        stranger->position.y = control.position.y + 1.0f * forward.y;
        stranger->position.z = control.position.z;
        actor_grid_build(&population.actor_grid, &population.agents);
        TEST_CHECK(
            interact_find_target(world, &population, control.position, forward) == stranger
        );
    }

    test_presentation_interact_place(&population, &control, stranger, 1.5f);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(population.dialog.is_open);
    TEST_CHECK(strcmp(population.dialog.text, "You are not my judge.") == 0);

    {
        const NationType other_nation = (NationType)((nation + 1) % NATION_TYPE_COUNT);
        Agent *own_trader = agent_list_find(&population.agents, population.ship[nation].trader_id);
        Agent *other_trader = agent_list_find(
            &population.agents,
            population.ship[other_nation].trader_id);
        Agent *other_judge = NULL;

        for (s32 i = 0; i < population.agents.count; ++i)
        {
            Agent *agent = &population.agents.agent[i];

            if (agent->role == AGENT_ROLE_JUDGE && agent->nation_type == other_nation)
            {
                other_judge = agent;
            }
        }

        struct
        {
            Agent *agent;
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

        TEST_CHECK(own_trader != NULL && other_trader != NULL && other_judge != NULL);

        TEST_TALLY_BEGIN();
        for (s32 index = 0; index < (s32)(sizeof(talk) / sizeof(talk[0])); ++index)
        {
            Agent *agent = talk[index].agent;
            const char *name = nation_get_personal_name(agent->nation_type, agent->name);

            population.ship[agent->nation_type].phase = (u8)talk[index].phase;
            population.ship[agent->nation_type].ration_stock = talk[index].stock;
            population.ship[agent->nation_type].water_stock = talk[index].stock;

            if (population.dialog.is_open)
            {
                test_presentation_press(&platform, BUTTON_TYPE_NONE);
                test_presentation_press(&platform, BUTTON_TYPE_F);
                interact_update(world, &population, &control, &platform, true);
            }

            test_presentation_interact_place(&population, &control, agent, 1.5f);
            test_presentation_press(&platform, BUTTON_TYPE_NONE);
            test_presentation_press(&platform, BUTTON_TYPE_F);
            interact_update(world, &population, &control, &platform, true);

            TEST_CHECK(population.dialog.is_open);
            TEST_CHECK_S32(population.dialog.speaker_id, agent->id);
            TEST_CHECK(name != NULL && strncmp(population.dialog.speaker, name, strlen(name)) == 0);
            TEST_CHECK(strstr(population.dialog.speaker, talk[index].role) != NULL);
            TEST_CHECK(strcmp(population.dialog.text, talk[index].line) == 0);
        }
        TEST_TALLY_END();

        test_presentation_interact_place(&population,
                                         &control,
                                         stranger,
                                         INTERACT_RANGE + 5.0f);
        TEST_CHECK(
            interact_find_target(
                world,
                &population,
                control.position,
                quaternion_get_forward(control.orientation)
            ) == NULL
        );
    }

    control.actor_id = AGENT_ID_NONE;
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, true);
    TEST_CHECK(!population.dialog.is_open);

    control.actor_id = population.judge_id;
    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_F);
    interact_update(world, &population, &control, &platform, false);
    TEST_CHECK(!population.dialog.is_open);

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
                    test_presentation_interact_place(&population, &control, friend_agent, 2.0f);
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
        TEST_CHECK(
            interact_find_target(
                world,
                &population,
                control.position,
                quaternion_get_forward(control.orientation)
            ) == NULL
        );

        TEST_CHECK_F32(world_cast_ray(world, control.position, vec3_make(-1.0f, 0.0f, 0.0f), 0.9f),
                       0.9f,
                       1e-4f);

        TEST_CHECK_F32(world_cast_ray(world,
                                      vec3_add(control.position, vec3_make(1.0f, 0.0f, 0.0f)),
                                      vec3_make(1.0f, 0.0f, 0.0f),
                                      INTERACT_RANGE),
                       0.0f,
                       0.0f);
    }

    population_quit(&population);
}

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

static void
test_presentation_check_text_panel(const Screen *screen,
                                   const s32 panel_index,
                                   const s32 first_label,
                                   const s32 label_count,
                                   const f32 width,
                                   const f32 height)
{
    const ScreenPanel *panel = &screen->panel[panel_index];
    const f32 left = panel->x;
    const f32 top = panel->y;
    const f32 right = left + panel->width;
    const f32 bottom = top + panel->height;
    f32 previous_bottom = top;

    TEST_CHECK(left >= 0.0f && right <= width);
    TEST_CHECK(top >= 0.0f && bottom <= height);

    TEST_TALLY_BEGIN();
    for (s32 i = first_label; i < first_label + label_count; ++i)
    {
        f32 text_width = 0.0f;
        f32 text_height = 0.0f;

        screen_measure_text(screen, screen->label[i].text, &text_width, &text_height);

        TEST_CHECK(screen->label[i].x > left && screen->label[i].x + text_width < right);
        TEST_CHECK(
            screen->label[i].y > previous_bottom ||
            (i == first_label && screen->label[i].y > top)
        );
        TEST_CHECK(screen->label[i].y + text_height < bottom);

        previous_bottom = screen->label[i].y + text_height;
    }
    TEST_TALLY_END();
}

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
    population_init_lists(&population);
    memset(&debug, 0, sizeof(debug));
    menu_init(&menu);

    screen.measure_text = test_presentation_measure_text;
    debug.is_visible = true;

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < 3; ++index)
    {
        const f32 width = widths[index];
        const f32 height = 768.0f;

        debug.reply[0] = '\0';
        debug.is_typing = false;
        screen_update(&screen, &control, &menu, &population, width, height, &debug, NULL);
        TEST_CHECK_S32(screen.panel_count, 1 + SCREEN_CROSSHAIR_PANEL_COUNT);
        TEST_CHECK_S32(screen.label_count, 1);
        test_presentation_check_text_panel(&screen, 0, 0, 1, width, height);
        TEST_CHECK_F32(screen.panel[0].y + screen.panel[0].height, height - 16.0f, 1e-3f);
        TEST_CHECK_F32(screen.panel[0].x, 16.0f, 0.0f);

        debug_run_command(&debug, "list");
        debug.is_typing = true;
        SDL_strlcpy(debug.command,
                    "set routes 0 and then a great deal more typed past the edge",
                    sizeof(debug.command));
        screen_update(&screen, &control, &menu, &population, width, height, &debug, NULL);
        TEST_CHECK_S32(screen.label_count, 3);
        test_presentation_check_text_panel(&screen, 0, 0, 3, width, height);

        {
            const char *text = screen.label[2].text;
            const size_t length = strlen(text);

            TEST_CHECK(length >= 2 && strcmp(text + length - 2, "e_") == 0);
        }

        dialog_open(&population.dialog,
                    1,
                    "Eagle agent, Prophet",
                    "I'm parched and won't last without water.");
        debug.is_visible = false;
        screen_update(&screen, &control, &menu, &population, width, height, &debug, NULL);
        TEST_CHECK_S32(screen.panel_count, 1 + SCREEN_CROSSHAIR_PANEL_COUNT);
        TEST_CHECK_S32(screen.label_count, 2);
        test_presentation_check_text_panel(&screen, 0, 0, 2, width, height);
        TEST_CHECK_F32(screen.panel[0].x + screen.panel[0].width / 2.0f, width / 2.0f, 1e-3f);

        dialog_close(&population.dialog);
        debug.is_visible = true;
    }
    TEST_TALLY_END();
}

static void
test_presentation_voxel_design_mesh(void)
{
    static VoxelDesign design;
    static u8 texels[MESH_DESIGN_TEXTURE_WIDTH * MESH_DESIGN_TEXTURE_HEIGHT * 4];
    static const u8 gold[3] = { 198, 156, 54 };
    static const u8 gray[3] = { 100, 100, 100 };
    ModelVertexList vertex;
    model_vertex_list_init(&vertex,
                            test_get_arena(),
                            MESH_MODEL_VERTEX_CAPACITY,
                            MESH_MODEL_SOURCE_CAPACITY);

    voxel_design_clear(&design);
    mesh_build_voxel_design(&design, &vertex);
    TEST_CHECK_S32(vertex.count, 0);

    TEST_CHECK(voxel_design_paint(&design, 0, 0, 30, gold));
    mesh_build_voxel_design(&design, &vertex);
    TEST_CHECK_S32(vertex.count, 6 * SECTOR_VERTEX_COUNT_PER_QUAD);

    TEST_CHECK(voxel_design_paint(&design, 1, 0, 30, gray));
    mesh_build_voxel_design(&design, &vertex);
    TEST_CHECK_S32(vertex.count, 10 * SECTOR_VERTEX_COUNT_PER_QUAD);

    TEST_TALLY_BEGIN();
    for (s32 i = 0; i < vertex.count; ++i)
    {
        const ModelVertex *corner = &vertex.vertex[i];

        for (s32 axis = 0; axis < 3; ++axis)
        {
            const f32 pixels = corner->position[axis] * (f32)CELL_SIZE_IN_PIXELS;

            TEST_CHECK_F32(pixels, f32_floor(pixels + 0.5f), 1e-4f);
        }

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
    for (s32 i = 0; i + 2 < vertex.count; i += 3)
    {
        const ModelVertex *a = &vertex.vertex[i];
        const ModelVertex *b = &vertex.vertex[i + 1];
        const ModelVertex *c = &vertex.vertex[i + 2];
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

    voxel_design_clear(&design);
    TEST_CHECK(voxel_design_paint(&design, 18, 0, 0, gold));
    mesh_build_voxel_design(&design, &vertex);
    TEST_CHECK_S32(vertex.count, 5 * SECTOR_VERTEX_COUNT_PER_QUAD);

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
        for (s32 i = 0; i < SECTOR_VERTEX_COUNT_PER_QUAD; ++i)
        {
            TEST_CHECK_F32(face[i].position[0] * (f32)CELL_SIZE_IN_PIXELS, 19.25f, 1e-4f);
            TEST_CHECK_F32(face[i].uv[0] * (f32)MESH_DESIGN_TEXTURE_WIDTH,
                           (f32)MESH_DESIGN_HIGHLIGHT_COLUMN + 0.5f,
                           1e-4f);
        }
        TEST_TALLY_END();

        TEST_CHECK_S32(
            texels[(MESH_DESIGN_HIGHLIGHT_ERASE * MESH_DESIGN_TEXTURE_WIDTH +
                    MESH_DESIGN_HIGHLIGHT_COLUMN) * 4 + 3],
            255);
    }

    TEST_CHECK(DESIGN_FACE_SHADE[DIRECTION_UP] > DESIGN_FACE_SHADE[DIRECTION_EAST]);
    TEST_CHECK(DESIGN_FACE_SHADE[DIRECTION_EAST] > DESIGN_FACE_SHADE[DIRECTION_NORTH]);
    TEST_CHECK(DESIGN_FACE_SHADE[DIRECTION_NORTH] > DESIGN_FACE_SHADE[DIRECTION_DOWN]);
}

static void
test_presentation_editor_ray(void)
{
    static VoxelDesign design;
    static const u8 gold[3] = { 198, 156, 54 };

    voxel_design_clear(&design);

    EditorRayHit hit = editor_cast_ray(&design,
                                       vec3_make(100.5f, 0.5f, 2.5f),
                                       vec3_make(-1.0f, 0.0f, 0.0f));

    TEST_CHECK(!hit.is_voxel);
    TEST_CHECK(hit.has_place);
    TEST_CHECK_S32(hit.place[AXIS_X], 18);
    TEST_CHECK_S32(hit.place[AXIS_Y], 0);
    TEST_CHECK_S32(hit.place[AXIS_Z], 2);

    TEST_CHECK_S32(hit.cell[AXIS_X], 17);
    TEST_CHECK_S32(hit.cell[AXIS_Z], 2);
    TEST_CHECK_S32(hit.face, DIRECTION_EAST);

    hit = editor_cast_ray(&design, vec3_make(0.5f, 0.5f, 100.0f), vec3_make(0.0f, 0.0f, -1.0f));
    TEST_CHECK(hit.has_place);
    TEST_CHECK_S32(hit.place[AXIS_Z], 21);
    TEST_CHECK_S32(hit.cell[AXIS_Z], 20);
    TEST_CHECK_S32(hit.face, DIRECTION_UP);

    TEST_CHECK(voxel_design_paint(&design, 18, 0, 2, gold));

    hit = editor_cast_ray(&design, vec3_make(100.5f, 0.5f, 2.5f), vec3_make(-1.0f, 0.0f, 0.0f));
    TEST_CHECK(hit.is_voxel);
    TEST_CHECK_S32(hit.voxel[AXIS_X], 18);
    TEST_CHECK(hit.has_place);
    TEST_CHECK_S32(hit.place[AXIS_X], 19);
    TEST_CHECK_S32(hit.cell[AXIS_X], 18);
    TEST_CHECK_S32(hit.face, DIRECTION_EAST);

    hit = editor_cast_ray(&design,
                          vec3_make(18.5f, 0.5f, 50.0f),
                          vec3_normalize(vec3_make(0.0f, 0.0f, -1.0f)));
    TEST_CHECK(hit.is_voxel);
    TEST_CHECK_S32(hit.place[AXIS_Z], 3);
    TEST_CHECK_S32(hit.face, DIRECTION_UP);

    hit = editor_cast_ray(&design, vec3_make(100.0f, 0.5f, 35.0f), vec3_make(-1.0f, 0.0f, 0.0f));
    TEST_CHECK(!hit.is_voxel && !hit.has_place);

    hit = editor_cast_ray(&design, vec3_make(100.0f, 100.0f, 0.0f), vec3_make(1.0f, 0.0f, 0.0f));
    TEST_CHECK(!hit.is_voxel && !hit.has_place);
}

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
            const EditorButtonPlace place = EDITOR_BUTTON_RECORD[button].place;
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

        TEST_CHECK_S32(EDITOR_BUTTON_RECORD[1].action, EDITOR_ACTION_TOOL_PICK);
        TEST_CHECK_S32(EDITOR_BUTTON_RECORD[2].action, EDITOR_ACTION_TOOL_FILL);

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

        TEST_CHECK(!editor_redo(&editor));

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

            TEST_CHECK_S32(EDITOR_BUTTON_RECORD[8].action, EDITOR_ACTION_RESET_PALETTE);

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

        TEST_CHECK(memcmp(pattern_design_get(
            &(*culture_get_pattern_design(&culture, DESIGN_TARGET_INSIGNIA, nation)),
            0,
            0),
                          DESIGN_PALETTE[15],
                          3) != 0);

        menu.is_open = true;
        screen_update(&screen, &control, &menu, &population, width, height, NULL, &editor);
        TEST_CHECK(screen.panel_count > DESIGN_PALETTE_COUNT);
        TEST_CHECK(screen.panel_count < SCREEN_PANEL_CAPACITY);
        TEST_CHECK(strstr(screen.label[0].text,
                          DESIGN_TARGET_RECORD[DESIGN_TARGET_INSIGNIA].name) != NULL);
        TEST_CHECK(strstr(screen.label[0].text, "not saved") != NULL);
        TEST_CHECK(strcmp(screen.label[1].text,
                          DESIGN_TARGET_RECORD[DESIGN_TARGET_INSIGNIA].purpose) == 0);

        TEST_TALLY_BEGIN();
        for (s32 i = 0; i < screen.label_count; ++i)
        {
            for (s32 other = 0; other < NATION_TYPE_COUNT; ++other)
            {
                if (other != (s32)nation)
                {
                    TEST_CHECK(SDL_strcasestr(screen.label[i].text,
                                              NATION_TYPE_NAME[other]) == NULL);
                }
            }
        }
        TEST_TALLY_END();

        TEST_TALLY_BEGIN();
        for (s32 i = 0; i < screen.panel_count; ++i)
        {
            TEST_CHECK(screen.panel[i].x >= 0.0f &&
                       screen.panel[i].x + screen.panel[i].width <= width);
            TEST_CHECK(screen.panel[i].y >= 0.0f &&
                       screen.panel[i].y + screen.panel[i].height <= height);
        }
        TEST_TALLY_END();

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

            for (s32 y = 20; y < 30; ++y)
            {
                for (s32 x = 20; x < 30; ++x)
                {
                    const int is_ring = x == 20 || x == 29 || y == 20 || y == 29;

                    pattern_design_paint(&editor.pattern, x, y, is_ring ? dark : DESIGN_PALETTE[8]);
                }
            }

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

        {
            const MenuRect rect = editor_get_button_rect(&editor, 4, width, height);

            TEST_CHECK_S32(EDITOR_BUTTON_RECORD[4].action, EDITOR_ACTION_TEMPLATE);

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

        {
            const MenuRect rect = editor_get_button_rect(&editor, 3, width, height);

            TEST_CHECK_S32(EDITOR_BUTTON_RECORD[3].action, EDITOR_ACTION_SAVE);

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

        test_presentation_press(&platform, BUTTON_TYPE_TAB);
        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK(!editor.is_open);
        TEST_CHECK_S32(editor.action, EDITOR_ACTION_BACK);
        test_presentation_press(&platform, BUTTON_TYPE_NONE);
    }

    editor_open(&editor, DESIGN_TARGET_JUDGE_CROWN, nation, &culture);
    TEST_CHECK(memcmp(&editor.voxel,
                      &(*culture_get_voxel_design(&culture, DESIGN_TARGET_JUDGE_CROWN, nation)),
                      sizeof(editor.voxel)) == 0);

    {
        const EditorLayout layout = editor_get_layout(width, height);
        const s32 before = voxel_design_count(&editor.voxel);
        const s32 revision = editor.revision;

        editor.camera_yaw = 0.0f;
        editor.camera_pitch = 0.0f;
        platform.pointer_x = layout.work.x + layout.work.width / 2.0f;
        platform.pointer_y = layout.work.y + layout.work.height / 2.0f + 4.0f;

        editor_update(&editor, &platform, test_get_asset_directory());
        TEST_CHECK(editor.camera_position.x > 0.0f);
        TEST_CHECK_F32(editor.camera_position.y, 0.0f, 1e-4f);
        TEST_CHECK(editor.has_hover);

        TEST_CHECK(editor.hover[AXIS_X] >= 20);

        const s32 placed[3] = { editor.hover[AXIS_X], editor.hover[AXIS_Y], editor.hover[AXIS_Z] };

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

        TEST_CHECK_S32(voxel_design_count(&editor.voxel), before + 1);
        TEST_CHECK(voxel_design_get(&editor.voxel, placed[0], placed[1], placed[2]) != 0);
        TEST_CHECK(editor.revision > revision);
        TEST_CHECK(editor.is_modified);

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

        TEST_CHECK(editor_undo(&editor));
        TEST_CHECK(voxel_design_get(&editor.voxel, placed[0], placed[1], placed[2]) != 0);
        TEST_CHECK(editor_undo(&editor));
        TEST_CHECK_S32(voxel_design_count(&editor.voxel), before);
        TEST_CHECK(editor_redo(&editor));
        TEST_CHECK(editor_redo(&editor));
        TEST_CHECK_S32(voxel_design_count(&editor.voxel), before);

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
        TEST_CHECK(strstr(screen.label[0].text,
                          DESIGN_TARGET_RECORD[DESIGN_TARGET_JUDGE_CROWN].name) != NULL);
        TEST_CHECK(screen.panel_count < SCREEN_PANEL_CAPACITY);
        TEST_CHECK(screen.label_count < SCREEN_LABEL_CAPACITY);

        TEST_TALLY_BEGIN();
        for (s32 i = 0; i < screen.label_count; ++i)
        {
            TEST_CHECK(SDL_strlen(screen.label[i].text) < SCREEN_LABEL_TEXT_CAPACITY - 1);
        }
        TEST_TALLY_END();

        TEST_TALLY_BEGIN();
        for (s32 i = 0; i < screen.panel_count; ++i)
        {
            TEST_CHECK(
                screen.panel[i].x + screen.panel[i].width <= layout.work.x ||
                screen.panel[i].x >= layout.work.x + layout.work.width ||
                screen.panel[i].y + screen.panel[i].height <= layout.work.y ||
                screen.panel[i].y >= layout.work.y + layout.work.height
            );
        }
        TEST_TALLY_END();
    }

    population_quit(&population);
}

static void
test_presentation_admin(void)
{
    static Platform platform;
    static Population population;
    static Admin admin;
    static char summary[ADMIN_SUMMARY_LINE_COUNT][ADMIN_LINE_CAPACITY];
    char text[ADMIN_LINE_CAPACITY];

    memset(&platform, 0, sizeof(platform));
    memset(&admin, 0, sizeof(admin));
    population_quit(&population);
    memset(&population, 0, sizeof(population));
    test_init_population(&population);
    platform.frame_time = FIXED_FRAME_TIME_64;

    while (admin_count_page(&population, NATION_TYPE_LION) <= ADMIN_VISIBLE_ROWS + 2)
    {
        population_spawn_agent(
            &population, NATION_TYPE_LION, vec3_make(128.0f, 48.0f, 99.0f), 0.0f
        );
    }

    const s32 count = admin_count_page(&population, NATION_TYPE_LION);

    TEST_CHECK(count > ADMIN_VISIBLE_ROWS);
    TEST_CHECK(admin_find_row(&population, NATION_TYPE_LION, count - 1) != NULL);
    TEST_CHECK(admin_find_row(&population, NATION_TYPE_LION, count) == NULL);
    TEST_CHECK_S32(admin_count_page(&population, ADMIN_PAGE_RAIDERS), 0);

    admin_format_row(&population, admin_find_row(&population, NATION_TYPE_LION, 0), 0,
                     text, sizeof(text));
    TEST_CHECK(text[0] != '\0');
    admin_format_summary(&population, NATION_TYPE_LION, summary);
    TEST_CHECK(strncmp(summary[0], "Lion: ", 6) == 0);

    test_presentation_press(&platform, BUTTON_TYPE_I);
    admin_update(&admin, &platform, &population, false);
    TEST_CHECK(!admin.is_open);

    admin_update(&admin, &platform, &population, true);
    TEST_CHECK(admin.is_open);

    test_presentation_press(&platform, BUTTON_TYPE_3);
    admin_update(&admin, &platform, &population, true);
    TEST_CHECK_S32(admin.page, NATION_TYPE_LION);

    test_presentation_press(&platform, BUTTON_TYPE_UP);
    admin_update(&admin, &platform, &population, true);
    TEST_CHECK_S32(admin.row, 0);

    test_presentation_press(&platform, BUTTON_TYPE_PAGE_DOWN);
    admin_update(&admin, &platform, &population, true);
    TEST_CHECK_S32(admin.row, ADMIN_VISIBLE_ROWS);
    TEST_CHECK_S32(admin.top, 1);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_PAGE_DOWN);
    admin_update(&admin, &platform, &population, true);
    TEST_CHECK(admin.row <= count - 1);

    test_presentation_press(&platform, BUTTON_TYPE_RETURN);
    admin_update(&admin, &platform, &population, true);
    TEST_CHECK(admin.is_detail);

    test_presentation_press(&platform, BUTTON_TYPE_ESCAPE);
    admin_update(&admin, &platform, &population, true);
    TEST_CHECK(admin.is_open && !admin.is_detail);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_ESCAPE);
    admin_update(&admin, &platform, &population, true);
    TEST_CHECK(!admin.is_open);

    test_presentation_press(&platform, BUTTON_TYPE_NONE);
    test_presentation_press(&platform, BUTTON_TYPE_I);
    admin_update(&admin, &platform, &population, true);
    TEST_CHECK(admin.is_open);
    admin_update(&admin, &platform, &population, false);
    TEST_CHECK(!admin.is_open);

    population_quit(&population);
}

void
test_presentation_run(void)
{
    const World *world = test_get_world();

    test_presentation_screen();
    test_presentation_admin();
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

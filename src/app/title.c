#include "app/title.h"

#include "core/geometry.h"

#define TITLE_WIDTH 640.0f
#define TITLE_INSET 32.0f
#define TITLE_COLUMN_GAP 24.0f
#define TITLE_CONTENT_TOP 88.0f
#define TITLE_BUTTON_HEIGHT 60.0f
#define TITLE_SYMBOL_HEIGHT 112.0f
#define TITLE_SAVE_HEIGHT 52.0f
#define TITLE_SAVE_PITCH 64.0f
#define TITLE_SYMBOL_TOP (TITLE_CONTENT_TOP + TITLE_BUTTON_HEIGHT + 20.0f)
#define TITLE_LOAD_TOP (TITLE_SYMBOL_TOP + TITLE_SYMBOL_HEIGHT + 60.0f)
#define TITLE_EXIT_TOP (TITLE_LOAD_TOP + TITLE_BUTTON_HEIGHT + 12.0f)
#define TITLE_BACK_TOP (TITLE_CONTENT_TOP + (f32)SAVE_LIST_CAPACITY * TITLE_SAVE_PITCH + 12.0f)

#define TITLE_SYMBOL(nation) \
    { \
        TITLE_VIEW_MAIN, TITLE_ELEMENT_SYMBOL, "", TITLE_ACTION_CHOOSE_TRIBE, (nation), \
        TITLE_SYMBOL_TOP, TITLE_SYMBOL_HEIGHT, (nation), NATION_TYPE_COUNT \
    }
#define TITLE_SAVE(save) \
    { \
        TITLE_VIEW_LOAD, TITLE_ELEMENT_SAVE, "", TITLE_ACTION_LOAD_SAVE, (save), \
        TITLE_CONTENT_TOP + (f32)(save) * TITLE_SAVE_PITCH, TITLE_SAVE_HEIGHT, 0, 1 \
    }

const TitleElementRecord TITLE_ELEMENT_RECORD[TITLE_ELEMENT_COUNT] =
{
    {
        TITLE_VIEW_MAIN, TITLE_ELEMENT_BUTTON, "New Game", TITLE_ACTION_NEW_GAME, 0,
        TITLE_CONTENT_TOP, TITLE_BUTTON_HEIGHT, 0, 1
    },
    TITLE_SYMBOL(NATION_TYPE_BEAR),
    TITLE_SYMBOL(NATION_TYPE_EAGLE),
    TITLE_SYMBOL(NATION_TYPE_LION),
    TITLE_SYMBOL(NATION_TYPE_WOLF),
    {
        TITLE_VIEW_MAIN, TITLE_ELEMENT_CAPTION, "", TITLE_ACTION_NONE, 0,
        TITLE_SYMBOL_TOP + TITLE_SYMBOL_HEIGHT + 4.0f, 48.0f, 0, 1
    },
    {
        TITLE_VIEW_MAIN, TITLE_ELEMENT_BUTTON, "Load Game", TITLE_ACTION_SHOW_SAVES, 0,
        TITLE_LOAD_TOP, TITLE_BUTTON_HEIGHT, 0, 1
    },
    {
        TITLE_VIEW_MAIN, TITLE_ELEMENT_BUTTON, "Exit", TITLE_ACTION_EXIT, 0,
        TITLE_EXIT_TOP, TITLE_BUTTON_HEIGHT, 0, 1
    },
    TITLE_SAVE(0),
    TITLE_SAVE(1),
    TITLE_SAVE(2),
    TITLE_SAVE(3),
    TITLE_SAVE(4),
    TITLE_SAVE(5),
    {
        TITLE_VIEW_LOAD, TITLE_ELEMENT_BUTTON, "Back", TITLE_ACTION_BACK, 0,
        TITLE_BACK_TOP, TITLE_BUTTON_HEIGHT, 0, 1
    },
};

typedef char TitleSaveEntryCheck[SAVE_LIST_CAPACITY == 6 ? 1 : -1];

const f32 TITLE_VIEW_HEIGHT[TITLE_VIEW_COUNT] =
{
    TITLE_EXIT_TOP + TITLE_BUTTON_HEIGHT + TITLE_INSET,
    TITLE_BACK_TOP + TITLE_BUTTON_HEIGHT + TITLE_INSET
};

void
title_init(Title *title)
{
    title->is_open = true;
    title->is_in_game = false;
    title->view = TITLE_VIEW_MAIN;
    title->tribe = NATION_TYPE_BEAR;
    title->save_count = 0;
    title->hover_element = INDEX_NONE;
    title->pressed_element = INDEX_NONE;
    title->action = TITLE_ACTION_NONE;
    title->action_index = 0;
}

void
title_show_saves(Title *title,
                 const s32 save_count,
                 const int is_in_game)
{
    title->is_open = true;
    title->is_in_game = is_in_game;
    title->view = TITLE_VIEW_LOAD;
    title->save_count = save_count;
    title->hover_element = INDEX_NONE;
    title->pressed_element = INDEX_NONE;
}

MenuRect
title_get_frame(const TitleView view,
                const f32 width,
                const f32 height)
{
    MenuRect frame;

    frame.width = TITLE_WIDTH;
    frame.height = TITLE_VIEW_HEIGHT[view];
    frame.x = f32_max(0.0f, (width - frame.width) / 2.0f);
    frame.y = f32_max(0.0f, (height - frame.height) / 2.0f);

    return frame;
}

MenuRect
title_get_element_rect(const s32 element,
                       const f32 width,
                       const f32 height)
{
    const TitleElementRecord *record = &TITLE_ELEMENT_RECORD[element];
    const MenuRect frame = title_get_frame((TitleView)record->view, width, height);
    const f32 inner = frame.width - 2.0f * TITLE_INSET;
    const f32 column_width = (
        (inner - (f32)(record->column_count - 1) * TITLE_COLUMN_GAP) /
        (f32)record->column_count
    );
    MenuRect rect;

    rect.x = frame.x + TITLE_INSET + (f32)record->column * (column_width + TITLE_COLUMN_GAP);
    rect.y = frame.y + record->top;
    rect.width = column_width;
    rect.height = record->height;

    return rect;
}

int
title_element_is_shown(const Title *title,
                       const s32 element)
{
    const TitleElementRecord *record = &TITLE_ELEMENT_RECORD[element];

    return (
        record->view == (u8)title->view &&
        (record->kind != TITLE_ELEMENT_SAVE || record->index < title->save_count)
    );
}

int
title_element_is_enabled(const Title *title,
                         const s32 element)
{
    const TitleAction action = (TitleAction)TITLE_ELEMENT_RECORD[element].action;

    return (
        action != TITLE_ACTION_NONE &&
        (action != TITLE_ACTION_NEW_GAME || title->tribe < NATION_TYPE_COUNT)
    );
}

static s32
title_find_hover_element(const Title *title,
                         const Platform *platform)
{
    for (s32 element = 0; element < TITLE_ELEMENT_COUNT; ++element)
    {
        if (!title_element_is_shown(title, element) || !title_element_is_enabled(title, element))
        {
            continue;
        }

        const MenuRect rect = title_get_element_rect(
            element,
            (f32)platform->window_width,
            (f32)platform->window_height
        );

        if (platform->pointer_x >= rect.x && platform->pointer_x < rect.x + rect.width &&
            platform->pointer_y >= rect.y && platform->pointer_y < rect.y + rect.height)
        {
            return element;
        }
    }

    return INDEX_NONE;
}

void
title_update(Title *title,
             const Platform *platform)
{
    title->action = TITLE_ACTION_NONE;
    title->hover_element = title_find_hover_element(title, platform);

    if (platform_button_is_pressed(platform, BUTTON_TYPE_MOUSE_1))
    {
        title->pressed_element = title->hover_element;
    }

    if (!platform_button_is_released(platform, BUTTON_TYPE_MOUSE_1))
    {
        return;
    }

    const s32 element = title->pressed_element;

    title->pressed_element = INDEX_NONE;

    if (element == INDEX_NONE || element != title->hover_element)
    {
        return;
    }

    title->action = (TitleAction)TITLE_ELEMENT_RECORD[element].action;
    title->action_index = TITLE_ELEMENT_RECORD[element].index;

    switch (title->action)
    {
        case TITLE_ACTION_CHOOSE_TRIBE:
            title->tribe = (NationType)title->action_index;
            break;

        case TITLE_ACTION_BACK:
            title->view = TITLE_VIEW_MAIN;
            title->is_open = !title->is_in_game;
            break;

        default:
            break;
    }

    title->hover_element = title_find_hover_element(title, platform);
}

// ============================================================================
// File:    src/app/title.c
// Layer:   app
// Purpose: Implementation of the window at the start of a session declared in
//          app/title.h.
// ============================================================================

#include "app/title.h"

#include "core/geometry.h"

// Proportions of the window, in screen pixels.
// Width of the window.
#define TITLE_WIDTH 640.0f
// Distance of the window's elements from its left and right edges.
#define TITLE_INSET 32.0f
// Gap between the columns of a row.
#define TITLE_COLUMN_GAP 24.0f
// Top of the first element, below the window's heading.
#define TITLE_CONTENT_TOP 88.0f
// Height of a button.
#define TITLE_BUTTON_HEIGHT 60.0f
// Height of a tribe's symbol.
#define TITLE_SYMBOL_HEIGHT 112.0f
// Height of a saved game's row.
#define TITLE_SAVE_HEIGHT 52.0f
// Distance from the top of one saved game's row to the next.
#define TITLE_SAVE_PITCH 64.0f
// Top of the row of symbols.
#define TITLE_SYMBOL_TOP (TITLE_CONTENT_TOP + TITLE_BUTTON_HEIGHT + 20.0f)
// Top of Load Game, below the symbols and the line naming the tribe chosen.
#define TITLE_LOAD_TOP (TITLE_SYMBOL_TOP + TITLE_SYMBOL_HEIGHT + 60.0f)
// Top of Exit.
#define TITLE_EXIT_TOP (TITLE_LOAD_TOP + TITLE_BUTTON_HEIGHT + 12.0f)
// Top of Back, below every saved game's row.
#define TITLE_BACK_TOP (TITLE_CONTENT_TOP + (f32)SAVE_LIST_CAPACITY * TITLE_SAVE_PITCH + 12.0f)

// Writes the row of a tribe's symbol, and of a saved game.
#define TITLE_SYMBOL(nation) \
    { \
        TITLE_VIEW_MAIN, TITLE_ELEMENT_SYMBOL, "", TITLE_ACTION_CHOOSE_TRIBE, (nation), \
        TITLE_SYMBOL_TOP, TITLE_SYMBOL_HEIGHT, (nation), NATION_TYPE_COUNT \
    }
#define TITLE_SAVE(row) \
    { \
        TITLE_VIEW_LOAD, TITLE_ELEMENT_SAVE, "", TITLE_ACTION_LOAD_SAVE, (row), \
        TITLE_CONTENT_TOP + (f32)(row) * TITLE_SAVE_PITCH, TITLE_SAVE_HEIGHT, 0, 1 \
    }

// The elements of the window. Adding an element is adding a row.
const TitleElementRecord TITLE_ELEMENT_TABLE[TITLE_ELEMENT_COUNT] =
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

// Fails to compile unless TITLE_ELEMENT_TABLE has a row written for every saved game the list
// holds: change the TITLE_SAVE rows with SAVE_LIST_CAPACITY.
typedef char TitleSaveRowCheck[SAVE_LIST_CAPACITY == 6 ? 1 : -1];

// Height of the window in each view, in pixels.
const f32 TITLE_VIEW_HEIGHT[TITLE_VIEW_COUNT] =
{
    TITLE_EXIT_TOP + TITLE_BUTTON_HEIGHT + TITLE_INSET,
    TITLE_BACK_TOP + TITLE_BUTTON_HEIGHT + TITLE_INSET
};

// Opens the window on its main choices, with the Bear chosen.
void
title_init(Title *title)
{
    title->is_open = true;
    title->is_in_game = false;
    title->view = TITLE_VIEW_MAIN;
    // The Bear is chosen to start with, so that New Game is ready at once.
    title->tribe = NATION_TYPE_BEAR;
    title->save_count = 0;
    title->hover_element = INDEX_NONE;
    title->pressed_element = INDEX_NONE;
    title->action = TITLE_ACTION_NONE;
    title->action_index = 0;
}

// Opens the window on the list of saved games.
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

// Computes where the window lies on a screen: centered, as tall as its view.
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

// Computes where an element lies on a screen: in its column of its row, inside the window of its
// view.
MenuRect
title_get_element_rect(const s32 element,
                       const f32 width,
                       const f32 height)
{
    const TitleElementRecord *record = &TITLE_ELEMENT_TABLE[element];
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

// Tests whether an element is in the view shown and has something to show: a saved game's row only
// while there is a game in it.
int
title_element_is_shown(const Title *title,
                       const s32 element)
{
    const TitleElementRecord *record = &TITLE_ELEMENT_TABLE[element];

    return (
        record->view == (u8)title->view &&
        (record->kind != TITLE_ELEMENT_SAVE || record->index < title->save_count)
    );
}

// Tests whether a shown element can be pressed: one that asks for something, and New Game only once
// a tribe is chosen.
int
title_element_is_enabled(const Title *title,
                         const s32 element)
{
    const TitleAction action = (TitleAction)TITLE_ELEMENT_TABLE[element].action;

    return (
        action != TITLE_ACTION_NONE &&
        (action != TITLE_ACTION_NEW_GAME || title->tribe < NATION_TYPE_COUNT)
    );
}

// Finds the element under the pointer that can be pressed. Returns the row of TITLE_ELEMENT_TABLE,
// or INDEX_NONE.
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

// Runs one frame of the window: the mouse works the elements of the view shown, each firing when
// the mouse is released over the element the press began on. Choosing a tribe and going back are
// done here, back to the main choices or, in play, out of the window; what else an element asks for
// is left in action for the application.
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

    title->action = (TitleAction)TITLE_ELEMENT_TABLE[element].action;
    title->action_index = TITLE_ELEMENT_TABLE[element].index;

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

    // The elements have moved under a pointer that has not.
    title->hover_element = title_find_hover_element(title, platform);
}

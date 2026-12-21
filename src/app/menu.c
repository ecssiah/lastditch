// ============================================================================
// File:    src/app/menu.c
// Layer:   app
// Purpose: Implementation of the primary menu declared in app/menu.h.
// ============================================================================

#include "app/menu.h"

// Proportions of the primary menu, in screen pixels unless a name says otherwise.
// Gap around the menu, as a fraction of the screen size.
#define MENU_MARGIN        0.12f
// Width of the menu's frame.
#define MENU_BORDER        6.0f
// Height of the row of tabs.
#define MENU_TAB_HEIGHT    64.0f
// Distance of a page's content from its left edge.
#define MENU_CONTENT_INSET 28.0f
// Distance of a page's first button from its top edge, below its first line.
#define MENU_CONTENT_TOP   84.0f
// Width of a button.
#define MENU_BUTTON_WIDTH  280.0f
// Height of a button.
#define MENU_BUTTON_HEIGHT 60.0f
// Gap between the buttons of a page.
#define MENU_BUTTON_GAP    12.0f
// Gap between the columns of a page.
#define MENU_COLUMN_GAP    28.0f

// The pages of the primary menu. Adding a page is adding a row.
const MenuPageRecord MENU_PAGE_TABLE[MENU_PAGE_COUNT] =
{
    // name     tab text       button
    { "Judge",  "1  Judge",    BUTTON_TYPE_1 },
    { "Rule",   "2  Rule",     BUTTON_TYPE_2 },
    { "Design", "3  Design",   BUTTON_TYPE_3 },
    { "Time",   "4  Time",     BUTTON_TYPE_4 },
    { "System", "5  System",   BUTTON_TYPE_5 }
};

// The buttons of the primary menu. Adding a button is adding a row.
const MenuButtonRecord MENU_BUTTON_TABLE[MENU_BUTTON_COUNT] =
{
    // page             column  slot                    text        action
    { MENU_PAGE_SYSTEM, 0, MENU_BUTTON_SLOT_WHOLE, "Save Game", MENU_ACTION_SAVE_GAME },
    { MENU_PAGE_SYSTEM, 0, MENU_BUTTON_SLOT_WHOLE, "Load Game", MENU_ACTION_SHOW_SAVES },
    { MENU_PAGE_SYSTEM, 0, MENU_BUTTON_SLOT_WHOLE, "Exit",      MENU_ACTION_QUIT },
    { MENU_PAGE_RULE,   0, MENU_BUTTON_SLOT_RULE_FIRST,  "Expansion", MENU_ACTION_FOCUS_EXPANSION },
    { MENU_PAGE_RULE,   0, MENU_BUTTON_SLOT_RULE_SECOND, "Devotion",  MENU_ACTION_FOCUS_DEVOTION },
    { MENU_PAGE_RULE,   0, MENU_BUTTON_SLOT_RULE_THIRD,  "Stability", MENU_ACTION_FOCUS_STABILITY },
    {
        MENU_PAGE_DESIGN, 0, MENU_BUTTON_SLOT_WHOLE, "Judge's Crown",
        MENU_ACTION_DESIGN_JUDGE_CROWN
    },
    {
        MENU_PAGE_DESIGN, 0, MENU_BUTTON_SLOT_WHOLE, "Military Cap",
        MENU_ACTION_DESIGN_MILITARY_CAP
    },
    {
        MENU_PAGE_DESIGN, 0, MENU_BUTTON_SLOT_WHOLE, "Merchant's Cap",
        MENU_ACTION_DESIGN_MERCHANT_CAP
    },
    { MENU_PAGE_DESIGN, 0, MENU_BUTTON_SLOT_WHOLE, "Head Wrap", MENU_ACTION_DESIGN_HEAD_WRAP },
    { MENU_PAGE_DESIGN, 0, MENU_BUTTON_SLOT_WHOLE, "Tribal Insignia", MENU_ACTION_DESIGN_INSIGNIA },
    {
        MENU_PAGE_DESIGN, 0, MENU_BUTTON_SLOT_WHOLE, "Corner Post",
        MENU_ACTION_DESIGN_CORNER_POST
    },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_LEFT,  "-",        MENU_ACTION_TARGET_YEAR_EARLIER },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_RIGHT, "+",        MENU_ACTION_TARGET_YEAR_LATER },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_LEFT,  "-",        MENU_ACTION_TARGET_MONTH_EARLIER },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_RIGHT, "+",        MENU_ACTION_TARGET_MONTH_LATER },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_LEFT,  "-",        MENU_ACTION_TARGET_DAY_EARLIER },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_RIGHT, "+",        MENU_ACTION_TARGET_DAY_LATER },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_LEFT,  "-",        MENU_ACTION_TARGET_HOUR_EARLIER },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_RIGHT, "+",        MENU_ACTION_TARGET_HOUR_LATER },
    { MENU_PAGE_TIME,   0, MENU_BUTTON_SLOT_WHOLE, "Fast Forward", MENU_ACTION_FAST_FORWARD }
};

// Finds the design a button of the Design page opens, or DESIGN_TARGET_COUNT for an action that
// opens none.
DesignTarget
menu_get_design_target(const MenuAction action)
{
    switch (action)
    {
        case MENU_ACTION_DESIGN_JUDGE_CROWN:
            return DESIGN_TARGET_JUDGE_CROWN;

        case MENU_ACTION_DESIGN_MILITARY_CAP:
            return DESIGN_TARGET_MILITARY_CAP;

        case MENU_ACTION_DESIGN_MERCHANT_CAP:
            return DESIGN_TARGET_MERCHANT_CAP;

        case MENU_ACTION_DESIGN_HEAD_WRAP:
            return DESIGN_TARGET_HEAD_WRAP;

        case MENU_ACTION_DESIGN_INSIGNIA:
            return DESIGN_TARGET_INSIGNIA;

        case MENU_ACTION_DESIGN_CORNER_POST:
            return DESIGN_TARGET_CORNER_POST;

        default:
            return DESIGN_TARGET_COUNT;
    }
}

// Finds the focus a button of the Rule page gives, or FOCUS_COUNT for an action that gives none.
FocusType
menu_get_focus(const MenuAction action)
{
    switch (action)
    {
        case MENU_ACTION_FOCUS_EXPANSION:
            return FOCUS_EXPANSION;

        case MENU_ACTION_FOCUS_DEVOTION:
            return FOCUS_DEVOTION;

        case MENU_ACTION_FOCUS_STABILITY:
            return FOCUS_STABILITY;

        default:
            return FOCUS_COUNT;
    }
}

// Finds which field of the fast forward target a button of the Time page moves, and which way. The
// field is FAST_FORWARD_FIELD_COUNT for an action that moves none.
FastForwardField
menu_get_target_change(const MenuAction action,
                       s32 *change)
{
    *change = 0;

    switch (action)
    {
        case MENU_ACTION_TARGET_YEAR_EARLIER:
            *change = -1;
            return FAST_FORWARD_FIELD_YEAR;

        case MENU_ACTION_TARGET_YEAR_LATER:
            *change = 1;
            return FAST_FORWARD_FIELD_YEAR;

        case MENU_ACTION_TARGET_MONTH_EARLIER:
            *change = -1;
            return FAST_FORWARD_FIELD_MONTH;

        case MENU_ACTION_TARGET_MONTH_LATER:
            *change = 1;
            return FAST_FORWARD_FIELD_MONTH;

        case MENU_ACTION_TARGET_DAY_EARLIER:
            *change = -1;
            return FAST_FORWARD_FIELD_DAY;

        case MENU_ACTION_TARGET_DAY_LATER:
            *change = 1;
            return FAST_FORWARD_FIELD_DAY;

        case MENU_ACTION_TARGET_HOUR_EARLIER:
            *change = -1;
            return FAST_FORWARD_FIELD_HOUR;

        case MENU_ACTION_TARGET_HOUR_LATER:
            *change = 1;
            return FAST_FORWARD_FIELD_HOUR;

        default:
            return FAST_FORWARD_FIELD_COUNT;
    }
}

// Closes the menu and selects its first page.
void
menu_init(Menu *menu)
{
    menu->is_open = false;
    menu->page = MENU_PAGE_JUDGE;
    menu->hover_button = INDEX_NONE;
    menu->pressed_button = INDEX_NONE;
    menu->hover_tab = INDEX_NONE;
    menu->action = MENU_ACTION_NONE;
}

// Computes where the parts of the menu lie on a screen.
MenuLayout
menu_get_layout(const f32 width,
                const f32 height)
{
    MenuLayout layout;

    layout.frame.x = width * MENU_MARGIN;
    layout.frame.y = height * MENU_MARGIN;
    layout.frame.width = width - 2.0f * layout.frame.x;
    layout.frame.height = height - 2.0f * layout.frame.y;

    layout.tabs.x = layout.frame.x + MENU_BORDER;
    layout.tabs.y = layout.frame.y + MENU_BORDER;
    layout.tabs.width = layout.frame.width - 2.0f * MENU_BORDER;
    layout.tabs.height = MENU_TAB_HEIGHT;

    layout.page.x = layout.tabs.x;
    layout.page.y = layout.tabs.y + layout.tabs.height;
    layout.page.width = layout.tabs.width;
    layout.page.height = layout.frame.height - 2.0f * MENU_BORDER - layout.tabs.height;

    return layout;
}

// Computes where a page's tab lies on a screen: its share of the row of tabs, the pages' tabs side
// by side in MENU_PAGE_TABLE order.
MenuRect
menu_get_tab_rect(const s32 page,
                  const f32 width,
                  const f32 height)
{
    const MenuLayout layout = menu_get_layout(width, height);
    const f32 tab_width = layout.tabs.width / (f32)MENU_PAGE_COUNT;
    MenuRect rect;

    rect.x = layout.tabs.x + (f32)page * tab_width;
    rect.y = layout.tabs.y;
    rect.width = tab_width;
    rect.height = layout.tabs.height;

    return rect;
}

// Finds the page whose tab is under the pointer and returns its row of MENU_PAGE_TABLE, or
// INDEX_NONE.
static s32
menu_find_hover_tab(const Platform *platform)
{
    for (s32 page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        const MenuRect rect = menu_get_tab_rect(
            page,
            (f32)platform->window_width,
            (f32)platform->window_height
        );

        if (platform->pointer_x >= rect.x && platform->pointer_x < rect.x + rect.width &&
            platform->pointer_y >= rect.y && platform->pointer_y < rect.y + rect.height)
        {
            return page;
        }
    }

    return INDEX_NONE;
}

// Says whether a button of this slot is the last of its row, so that the next button goes on the
// row below.
static int
menu_slot_ends_row(const MenuButtonSlot slot)
{
    return (
        slot == MENU_BUTTON_SLOT_WHOLE ||
        slot == MENU_BUTTON_SLOT_RIGHT ||
        slot == MENU_BUTTON_SLOT_RULE_THIRD
    );
}

// Computes where a button lies on a screen: below the page's first line, after the rows before it
// in the same column of the same page. A button of a pair is a square as tall as a row.
MenuRect
menu_get_button_rect(const s32 button,
                     const f32 width,
                     const f32 height)
{
    const MenuLayout layout = menu_get_layout(width, height);
    s32 position = 0;

    for (s32 row = 0; row < button; ++row)
    {
        position += MENU_BUTTON_TABLE[row].page == MENU_BUTTON_TABLE[button].page &&
            MENU_BUTTON_TABLE[row].column == MENU_BUTTON_TABLE[button].column &&
            menu_slot_ends_row(MENU_BUTTON_TABLE[row].slot);
    }

    MenuRect rect;
    rect.x =
        layout.page.x +
        MENU_CONTENT_INSET +
        (f32)MENU_BUTTON_TABLE[button].column *
        (MENU_BUTTON_WIDTH + MENU_COLUMN_GAP);
    
    rect.y =
        layout.page.y +
        MENU_CONTENT_TOP +
        (f32)position *
        (MENU_BUTTON_HEIGHT + MENU_BUTTON_GAP);
    
    const MenuButtonSlot slot = MENU_BUTTON_TABLE[button].slot;
    const int is_rule_button = (
        slot == MENU_BUTTON_SLOT_RULE_FIRST ||
        slot == MENU_BUTTON_SLOT_RULE_SECOND ||
        slot == MENU_BUTTON_SLOT_RULE_THIRD
    );

    // A half of a row is a square button, as tall as it is wide.
    rect.width = slot == MENU_BUTTON_SLOT_WHOLE ? MENU_BUTTON_WIDTH : MENU_BUTTON_HEIGHT;
    rect.height = MENU_BUTTON_HEIGHT;

    if (slot == MENU_BUTTON_SLOT_RIGHT)
    {
        rect.x += rect.width + MENU_BUTTON_GAP;
    }

    // The buttons of a rule stand side by side after the rule's name.
    if (is_rule_button)
    {
        const f32 index = (f32)(slot - MENU_BUTTON_SLOT_RULE_FIRST);

        rect.width = MENU_RULE_BUTTON_WIDTH;
        rect.x += MENU_RULE_NAME_WIDTH + index * (MENU_RULE_BUTTON_WIDTH + MENU_BUTTON_GAP);
    }

    return rect;
}

// Finds the button of the current page under the pointer and returns its row, or INDEX_NONE.
static s32
menu_find_hover_button(const Menu *menu,
                       const Platform *platform)
{
    for (s32 row = 0; row < MENU_BUTTON_COUNT; ++row)
    {
        if (MENU_BUTTON_TABLE[row].page == menu->page)
        {
            const MenuRect rect = menu_get_button_rect(
                row,
                (f32)platform->window_width,
                (f32)platform->window_height
            );

            if (platform->pointer_x >= rect.x && platform->pointer_x < rect.x + rect.width &&
                platform->pointer_y >= rect.y && platform->pointer_y < rect.y + rect.height)
            {
                return row;
            }
        }
    }

    return INDEX_NONE;
}

// Runs one frame of the menu: BUTTON_TYPE_TAB opens or closes it and, while it is open, a page's
// key or a click on its tab selects that page and the mouse works the buttons of the page. A tab is
// selected as soon as it is pressed. A button fires when the mouse is released over the button the
// press began on, so a press can be abandoned by moving off it.
void
menu_update(Menu *menu,
            const Platform *platform)
{
    menu->action = MENU_ACTION_NONE;

    if (platform_button_is_pressed(platform, BUTTON_TYPE_TAB))
    {
        menu->is_open = !menu->is_open;
    }

    if (!menu->is_open)
    {
        menu->hover_button = INDEX_NONE;
        menu->pressed_button = INDEX_NONE;
        menu->hover_tab = INDEX_NONE;

        return;
    }

    menu->hover_tab = menu_find_hover_tab(platform);

    for (s32 page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        const int is_clicked = (
            page == menu->hover_tab &&
            platform_button_is_pressed(platform, BUTTON_TYPE_MOUSE_1)
        );
        const int is_pressed =
            platform_button_is_pressed(platform, MENU_PAGE_TABLE[page].button);

        if ((is_pressed || is_clicked) && menu->page != (MenuPageType)page)
        {
            menu->page = (MenuPageType)page;
            menu->pressed_button = INDEX_NONE;
        }
    }

    menu->hover_button = menu_find_hover_button(menu, platform);

    if (platform_button_is_pressed(platform, BUTTON_TYPE_MOUSE_1))
    {
        menu->pressed_button = menu->hover_button;
    }

    if (platform_button_is_released(platform, BUTTON_TYPE_MOUSE_1))
    {
        if (menu->pressed_button != INDEX_NONE && menu->pressed_button == menu->hover_button)
        {
            menu->action = MENU_BUTTON_TABLE[menu->pressed_button].action;
        }

        menu->pressed_button = INDEX_NONE;
    }
}

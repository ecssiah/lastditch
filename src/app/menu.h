// ============================================================================
// File:    src/app/menu.h
// Layer:   app
// Purpose: The primary menu: whether it is open, which page it shows, its
//          buttons, its layout and the input that changes them. Drawing it is
//          the job of app/screen.h. The menu never pauses the game: the
//          simulation keeps running whether it is open or closed. The System page
//          saves the game, opens the list of saved games to load one from, and exits.
// ============================================================================

#ifndef APP_MENU_H
#define APP_MENU_H

#include "app/design.h"
#include "app/fast_forward.h"
#include "app/rule.h"
#include "core/table.h"
#include "core/types.h"
#include "platform/platform.h"

// ----------------------------------------------------------------------------
// Enum:    MenuPageType
// Purpose: Key of MENU_PAGE_TABLE: the pages of the primary menu.
// ----------------------------------------------------------------------------
typedef enum MenuPageType
{
    // The judge page.
    MENU_PAGE_JUDGE,
    // The rule page: the rules the judge sets. It reports nothing of the tribe; the
    // judge learns that by observation.
    MENU_PAGE_RULE,
    // The design page: the tribe's designs, each opened in the editor.
    MENU_PAGE_DESIGN,
    // The time page: the date, and fast forwarding to a time ahead.
    MENU_PAGE_TIME,
    // The system page. It is always the final tab: add new pages before it.
    MENU_PAGE_SYSTEM,
    // Number of pages.
    MENU_PAGE_COUNT
} MenuPageType;

// ----------------------------------------------------------------------------
// Record:  MenuPageRecord
// Purpose: Row type of MENU_PAGE_TABLE.
// ----------------------------------------------------------------------------
typedef struct MenuPageRecord
{
    // Name of the page.
    const char *name;
    // Text of the page's tab, with its key.
    const char *tab_text;
    // Button that selects the page while the menu is open.
    ButtonType button;
} MenuPageRecord;

// ----------------------------------------------------------------------------
// Reference: MENU_PAGE_TABLE
// Purpose:   The pages of the primary menu. Adding a page is adding a row.
// Key:       MenuPageType
// Order:     rows in MenuPageType order, which is the order of the tabs
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const MenuPageRecord MENU_PAGE_TABLE[MENU_PAGE_COUNT];

// ----------------------------------------------------------------------------
// Enum:    MenuAction
// Purpose: What a menu button asks the application to do.
// ----------------------------------------------------------------------------
typedef enum MenuAction
{
    // Nothing.
    MENU_ACTION_NONE,
    // Quit the application.
    MENU_ACTION_QUIT,
    // Save the game to its file.
    MENU_ACTION_SAVE_GAME,
    // Open the list of saved games, to load one in place of the game.
    MENU_ACTION_SHOW_SAVES,
    // Give the judge's nation the Expansion focus.
    MENU_ACTION_FOCUS_EXPANSION,
    // Give the judge's nation the Devotion focus.
    MENU_ACTION_FOCUS_DEVOTION,
    // Give the judge's nation the Stability focus.
    MENU_ACTION_FOCUS_STABILITY,
    // Open the editor on the tribe's design of the judge's crown.
    MENU_ACTION_DESIGN_JUDGE_CROWN,
    // Open the editor on the tribe's military cap.
    MENU_ACTION_DESIGN_MILITARY_CAP,
    // Open the editor on the tribe's merchant's cap.
    MENU_ACTION_DESIGN_MERCHANT_CAP,
    // Open the editor on the tribe's head wrap.
    MENU_ACTION_DESIGN_HEAD_WRAP,
    // Open the editor on the tribe's insignia.
    MENU_ACTION_DESIGN_INSIGNIA,
    // Open the editor on the tribe's corner post.
    MENU_ACTION_DESIGN_CORNER_POST,
    // Move the year of the fast forward target back or on by one.
    MENU_ACTION_TARGET_YEAR_EARLIER,
    MENU_ACTION_TARGET_YEAR_LATER,
    // Move the month of the fast forward target back or on by one.
    MENU_ACTION_TARGET_MONTH_EARLIER,
    MENU_ACTION_TARGET_MONTH_LATER,
    // Move the day of the fast forward target back or on by one.
    MENU_ACTION_TARGET_DAY_EARLIER,
    MENU_ACTION_TARGET_DAY_LATER,
    // Move the hour of the fast forward target back or on by one.
    MENU_ACTION_TARGET_HOUR_EARLIER,
    MENU_ACTION_TARGET_HOUR_LATER,
    // Fast forward to the target.
    MENU_ACTION_FAST_FORWARD
} MenuAction;

// ----------------------------------------------------------------------------
// Constants: rule rows
// Purpose:   Proportions of a rule's row on the Rule page, in screen pixels: the
//            rule's name, then its buttons side by side.
// ----------------------------------------------------------------------------
// Width reserved for the name of a rule, at the left of its row.
#define MENU_RULE_NAME_WIDTH   200.0f
// Width of each button of a rule.
#define MENU_RULE_BUTTON_WIDTH 180.0f

// ----------------------------------------------------------------------------
// Constants: menu table sizes
// Purpose:   Row counts of the menu reference tables whose size is not given
//            by an enum.
// ----------------------------------------------------------------------------
// Rows of MENU_BUTTON_TABLE.
#define MENU_BUTTON_COUNT 21

// ----------------------------------------------------------------------------
// Enum:    MenuButtonSlot
// Purpose: How much of its row of a column a button fills: all of it, a square at
//          its start so that a pair shares the row, or one of the three buttons that
//          stand in a row to the right of the name of a rule.
// ----------------------------------------------------------------------------
typedef enum MenuButtonSlot
{
    // The whole row.
    MENU_BUTTON_SLOT_WHOLE,
    // A square at the start of the row.
    MENU_BUTTON_SLOT_LEFT,
    // A square beside the left one.
    MENU_BUTTON_SLOT_RIGHT,
    // The first of three buttons of a rule, after the rule's name.
    MENU_BUTTON_SLOT_RULE_FIRST,
    // The second of the three, beside the first.
    MENU_BUTTON_SLOT_RULE_SECOND,
    // The third of the three, beside the second; the row ends with it.
    MENU_BUTTON_SLOT_RULE_THIRD
} MenuButtonSlot;

// ----------------------------------------------------------------------------
// Record:  MenuButtonRecord
// Purpose: Row type of MENU_BUTTON_TABLE.
// ----------------------------------------------------------------------------
typedef struct MenuButtonRecord
{
    // Page the button is on.
    MenuPageType page;

    // Column of the page the button is stacked in, from the left.
    s32 column;

    // Part of its row the button fills. A right half shares the row of the left half
    // before it in the table, and so do the second and third buttons of a rule with
    // the first.
    MenuButtonSlot slot;

    // Text shown on the button. A lone + or - is drawn as a large sign instead.
    const char *text;

    // What pressing the button does.
    MenuAction action;
} MenuButtonRecord;

// ----------------------------------------------------------------------------
// Reference: MENU_BUTTON_TABLE
// Purpose:   The buttons of the primary menu. Adding a button is adding a row.
// Key:       row number
// Order:     within a page, buttons are stacked downwards in table order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const MenuButtonRecord MENU_BUTTON_TABLE[MENU_BUTTON_COUNT];

// ----------------------------------------------------------------------------
// Value:   MenuRect
// Purpose: A rectangle on the screen, in pixels.
// ----------------------------------------------------------------------------
typedef struct MenuRect
{
    // Left edge.
    f32 x;
    // Top edge.
    f32 y;
    // Width.
    f32 width;
    // Height.
    f32 height;
} MenuRect;

// ----------------------------------------------------------------------------
// Record:  MenuLayout
// Purpose: Where the parts of the menu lie on a screen of a given size, shared
//          by drawing and by testing where the pointer is.
// ----------------------------------------------------------------------------
typedef struct MenuLayout
{
    // Outer edge of the menu.
    MenuRect frame;
    // The row of tabs.
    MenuRect tabs;
    // The current page, below the tabs.
    MenuRect page;
} MenuLayout;

// ----------------------------------------------------------------------------
// State:   Menu
// Purpose: State of the primary menu. The page is kept while the menu is
//          closed, so it reopens where it was left. Opening the menu never
//          pauses the game.
// ----------------------------------------------------------------------------
typedef struct Menu
{
    // True while the menu is shown and holds the player's input.
    int is_open;

    // Page shown while the menu is open.
    MenuPageType page;

    // [FK -> MENU_BUTTON_TABLE row] Button under the pointer, or TABLE_ROW_NONE.
    s32 hover_button;

    // [FK -> MENU_BUTTON_TABLE row] Button the held mouse press began on, or TABLE_ROW_NONE.
    s32 pressed_button;

    // [FK -> MENU_PAGE_TABLE row] Page whose tab is under the pointer, or
    // TABLE_ROW_NONE.
    s32 hover_tab;

    // What a button asked for this frame, for the application to carry out.
    MenuAction action;
} Menu;

// ----------------------------------------------------------------------------
// Function: menu_get_design_target
// Purpose:  Finds the design a button of the Design page opens.
// Params:   action - the button's action
// Returns:  The design's target, or DESIGN_TARGET_COUNT for an action that opens
//           none.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
DesignTarget menu_get_design_target(MenuAction action);

// ----------------------------------------------------------------------------
// Function: menu_get_focus
// Purpose:  Finds the focus a button of the Rule page gives.
// Params:   action - the button's action
// Returns:  The focus, or FOCUS_COUNT for an action that gives none.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
FocusType menu_get_focus(MenuAction action);

// ----------------------------------------------------------------------------
// Function: menu_get_target_change
// Purpose:  Finds which field of the fast forward target a button of the Time page
//           moves, and which way.
// Params:   action - the button's action
//           change - receives 1 for later, -1 for earlier
// Returns:  The field, or FAST_FORWARD_FIELD_COUNT for an action that moves none.
// Reads:    arguments only
// Writes:   change
// ----------------------------------------------------------------------------
FastForwardField menu_get_target_change(MenuAction action,
                                        s32 *change);

// ----------------------------------------------------------------------------
// Function: menu_init
// Purpose:  Closes the menu and selects its first page.
// Params:   menu - menu state to initialise
// Returns:  nothing
// Reads:    nothing
// Writes:   menu
// ----------------------------------------------------------------------------
void menu_init(Menu *menu);

// ----------------------------------------------------------------------------
// Function: menu_update
// Purpose:  Runs one frame of the menu: BUTTON_TYPE_TAB opens or closes it and,
//           while it is open, a page's key or a click on its tab selects that
//           page and the mouse works the buttons of the page. A tab is selected
//           as soon as it is pressed. A button fires when the mouse is
//           released over the button the press began on, so a press can be
//           abandoned by moving off it.
// Params:   menu     - menu state
//           platform - source of button and pointer input
// Returns:  nothing
// Reads:    platform: buttons, pointer position, drawable size;
//           MENU_PAGE_TABLE, MENU_BUTTON_TABLE
// Writes:   menu
// ----------------------------------------------------------------------------
void menu_update(Menu *menu,
                 const Platform *platform);

// ----------------------------------------------------------------------------
// Function: menu_get_layout
// Purpose:  Computes where the parts of the menu lie on a screen.
// Params:   width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  The layout.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
MenuLayout menu_get_layout(f32 width,
                           f32 height);

// ----------------------------------------------------------------------------
// Function: menu_get_tab_rect
// Purpose:  Computes where a page's tab lies on a screen: its share of the row of
//           tabs, the pages' tabs side by side in MENU_PAGE_TABLE order.
// Params:   page   - row of MENU_PAGE_TABLE
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  The tab's rectangle, the whole of its share of the row.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
MenuRect menu_get_tab_rect(s32 page,
                           f32 width,
                           f32 height);

// ----------------------------------------------------------------------------
// Function: menu_get_button_rect
// Purpose:  Computes where a button lies on a screen: below the page's first line,
//           after the rows before it in the same column of the same page. A button of
//           a pair is a square as tall as a row.
// Params:   button - row of MENU_BUTTON_TABLE
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  The button's rectangle.
// Reads:    MENU_BUTTON_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
MenuRect menu_get_button_rect(s32 button,
                              f32 width,
                              f32 height);

#endif

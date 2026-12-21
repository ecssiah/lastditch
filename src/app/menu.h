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
#include "core/types.h"
#include "platform/platform.h"

// Key of MENU_PAGE_TABLE: the pages of the primary menu.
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

// Row type of MENU_PAGE_TABLE.
typedef struct MenuPageRecord
{
    // Name of the page.
    const char *name;
    // Text of the page's tab, with its key.
    const char *tab_text;
    // Button that selects the page while the menu is open.
    ButtonType button;
} MenuPageRecord;

extern const MenuPageRecord MENU_PAGE_TABLE[MENU_PAGE_COUNT];

// What a menu button asks the application to do.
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

// Proportions of a rule's row on the Rule page, in screen pixels: the rule's name, then its buttons
// side by side.
// Width reserved for the name of a rule, at the left of its row.
#define MENU_RULE_NAME_WIDTH   200.0f
// Width of each button of a rule.
#define MENU_RULE_BUTTON_WIDTH 180.0f

// Row counts of the menu reference tables whose size is not given by an enum.
// Rows of MENU_BUTTON_TABLE.
#define MENU_BUTTON_COUNT 21

// How much of its row of a column a button fills: all of it, a square at its start so that a pair
// shares the row, or one of the three buttons that stand in a row to the right of the name of a
// rule.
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

// Row type of MENU_BUTTON_TABLE.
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

extern const MenuButtonRecord MENU_BUTTON_TABLE[MENU_BUTTON_COUNT];

// A rectangle on the screen, in pixels.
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

// Where the parts of the menu lie on a screen of a given size, shared by drawing and by testing
// where the pointer is.
typedef struct MenuLayout
{
    // Outer edge of the menu.
    MenuRect frame;
    // The row of tabs.
    MenuRect tabs;
    // The current page, below the tabs.
    MenuRect page;
} MenuLayout;

// State of the primary menu. The page is kept while the menu is closed, so it reopens where it was
// left. Opening the menu never pauses the game.
typedef struct Menu
{
    // True while the menu is shown and holds the player's input.
    int is_open;

    // Page shown while the menu is open.
    MenuPageType page;

    // [FK -> MENU_BUTTON_TABLE row] Button under the pointer, or INDEX_NONE.
    s32 hover_button;

    // [FK -> MENU_BUTTON_TABLE row] Button the held mouse press began on, or INDEX_NONE.
    s32 pressed_button;

    // [FK -> MENU_PAGE_TABLE row] Page whose tab is under the pointer, or
    // INDEX_NONE.
    s32 hover_tab;

    // What a button asked for this frame, for the application to carry out.
    MenuAction action;
} Menu;

DesignTarget menu_get_design_target(MenuAction action);

FocusType menu_get_focus(MenuAction action);

FastForwardField menu_get_target_change(MenuAction action,
                                        s32 *change);

void menu_init(Menu *menu);

void menu_update(Menu *menu,
                 const Platform *platform);

MenuLayout menu_get_layout(f32 width,
                           f32 height);

MenuRect menu_get_tab_rect(s32 page,
                           f32 width,
                           f32 height);

MenuRect menu_get_button_rect(s32 button,
                              f32 width,
                              f32 height);

#endif

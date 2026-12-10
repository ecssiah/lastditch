// ============================================================================
// File:    src/app/menu.h
// Layer:   app
// Purpose: The primary menu: whether it is open, which page it shows, its
//          buttons, its layout and the input that changes them. Drawing it is
//          the job of app/screen.h. The menu never pauses the game: the
//          simulation keeps running whether it is open or closed.
// ============================================================================

#ifndef APP_MENU_H
#define APP_MENU_H

#include "app/data/design.h"
#include "core/table.h"
#include "core/types.h"
#include "platform/platform.h"

// ----------------------------------------------------------------------------
// Enum:    MenuPageType
// Purpose: Key of MENU_PAGE_TABLE: the pages of the primary menu.
// ----------------------------------------------------------------------------
typedef enum MenuPageType
{
    MENU_PAGE_JUDGE,                // The judge page.
    MENU_PAGE_RULE,                 // The rule page.
    // The design page: the tribe's designs, each opened in the editor.
    MENU_PAGE_DESIGN,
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
    const char *name;               // Name shown on the page's tab.
    const char *tab_text;           // Text of the page's tab, with its key.
    ButtonType button;              // Button that selects the page while the menu is open.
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
    MENU_ACTION_NONE,               // Nothing.
    MENU_ACTION_QUIT,               // Quit the application.
    // Put the judge's nation under Rest.
    MENU_ACTION_RULE_REST,
    // Put the judge's nation under Scavenge.
    MENU_ACTION_RULE_SCAVENGE,
    // Put the judge's nation under Trade.
    MENU_ACTION_RULE_TRADE,
    // Put the judge's nation under Develop.
    MENU_ACTION_RULE_DEVELOP,
    // Let the judge's agents scavenge one floor deeper.
    MENU_ACTION_FLOOR_DEEPER,
    // Keep the judge's agents one floor higher.
    MENU_ACTION_FLOOR_HIGHER,
    // Make one of the judge's military agents unassigned.
    MENU_ACTION_MILITARY_FEWER,
    // Make one of the judge's religious agents unassigned.
    MENU_ACTION_RELIGIOUS_FEWER,
    // Make one of the judge's economic agents unassigned.
    MENU_ACTION_ECONOMIC_FEWER,
    // Make one of the judge's unassigned agents military.
    MENU_ACTION_MILITARY_MORE,
    // Make one of the judge's unassigned agents religious.
    MENU_ACTION_RELIGIOUS_MORE,
    // Make one of the judge's unassigned agents economic.
    MENU_ACTION_ECONOMIC_MORE,
    // Open the editor on the tribe's design of the judge's crown.
    MENU_ACTION_DESIGN_JUDGE_CROWN,
    // Open the editor on the tribe's military cap.
    MENU_ACTION_DESIGN_MILITARY_CAP,
    // Open the editor on the tribe's merchant's cap.
    MENU_ACTION_DESIGN_MERCHANT_CAP,
    // Open the editor on the tribe's head wrap.
    MENU_ACTION_DESIGN_HEAD_WRAP,
    // Open the editor on the tribe's insignia.
    MENU_ACTION_DESIGN_INSIGNIA
} MenuAction;

// ----------------------------------------------------------------------------
// Constants: menu table sizes
// Purpose:   Row counts of the menu reference tables whose size is not given
//            by an enum.
// ----------------------------------------------------------------------------
// Rows of MENU_BUTTON_TABLE.
#define MENU_BUTTON_COUNT 18

// ----------------------------------------------------------------------------
// Enum:    MenuButtonSlot
// Purpose: How much of its row of a column a button fills: all of it, or half of it
//          so that a pair shares the row.
// ----------------------------------------------------------------------------
typedef enum MenuButtonSlot
{
    // The whole row.
    MENU_BUTTON_SLOT_WHOLE,
    // The left half of the row.
    MENU_BUTTON_SLOT_LEFT,
    // The right half of the row.
    MENU_BUTTON_SLOT_RIGHT
} MenuButtonSlot;

// ----------------------------------------------------------------------------
// Record:  MenuButtonRecord
// Purpose: Row type of MENU_BUTTON_TABLE.
// ----------------------------------------------------------------------------
typedef struct MenuButtonRecord
{
    MenuPageType page;              // Page the button is on.
    // Column of the page the button is stacked in, from the left.
    s32 column;
    // Part of its row the button fills. A right half shares the row of the left half
    // before it in the table.
    MenuButtonSlot slot;
    const char *text;               // Text shown on the button.
    MenuAction action;              // What pressing the button does.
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
    f32 x;                          // Left edge.
    f32 y;                          // Top edge.
    f32 width;                      // Width.
    f32 height;                     // Height.
} MenuRect;

// ----------------------------------------------------------------------------
// Record:  MenuLayout
// Purpose: Where the parts of the menu lie on a screen of a given size, shared
//          by drawing and by testing where the pointer is.
// ----------------------------------------------------------------------------
typedef struct MenuLayout
{
    MenuRect frame;                 // Outer edge of the menu.
    MenuRect tabs;                  // The row of tabs.
    MenuRect page;                  // The current page, below the tabs.
} MenuLayout;

// ----------------------------------------------------------------------------
// State:   Menu
// Purpose: State of the primary menu. The page is kept while the menu is
//          closed, so it reopens where it was left. Opening the menu never
//          pauses the game.
// ----------------------------------------------------------------------------
typedef struct Menu
{
    int is_open;                    // True while the menu is shown and holds the player's input.
    MenuPageType page;              // Page shown while the menu is open.
    s32 hover_button;               // [FK -> MENU_BUTTON_TABLE row] Button under the pointer, or TABLE_ROW_NONE.
    s32 pressed_button;             // [FK -> MENU_BUTTON_TABLE row] Button the held mouse press began on, or TABLE_ROW_NONE.
    MenuAction action;              // What a button asked for this frame, for the application to carry out.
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
//           while it is open, a page's button selects that page and the mouse
//           works the buttons of the page. A button fires when the mouse is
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
// Function: menu_get_button_rect
// Purpose:  Computes where a button lies on a screen: below the page's title,
//           after the rows before it in the same column of the same page.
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

// ============================================================================
// File:    src/app/title.h
// Layer:   app
// Purpose: The start of every session: a window over the view of the tower from
//          above, while time stands still, that begins a new game as one of the
//          four tribes, loads a saved one, or exits. The same window lists the
//          saved games when Load Game is pressed on the System page in play. Its
//          elements, their layout and the input that works them are here; drawing
//          it is the job of app/screen.h, and carrying out what it asks is the
//          application's.
// ============================================================================

#ifndef APP_TITLE_H
#define APP_TITLE_H

#include "app/nation.h"
#include "app/menu.h"
#include "app/save.h"
#include "core/types.h"
#include "platform/platform.h"

// ----------------------------------------------------------------------------
// Enum:    TitleView
// Purpose: What the window shows: its main choices, or the saved games to load.
// ----------------------------------------------------------------------------
typedef enum TitleView
{
    // New Game, the four tribes, Load Game and Exit.
    TITLE_VIEW_MAIN,
    // The saved games, and Back.
    TITLE_VIEW_LOAD,
    // Number of views.
    TITLE_VIEW_COUNT
} TitleView;

// ----------------------------------------------------------------------------
// Enum:    TitleAction
// Purpose: What an element of the window asks for.
// ----------------------------------------------------------------------------
typedef enum TitleAction
{
    // Nothing.
    TITLE_ACTION_NONE,
    // Begin a new game as the tribe chosen.
    TITLE_ACTION_NEW_GAME,
    // Choose the tribe of the element's index.
    TITLE_ACTION_CHOOSE_TRIBE,
    // Show the saved games.
    TITLE_ACTION_SHOW_SAVES,
    // Load the saved game of the element's index in the list.
    TITLE_ACTION_LOAD_SAVE,
    // Go back to the main choices.
    TITLE_ACTION_BACK,
    // Leave the application.
    TITLE_ACTION_EXIT
} TitleAction;

// ----------------------------------------------------------------------------
// Enum:    TitleElementKind
// Purpose: How an element of the window is drawn.
// ----------------------------------------------------------------------------
typedef enum TitleElementKind
{
    // A button with its text.
    TITLE_ELEMENT_BUTTON,
    // A tribe's symbol, to choose it.
    TITLE_ELEMENT_SYMBOL,
    // A saved game: its tribe and its date.
    TITLE_ELEMENT_SAVE,
    // A line naming the tribe chosen; it cannot be pressed.
    TITLE_ELEMENT_CAPTION
} TitleElementKind;

// ----------------------------------------------------------------------------
// Constants: title table sizes
// Purpose:   Row counts of the title's reference tables.
// ----------------------------------------------------------------------------
// Rows of TITLE_ELEMENT_TABLE: three buttons, the four tribes and the line naming
// the one chosen in the main view, and a row for each saved game listed and Back.
#define TITLE_ELEMENT_COUNT (3 + NATION_TYPE_COUNT + 1 + SAVE_LIST_CAPACITY + 1)

// ----------------------------------------------------------------------------
// Record:  TitleElementRecord
// Purpose: Row type of TITLE_ELEMENT_TABLE.
// ----------------------------------------------------------------------------
typedef struct TitleElementRecord
{
    // TitleView the element is in.
    u8 view;

    // TitleElementKind of the element.
    u8 kind;

    // Text of a button.
    const char *text;

    // TitleAction pressing it asks for.
    u8 action;

    // The tribe of a symbol, or the row of the save list of a saved game; 0 for a
    // button.
    s32 index;

    // Top edge, down from the top of the window, in pixels.
    f32 top;

    // Height, in pixels.
    f32 height;

    // Which of the columns of its row it is, from the left.
    s32 column;

    // Number of columns its row is split into.
    s32 column_count;
} TitleElementRecord;

// ----------------------------------------------------------------------------
// Reference: TITLE_ELEMENT_TABLE
// Purpose:   The elements of the window. Adding an element is adding a row.
// Key:       row number
// Order:     none; each row places itself
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const TitleElementRecord TITLE_ELEMENT_TABLE[TITLE_ELEMENT_COUNT];

// ----------------------------------------------------------------------------
// Reference: TITLE_VIEW_HEIGHT
// Purpose:   Height of the window in each view, in pixels.
// Key:       TitleView
// Order:     TitleView order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const f32 TITLE_VIEW_HEIGHT[TITLE_VIEW_COUNT];

// ----------------------------------------------------------------------------
// State:   Title
// Purpose: State of the window at the start of a session.
// ----------------------------------------------------------------------------
typedef struct Title
{
    // True while the window is shown: until a game is begun or loaded, or while the
    // saved games are listed in play.
    int is_open;

    // True while it was opened in play, from the System page: it shows only the
    // saved games, and Back closes it, back to the game.
    int is_in_game;

    // TitleView shown.
    TitleView view;

    // Tribe chosen for a new game: the Bear until another is chosen, or
    // NATION_TYPE_COUNT for none.
    NationType tribe;

    // Number of saved games listed, set by the application when it lists them.
    s32 save_count;

    // [FK -> TITLE_ELEMENT_TABLE row] Element under the pointer that can be
    // pressed, or TABLE_ROW_NONE.
    s32 hover_element;

    // [FK -> TITLE_ELEMENT_TABLE row] Element the held mouse press began on, or
    // TABLE_ROW_NONE.
    s32 pressed_element;

    // TitleAction an element asked for this frame, for the application to carry out.
    TitleAction action;

    // Index of the element that asked: the tribe, or the row of the save list.
    s32 action_index;
} Title;

// ----------------------------------------------------------------------------
// Function: title_init
// Purpose:  Opens the window on its main choices, with the Bear chosen.
// Params:   title - title state to initialise
// Returns:  nothing
// Reads:    nothing
// Writes:   title
// ----------------------------------------------------------------------------
void title_init(Title *title);

// ----------------------------------------------------------------------------
// Function: title_show_saves
// Purpose:  Opens the window on the list of saved games.
// Params:   title      - title state
//           save_count - number of saved games listed
//           is_in_game - true when it is opened in play, over the game
// Returns:  nothing
// Reads:    arguments only
// Writes:   title
// ----------------------------------------------------------------------------
void title_show_saves(Title *title,
                      s32 save_count,
                      int is_in_game);

// ----------------------------------------------------------------------------
// Function: title_get_frame
// Purpose:  Computes where the window lies on a screen: centered, as tall as its
//           view.
// Params:   view   - the view shown
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  The window's rectangle.
// Reads:    TITLE_VIEW_HEIGHT
// Writes:   nothing
// ----------------------------------------------------------------------------
MenuRect title_get_frame(TitleView view,
                         f32 width,
                         f32 height);

// ----------------------------------------------------------------------------
// Function: title_get_element_rect
// Purpose:  Computes where an element lies on a screen: in its column of its row,
//           inside the window of its view.
// Params:   element - row of TITLE_ELEMENT_TABLE
//           width   - width of the screen, in pixels
//           height  - height of the screen, in pixels
// Returns:  The element's rectangle.
// Reads:    TITLE_ELEMENT_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
MenuRect title_get_element_rect(s32 element,
                                f32 width,
                                f32 height);

// ----------------------------------------------------------------------------
// Function: title_element_is_shown
// Purpose:  Tests whether an element is in the view shown and has something to
//           show: a saved game's row only while there is a game in it.
// Params:   title   - title state
//           element - row of TITLE_ELEMENT_TABLE
// Returns:  true when it is shown.
// Reads:    title.view, title.save_count, TITLE_ELEMENT_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
int title_element_is_shown(const Title *title,
                           s32 element);

// ----------------------------------------------------------------------------
// Function: title_element_is_enabled
// Purpose:  Tests whether a shown element can be pressed: one that asks for
//           something, and New Game only once a tribe is chosen.
// Params:   title   - title state
//           element - row of TITLE_ELEMENT_TABLE
// Returns:  true when it can be pressed.
// Reads:    title.tribe, TITLE_ELEMENT_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
int title_element_is_enabled(const Title *title,
                             s32 element);

// ----------------------------------------------------------------------------
// Function: title_update
// Purpose:  Runs one frame of the window: the mouse works the elements of the view
//           shown, each firing when the mouse is released over the element the
//           press began on. Choosing a tribe and going back are done here, back to
//           the main choices or, in play, out of the window; what else an element
//           asks for is left in action for the application.
// Params:   title    - title state
//           platform - source of button and pointer input
// Returns:  nothing
// Reads:    platform: buttons, pointer position, window size; TITLE_ELEMENT_TABLE
// Writes:   title
// ----------------------------------------------------------------------------
void title_update(Title *title,
                  const Platform *platform);

#endif

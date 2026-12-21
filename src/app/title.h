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

// What the window shows: its main choices, or the saved games to load.
typedef enum TitleView
{
    // New Game, the four tribes, Load Game and Exit.
    TITLE_VIEW_MAIN,
    // The saved games, and Back.
    TITLE_VIEW_LOAD,
    // Number of views.
    TITLE_VIEW_COUNT
} TitleView;

// What an element of the window asks for.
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

// How an element of the window is drawn.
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

// Row counts of the title's reference tables.
// Rows of TITLE_ELEMENT_TABLE: three buttons, the four tribes and the line naming
// the one chosen in the main view, and a row for each saved game listed and Back.
#define TITLE_ELEMENT_COUNT (3 + NATION_TYPE_COUNT + 1 + SAVE_LIST_CAPACITY + 1)

// Row type of TITLE_ELEMENT_TABLE.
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

extern const TitleElementRecord TITLE_ELEMENT_TABLE[TITLE_ELEMENT_COUNT];

extern const f32 TITLE_VIEW_HEIGHT[TITLE_VIEW_COUNT];

// State of the window at the start of a session.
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
    // pressed, or INDEX_NONE.
    s32 hover_element;

    // [FK -> TITLE_ELEMENT_TABLE row] Element the held mouse press began on, or
    // INDEX_NONE.
    s32 pressed_element;

    // TitleAction an element asked for this frame, for the application to carry out.
    TitleAction action;

    // Index of the element that asked: the tribe, or the row of the save list.
    s32 action_index;
} Title;

void title_init(Title *title);

void title_show_saves(Title *title,
                      s32 save_count,
                      int is_in_game);

MenuRect title_get_frame(TitleView view,
                         f32 width,
                         f32 height);

MenuRect title_get_element_rect(s32 element,
                                f32 width,
                                f32 height);

int title_element_is_shown(const Title *title,
                           s32 element);

int title_element_is_enabled(const Title *title,
                             s32 element);

void title_update(Title *title,
                  const Platform *platform);

#endif

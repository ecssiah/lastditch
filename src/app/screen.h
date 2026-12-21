// ============================================================================
// File:    src/app/screen.h
// Layer:   app
// Purpose: Everything drawn in screen space: the text labels and solid panels
//          of the heads-up display and the primary menu, produced each frame
//          for the renderer.
// ============================================================================

#ifndef APP_SCREEN_H
#define APP_SCREEN_H

#include "app/control.h"
#include "app/debug.h"
#include "app/editor.h"
#include "app/fast_forward.h"
#include "app/menu.h"
#include "app/save.h"
#include "app/title.h"
#include "core/color.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: screen limits
// Purpose:   Fixed capacity of the label table. Labels are rebuilt every
//            frame, so the table never allocates.
// ----------------------------------------------------------------------------
// Most labels on screen at once.
#define SCREEN_LABEL_CAPACITY 56
// Longest label text, with terminator.
#define SCREEN_LABEL_TEXT_CAPACITY 96
// Panels the crosshair takes: a backing and an arm for each of its four arms. In play
// they are the last panels of the frame.
#define SCREEN_CROSSHAIR_PANEL_COUNT 8
// Most panels on screen at once: the design editor has one for each swatch and for
// each band of its color picker.
#define SCREEN_PANEL_CAPACITY 96
// Corners of a panel: top left, top right, bottom right, bottom left.
#define SCREEN_PANEL_CORNER_COUNT 4

// ----------------------------------------------------------------------------
// Table:    ScreenLabelTable
// Purpose:  The text labels to draw this frame.
// Key:      row number
// Order:    the order in which the labels were added
// Lifetime: emptied and refilled by screen_update every frame; read by the
//           renderer in the same frame
// ----------------------------------------------------------------------------
typedef struct ScreenLabelTable
{
    // Number of labels this frame.
    s32 row_count;

    // Label text, null-terminated UTF-8.
    char text[SCREEN_LABEL_CAPACITY][SCREEN_LABEL_TEXT_CAPACITY];

    // Left edge of the label, in screen pixels.
    f32 x[SCREEN_LABEL_CAPACITY];

    // Top edge of the label, in screen pixels.
    f32 y[SCREEN_LABEL_CAPACITY];

    // Non-zero when x is the right edge of the label rather than its left.
    u8 is_right_aligned[SCREEN_LABEL_CAPACITY];

    // Non-zero when the label is drawn in the large font, as the main line of a
    // screen.
    u8 is_large[SCREEN_LABEL_CAPACITY];
} ScreenLabelTable;

// ----------------------------------------------------------------------------
// Table:    ScreenPanelTable
// Purpose:  The solid rectangles to draw this frame, behind all text.
// Key:      row number
// Order:    drawing order: later panels cover earlier ones
// Lifetime: emptied and refilled by screen_update every frame; read by the
//           renderer in the same frame
// ----------------------------------------------------------------------------
typedef struct ScreenPanelTable
{
    // Number of panels this frame.
    s32 row_count;

    // Left edge of the panel, in screen pixels.
    f32 x[SCREEN_PANEL_CAPACITY];

    // Top edge of the panel, in screen pixels.
    f32 y[SCREEN_PANEL_CAPACITY];

    // Width of the panel, in screen pixels.
    f32 width[SCREEN_PANEL_CAPACITY];

    // Height of the panel, in screen pixels.
    f32 height[SCREEN_PANEL_CAPACITY];

    // Color of the panel, with opacity.
    Color color[SCREEN_PANEL_CAPACITY];

    // Color at each corner, top left first and clockwise, blended across the panel;
    // all four are color for a flat panel.
    Color corner[SCREEN_PANEL_CAPACITY][SCREEN_PANEL_CORNER_COUNT];
} ScreenPanelTable;

// ----------------------------------------------------------------------------
// Table:    ScreenSymbolTable
// Purpose:  The tribes' symbols drawn on the screen this frame, one row each, in
//           squares over the panels. The renderer draws each with the symbol's own
//           texture.
// Key:      row number
// Order:    the order they are drawn in
// Lifetime: emptied and refilled by screen_update every frame; fixed arrays, so
//           the table never allocates
// ----------------------------------------------------------------------------
typedef struct ScreenSymbolTable
{
    // Number of symbols this frame.
    s32 row_count;

    // Left edge of the symbol, in screen pixels.
    f32 x[NATION_TYPE_COUNT];

    // Top edge of the symbol, in screen pixels.
    f32 y[NATION_TYPE_COUNT];

    // Width and height of the symbol, in screen pixels.
    f32 size[NATION_TYPE_COUNT];

    // [FK -> NationTypeId] Tribe whose symbol it is.
    NationType nation[NATION_TYPE_COUNT];
} ScreenSymbolTable;

// ----------------------------------------------------------------------------
// Constants: text estimate
// Purpose:   How big text is taken to be when the screen has no way to measure it,
//            as in the tests: generous, so that panels sized by it hold their text.
// ----------------------------------------------------------------------------
// Width of each byte of a label, in screen pixels.
#define SCREEN_TEXT_ESTIMATE_WIDTH 14.0f
// Height of a line of text, in screen pixels.
#define SCREEN_TEXT_ESTIMATE_HEIGHT 34.0f

// ----------------------------------------------------------------------------
// Type:    ScreenMeasureTextFunction
// Purpose: Signature of the function that finds how big a label is drawn.
// Params:  context - what the function was given along with it (the font)
//          text    - the label text
//          width   - receives the width, in screen pixels
//          height  - receives the height of a line, in screen pixels
// ----------------------------------------------------------------------------
typedef void (*ScreenMeasureTextFunction)(const void *context,
                                          const char *text,
                                          f32 *width,
                                          f32 *height);

// ----------------------------------------------------------------------------
// State:   Screen
// Purpose: State of the heads-up display.
// ----------------------------------------------------------------------------
typedef struct Screen
{
    // The labels to draw this frame.
    ScreenLabelTable label;

    // The panels to draw this frame.
    ScreenPanelTable panel;

    // The tribes' symbols to draw this frame.
    ScreenSymbolTable symbol;

    // Finds how big a label is drawn, so that panels fit what they hold; set by the
    // renderer to measure with its font. NULL measures with the text estimate.
    ScreenMeasureTextFunction measure_text;

    // Passed to measure_text.
    const void *measure_context;

    // The world's clock, which the Time page reads the date from; set by the
    // renderer every frame. NULL leaves the date out.
    const Clock *clock;

    // The fast forward target the Time page shows; set by the renderer every frame.
    // NULL leaves the target out.
    const FastForward *fast_forward;

    // The window at the start of a session, which while it is open is all the
    // screen shows; set by the renderer every frame. NULL shows none.
    const Title *title;

    // The saved games the window lists; set by the renderer every frame. NULL lists
    // none.
    const SaveList *saves;
} Screen;

// ----------------------------------------------------------------------------
// Function: screen_measure_text
// Purpose:  Finds how big a label is drawn.
// Params:   screen - screen state
//           text   - the label text
//           width  - receives the width, in screen pixels
//           height - receives the height of a line, in screen pixels
// Returns:  nothing
// Reads:    screen.measure_text, screen.measure_context
// Writes:   width, height
// ----------------------------------------------------------------------------
void screen_measure_text(const Screen *screen,
                         const char *text,
                         f32 *width,
                         f32 *height);

// ----------------------------------------------------------------------------
// Function: screen_update_fast_forward
// Purpose:  Rebuilds the labels for a frame of a fast forward run: its status,
//           alone on the screen, a little left of the middle and centered from top
//           to bottom.
// Params:   screen       - screen state
//           fast_forward - the run
//           clock        - the world's clock
//           width        - width of the screen, in pixels
//           height       - height of the screen, in pixels
// Returns:  nothing
// Reads:    fast_forward, clock
// Writes:   screen.label, screen.panel
// ----------------------------------------------------------------------------
void screen_update_fast_forward(Screen *screen,
                                const FastForward *fast_forward,
                                const Clock *clock,
                                f32 width,
                                f32 height);

// ----------------------------------------------------------------------------
// Function: screen_update
// Purpose:  Rebuilds the labels, panels and symbols for this frame: while the window
//           at the start of a session is open, it alone, with the messages; while
//           the design editor is open, the editor around the design (the design itself is drawn by
//           the renderer); while the menu is
//           open, its panels, tabs and current page; otherwise the dialog, if
//           the judge is in a conversation, and, if the debug text is shown, the
//           camera position and the cell, sector and floor that contain it.
//           In debug mode the command line is shown at the bottom left, unless
//           the menu is open and no command is being typed. The player's messages
//           are always shown, at the bottom right of the screen, newest lowest.
// Params:   screen - screen state
//           control - source of the camera position
//           menu    - state of the primary menu
//           population - source of what the judge knows of its nation, of what
//                        the judge wears and carries, and of the dialog
//           width   - width of the screen, in pixels
//           height  - height of the screen, in pixels
//           debug   - debug mode, for its command line and the info option;
//                     NULL draws nothing of it
//           editor  - the design editor; NULL when there is none
// Returns:  nothing
// Reads:    control.position; menu; MENU_PAGE_TABLE; population.nation_*,
//           population.equipment, population.inventory, population.message,
//           population.dialog; debug; editor; DESIGN_TARGET_TABLE, DESIGN_PALETTE,
//           EDITOR_BUTTON_TABLE
// Writes:   screen.label, screen.panel
// ----------------------------------------------------------------------------
void screen_update(Screen *screen,
                   const Control *control,
                   const Menu *menu,
                   const Population *population,
                   f32 width,
                   f32 height,
                   const Debug *debug,
                   const Editor *editor);

#endif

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

// Fixed capacity of the label table.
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

// The text labels to draw this frame, emptied and refilled by screen_update every frame.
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

// The solid rectangles to draw this frame, behind all text. Later panels cover earlier ones, and
// the table is emptied and refilled by screen_update every frame.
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

// The tribes' symbols drawn on the screen this frame, one row each, in squares over the panels. The
// renderer draws each with the symbol's own texture.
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

// How big text is taken to be when the screen has no way to measure it, as in the tests: generous,
// so that panels sized by it hold their text.
// Width of each byte of a label, in screen pixels.
#define SCREEN_TEXT_ESTIMATE_WIDTH 14.0f
// Height of a line of text, in screen pixels.
#define SCREEN_TEXT_ESTIMATE_HEIGHT 34.0f

// Signature of the function that finds how big a label is drawn.
typedef void (*ScreenMeasureTextFunction)(const void *context,
                                          const char *text,
                                          f32 *width,
                                          f32 *height);

// State of the heads-up display.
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

void screen_measure_text(const Screen *screen,
                         const char *text,
                         f32 *width,
                         f32 *height);

void screen_update_fast_forward(Screen *screen,
                                const FastForward *fast_forward,
                                const Clock *clock,
                                f32 width,
                                f32 height);

void screen_update(Screen *screen,
                   const Control *control,
                   const Menu *menu,
                   const Population *population,
                   f32 width,
                   f32 height,
                   const Debug *debug,
                   const Editor *editor);

#endif

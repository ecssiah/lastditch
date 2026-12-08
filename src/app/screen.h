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
#include "app/menu.h"
#include "core/color.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: screen limits
// Purpose:   Fixed capacity of the label table. Labels are rebuilt every
//            frame, so the table never allocates.
// ----------------------------------------------------------------------------
#define SCREEN_LABEL_CAPACITY 40            // Most labels on screen at once.
#define SCREEN_LABEL_TEXT_CAPACITY 96       // Longest label text, with terminator.
#define SCREEN_PANEL_CAPACITY 24            // Most panels on screen at once.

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
    s32 row_count;                                                      // Number of labels this frame.
    char text[SCREEN_LABEL_CAPACITY][SCREEN_LABEL_TEXT_CAPACITY];       // Label text, null-terminated UTF-8.
    f32 x[SCREEN_LABEL_CAPACITY];                                       // Left edge of the label, in screen pixels.
    f32 y[SCREEN_LABEL_CAPACITY];                                       // Top edge of the label, in screen pixels.
    // Non-zero when x is the right edge of the label rather than its left.
    u8 is_right_aligned[SCREEN_LABEL_CAPACITY];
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
    s32 row_count;                          // Number of panels this frame.
    f32 x[SCREEN_PANEL_CAPACITY];           // Left edge of the panel, in screen pixels.
    f32 y[SCREEN_PANEL_CAPACITY];           // Top edge of the panel, in screen pixels.
    f32 width[SCREEN_PANEL_CAPACITY];       // Width of the panel, in screen pixels.
    f32 height[SCREEN_PANEL_CAPACITY];      // Height of the panel, in screen pixels.
    Color color[SCREEN_PANEL_CAPACITY];     // Color of the panel, with opacity.
} ScreenPanelTable;

// ----------------------------------------------------------------------------
// State:   Screen
// Purpose: State of the heads-up display.
// ----------------------------------------------------------------------------
typedef struct Screen
{
    ScreenLabelTable label;         // The labels to draw this frame.
    ScreenPanelTable panel;         // The panels to draw this frame.
} Screen;

// ----------------------------------------------------------------------------
// Function: screen_update
// Purpose:  Rebuilds the labels and panels for this frame: while the menu is
//           open, its panels, tabs and current page; otherwise, if the debug
//           text is shown, the camera position and the cell, sector and floor
//           that contain it. The player's messages are always shown, at the bottom
//           right of the screen, newest lowest.
// Params:   screen - screen state
//           control - source of the camera position
//           menu    - state of the primary menu
//           population - source of the rule of the judge's nation, and of what
//                        the judge wears and carries
//           width   - width of the screen, in pixels
//           height  - height of the screen, in pixels
//           show_debug_info - whether the debug text is shown
// Returns:  nothing
// Reads:    control.position; menu; MENU_PAGE_TABLE; population.nation_rule,
//           population.equipment, population.inventory, population.message
// Writes:   screen.label, screen.panel
// ----------------------------------------------------------------------------
void screen_update(Screen *screen,
                   const Control *control,
                   const Menu *menu,
                   const Population *population,
                   f32 width,
                   f32 height,
                   int show_debug_info);

#endif

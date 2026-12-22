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

#define SCREEN_LABEL_CAPACITY 96
#define SCREEN_LABEL_TEXT_CAPACITY 96
#define SCREEN_CROSSHAIR_PANEL_COUNT 8
#define SCREEN_PANEL_CAPACITY 96
#define SCREEN_PANEL_CORNER_COUNT 4

typedef struct ScreenLabel
{
    char text[SCREEN_LABEL_TEXT_CAPACITY];
    f32 x;
    f32 y;
    u8 is_right_aligned;
    u8 is_large;
} ScreenLabel;

typedef struct ScreenPanel
{
    f32 x;
    f32 y;
    f32 width;
    f32 height;
    Color color;
    Color corner[SCREEN_PANEL_CORNER_COUNT];
} ScreenPanel;

typedef struct ScreenSymbol
{
    f32 x;
    f32 y;
    f32 size;
    NationType nation;
} ScreenSymbol;

#define SCREEN_TEXT_ESTIMATE_WIDTH 14.0f
#define SCREEN_TEXT_ESTIMATE_HEIGHT 34.0f

typedef void (*ScreenMeasureTextFunction)(const void *context,
                                          const char *text,
                                          f32 *width,
                                          f32 *height);

typedef struct Screen
{
    ScreenLabel label[SCREEN_LABEL_CAPACITY];
    s32 label_count;
    ScreenPanel panel[SCREEN_PANEL_CAPACITY];
    s32 panel_count;
    ScreenSymbol symbol[NATION_TYPE_COUNT];
    s32 symbol_count;
    ScreenMeasureTextFunction measure_text;
    const void *measure_context;
    const Clock *clock;
    const FastForward *fast_forward;
    const Title *title;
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

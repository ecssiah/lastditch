#ifndef APP_TITLE_H
#define APP_TITLE_H

#include "app/nation.h"
#include "app/menu.h"
#include "app/save.h"
#include "core/types.h"
#include "platform/platform.h"

typedef enum TitleView
{
    TITLE_VIEW_MAIN,
    TITLE_VIEW_LOAD,
    TITLE_VIEW_COUNT
} TitleView;

typedef enum TitleAction
{
    TITLE_ACTION_NONE,
    TITLE_ACTION_NEW_GAME,
    TITLE_ACTION_CHOOSE_TRIBE,
    TITLE_ACTION_SHOW_SAVES,
    TITLE_ACTION_LOAD_SAVE,
    TITLE_ACTION_BACK,
    TITLE_ACTION_EXIT
} TitleAction;

typedef enum TitleElementKind
{
    TITLE_ELEMENT_BUTTON,
    TITLE_ELEMENT_SYMBOL,
    TITLE_ELEMENT_SAVE,
    TITLE_ELEMENT_CAPTION
} TitleElementKind;

#define TITLE_ELEMENT_COUNT (3 + NATION_TYPE_COUNT + 1 + SAVE_LIST_CAPACITY + 1)

typedef struct TitleElementRecord
{
    u8 view;
    u8 kind;
    const char *text;
    u8 action;
    s32 index;
    f32 top;
    f32 height;
    s32 column;
    s32 column_count;
} TitleElementRecord;

extern const TitleElementRecord TITLE_ELEMENT_RECORD[TITLE_ELEMENT_COUNT];

extern const f32 TITLE_VIEW_HEIGHT[TITLE_VIEW_COUNT];

typedef struct Title
{
    int is_open;
    int is_in_game;
    TitleView view;
    NationType tribe;
    s32 save_count;
    s32 hover_element;
    s32 pressed_element;
    TitleAction action;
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

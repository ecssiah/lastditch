#ifndef APP_MENU_H
#define APP_MENU_H

#include "app/design.h"
#include "app/fast_forward.h"
#include "app/rule.h"
#include "core/types.h"
#include "platform/platform.h"

typedef enum MenuPageType
{
    MENU_PAGE_JUDGE,
    MENU_PAGE_RULE,
    MENU_PAGE_DESIGN,
    MENU_PAGE_TIME,
    MENU_PAGE_SYSTEM,
    MENU_PAGE_COUNT
} MenuPageType;

typedef struct MenuPageRecord
{
    const char *name;
    const char *tab_text;
    ButtonType button;
} MenuPageRecord;

extern const MenuPageRecord MENU_PAGE_RECORD[MENU_PAGE_COUNT];

typedef enum MenuAction
{
    MENU_ACTION_NONE,
    MENU_ACTION_QUIT,
    MENU_ACTION_SAVE_GAME,
    MENU_ACTION_SHOW_SAVES,
    MENU_ACTION_FOCUS_EXPANSION,
    MENU_ACTION_FOCUS_DEVOTION,
    MENU_ACTION_FOCUS_STABILITY,
    MENU_ACTION_DESIGN_JUDGE_CROWN,
    MENU_ACTION_DESIGN_MILITARY_CAP,
    MENU_ACTION_DESIGN_MERCHANT_CAP,
    MENU_ACTION_DESIGN_HEAD_WRAP,
    MENU_ACTION_DESIGN_INSIGNIA,
    MENU_ACTION_DESIGN_CORNER_POST,
    MENU_ACTION_TARGET_YEAR_EARLIER,
    MENU_ACTION_TARGET_YEAR_LATER,
    MENU_ACTION_TARGET_MONTH_EARLIER,
    MENU_ACTION_TARGET_MONTH_LATER,
    MENU_ACTION_TARGET_DAY_EARLIER,
    MENU_ACTION_TARGET_DAY_LATER,
    MENU_ACTION_TARGET_HOUR_EARLIER,
    MENU_ACTION_TARGET_HOUR_LATER,
    MENU_ACTION_FAST_FORWARD
} MenuAction;

#define MENU_RULE_NAME_WIDTH   200.0f
#define MENU_RULE_BUTTON_WIDTH 180.0f

#define MENU_BUTTON_COUNT 21

typedef enum MenuButtonSlot
{
    MENU_BUTTON_SLOT_WHOLE,
    MENU_BUTTON_SLOT_LEFT,
    MENU_BUTTON_SLOT_RIGHT,
    MENU_BUTTON_SLOT_RULE_FIRST,
    MENU_BUTTON_SLOT_RULE_SECOND,
    MENU_BUTTON_SLOT_RULE_THIRD
} MenuButtonSlot;

typedef struct MenuButtonRecord
{
    MenuPageType page;
    s32 column;
    MenuButtonSlot slot;
    const char *text;
    MenuAction action;
} MenuButtonRecord;

extern const MenuButtonRecord MENU_BUTTON_RECORD[MENU_BUTTON_COUNT];

typedef struct MenuRect
{
    f32 x;
    f32 y;
    f32 width;
    f32 height;
} MenuRect;

typedef struct MenuLayout
{
    MenuRect frame;
    MenuRect tabs;
    MenuRect page;
} MenuLayout;

typedef struct Menu
{
    int is_open;
    MenuPageType page;
    s32 hover_button;
    s32 pressed_button;
    s32 hover_tab;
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

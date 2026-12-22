#include "app/screen.h"

#include <assert.h>
#include <string.h>

#include "app/nation.h"
#include "app/constants.h"
#include "app/admin.h"
#include "app/design.h"
#include "app/life.h"
#include "app/population.h"
#include "app/report.h"
#include "app/trade.h"
#include "app/world.h"

#define SCREEN_MENU_TAB_GAP 3.0f
#define SCREEN_MENU_TEXT_INSET 18.0f
#define SCREEN_MENU_PADDING 28.0f
#define SCREEN_MENU_JUDGE_TOP 84.0f
#define SCREEN_MENU_JUDGE_LINE 28.0f
#define SCREEN_MENU_JUDGE_SECTION_GAP 20.0f
#define SCREEN_MENU_JUDGE_INDENT 20.0f
#define SCREEN_MENU_PAIR_LABEL_GAP 16.0f
#define SCREEN_MENU_SIGN_LENGTH 0.5f
#define SCREEN_MENU_SIGN_THICKNESS 6.0f

#define SCREEN_FAST_FORWARD_WIDTH 760.0f
#define SCREEN_FAST_FORWARD_LINE 40.0f
#define SCREEN_FAST_FORWARD_DATE_LINE 96.0f

#define SCREEN_MESSAGE_MARGIN_X 24.0f
#define SCREEN_MESSAGE_MARGIN_Y 48.0f
#define SCREEN_MESSAGE_LINE 28.0f

#define SCREEN_TEXT_PANEL_MARGIN 16.0f
#define SCREEN_TEXT_PANEL_PADDING 14.0f
#define SCREEN_TEXT_PANEL_LINE_GAP 4.0f
#define SCREEN_DIALOG_WIDTH_MIN 360.0f
#define SCREEN_DIALOG_TOP 0.62f
#define SCREEN_DEBUG_WIDTH_MIN 420.0f
#define SCREEN_REPORT_WIDTH 520.0f
#define SCREEN_REPORT_TOP 116.0f
#define SCREEN_HELP_LINE_CAPACITY 16
#define SCREEN_ADMIN_WIDTH_MIN 900.0f
#define SCREEN_ADMIN_DETAIL_TOP 150.0f
#define SCREEN_ADMIN_LINE_CAPACITY (1 + ADMIN_SUMMARY_LINE_COUNT + ADMIN_VISIBLE_ROWS + 1)

#define SCREEN_CROSSHAIR_ARM 6.0f
#define SCREEN_CROSSHAIR_GAP 3.0f
#define SCREEN_CROSSHAIR_THICKNESS 2.0f
#define SCREEN_CROSSHAIR_OUTLINE 1.0f

#define SCREEN_TITLE_HEADING_HEIGHT 76.0f
#define SCREEN_TITLE_SYMBOL_BORDER 6.0f
#define SCREEN_TITLE_SAVE_TEXT_INSET 9.0f

static const Color SCREEN_COLOR_MENU_FRAME = { 0.03f, 0.04f, 0.05f, 0.96f };
static const Color SCREEN_COLOR_MENU_TAB = { 0.11f, 0.13f, 0.16f, 1.0f };
static const Color SCREEN_COLOR_MENU_TAB_HOVER = { 0.15f, 0.18f, 0.22f, 1.0f };
static const Color SCREEN_COLOR_MENU_PAGE = { 0.20f, 0.24f, 0.29f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON = { 0.30f, 0.36f, 0.43f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON_HOVER = { 0.40f, 0.48f, 0.57f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON_PRESSED = { 0.14f, 0.17f, 0.21f, 1.0f };
static const Color SCREEN_COLOR_MENU_SIGN = { 0.92f, 0.90f, 0.84f, 1.0f };
static const Color SCREEN_COLOR_EDITOR_HIGHLIGHT = { 0.92f, 0.90f, 0.84f, 1.0f };
static const Color SCREEN_COLOR_CROSSHAIR = { 0.92f, 0.90f, 0.84f, 0.60f };
static const Color SCREEN_COLOR_CROSSHAIR_OUTLINE = { 0.03f, 0.04f, 0.05f, 0.30f };

#define SCREEN_EDITOR_PADDING 20.0f
#define SCREEN_EDITOR_LINE 34.0f
#define SCREEN_EDITOR_RING 3.0f
#define SCREEN_EDITOR_TOOL_LABEL_GAP 40.0f

static void
screen_draw_text(Screen *screen,
                 const char *text,
                 const f32 x,
                 const f32 y)
{
    const s32 index = screen->label_count;

    assert(index < SCREEN_LABEL_CAPACITY);

    if (index >= SCREEN_LABEL_CAPACITY)
    {
        return;
    }

    ScreenLabel *label = &screen->label[index];

    SDL_strlcpy(label->text, text, SCREEN_LABEL_TEXT_CAPACITY);

    label->x = x;
    label->y = y;
    label->is_right_aligned = false;
    label->is_large = false;

    screen->label_count = index + 1;
}

static void
screen_draw_large_text(Screen *screen,
                       const char *text,
                       const f32 x,
                       const f32 y)
{
    const s32 index = screen->label_count;

    screen_draw_text(screen, text, x, y);

    if (index < screen->label_count)
    {
        screen->label[index].is_large = true;
    }
}

static void
screen_draw_debug_info(Screen *screen,
                       const Control *control)
{
    char cell_coordinate_text[SCREEN_LABEL_TEXT_CAPACITY] = "Cell - - -";
    char sector_coordinate_text[SCREEN_LABEL_TEXT_CAPACITY] = "Sector - -";
    char floor_text[SCREEN_LABEL_TEXT_CAPACITY] = "Floor -";

    const IVec3 cell_coordinate = world_position_to_cell_coordinate(
        control->position.x,
        control->position.y,
        control->position.z
    );

    const IVec2 sector_coordinate = world_cell_coordinate_to_sector_coordinate(
        cell_coordinate.x,
        cell_coordinate.y
    );

    char position_text[SCREEN_LABEL_TEXT_CAPACITY];
    SDL_snprintf(
        position_text, sizeof(position_text),
        "Position %.1f %.1f %.1f",
        (double)control->position.x, (double)control->position.y, (double)control->position.z
    );

    if (world_cell_coordinate_is_valid(cell_coordinate.x, cell_coordinate.y, cell_coordinate.z))
    {
        SDL_snprintf(
            cell_coordinate_text, sizeof(cell_coordinate_text),
            "Cell %d %d %d",
            (int)cell_coordinate.x, (int)cell_coordinate.y, (int)cell_coordinate.z
        );
    }

    if (world_sector_coordinate_is_valid(sector_coordinate.x, sector_coordinate.y))
    {
        SDL_snprintf(
            sector_coordinate_text, sizeof(sector_coordinate_text),
            "Sector %d %d",
            (int)sector_coordinate.x, (int)sector_coordinate.y
        );
    }

    if (cell_coordinate.z >= 0)
    {
        const s32 floor_number = world_get_floor(cell_coordinate.z);

        if (floor_number < FLOOR_COUNT)
        {
            SDL_snprintf(
                floor_text, sizeof(floor_text),
                floor_number < TOWER_FLOOR_COUNT ? "Floor T-%d" : "Floor R-%d",
                (int)floor_number
            );
        }
    }

    screen_draw_text(screen, position_text, 20.0f, 20.0f);
    screen_draw_text(screen, cell_coordinate_text, 20.0f, 42.0f);
    screen_draw_text(screen, sector_coordinate_text, 20.0f, 64.0f);
    screen_draw_text(screen, floor_text, 20.0f, 86.0f);
}

static void
screen_draw_panel(Screen *screen,
                  const f32 x,
                  const f32 y,
                  const f32 width,
                  const f32 height,
                  const Color color)
{
    const s32 index = screen->panel_count;

    assert(index < SCREEN_PANEL_CAPACITY);

    if (index >= SCREEN_PANEL_CAPACITY)
    {
        return;
    }

    ScreenPanel *panel = &screen->panel[index];

    panel->x = x;
    panel->y = y;
    panel->width = width;
    panel->height = height;
    panel->color = color;

    for (s32 corner = 0; corner < SCREEN_PANEL_CORNER_COUNT; ++corner)
    {
        panel->corner[corner] = color;
    }

    screen->panel_count = index + 1;
}

static void
screen_draw_gradient_panel(Screen *screen,
                           const MenuRect rect,
                           const Color *corner)
{
    const s32 index = screen->panel_count;

    screen_draw_panel(screen, rect.x, rect.y, rect.width, rect.height, corner[0]);

    if (screen->panel_count > index)
    {
        memcpy(screen->panel[index].corner, corner, sizeof(screen->panel[index].corner));
    }
}

void
screen_measure_text(const Screen *screen,
                    const char *text,
                    f32 *width,
                    f32 *height)
{
    if (screen->measure_text != NULL)
    {
        screen->measure_text(screen->measure_context, text, width, height);

        return;
    }

    *width = (f32)SDL_strlen(text) * SCREEN_TEXT_ESTIMATE_WIDTH;
    *height = SCREEN_TEXT_ESTIMATE_HEIGHT;
}

static void
screen_fit_text(const Screen *screen,
                char *text,
                const f32 width,
                const int keeps_end)
{
    f32 text_width = 0.0f;
    f32 text_height = 0.0f;
    size_t length = SDL_strlen(text);

    screen_measure_text(screen, text, &text_width, &text_height);

    while (length > 0 && text_width > width)
    {
        if (keeps_end)
        {
            memmove(text, text + 1, length);
        }
        else
        {
            text[length - 1] = '\0';
        }

        --length;

        screen_measure_text(screen, text, &text_width, &text_height);
    }
}

static void
screen_draw_text_panel(Screen *screen,
                       char line[][SCREEN_LABEL_TEXT_CAPACITY],
                       const s32 line_count,
                       const int *keeps_end,
                       const f32 x,
                       const f32 y,
                       const f32 width_min,
                       const f32 screen_width,
                       const f32 screen_height)
{
    const f32 width_max = screen_width - 2.0f * SCREEN_TEXT_PANEL_MARGIN;
    const f32 text_width_max = width_max - 2.0f * SCREEN_TEXT_PANEL_PADDING;
    f32 panel_width = width_min;
    f32 line_height = 0.0f;

    for (s32 line_index = 0; line_index < line_count; ++line_index)
    {
        f32 text_width = 0.0f;
        f32 text_height = 0.0f;

        screen_fit_text(screen, line[line_index], text_width_max, keeps_end[line_index]);
        screen_measure_text(screen, line[line_index], &text_width, &text_height);

        panel_width = f32_max(panel_width, text_width + 2.0f * SCREEN_TEXT_PANEL_PADDING);
        line_height = f32_max(line_height, text_height);
    }

    panel_width = f32_min(panel_width, width_max);

    const f32 panel_height = 2.0f * SCREEN_TEXT_PANEL_PADDING +
        (f32)line_count * line_height + (f32)(line_count - 1) * SCREEN_TEXT_PANEL_LINE_GAP;
    const f32 panel_x = x < 0.0f ? (screen_width - panel_width) / 2.0f : x;
    const f32 panel_y = y < 0.0f ? screen_height - SCREEN_TEXT_PANEL_MARGIN - panel_height : y;

    screen_draw_panel(screen, panel_x, panel_y, panel_width, panel_height, SCREEN_COLOR_MENU_FRAME);

    for (s32 line_index = 0; line_index < line_count; ++line_index)
    {
        screen_draw_text(
            screen,
            line[line_index],
            panel_x + SCREEN_TEXT_PANEL_PADDING,
            (
                panel_y +
                SCREEN_TEXT_PANEL_PADDING +
                (f32)line_index * (line_height + SCREEN_TEXT_PANEL_LINE_GAP)
            )
        );
    }
}

static void
screen_draw_judge_page(Screen *screen,
                       const MenuLayout *layout,
                       const Population *population)
{
    const Agent *judge = agent_list_find(&population->agents, population->judge_id);
    const f32 x = layout->page.x + SCREEN_MENU_PADDING;
    f32 y = layout->page.y + SCREEN_MENU_JUDGE_TOP;

    assert(judge != NULL);

    screen_draw_text(screen, "Equipment", x, y);
    y += SCREEN_MENU_JUDGE_LINE;

    char text[SCREEN_LABEL_TEXT_CAPACITY];
    for (s32 index = 0; index < EQUIPMENT_SLOT_COUNT; ++index)
    {
        const Item *worn = equipment_get_worn(judge, (EquipmentSlot)index);

        if (worn != NULL && worn->type == ITEM_TYPE_SHIELD)
        {
            SDL_snprintf(
                text,
                sizeof(text),
                "%s: %s (%i%%)",
                EQUIPMENT_SLOT_NAME[index],
                worn->name,
                (int)(worn->amount * 100.0f + 0.5f)
            );
        }
        else
        {
            SDL_snprintf(
                text,
                sizeof(text),
                "%s: %s",
                EQUIPMENT_SLOT_NAME[index],
                worn != NULL ? worn->name : "Empty"
            );
        }

        screen_draw_text(screen, text, x + SCREEN_MENU_JUDGE_INDENT, y);
        y += SCREEN_MENU_JUDGE_LINE;
    }

    y += SCREEN_MENU_JUDGE_SECTION_GAP;

    SDL_snprintf(
        text,
        sizeof(text),
        "Inventory (%i/%i)",
        (int)judge->item_count,
        INVENTORY_CAPACITY
    );

    screen_draw_text(screen, text, x, y);
    y += SCREEN_MENU_JUDGE_LINE;

    for (s32 index = 0; index < INVENTORY_CAPACITY; ++index)
    {
        if (index < judge->item_count)
        {
            const Item *item = &judge->item[index];

            if (item->quantity > 1)
            {
                SDL_snprintf(
                    text,
                    sizeof(text),
                    "%i: %s x%i, amount %.2f, quality %.2f",
                    (int)index + 1,
                    item->name,
                    (int)item->quantity,
                    (double)item->amount,
                    (double)item->quality
                );
            }
            else
            {
                SDL_snprintf(
                    text, sizeof(text), "%i: %s, amount %.2f, quality %.2f",
                    (int)index + 1, item->name, (double)item->amount, (double)item->quality
                );
            }
        }
        else
        {
            SDL_snprintf(text, sizeof(text), "%i: Empty", (int)index + 1);
        }

        screen_draw_text(screen, text, x + SCREEN_MENU_JUDGE_INDENT, y);
        y += SCREEN_MENU_JUDGE_LINE;
    }
}

static void
screen_draw_pair_label(Screen *screen,
                       const MenuAction action,
                       const char *text,
                       const f32 width,
                       const f32 height)
{
    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        if (MENU_BUTTON_RECORD[button].action == action)
        {
            const MenuRect rect = menu_get_button_rect(button, width, height);

            screen_draw_text(
                screen,
                text,
                rect.x + rect.width + SCREEN_MENU_PAIR_LABEL_GAP,
                rect.y + SCREEN_MENU_TEXT_INSET
            );
        }
    }
}

static void
screen_draw_time_page(Screen *screen,
                      const MenuLayout *layout,
                      const f32 width,
                      const f32 height)
{
    char text[SCREEN_LABEL_TEXT_CAPACITY];
    char date[CALENDAR_TEXT_CAPACITY];

    if (screen->clock != NULL)
    {
        calendar_format(clock_get_date(screen->clock), date, sizeof(date));
        SDL_snprintf(text, sizeof(text), "Now: %s", date);
        screen_draw_text(
            screen,
            text,
            layout->page.x + SCREEN_MENU_PADDING,
            layout->page.y + SCREEN_MENU_PADDING
        );
    }

    if (screen->fast_forward == NULL)
    {
        return;
    }

    const CalendarDate target = screen->fast_forward->target;

    SDL_snprintf(text, sizeof(text), "Year %d", (int)target.year);
    screen_draw_pair_label(screen, MENU_ACTION_TARGET_YEAR_LATER, text, width, height);

    screen_draw_pair_label(
        screen,
        MENU_ACTION_TARGET_MONTH_LATER,
        CALENDAR_MONTH_NAME[target.month],
        width,
        height
    );

    SDL_snprintf(
        text,
        sizeof(text),
        "Day %d of %d",
        (int)target.day + 1,
        (int)calendar_get_month_days(target.year, target.month)
    );
    screen_draw_pair_label(screen, MENU_ACTION_TARGET_DAY_LATER, text, width, height);

    SDL_snprintf(text, sizeof(text), "%02d:00", (int)target.hour);
    screen_draw_pair_label(screen, MENU_ACTION_TARGET_HOUR_LATER, text, width, height);
}

static int
screen_draw_sign(Screen *screen,
                 const char *text,
                 const MenuRect rect)
{
    if ((text[0] != '+' && text[0] != '-') || text[1] != '\0')
    {
        return false;
    }

    const f32 length = (
        SCREEN_MENU_SIGN_LENGTH * (rect.width < rect.height ? rect.width : rect.height)
    );
    const f32 center_x = rect.x + 0.5f * rect.width;
    const f32 center_y = rect.y + 0.5f * rect.height;

    screen_draw_panel(
        screen,
        center_x - 0.5f * length, center_y - 0.5f * SCREEN_MENU_SIGN_THICKNESS,
        length, SCREEN_MENU_SIGN_THICKNESS,
        SCREEN_COLOR_MENU_SIGN
    );

    if (text[0] == '+')
    {
        screen_draw_panel(
            screen,
            center_x - 0.5f * SCREEN_MENU_SIGN_THICKNESS, center_y - 0.5f * length,
            SCREEN_MENU_SIGN_THICKNESS, length,
            SCREEN_COLOR_MENU_SIGN
        );
    }

    return true;
}

static void
screen_draw_menu(Screen *screen,
                 const Menu *menu,
                 const Population *population,
                 const f32 width,
                 const f32 height)
{
    const MenuLayout layout = menu_get_layout(width, height);

    screen_draw_panel(
        screen,
        layout.frame.x,
        layout.frame.y,
        layout.frame.width,
        layout.frame.height,
        SCREEN_COLOR_MENU_FRAME
    );
    s32 page;
    screen_draw_panel(
        screen,
        layout.page.x,
        layout.page.y,
        layout.page.width,
        layout.page.height,
        SCREEN_COLOR_MENU_PAGE
    );

    for (page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        const MenuRect tab = menu_get_tab_rect(page, width, height);
        const f32 tab_x = tab.x;
        const int is_current = page == (s32)menu->page;
        const int is_hover = page == menu->hover_tab;

        screen_draw_panel(
            screen,
            tab_x + SCREEN_MENU_TAB_GAP,
            tab.y,
            tab.width - 2.0f * SCREEN_MENU_TAB_GAP,
            tab.height - (is_current ? 0.0f : SCREEN_MENU_TAB_GAP),
            is_current
                ? SCREEN_COLOR_MENU_PAGE
                : (is_hover ? SCREEN_COLOR_MENU_TAB_HOVER : SCREEN_COLOR_MENU_TAB)
        );

        screen_draw_text(
            screen,
            MENU_PAGE_RECORD[page].tab_text,
            tab_x + SCREEN_MENU_PADDING,
            layout.tabs.y + SCREEN_MENU_TEXT_INSET
        );
    }

    if (menu->page == MENU_PAGE_JUDGE)
    {
        screen_draw_judge_page(screen, &layout, population);
    }

    if (menu->page == MENU_PAGE_TIME)
    {
        screen_draw_time_page(screen, &layout, width, height);
    }

    if (menu->page == MENU_PAGE_CULTURE)
    {
        for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
        {
            const MenuAction action = MENU_BUTTON_RECORD[button].action;
            const DesignTarget target = menu_get_design_target(action);

            if (target != DESIGN_TARGET_COUNT)
            {
                screen_draw_pair_label(
                    screen,
                    action,
                    DESIGN_TARGET_RECORD[target].purpose,
                    width,
                    height
                );
            }
        }
    }

    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        if (MENU_BUTTON_RECORD[button].page == menu->page)
        {
            const MenuRect rect = menu_get_button_rect(button, width, height);
            const int is_hover = menu->hover_button == button;
            const int is_pressed = is_hover && menu->pressed_button == button;

            screen_draw_panel(
                screen,
                rect.x,
                rect.y,
                rect.width,
                rect.height,
                is_pressed
                    ? SCREEN_COLOR_MENU_BUTTON_PRESSED
                    : (is_hover ? SCREEN_COLOR_MENU_BUTTON_HOVER : SCREEN_COLOR_MENU_BUTTON)
            );

            if (!screen_draw_sign(screen, MENU_BUTTON_RECORD[button].text, rect))
            {
                screen_draw_text(
                    screen,
                    MENU_BUTTON_RECORD[button].text,
                    rect.x + SCREEN_MENU_PADDING,
                    rect.y + SCREEN_MENU_TEXT_INSET
                );
            }
        }
    }
}

static Color
screen_color_from_bytes(const u8 *color)
{
    return color_make((f32)color[0] / 255.0f, (f32)color[1] / 255.0f, (f32)color[2] / 255.0f, 1.0f);
}

static void
screen_draw_centered_text(Screen *screen,
                          const char *text,
                          const MenuRect rect)
{
    f32 text_width = 0.0f;
    f32 text_height = 0.0f;

    screen_measure_text(screen, text, &text_width, &text_height);

    screen_draw_text(
        screen,
        text,
        rect.x + f32_max(0.0f, (rect.width - text_width) / 2.0f),
        rect.y + f32_max(0.0f, (rect.height - text_height) / 2.0f)
    );
}

static void
screen_format_tribe(char *text,
                    const size_t capacity,
                    const NationType nation)
{
    SDL_strlcpy(text, NATION_TYPE_NAME[nation], capacity);

    if (text[0] != '\0')
    {
        text[0] = (char)SDL_toupper((unsigned char)text[0]);
    }
}

static void
screen_draw_symbol(Screen *screen,
                   const f32 x,
                   const f32 y,
                   const f32 size,
                   const NationType nation)
{
    const s32 index = screen->symbol_count;

    if (index >= NATION_TYPE_COUNT)
    {
        return;
    }

    ScreenSymbol *symbol = &screen->symbol[index];

    symbol->x = x;
    symbol->y = y;
    symbol->size = size;
    symbol->nation = nation;
    screen->symbol_count = index + 1;
}

static void
screen_draw_title(Screen *screen,
                  const Title *title,
                  const SaveList *saves,
                  const f32 width,
                  const f32 height)
{
    const MenuRect frame = title_get_frame(title->view, width, height);
    const s32 save_count = saves != NULL ? saves->count : 0;
    char text[SCREEN_LABEL_TEXT_CAPACITY];
    MenuRect heading = frame;

    heading.height = SCREEN_TITLE_HEADING_HEIGHT;

    screen_draw_panel(screen, frame.x, frame.y, frame.width, frame.height, SCREEN_COLOR_MENU_FRAME);
    screen_draw_centered_text(
        screen,
        title->view == TITLE_VIEW_MAIN ? "Last Ditch" : "Load Game",
        heading
    );

    for (s32 element = 0; element < TITLE_ELEMENT_COUNT; ++element)
    {
        const TitleElementRecord *record = &TITLE_ELEMENT_RECORD[element];

        if (!title_element_is_shown(title, element))
        {
            continue;
        }

        const MenuRect rect = title_get_element_rect(element, width, height);
        const int is_hover = title->hover_element == element;
        const int is_pressed = is_hover && title->pressed_element == element;
        const Color color = (
            !title_element_is_enabled(title, element)
                ? SCREEN_COLOR_MENU_TAB
                : is_pressed
                    ? SCREEN_COLOR_MENU_BUTTON_PRESSED
                    : is_hover
                        ? SCREEN_COLOR_MENU_BUTTON_HOVER
                        : SCREEN_COLOR_MENU_BUTTON
        );

        if (record->kind == TITLE_ELEMENT_CAPTION)
        {
            if (title->tribe < NATION_TYPE_COUNT)
            {
                char tribe[SCREEN_LABEL_TEXT_CAPACITY];

                screen_format_tribe(tribe, sizeof(tribe), title->tribe);
                SDL_snprintf(text, sizeof(text), "The %s tribe", tribe);
            }
            else
            {
                SDL_strlcpy(text, "Choose a tribe", sizeof(text));
            }

            screen_draw_centered_text(screen, text, rect);

            continue;
        }

        if (record->kind == TITLE_ELEMENT_SYMBOL)
        {
            const f32 size = f32_min(rect.width, rect.height);
            const f32 x = rect.x + (rect.width - size) / 2.0f;
            const int is_chosen = (s32)title->tribe == record->index;

            screen_draw_panel(
                screen,
                x,
                rect.y,
                size,
                size,
                is_chosen ? SCREEN_COLOR_EDITOR_HIGHLIGHT : color
            );
            screen_draw_symbol(
                screen, x + SCREEN_TITLE_SYMBOL_BORDER, rect.y + SCREEN_TITLE_SYMBOL_BORDER,
                size - 2.0f * SCREEN_TITLE_SYMBOL_BORDER, (NationType)record->index
            );

            continue;
        }

        screen_draw_panel(screen, rect.x, rect.y, rect.width, rect.height, color);

        if (record->kind == TITLE_ELEMENT_SAVE && saves != NULL)
        {
            char tribe[SCREEN_LABEL_TEXT_CAPACITY];

            screen_format_tribe(
                tribe,
                sizeof(tribe),
                (NationType)saves->save[record->index].nation
            );
            SDL_snprintf(text, sizeof(text), "%s    %s", tribe, saves->save[record->index].date);
            screen_fit_text(screen, text, rect.width - 2.0f * SCREEN_TEXT_PANEL_PADDING, false);
            screen_draw_text(
                screen,
                text,
                rect.x + SCREEN_TEXT_PANEL_PADDING,
                rect.y + SCREEN_TITLE_SAVE_TEXT_INSET
            );

            continue;
        }

        screen_draw_centered_text(screen, record->text, rect);
    }

    for (
        s32 element = 0;
        element < TITLE_ELEMENT_COUNT && title->view == TITLE_VIEW_LOAD && save_count == 0;
        ++element
    )
    {
        if (TITLE_ELEMENT_RECORD[element].kind == TITLE_ELEMENT_SAVE)
        {
            screen_draw_centered_text(
                screen,
                "No saved games",
                title_get_element_rect(element, width, height)
            );
            break;
        }
    }
}

static void
screen_draw_editor(Screen *screen,
                   const Editor *editor,
                   const f32 width,
                   const f32 height)
{
    const EditorLayout layout = editor_get_layout(width, height);
    const DesignTargetRecord *target = &DESIGN_TARGET_RECORD[editor->target];
    const int is_voxel = target->kind == DESIGN_KIND_VOXEL;
    char text[SCREEN_LABEL_TEXT_CAPACITY];

    screen_draw_panel(
        screen,
        layout.header.x,
        layout.header.y,
        layout.header.width,
        layout.header.height,
        SCREEN_COLOR_MENU_FRAME
    );
    screen_draw_panel(
        screen,
        layout.side.x,
        layout.side.y,
        layout.side.width,
        layout.side.height,
        SCREEN_COLOR_MENU_PAGE
    );
    screen_draw_panel(
        screen,
        layout.footer.x,
        layout.footer.y,
        layout.footer.width,
        layout.footer.height,
        SCREEN_COLOR_MENU_FRAME
    );

    if (!is_voxel)
    {
        screen_draw_panel(
            screen,
            layout.work.x,
            layout.work.y,
            layout.work.width,
            layout.work.height,
            SCREEN_COLOR_MENU_TAB
        );
        screen_draw_panel(
            screen,
            layout.canvas.x - SCREEN_EDITOR_RING,
            layout.canvas.y - SCREEN_EDITOR_RING,
            layout.canvas.width + 2.0f * SCREEN_EDITOR_RING,
            layout.canvas.height + 2.0f * SCREEN_EDITOR_RING,
            SCREEN_COLOR_EDITOR_HIGHLIGHT
        );
    }

    {
        char nation_name[SCREEN_LABEL_TEXT_CAPACITY];

        SDL_strlcpy(nation_name, NATION_TYPE_NAME[editor->nation_type], sizeof(nation_name));
        nation_name[0] = (char)SDL_toupper((unsigned char)nation_name[0]);

        SDL_snprintf(
            text, sizeof(text), "%s of the %s tribe%s",
            target->name, nation_name, editor->is_modified ? "  (not saved)" : ""
        );

        screen_draw_text(
            screen,
            text,
            layout.header.x + SCREEN_EDITOR_PADDING,
            layout.header.y + SCREEN_EDITOR_PADDING
        );
        screen_draw_text(
            screen,
            target->purpose,
            layout.header.x + SCREEN_EDITOR_PADDING,
            layout.header.y + SCREEN_EDITOR_PADDING + SCREEN_EDITOR_LINE
        );
    }

    screen_draw_text(
        screen,
        "Color",
        layout.side.x + SCREEN_EDITOR_PADDING,
        layout.side.y + SCREEN_EDITOR_PADDING - 4.0f
    );
    screen_draw_panel(
        screen,
        layout.current_color.x,
        layout.current_color.y,
        layout.current_color.width,
        layout.current_color.height,
        screen_color_from_bytes(editor->color)
    );

    for (s32 swatch = 0; swatch < DESIGN_PALETTE_COUNT; ++swatch)
    {
        const MenuRect rect = editor_get_swatch_rect(swatch, width, height);

        if (swatch == editor->swatch)
        {
            screen_draw_panel(
                screen,
                rect.x - SCREEN_EDITOR_RING, rect.y - SCREEN_EDITOR_RING,
                rect.width + 2.0f * SCREEN_EDITOR_RING, rect.height + 2.0f * SCREEN_EDITOR_RING,
                SCREEN_COLOR_EDITOR_HIGHLIGHT
            );
        }

        screen_draw_panel(
            screen,
            rect.x,
            rect.y,
            rect.width,
            rect.height,
            screen_color_from_bytes(editor->palette[swatch])
        );
    }

    {
        const Color black = color_make(0.0f, 0.0f, 0.0f, 1.0f);
        const Color white = SCREEN_COLOR_EDITOR_HIGHLIGHT;
        const f32 marker = 2.0f * SCREEN_EDITOR_RING;

        screen_draw_panel(
            screen,
            layout.picker.x,
            layout.picker.y,
            layout.picker.width,
            layout.picker.height,
            SCREEN_COLOR_MENU_PAGE
        );
        screen_draw_text(
            screen,
            "Mix",
            layout.picker.x + SCREEN_EDITOR_PADDING,
            layout.picker.y + SCREEN_EDITOR_PADDING - 4.0f
        );

        for (s32 band = 0; band < EDITOR_SHADE_BAND_COUNT; ++band)
        {
            u8 left[3];
            u8 right[3];
            const f32 band_width = layout.shade.width / (f32)EDITOR_SHADE_BAND_COUNT;
            const MenuRect rect =
            {
                layout.shade.x + (f32)band * band_width,
                layout.shade.y,
                band_width,
                layout.shade.height
            };

            editor_hsv_to_rgb(editor->hue, (f32)band / (f32)EDITOR_SHADE_BAND_COUNT, 1.0f, left);
            editor_hsv_to_rgb(
                editor->hue,
                (f32)(band + 1) / (f32)EDITOR_SHADE_BAND_COUNT,
                1.0f,
                right
            );

            const Color corner[SCREEN_PANEL_CORNER_COUNT] =
            {
                screen_color_from_bytes(left),
                screen_color_from_bytes(right),
                black,
                black
            };

            screen_draw_gradient_panel(screen, rect, corner);
        }

        for (s32 band = 0; band < EDITOR_HUE_BAND_COUNT; ++band)
        {
            u8 left[3];
            u8 right[3];
            const f32 band_width = layout.hue.width / (f32)EDITOR_HUE_BAND_COUNT;
            const MenuRect rect =
            {
                layout.hue.x + (f32)band * band_width,
                layout.hue.y,
                band_width,
                layout.hue.height
            };

            editor_hsv_to_rgb((f32)band / (f32)EDITOR_HUE_BAND_COUNT, 1.0f, 1.0f, left);
            editor_hsv_to_rgb((f32)(band + 1) / (f32)EDITOR_HUE_BAND_COUNT, 1.0f, 1.0f, right);

            const Color corner[SCREEN_PANEL_CORNER_COUNT] =
            {
                screen_color_from_bytes(left),
                screen_color_from_bytes(right),
                screen_color_from_bytes(right),
                screen_color_from_bytes(left)
            };

            screen_draw_gradient_panel(screen, rect, corner);
        }

        {
            const f32 shade_x = layout.shade.x + editor->saturation * layout.shade.width;
            const f32 shade_y = layout.shade.y + (1.0f - editor->value) * layout.shade.height;
            const f32 hue_x = layout.hue.x + editor->hue * layout.hue.width;

            screen_draw_panel(
                screen,
                shade_x - 2.0f * marker,
                shade_y - 2.0f * marker,
                4.0f * marker,
                4.0f * marker,
                white
            );
            screen_draw_panel(
                screen,
                shade_x - marker,
                shade_y - marker,
                2.0f * marker,
                2.0f * marker,
                screen_color_from_bytes(editor->color)
            );
            screen_draw_panel(
                screen,
                hue_x - SCREEN_EDITOR_RING / 2.0f,
                layout.hue.y - SCREEN_EDITOR_RING,
                SCREEN_EDITOR_RING,
                layout.hue.height + 2.0f * SCREEN_EDITOR_RING,
                white
            );
        }

        SDL_snprintf(
            text,
            sizeof(text),
            "#%02X%02X%02X",
            (unsigned int)editor->color[0],
            (unsigned int)editor->color[1],
            (unsigned int)editor->color[2]
        );
        screen_draw_text(
            screen,
            text,
            layout.hue.x,
            layout.hue.y + layout.hue.height + SCREEN_EDITOR_PADDING - 4.0f
        );
    }

    int has_tool_label = false;

    for (s32 button = 0; button < EDITOR_BUTTON_COUNT; ++button)
    {
        if (!editor_button_is_shown(editor, button))
        {
            continue;
        }

        const MenuRect rect = editor_get_button_rect(editor, button, width, height);
        const int is_hover = editor->hover_button == button;
        const int is_pressed = (is_hover && editor->pressed_button == button) ||
            EDITOR_BUTTON_RECORD[button].action == editor_get_tool_action(editor->tool);

        if (EDITOR_BUTTON_RECORD[button].place == EDITOR_BUTTON_PLACE_TOOL && !has_tool_label)
        {
            screen_draw_text(screen, "Tool", rect.x, rect.y - SCREEN_EDITOR_TOOL_LABEL_GAP);
            has_tool_label = true;
        }

        screen_draw_panel(
            screen,
            rect.x,
            rect.y,
            rect.width,
            rect.height,
            is_pressed
                ? SCREEN_COLOR_MENU_BUTTON_PRESSED
                : (is_hover ? SCREEN_COLOR_MENU_BUTTON_HOVER : SCREEN_COLOR_MENU_BUTTON)
        );

        screen_draw_centered_text(screen, EDITOR_BUTTON_RECORD[button].text, rect);
    }

    if (is_voxel)
    {
        s32 last_tool_button = 0;

        for (s32 button = 0; button < EDITOR_BUTTON_COUNT; ++button)
        {
            if (
                EDITOR_BUTTON_RECORD[button].place == EDITOR_BUTTON_PLACE_TOOL &&
                editor_button_is_shown(editor, button)
            )
            {
                last_tool_button = button;
            }
        }

        const MenuRect tool = editor_get_button_rect(editor, last_tool_button, width, height);

        SDL_snprintf(text, sizeof(text), "%d voxels", (int)voxel_design_count(&editor->voxel));
        screen_draw_text(screen, text, tool.x, tool.y + tool.height + SCREEN_EDITOR_PADDING);
    }

    {
        const MenuRect info =
        {
            layout.footer.x + SCREEN_EDITOR_PADDING,
            layout.footer.y,
            0.0f,
            layout.footer.height
        };
        f32 text_width = 0.0f;
        f32 text_height = 0.0f;

        if (!is_voxel && editor->has_hover)
        {
            SDL_snprintf(
                text,
                sizeof(text),
                "Pixel %d, %d",
                (int)editor->hover[AXIS_X],
                (int)editor->hover[AXIS_Y]
            );
        }
        else
        {
            text[0] = '\0';
        }

        if (text[0] != '\0')
        {
            screen_measure_text(screen, text, &text_width, &text_height);
            screen_draw_text(
                screen,
                text,
                info.x,
                info.y + f32_max(0.0f, (info.height - text_height) / 2.0f)
            );
        }
    }
}

static void
screen_draw_messages(Screen *screen,
                     const MessageLog *messages,
                     const f32 width,
                     const f32 height)
{
    const f32 scroll = message_log_get_scroll(messages) * SCREEN_MESSAGE_LINE;

    for (s32 i = 0; i < messages->count; ++i)
    {
        const s32 rank = messages->count - 1 - i;
        const s32 label_index = screen->label_count;

        screen_draw_text(
            screen,
            messages->message[i].text,
            width - SCREEN_MESSAGE_MARGIN_X,
            height - SCREEN_MESSAGE_MARGIN_Y - (f32)rank * SCREEN_MESSAGE_LINE + scroll
        );

        screen->label[label_index].is_right_aligned = true;
    }
}

static void
screen_draw_dialog(Screen *screen,
                   const Dialog *dialog,
                   const f32 width,
                   const f32 height)
{
    if (!dialog->is_open)
    {
        return;
    }

    char line[2][SCREEN_LABEL_TEXT_CAPACITY];
    static const int keeps_end[2] = { false, false };

    SDL_strlcpy(line[0], dialog->speaker, SCREEN_LABEL_TEXT_CAPACITY);
    SDL_strlcpy(line[1], dialog->text, SCREEN_LABEL_TEXT_CAPACITY);

    screen_draw_text_panel(
        screen,
        line,
        2,
        keeps_end,
        -1.0f,
        height * SCREEN_DIALOG_TOP,
        SCREEN_DIALOG_WIDTH_MIN,
        width,
        height
    );
}

static void
screen_draw_debug_command_line(Screen *screen,
                               const Debug *debug,
                               const f32 width,
                               const f32 height)
{
    char line[3][SCREEN_LABEL_TEXT_CAPACITY];
    int keeps_end[3] = { false, false, false };
    s32 line_count = 0;

    if (debug->reply[0] != '\0')
    {
        SDL_strlcpy(line[line_count], debug->reply, SCREEN_LABEL_TEXT_CAPACITY);
        ++line_count;
    }

    if (debug->is_typing)
    {
        char hint[SCREEN_LABEL_TEXT_CAPACITY];

        debug_format_hint(debug, hint, sizeof(hint));

        if (hint[0] != '\0')
        {
            SDL_strlcpy(line[line_count], hint, SCREEN_LABEL_TEXT_CAPACITY);
            ++line_count;
        }

        SDL_snprintf(line[line_count], SCREEN_LABEL_TEXT_CAPACITY, "> %s_", debug->command);
        keeps_end[line_count] = true;
    }
    else
    {
        SDL_strlcpy(
            line[line_count],
            "Enter  type a command, help lists them     ~  leave debug mode",
            SCREEN_LABEL_TEXT_CAPACITY
        );
    }

    ++line_count;

    screen_draw_text_panel(
        screen, line, line_count, keeps_end,
        SCREEN_TEXT_PANEL_MARGIN, -1.0f, SCREEN_DEBUG_WIDTH_MIN, width, height
    );
}

static void
screen_draw_debug_help(Screen *screen,
                       const f32 width,
                       const f32 height)
{
    char line[SCREEN_HELP_LINE_CAPACITY][SCREEN_LABEL_TEXT_CAPACITY];
    static const int keeps_end[SCREEN_HELP_LINE_CAPACITY] = { false };
    const s32 line_count = s32_min(debug_get_help_line_count(), SCREEN_HELP_LINE_CAPACITY);

    for (s32 index = 0; index < line_count; ++index)
    {
        debug_format_help_line(index, line[index], SCREEN_LABEL_TEXT_CAPACITY);
    }

    screen_draw_text_panel(
        screen, line, line_count, keeps_end,
        SCREEN_TEXT_PANEL_MARGIN, SCREEN_REPORT_TOP, SCREEN_DEBUG_WIDTH_MIN, width, height
    );
}

static void
screen_draw_report(Screen *screen,
                   const Population *population,
                   const Agent *agent,
                   const f32 top,
                   const f32 width,
                   const f32 height)
{
    Report report;

    report_fill(&report, population, agent);

    const f32 column_x[REPORT_COLUMN_COUNT] =
    {
        SCREEN_TEXT_PANEL_MARGIN,
        f32_max(SCREEN_TEXT_PANEL_MARGIN, width - SCREEN_TEXT_PANEL_MARGIN - SCREEN_REPORT_WIDTH)
    };
    static const int keeps_end[REPORT_LINE_CAPACITY] = { false };

    for (s32 column = 0; column < REPORT_COLUMN_COUNT; ++column)
    {
        screen_draw_text_panel(
            screen,
            report.line[column],
            report.line_count[column],
            keeps_end,
            column_x[column],
            top,
            SCREEN_REPORT_WIDTH,
            width,
            height
        );
    }
}

static void
screen_draw_agent_report(Screen *screen,
                         const Population *population,
                         const Debug *debug,
                         const f32 width,
                         const f32 height)
{
    if (!debug->has_inspected)
    {
        return;
    }

    const Agent *agent = agent_list_find(&population->agents, debug->inspected_id);

    if (agent != NULL)
    {
        screen_draw_report(screen, population, agent, SCREEN_REPORT_TOP, width, height);
    }
}

static void
screen_draw_admin(Screen *screen,
                  const Admin *admin,
                  const Population *population,
                  const f32 width,
                  const f32 height)
{
    static const int keeps_end[SCREEN_ADMIN_LINE_CAPACITY] = { false };
    char line[SCREEN_ADMIN_LINE_CAPACITY][SCREEN_LABEL_TEXT_CAPACITY];
    char summary[ADMIN_SUMMARY_LINE_COUNT][ADMIN_LINE_CAPACITY];
    const s64 now = screen->clock != NULL ? (s64)clock_get_world_seconds(screen->clock) : 0;
    const s32 count = admin_count_page(population, admin->page);
    const Agent *selected = admin_find_row(population, admin->page, admin->row);
    s32 line_count = 0;

    SDL_snprintf(
        line[line_count++],
        SCREEN_LABEL_TEXT_CAPACITY,
        "ADMIN  1-4 tribes  5 raiders  Up/Down  PgUp/PgDn  Enter %s  I leave",
        admin->is_detail ? "list" : "details"
    );

    admin_format_summary(population, admin->page, summary);

    for (s32 index = 0; index < ADMIN_SUMMARY_LINE_COUNT; ++index)
    {
        if (summary[index][0] != '\0')
        {
            SDL_strlcpy(line[line_count++], summary[index], SCREEN_LABEL_TEXT_CAPACITY);
        }
    }

    if (admin->is_detail && selected != NULL)
    {
        screen_draw_text_panel(
            screen, line, line_count, keeps_end,
            SCREEN_TEXT_PANEL_MARGIN, SCREEN_TEXT_PANEL_MARGIN,
            SCREEN_REPORT_WIDTH, width, height
        );
        screen_draw_report(
            screen, population, selected, SCREEN_ADMIN_DETAIL_TOP, width, height
        );

        return;
    }

    const s32 last = s32_min(count, admin->top + ADMIN_VISIBLE_ROWS);

    for (s32 row = admin->top; row < last; ++row)
    {
        const Agent *agent = admin_find_row(population, admin->page, row);
        char text[ADMIN_LINE_CAPACITY];

        admin_format_row(population, agent, now, text, sizeof(text));
        SDL_snprintf(
            line[line_count++],
            SCREEN_LABEL_TEXT_CAPACITY,
            "%s %s",
            row == admin->row ? ">" : " ",
            text
        );
    }

    if (count == 0)
    {
        SDL_strlcpy(line[line_count++], "No one here", SCREEN_LABEL_TEXT_CAPACITY);
    }
    else
    {
        SDL_snprintf(
            line[line_count++],
            SCREEN_LABEL_TEXT_CAPACITY,
            "%d of %d",
            (int)(admin->row + 1),
            (int)count
        );
    }

    screen_draw_text_panel(
        screen, line, line_count, keeps_end,
        SCREEN_TEXT_PANEL_MARGIN, SCREEN_TEXT_PANEL_MARGIN,
        SCREEN_ADMIN_WIDTH_MIN, width, height
    );
}

void
screen_update_fast_forward(Screen *screen,
                           const FastForward *fast_forward,
                           const Clock *clock,
                           const f32 width,
                           const f32 height)
{
    char line[FAST_FORWARD_STATUS_LINE_COUNT][FAST_FORWARD_STATUS_LINE_CAPACITY];

    screen->label_count = 0;
    screen->panel_count = 0;

    fast_forward_format_status(fast_forward, clock, line);

    const f32 x = f32_max(SCREEN_MENU_PADDING, (width - SCREEN_FAST_FORWARD_WIDTH) / 2.0f);
    const f32 block_height = (
        SCREEN_FAST_FORWARD_DATE_LINE +
        (f32)(FAST_FORWARD_STATUS_LINE_COUNT - 1) * SCREEN_FAST_FORWARD_LINE
    );
    const f32 top = (height - block_height) / 2.0f;

    screen_draw_large_text(screen, line[0], x, top);

    for (s32 line_index = 1; line_index < FAST_FORWARD_STATUS_LINE_COUNT; ++line_index)
    {
        screen_draw_text(
            screen,
            line[line_index],
            x,
            top + SCREEN_FAST_FORWARD_DATE_LINE + (f32)(line_index - 1) * SCREEN_FAST_FORWARD_LINE
        );
    }
}

static void
screen_draw_crosshair(Screen *screen,
                      const f32 width,
                      const f32 height)
{
    const f32 center_x = f32_floor(width / 2.0f);
    const f32 center_y = f32_floor(height / 2.0f);
    const f32 half = SCREEN_CROSSHAIR_THICKNESS / 2.0f;
    const f32 reach = SCREEN_CROSSHAIR_GAP + SCREEN_CROSSHAIR_ARM;

    const f32 arm_x[4] = { -reach, SCREEN_CROSSHAIR_GAP, -half, -half };
    const f32 arm_y[4] = { -half, -half, -reach, SCREEN_CROSSHAIR_GAP };
    const f32 arm_width[4] =
    {
        SCREEN_CROSSHAIR_ARM,
        SCREEN_CROSSHAIR_ARM,
        SCREEN_CROSSHAIR_THICKNESS,
        SCREEN_CROSSHAIR_THICKNESS
    };
    const f32 arm_height[4] =
    {
        SCREEN_CROSSHAIR_THICKNESS,
        SCREEN_CROSSHAIR_THICKNESS,
        SCREEN_CROSSHAIR_ARM,
        SCREEN_CROSSHAIR_ARM
    };

    for (s32 pass = 0; pass < 2; ++pass)
    {
        const f32 outline = pass == 0 ? SCREEN_CROSSHAIR_OUTLINE : 0.0f;

        for (s32 arm = 0; arm < 4; ++arm)
        {
            screen_draw_panel(
                screen,
                center_x + arm_x[arm] - outline, center_y + arm_y[arm] - outline,
                arm_width[arm] + 2.0f * outline, arm_height[arm] + 2.0f * outline,
                pass == 0 ? SCREEN_COLOR_CROSSHAIR_OUTLINE : SCREEN_COLOR_CROSSHAIR
            );
        }
    }
}

void
screen_update(Screen *screen,
              const Control *control,
              const Menu *menu,
              const Population *population,
              const f32 width,
              const f32 height,
              const Debug *debug,
              const Editor *editor)
{
    const int is_editing = editor != NULL && editor->is_open;
    const int is_admin = (
        debug != NULL &&
        DEBUG_TOOLS_ENABLED &&
        debug->is_visible &&
        debug->admin.is_open &&
        !menu->is_open &&
        !is_editing
    );

    screen->label_count = 0;
    screen->panel_count = 0;
    screen->symbol_count = 0;

    if (screen->title != NULL && screen->title->is_open)
    {
        screen_draw_title(screen, screen->title, screen->saves, width, height);
        screen_draw_messages(screen, &population->message, width, height);

        return;
    }

    if (is_editing)
    {
        screen_draw_editor(screen, editor, width, height);
    }
    else if (menu->is_open)
    {
        screen_draw_menu(screen, menu, population, width, height);
    }
    else if (is_admin)
    {
        screen_draw_admin(screen, &debug->admin, population, width, height);
    }
    else
    {
        screen_draw_dialog(screen, &population->dialog, width, height);

        if (debug != NULL && debug_option_is_active(debug, DEBUG_OPTION_INFO))
        {
            screen_draw_debug_info(screen, control);

            if (!debug->is_help_open)
            {
                screen_draw_agent_report(screen, population, debug, width, height);
            }
        }

        if (debug != NULL && DEBUG_TOOLS_ENABLED && debug->is_visible && debug->is_help_open)
        {
            screen_draw_debug_help(screen, width, height);
        }
    }

    if (
        debug != NULL &&
        DEBUG_TOOLS_ENABLED &&
        debug->is_visible &&
        !is_admin &&
        ((!menu->is_open && !is_editing) || debug->is_typing)
    )
    {
        screen_draw_debug_command_line(screen, debug, width, height);
    }

    screen_draw_messages(
        screen, &population->message, width,
        is_editing ? editor_get_layout(width, height).footer.y : height
    );

    if (!is_editing && !menu->is_open && !is_admin)
    {
        screen_draw_crosshair(screen, width, height);
    }
}

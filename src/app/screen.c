// ============================================================================
// File:    src/app/screen.c
// Layer:   app
// Purpose: Implementation of the heads-up display declared in app/screen.h.
// ============================================================================

#include "app/screen.h"

#include <assert.h>
#include <string.h>

#include "app/nation.h"
#include "app/constants.h"
#include "app/design.h"
#include "app/population.h"
#include "app/rule.h"
#include "app/trade.h"
#include "app/world.h"

// ----------------------------------------------------------------------------
// Constants: menu text
// Purpose:   Where text sits inside the menu's panels, in screen pixels.
// ----------------------------------------------------------------------------
// Gap around each tab.
#define SCREEN_MENU_TAB_GAP 3.0f
// Distance of text from the top edge of a tab or button.
#define SCREEN_MENU_TEXT_INSET 18.0f
// Distance of text from the left edge of its panel.
#define SCREEN_MENU_PADDING 28.0f
// Distance of the Judge page's first line from the top edge of the page.
#define SCREEN_MENU_JUDGE_TOP 84.0f
// Distance between the lines of the Judge page.
#define SCREEN_MENU_JUDGE_LINE 28.0f
// Extra distance between the sections of the Judge page.
#define SCREEN_MENU_JUDGE_SECTION_GAP 20.0f
// Distance of a section's lines from the left edge of its heading.
#define SCREEN_MENU_JUDGE_INDENT 20.0f
// Distance of a button pair's label from the pair's right edge.
#define SCREEN_MENU_PAIR_LABEL_GAP 16.0f
// Length of each bar of the sign on a + or - button, as a share of the button's edge.
#define SCREEN_MENU_SIGN_LENGTH 0.5f
// Thickness of each bar of the sign on a + or - button, in pixels.
#define SCREEN_MENU_SIGN_THICKNESS 6.0f

// ----------------------------------------------------------------------------
// Constants: fast forward screen
// Purpose:   Where the status of a fast forward run sits, in screen pixels.
// ----------------------------------------------------------------------------
// Width of the column of status lines, which is centered on the screen.
#define SCREEN_FAST_FORWARD_WIDTH 760.0f
// Distance between the status lines.
#define SCREEN_FAST_FORWARD_LINE 40.0f
// Distance from the top of the date, in the large font, to the first line below it.
#define SCREEN_FAST_FORWARD_DATE_LINE 96.0f

// ----------------------------------------------------------------------------
// Constants: messages
// Purpose:   Where the player's messages sit, in screen pixels.
// ----------------------------------------------------------------------------
// Distance of the messages from the right edge of the screen.
#define SCREEN_MESSAGE_MARGIN_X 24.0f
// Distance of the newest message's top edge from the bottom edge of the screen.
#define SCREEN_MESSAGE_MARGIN_Y 48.0f
// Distance between the lines of the messages.
#define SCREEN_MESSAGE_LINE 28.0f

// ----------------------------------------------------------------------------
// Constants: text panels
// Purpose:   How the dialog and debug mode's command line sit around their text, in
//            screen pixels unless a name says otherwise. Both panels are sized from
//            the measured text, so that the text always lies inside them.
// ----------------------------------------------------------------------------
// Gap between a text panel and the edges of the screen.
#define SCREEN_TEXT_PANEL_MARGIN 16.0f
// Gap between a text panel's edges and the text inside it.
#define SCREEN_TEXT_PANEL_PADDING 14.0f
// Gap between two lines of a text panel.
#define SCREEN_TEXT_PANEL_LINE_GAP 4.0f
// Narrowest the dialog's panel gets.
#define SCREEN_DIALOG_WIDTH_MIN 360.0f
// Top edge of the dialog's panel, as a fraction of the screen height.
#define SCREEN_DIALOG_TOP 0.62f
// Narrowest the command line's panel gets.
#define SCREEN_DEBUG_WIDTH_MIN 420.0f

// ----------------------------------------------------------------------------
// Constants: crosshair
// Purpose:   The size of the crosshair at the middle of the screen, in screen
//            pixels: four short arms about an open center, each on a slightly
//            larger, darker backing so that it shows against sky and wall alike.
//            SCREEN_CROSSHAIR_PANEL_COUNT, in src/app/screen.h, is how many panels
//            it takes.
// ----------------------------------------------------------------------------
// Length of each arm.
#define SCREEN_CROSSHAIR_ARM 6.0f
// Gap between the middle of the screen and the start of each arm.
#define SCREEN_CROSSHAIR_GAP 3.0f
// Thickness of each arm.
#define SCREEN_CROSSHAIR_THICKNESS 2.0f
// How far the backing reaches past an arm on every side.
#define SCREEN_CROSSHAIR_OUTLINE 1.0f

// ----------------------------------------------------------------------------
// Constants: title window
// Purpose:   How the window at the start of a session is drawn, in screen pixels.
//            Where its elements lie is app/title.h's.
// ----------------------------------------------------------------------------
// Height of the band at the top of the window its heading is centered in.
#define SCREEN_TITLE_HEADING_HEIGHT 76.0f
// Width of the square's edge left showing about a tribe's symbol.
#define SCREEN_TITLE_SYMBOL_BORDER 6.0f
// Distance of a saved game's text from the top of its row.
#define SCREEN_TITLE_SAVE_TEXT_INSET 9.0f

// ----------------------------------------------------------------------------
// Reference: menu colors
// Purpose:   Colors of the primary menu's panels.
// Key:       name
// Order:     none
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const Color SCREEN_COLOR_MENU_FRAME = { 0.03f, 0.04f, 0.05f, 0.96f };
static const Color SCREEN_COLOR_MENU_TAB = { 0.11f, 0.13f, 0.16f, 1.0f };
// A tab other than the current page's, under the pointer.
static const Color SCREEN_COLOR_MENU_TAB_HOVER = { 0.15f, 0.18f, 0.22f, 1.0f };
static const Color SCREEN_COLOR_MENU_PAGE = { 0.20f, 0.24f, 0.29f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON = { 0.30f, 0.36f, 0.43f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON_HOVER = { 0.40f, 0.48f, 0.57f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON_PRESSED = { 0.14f, 0.17f, 0.21f, 1.0f };
// The sign on a + or - button.
static const Color SCREEN_COLOR_MENU_SIGN = { 0.92f, 0.90f, 0.84f, 1.0f };
// The ring around the swatch of the color in hand, and the edge of the canvas.
static const Color SCREEN_COLOR_EDITOR_HIGHLIGHT = { 0.92f, 0.90f, 0.84f, 1.0f };
// The arms of the crosshair, light and half seen through.
static const Color SCREEN_COLOR_CROSSHAIR = { 0.92f, 0.90f, 0.84f, 0.60f };
// The backing of the crosshair's arms.
static const Color SCREEN_COLOR_CROSSHAIR_OUTLINE = { 0.03f, 0.04f, 0.05f, 0.30f };

// ----------------------------------------------------------------------------
// Constants: design text
// Purpose:   Where the text of the Design page and the editor sits, in screen
//            pixels.
// ----------------------------------------------------------------------------
// Distance of the editor's text from the edges of its bands.
#define SCREEN_EDITOR_PADDING 20.0f
// Distance between the lines of the editor's header.
#define SCREEN_EDITOR_LINE 34.0f
// Width of the ring around the swatch of the color in hand.
#define SCREEN_EDITOR_RING 3.0f
// Distance of the label of the tools above the first tool.
#define SCREEN_EDITOR_TOOL_LABEL_GAP 40.0f

// ----------------------------------------------------------------------------
// Function: screen_draw_text
// Purpose:  Appends a label to the label table.
// Params:   screen - screen state
//           text   - label text; truncated to fit SCREEN_LABEL_TEXT_CAPACITY
//           x      - left edge of the label, in screen pixels
//           y      - top edge of the label, in screen pixels
// Returns:  nothing
// Reads:    text
// Writes:   screen.label
// Notes:    A label beyond SCREEN_LABEL_CAPACITY is dropped.
// ----------------------------------------------------------------------------
static void
screen_draw_text(Screen *screen,
                 const char *text,
                 const f32 x,
                 const f32 y)
{
    ScreenLabelTable *label = &screen->label;
    const s32 row = label->row_count;

    assert(row < SCREEN_LABEL_CAPACITY);

    if (row >= SCREEN_LABEL_CAPACITY)
    {
        return;
    }

    SDL_strlcpy(label->text[row], text, SCREEN_LABEL_TEXT_CAPACITY);

    label->x[row] = x;
    label->y[row] = y;
    label->is_right_aligned[row] = false;
    label->is_large[row] = false;

    label->row_count = row + 1;
}

// ----------------------------------------------------------------------------
// Function: screen_draw_large_text
// Purpose:  Appends a label drawn in the large font, the main line of a screen.
// Params:   screen - screen state
//           text   - label text; truncated to fit SCREEN_LABEL_TEXT_CAPACITY
//           x      - left edge of the label, in screen pixels
//           y      - top edge of the label, in screen pixels
// Returns:  nothing
// Reads:    text
// Writes:   screen.label
// Notes:    A label beyond SCREEN_LABEL_CAPACITY is dropped.
// ----------------------------------------------------------------------------
static void
screen_draw_large_text(Screen *screen,
                       const char *text,
                       const f32 x,
                       const f32 y)
{
    const s32 row = screen->label.row_count;

    screen_draw_text(screen, text, x, y);

    if (row < screen->label.row_count)
    {
        screen->label.is_large[row] = true;
    }
}

// ----------------------------------------------------------------------------
// Function: screen_draw_debug_info
// Purpose:  Adds the labels that report where the camera is.
// Params:   screen  - screen state
//           control - source of the camera position
// Returns:  nothing
// Reads:    control.position
// Writes:   screen.label
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: screen_draw_panel
// Purpose:  Appends a panel to the panel table.
// Params:   screen - screen state
//           x      - left edge of the panel, in screen pixels
//           y      - top edge of the panel, in screen pixels
//           width  - width of the panel, in screen pixels
//           height - height of the panel, in screen pixels
//           color  - color of the panel, with opacity
// Returns:  nothing
// Reads:    arguments only
// Writes:   screen.panel
// Notes:    A panel beyond SCREEN_PANEL_CAPACITY is dropped.
// ----------------------------------------------------------------------------
static void
screen_draw_panel(Screen *screen,
                  const f32 x,
                  const f32 y,
                  const f32 width,
                  const f32 height,
                  const Color color)
{
    ScreenPanelTable *panel = &screen->panel;
    const s32 row = panel->row_count;

    assert(row < SCREEN_PANEL_CAPACITY);

    if (row >= SCREEN_PANEL_CAPACITY)
    {
        return;
    }

    panel->x[row] = x;
    panel->y[row] = y;
    panel->width[row] = width;
    panel->height[row] = height;
    panel->color[row] = color;

    for (s32 corner = 0; corner < SCREEN_PANEL_CORNER_COUNT; ++corner)
    {
        panel->corner[row][corner] = color;
    }

    panel->row_count = row + 1;
}

// ----------------------------------------------------------------------------
// Function: screen_draw_gradient_panel
// Purpose:  Appends a panel whose color blends between its corners.
// Params:   screen - screen state
//           rect   - where the panel lies
//           corner - color at each corner: top left, top right, bottom right,
//                    bottom left
// Returns:  nothing
// Reads:    arguments only
// Writes:   screen.panel
// Notes:    A panel beyond SCREEN_PANEL_CAPACITY is dropped.
// ----------------------------------------------------------------------------
static void
screen_draw_gradient_panel(Screen *screen,
                           const MenuRect rect,
                           const Color *corner)
{
    const s32 row = screen->panel.row_count;

    screen_draw_panel(screen, rect.x, rect.y, rect.width, rect.height, corner[0]);

    if (screen->panel.row_count > row)
    {
        memcpy(screen->panel.corner[row], corner, sizeof(screen->panel.corner[row]));
    }
}

// Documented in src/app/screen.h.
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

// ----------------------------------------------------------------------------
// Function: screen_fit_text
// Purpose:  Shortens a text, a byte at a time, until it is drawn no wider than a
//           width: from its start, so that the end stays, or from its end.
// Params:   screen    - screen state, for measuring
//           text      - the text; shortened in place
//           width     - widest the text may be drawn, in screen pixels
//           keeps_end - true to drop bytes from the start
// Returns:  nothing
// Reads:    text
// Writes:   text
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: screen_draw_text_panel
// Purpose:  Adds a panel with lines of text stacked in it, sized to hold them: as
//           wide as the widest line, within the bounds given, and as tall as the
//           lines. Lines too wide for the widest panel are shortened to fit.
// Params:   screen     - screen state
//           line       - the lines, top first; shortened in place to fit
//           line_count - number of lines
//           keeps_end  - for each line, true to shorten it from its start
//           x          - left edge of the panel, in screen pixels, or below zero
//                        to center the panel across the screen
//           y          - top edge of the panel, or below zero to put its bottom
//                        edge SCREEN_TEXT_PANEL_MARGIN above the bottom of the screen
//           width_min  - narrowest the panel may be
//           screen_width  - width of the screen, in pixels
//           screen_height - height of the screen, in pixels
// Returns:  nothing
// Reads:    the lines
// Writes:   screen.label, screen.panel, the lines
// ----------------------------------------------------------------------------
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

    for (s32 row = 0; row < line_count; ++row)
    {
        f32 text_width = 0.0f;
        f32 text_height = 0.0f;

        screen_fit_text(screen, line[row], text_width_max, keeps_end[row]);
        screen_measure_text(screen, line[row], &text_width, &text_height);

        panel_width = f32_max(panel_width, text_width + 2.0f * SCREEN_TEXT_PANEL_PADDING);
        line_height = f32_max(line_height, text_height);
    }

    panel_width = f32_min(panel_width, width_max);

    const f32 panel_height = 2.0f * SCREEN_TEXT_PANEL_PADDING +
        (f32)line_count * line_height + (f32)(line_count - 1) * SCREEN_TEXT_PANEL_LINE_GAP;
    const f32 panel_x = x < 0.0f ? (screen_width - panel_width) / 2.0f : x;
    const f32 panel_y = y < 0.0f ? screen_height - SCREEN_TEXT_PANEL_MARGIN - panel_height : y;

    screen_draw_panel(screen, panel_x, panel_y, panel_width, panel_height, SCREEN_COLOR_MENU_FRAME);

    for (s32 row = 0; row < line_count; ++row)
    {
        screen_draw_text(
            screen,
            line[row],
            panel_x + SCREEN_TEXT_PANEL_PADDING,
            (
                panel_y +
                SCREEN_TEXT_PANEL_PADDING +
                (f32)row * (line_height + SCREEN_TEXT_PANEL_LINE_GAP)
            )
        );
    }
}

// ----------------------------------------------------------------------------
// Function: screen_draw_judge_page
// Purpose:  Adds what the player's judge wears, slot by slot, its shield with the
//           charge it has left, and what it carries, entry by entry, showing the
//           empty ones.
// Params:   screen     - screen state
//           layout     - where the page lies
//           population - source of the judge's equipment and inventory
// Returns:  nothing
// Reads:    population.judge_id, population.equipment, population.inventory,
//           EQUIPMENT_SLOT_NAME
// Writes:   screen.label
// ----------------------------------------------------------------------------
static void
screen_draw_judge_page(Screen *screen,
                       const MenuLayout *layout,
                       const Population *population)
{
    const InventoryTable *inventory = &population->inventory;
    const EquipmentTable *equipment = &population->equipment;
    const s32 inventory_row = inventory_table_find_row(inventory, population->judge_id);
    const s32 equipment_row = equipment_table_find_row(equipment, population->judge_id);
    const f32 x = layout->page.x + SCREEN_MENU_PADDING;
    f32 y = layout->page.y + SCREEN_MENU_JUDGE_TOP;

    assert(inventory_row != TABLE_ROW_NONE && equipment_row != TABLE_ROW_NONE);

    screen_draw_text(screen, "Equipment", x, y);
    y += SCREEN_MENU_JUDGE_LINE;

    char text[SCREEN_LABEL_TEXT_CAPACITY];
    for (s32 index = 0; index < EQUIPMENT_SLOT_COUNT; ++index)
    {
        const Item *worn = equipment_table_get_worn(equipment, equipment_row, (EquipmentSlot)index);

        // A shield shows the charge it has left, as its wearer can feel.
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
        (int)inventory->item_count[inventory_row],
        INVENTORY_CAPACITY
    );

    screen_draw_text(screen, text, x, y);
    y += SCREEN_MENU_JUDGE_LINE;

    for (s32 index = 0; index < INVENTORY_CAPACITY; ++index)
    {
        if (index < inventory->item_count[inventory_row])
        {
            const Item *item = &inventory->item[inventory_row * INVENTORY_CAPACITY + index];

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

// ----------------------------------------------------------------------------
// Function: screen_draw_pair_label
// Purpose:  Adds a label to the right of a pair of buttons, on its row.
// Params:   screen - screen state
//           action - action of the pair's right button
//           text   - the label
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    MENU_BUTTON_TABLE
// Writes:   screen.label
// ----------------------------------------------------------------------------
static void
screen_draw_pair_label(Screen *screen,
                       const MenuAction action,
                       const char *text,
                       const f32 width,
                       const f32 height)
{
    for (s32 row = 0; row < MENU_BUTTON_COUNT; ++row)
    {
        if (MENU_BUTTON_TABLE[row].action == action)
        {
            const MenuRect rect = menu_get_button_rect(row, width, height);

            screen_draw_text(
                screen,
                text,
                rect.x + rect.width + SCREEN_MENU_PAIR_LABEL_GAP,
                rect.y + SCREEN_MENU_TEXT_INSET
            );
        }
    }
}

// ----------------------------------------------------------------------------
// Function: screen_draw_time_page
// Purpose:  Adds the Time page: the date now, and each field of the fast forward
//           target beside the buttons that move it.
// Params:   screen - screen state
//           layout - where the page lies
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    screen.clock, screen.fast_forward, CALENDAR_MONTH_NAME
// Writes:   screen.label
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: screen_draw_sign
// Purpose:  Draws the sign of a button whose text is a lone + or -, as bars in its
//           middle: one across for -, and one down as well for +.
// Params:   screen - screen state
//           text   - text of the button
//           rect   - where the button lies
// Returns:  true when the text was a sign and was drawn, false when it is to be
//           written out instead.
// Reads:    nothing
// Writes:   screen.panel
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: screen_draw_menu
// Purpose:  Adds the primary menu: a frame centered on the screen, a row of
//           tabs with the current page's tab highlighted and joined to the page
//           below it, the page itself and its buttons. The page's name is on its
//           tab alone. A + or - button shows a large sign.
// Params:   screen - screen state
//           menu   - state of the primary menu
//           population - source of what the judge knows of its nation, and of
//                        what the judge wears and carries
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    menu, MENU_PAGE_TABLE, MENU_BUTTON_TABLE, the judge's nation's
//           population.nation_* columns, population.equipment, population.inventory
// Writes:   screen.label, screen.panel
// ----------------------------------------------------------------------------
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
            MENU_PAGE_TABLE[page].tab_text,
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

    if (menu->page == MENU_PAGE_DESIGN)
    {
        for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
        {
            const MenuAction action = MENU_BUTTON_TABLE[button].action;
            const DesignTarget target = menu_get_design_target(action);

            if (target != DESIGN_TARGET_COUNT)
            {
                screen_draw_pair_label(
                    screen,
                    action,
                    DESIGN_TARGET_TABLE[target].purpose,
                    width,
                    height
                );
            }
        }
    }

    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        if (MENU_BUTTON_TABLE[button].page == menu->page)
        {
            const MenuRect rect = menu_get_button_rect(button, width, height);
            const int is_hover = menu->hover_button == button;
            const FocusType focus = menu_get_focus(MENU_BUTTON_TABLE[button].action);

            // The focus the judge's nation has stays lit, as a pressed button.
            const int is_current_focus = (
                focus != FOCUS_COUNT &&
                population->judge_id != TABLE_KEY_NONE &&
                population->nation_focus[rule_get_judge_nation(population)] == (u8)focus
            );
            const int is_pressed = (is_hover && menu->pressed_button == button) || is_current_focus;

            // The name of the rule stands to the left of its first button.
            if (focus == FOCUS_EXPANSION)
            {
                screen_draw_text(
                    screen,
                    "Set Focus",
                    rect.x - MENU_RULE_NAME_WIDTH,
                    rect.y + SCREEN_MENU_TEXT_INSET
                );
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

            if (!screen_draw_sign(screen, MENU_BUTTON_TABLE[button].text, rect))
            {
                screen_draw_text(
                    screen,
                    MENU_BUTTON_TABLE[button].text,
                    rect.x + SCREEN_MENU_PADDING,
                    rect.y + SCREEN_MENU_TEXT_INSET
                );
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Function: screen_color_from_bytes
// Purpose:  Converts a color of a design to the color of a panel.
// Params:   color - red, green and blue, from 0 to 255
// Returns:  The color, fully opaque.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static Color
screen_color_from_bytes(const u8 *color)
{
    return color_make((f32)color[0] / 255.0f, (f32)color[1] / 255.0f, (f32)color[2] / 255.0f, 1.0f);
}

// ----------------------------------------------------------------------------
// Function: screen_draw_centered_text
// Purpose:  Adds a label centered in a rectangle.
// Params:   screen - screen state
//           text   - the label
//           rect   - the rectangle
// Returns:  nothing
// Reads:    text
// Writes:   screen.label
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: screen_format_tribe
// Purpose:  Writes the name of a tribe as it is shown: "Lion".
// Params:   text     - receives the name
//           capacity - size of text, in bytes
//           nation   - the tribe
// Returns:  nothing
// Reads:    NATION_TYPE_NAME
// Writes:   text
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: screen_draw_symbol
// Purpose:  Appends a tribe's symbol to the symbol table.
// Params:   screen - screen state
//           x      - left edge, in screen pixels
//           y      - top edge, in screen pixels
//           size   - width and height, in screen pixels
//           nation - the tribe
// Returns:  nothing
// Reads:    arguments only
// Writes:   screen.symbol
// Notes:    A symbol beyond the table's capacity is dropped.
// ----------------------------------------------------------------------------
static void
screen_draw_symbol(Screen *screen,
                   const f32 x,
                   const f32 y,
                   const f32 size,
                   const NationType nation)
{
    ScreenSymbolTable *symbol = &screen->symbol;
    const s32 row = symbol->row_count;

    if (row >= NATION_TYPE_COUNT)
    {
        return;
    }

    symbol->x[row] = x;
    symbol->y[row] = y;
    symbol->size[row] = size;
    symbol->nation[row] = nation;
    symbol->row_count = row + 1;
}

// ----------------------------------------------------------------------------
// Function: screen_draw_title
// Purpose:  Adds the window at the start of a session: centered, with its heading
//           and the elements of its view. A button is lit under the pointer and
//           dimmed while it cannot be pressed; each tribe's symbol stands on a
//           square, lit when it is the one chosen, and the line below names it;
//           each saved game shows its tribe and the date in its world.
// Params:   screen - screen state
//           title  - the window's state
//           saves  - the saved games listed, or NULL for none
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    title, saves, TITLE_ELEMENT_TABLE
// Writes:   screen.label, screen.panel, screen.symbol
// ----------------------------------------------------------------------------
static void
screen_draw_title(Screen *screen,
                  const Title *title,
                  const SaveList *saves,
                  const f32 width,
                  const f32 height)
{
    const MenuRect frame = title_get_frame(title->view, width, height);
    const s32 save_count = saves != NULL ? saves->row_count : 0;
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
        const TitleElementRecord *record = &TITLE_ELEMENT_TABLE[element];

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

            screen_format_tribe(tribe, sizeof(tribe), (NationType)saves->nation[record->index]);
            SDL_snprintf(text, sizeof(text), "%s    %s", tribe, saves->date[record->index]);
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

    // An empty list says so where its first game would be.
    for (
        s32 element = 0;
        element < TITLE_ELEMENT_COUNT && title->view == TITLE_VIEW_LOAD && save_count == 0;
        ++element
    )
    {
        if (TITLE_ELEMENT_TABLE[element].kind == TITLE_ELEMENT_SAVE)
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

// ----------------------------------------------------------------------------
// Function: screen_draw_editor
// Purpose:  Adds the design editor around the design: a header that says what the
//           design is and what the tribe does with it, a column with the color in
//           hand, the palette and the tools, a column with the color picker, and a
//           footer with what the pointer is on and the buttons that undo, redo, save, start
//           over and leave. For a pattern, the room around
//           the canvas and a frame for it, which the canvas is drawn over; for a
//           voxel design, the work area is left open for the renderer's view.
// Params:   screen - screen state
//           editor - the editor
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    editor, DESIGN_TARGET_TABLE, EDITOR_BUTTON_TABLE, NATION_TYPE_NAME
// Writes:   screen.label, screen.panel
// ----------------------------------------------------------------------------
static void
screen_draw_editor(Screen *screen,
                   const Editor *editor,
                   const f32 width,
                   const f32 height)
{
    const EditorLayout layout = editor_get_layout(width, height);
    const DesignTargetRecord *target = &DESIGN_TARGET_TABLE[editor->target];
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

    // The header: what the design is, whose, whether it is saved, and its purpose.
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

    // The color in hand and the palette, with a ring around the swatch in hand.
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

    // The color picker: a square of the shades of the hue in hand, in bands across
    // it, and a bar of hues below, each marked where the color in hand lies.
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

        // The markers: a ring holding the color in hand, and a line across the bar.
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

    // The buttons: the tool in hand looks pressed.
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
            EDITOR_BUTTON_TABLE[button].action == editor_get_tool_action(editor->tool);

        // The label of the tools stands above the first of them.
        if (EDITOR_BUTTON_TABLE[button].place == EDITOR_BUTTON_PLACE_TOOL && !has_tool_label)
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

        screen_draw_centered_text(screen, EDITOR_BUTTON_TABLE[button].text, rect);
    }

    // Below the tools: how big a voxel design is.
    if (is_voxel)
    {
        s32 last_tool_row = 0;

        for (s32 button = 0; button < EDITOR_BUTTON_COUNT; ++button)
        {
            if (
                EDITOR_BUTTON_TABLE[button].place == EDITOR_BUTTON_PLACE_TOOL &&
                editor_button_is_shown(editor, button)
            )
            {
                last_tool_row = button;
            }
        }

        const MenuRect tool = editor_get_button_rect(editor, last_tool_row, width, height);

        SDL_snprintf(text, sizeof(text), "%d voxels", (int)voxel_design_count(&editor->voxel));
        screen_draw_text(screen, text, tool.x, tool.y + tool.height + SCREEN_EDITOR_PADDING);
    }

    // The footer: what the pointer is on.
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

// ----------------------------------------------------------------------------
// Function: screen_draw_messages
// Purpose:  Adds the player's messages at the bottom right of the screen. The newest
//           is lowest, and each one sent pushes the others up a line.
// Params:   screen   - screen state
//           messages - what to show
//           width    - width of the screen, in pixels
//           height   - height of the screen, in pixels
// Returns:  nothing
// Reads:    messages
// Writes:   screen.label
// ----------------------------------------------------------------------------
static void
screen_draw_messages(Screen *screen,
                     const MessageTable *messages,
                     const f32 width,
                     const f32 height)
{
    const f32 scroll = message_table_get_scroll(messages) * SCREEN_MESSAGE_LINE;

    for (s32 row = 0; row < messages->row_count; ++row)
    {
        const s32 rank = messages->row_count - 1 - row;
        const s32 label_row = screen->label.row_count;

        screen_draw_text(
            screen,
            messages->text[row],
            width - SCREEN_MESSAGE_MARGIN_X,
            height - SCREEN_MESSAGE_MARGIN_Y - (f32)rank * SCREEN_MESSAGE_LINE + scroll
        );

        screen->label.is_right_aligned[label_row] = true;
    }
}

// ----------------------------------------------------------------------------
// Function: screen_draw_dialog
// Purpose:  Adds the dialog, if it is open: a panel low in the middle of the screen
//           with who is speaking above what they said, sized to hold them.
// Params:   screen - screen state
//           dialog - what to show
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    dialog
// Writes:   screen.label, screen.panel
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: screen_draw_debug_command_line
// Purpose:  Adds debug mode's command line at the bottom left of the screen: the
//           last answer, if there is one, above the command being typed, or above
//           how to start typing one, on a panel sized to hold them.
// Params:   screen - screen state
//           debug  - debug mode
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    debug.is_typing, debug.command, debug.reply
// Writes:   screen.label, screen.panel
// ----------------------------------------------------------------------------
static void
screen_draw_debug_command_line(Screen *screen,
                               const Debug *debug,
                               const f32 width,
                               const f32 height)
{
    char line[2][SCREEN_LABEL_TEXT_CAPACITY];
    // The command keeps its end, where the typing is; the answer keeps its start.
    static const int keeps_end[2] = { false, true };
    s32 line_count = 0;

    if (debug->reply[0] != '\0')
    {
        SDL_strlcpy(line[line_count], debug->reply, SCREEN_LABEL_TEXT_CAPACITY);
        ++line_count;
    }

    if (debug->is_typing)
    {
        SDL_snprintf(line[line_count], SCREEN_LABEL_TEXT_CAPACITY, "> %s_", debug->command);
    }
    else
    {
        SDL_strlcpy(
            line[line_count],
            "Enter  type a debug command     ~  leave debug mode",
            SCREEN_LABEL_TEXT_CAPACITY
        );
    }

    ++line_count;

    screen_draw_text_panel(
        screen, line, line_count, line_count == 2 ? keeps_end : keeps_end + 1,
        SCREEN_TEXT_PANEL_MARGIN, -1.0f, SCREEN_DEBUG_WIDTH_MIN, width, height
    );
}

// Documented in src/app/screen.h.
void
screen_update_fast_forward(Screen *screen,
                           const FastForward *fast_forward,
                           const Clock *clock,
                           const f32 width,
                           const f32 height)
{
    char line[FAST_FORWARD_STATUS_LINE_COUNT][FAST_FORWARD_STATUS_LINE_CAPACITY];

    screen->label.row_count = 0;
    screen->panel.row_count = 0;

    fast_forward_format_status(fast_forward, clock, line);

    const f32 x = f32_max(SCREEN_MENU_PADDING, (width - SCREEN_FAST_FORWARD_WIDTH) / 2.0f);
    const f32 block_height = (
        SCREEN_FAST_FORWARD_DATE_LINE +
        (f32)(FAST_FORWARD_STATUS_LINE_COUNT - 1) * SCREEN_FAST_FORWARD_LINE
    );
    const f32 top = (height - block_height) / 2.0f;

    // The date now leads, large, and the rest of the run stands below it.
    screen_draw_large_text(screen, line[0], x, top);

    for (s32 row = 1; row < FAST_FORWARD_STATUS_LINE_COUNT; ++row)
    {
        screen_draw_text(
            screen,
            line[row],
            x,
            top + SCREEN_FAST_FORWARD_DATE_LINE + (f32)(row - 1) * SCREEN_FAST_FORWARD_LINE
        );
    }
}

// ----------------------------------------------------------------------------
// Function: screen_draw_crosshair
// Purpose:  Adds the crosshair at the middle of the screen, where the camera looks:
//           what the player's judge talks to and what the debug command line
//           spawns are both found along that line. It is snapped to whole pixels
//           so that it stays sharp.
// Params:   screen - screen state
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    the crosshair constants
// Writes:   screen.panel
// ----------------------------------------------------------------------------
static void
screen_draw_crosshair(Screen *screen,
                      const f32 width,
                      const f32 height)
{
    const f32 center_x = f32_floor(width / 2.0f);
    const f32 center_y = f32_floor(height / 2.0f);
    const f32 half = SCREEN_CROSSHAIR_THICKNESS / 2.0f;
    const f32 reach = SCREEN_CROSSHAIR_GAP + SCREEN_CROSSHAIR_ARM;

    // Left, right, up and down: the near end of each arm, as offsets from the middle.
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

// Documented in src/app/screen.h.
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

    screen->label.row_count = 0;
    screen->panel.row_count = 0;
    screen->symbol.row_count = 0;

    // The window at the start of a session stands alone, over the view of the tower.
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
    else
    {
        screen_draw_dialog(screen, &population->dialog, width, height);

        // Debug only: the camera's whereabouts, which no one in the world reports.
        if (debug != NULL && debug_option_is_active(debug, DEBUG_OPTION_INFO))
        {
            screen_draw_debug_info(screen, control);
        }
    }

    // The menu leaves too little room below it, so the command line waits for it
    // to close; a command being typed keeps it open.
    if (
        debug != NULL &&
        DEBUG_TOOLS_ENABLED &&
        debug->is_visible &&
        ((!menu->is_open && !is_editing) || debug->is_typing)
    )
    {
        screen_draw_debug_command_line(screen, debug, width, height);
    }

    // In the editor the messages stand above its footer, clear of its buttons.
    screen_draw_messages(
        screen, &population->message, width,
        is_editing ? editor_get_layout(width, height).footer.y : height
    );

    // In play the crosshair goes over everything else, and is the last of the panels.
    if (!is_editing && !menu->is_open)
    {
        screen_draw_crosshair(screen, width, height);
    }
}

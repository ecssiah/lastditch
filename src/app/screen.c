// ============================================================================
// File:    src/app/screen.c
// Layer:   app
// Purpose: Implementation of the heads-up display declared in app/screen.h.
// ============================================================================

#include "app/screen.h"

#include <assert.h>

#include "app/data/constants.h"
#include "app/population.h"
#include "app/judge.h"
#include "app/rule.h"
#include "app/trade.h"
#include "app/world.h"

// ----------------------------------------------------------------------------
// Constants: menu text
// Purpose:   Where text sits inside the menu's panels, in screen pixels.
// ----------------------------------------------------------------------------
#define SCREEN_MENU_TAB_GAP 3.0f            // Gap around each tab.
#define SCREEN_MENU_TEXT_INSET 18.0f        // Distance of text from the top edge of a tab or button.
#define SCREEN_MENU_PADDING 28.0f           // Distance of text from the left edge of its panel.
#define SCREEN_MENU_RULE_TEXT_X 180.0f      // Distance of the current rule's text from the left edge of the page.
// Distance of the Judge page's first line from the top edge of the page.
#define SCREEN_MENU_JUDGE_TOP 84.0f
// Distance between the lines of the Judge page.
#define SCREEN_MENU_JUDGE_LINE 28.0f
// Extra distance between the sections of the Judge page.
#define SCREEN_MENU_JUDGE_SECTION_GAP 20.0f
// Distance of a section's lines from the left edge of its heading.
#define SCREEN_MENU_JUDGE_INDENT 20.0f
// Distance of the Rule page's status from the left edge of the page.
#define SCREEN_MENU_STATUS_X 336.0f
// Distance of the Rule page's status from the top edge of the page: below its four
// rows of paired buttons.
#define SCREEN_MENU_STATUS_TOP 380.0f
// Distance of the other judges' lines from the top edge of the page: level with the
// status, clear of the paired buttons beside the first column.
#define SCREEN_MENU_JUDGES_TOP 380.0f
// Distance of a button pair's label from the pair's right edge.
#define SCREEN_MENU_PAIR_LABEL_GAP 16.0f
// Distance between the lines of the Rule page's status.
#define SCREEN_MENU_STATUS_LINE 24.0f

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
// Reference: menu colors
// Purpose:   Colors of the primary menu's panels.
// Key:       name
// Order:     none
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const Color SCREEN_COLOR_MENU_FRAME = { 0.03f, 0.04f, 0.05f, 0.96f };
static const Color SCREEN_COLOR_MENU_TAB = { 0.11f, 0.13f, 0.16f, 1.0f };
static const Color SCREEN_COLOR_MENU_PAGE = { 0.20f, 0.24f, 0.29f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON = { 0.30f, 0.36f, 0.43f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON_HOVER = { 0.40f, 0.48f, 0.57f, 1.0f };
static const Color SCREEN_COLOR_MENU_BUTTON_PRESSED = { 0.14f, 0.17f, 0.21f, 1.0f };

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

    label->row_count = row + 1;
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

    panel->row_count = row + 1;
}

// ----------------------------------------------------------------------------
// Function: screen_draw_judge_page
// Purpose:  Adds what the player's judge wears, slot by slot, and what it carries,
//           entry by entry, showing the empty ones.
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

        SDL_snprintf(text, sizeof(text), "%s: %s", EQUIPMENT_SLOT_NAME[index], worn != NULL ? worn->name : "Empty");

        screen_draw_text(screen, text, x + SCREEN_MENU_JUDGE_INDENT, y);
        y += SCREEN_MENU_JUDGE_LINE;
    }

    y += SCREEN_MENU_JUDGE_SECTION_GAP;

    SDL_snprintf(text, sizeof(text), "Inventory (%i/%i)", (int)inventory->item_count[inventory_row], INVENTORY_CAPACITY);

    screen_draw_text(screen, text, x, y);
    y += SCREEN_MENU_JUDGE_LINE;

    for (s32 index = 0; index < INVENTORY_CAPACITY; ++index)
    {
        if (index < inventory->item_count[inventory_row])
        {
            const Item *item = &inventory->item[inventory_row * INVENTORY_CAPACITY + index];

            SDL_snprintf(
                text, sizeof(text), "%i: %s, amount %.2f, quality %.2f",
                (int)index + 1, item->name, (double)item->amount, (double)item->quality
            );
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

            screen_draw_text(screen, text, rect.x + rect.width + SCREEN_MENU_PAIR_LABEL_GAP, rect.y + SCREEN_MENU_TEXT_INSET);
        }
    }
}

// ----------------------------------------------------------------------------
// Function: screen_draw_rule_status
// Purpose:  Adds what a judge needs in order to rule: the lowest floor of the Scavenge
//           rule and the split of its agents beside the buttons that change them, its
//           nation's stores, needs and ship, and how the other judges are ruling.
// Params:   screen     - screen state
//           layout     - where the page lies
//           population - source of the figures
//           width      - width of the screen, in pixels
//           height     - height of the screen, in pixels
// Returns:  nothing
// Reads:    population.nation_*, population.need, population.ship, RULE_TABLE,
//           actor.specialization
// Writes:   screen.label
// ----------------------------------------------------------------------------
static void
screen_draw_rule_status(Screen *screen,
                        const MenuLayout *layout,
                        const Population *population,
                        const f32 width,
                        const f32 height)
{
    static const MenuAction specialization_action[SPECIALIZATION_COUNT] =
    {
        MENU_ACTION_MILITARY_MORE,
        MENU_ACTION_RELIGIOUS_MORE,
        MENU_ACTION_ECONOMIC_MORE
    };

    const NationType nation = rule_get_judge_nation(population);
    const JudgeNationView view = judge_view_nation(population, nation);
    const ShipTable *ship = &population->ship;
    const f32 x = layout->page.x + SCREEN_MENU_STATUS_X;
    f32 y = layout->page.y + SCREEN_MENU_STATUS_TOP;

    char text[SCREEN_LABEL_TEXT_CAPACITY];

    SDL_snprintf(text, sizeof(text), "Lowest floor: T-%d", (int)population->nation_scavenge_floor[nation]);
    screen_draw_pair_label(screen, MENU_ACTION_FLOOR_HIGHER, text, width, height);

    for (s32 kind = 0; kind < SPECIALIZATION_COUNT; ++kind)
    {
        SDL_snprintf(
            text, sizeof(text), "%s: %d",
            SPECIALIZATION_NAME[kind], (int)rule_count_specialization(population, nation, (SpecializationType)kind)
        );
        screen_draw_pair_label(screen, specialization_action[kind], text, width, height);
    }

    SDL_snprintf(text, sizeof(text), "Unassigned: %d", (int)rule_count_specialization(population, nation, SPECIALIZATION_NONE));
    screen_draw_text(screen, text, x, y);
    y += SCREEN_MENU_STATUS_LINE;

    SDL_snprintf(
        text, sizeof(text), "Store: %d rations, %d water",
        (int)population->nation_rations[nation], (int)population->nation_water[nation]
    );
    screen_draw_text(screen, text, x, y);
    y += SCREEN_MENU_STATUS_LINE;

    SDL_snprintf(
        text, sizeof(text), "Components: %d credit, %d in piles",
        (int)population->nation_components[nation], (int)population->nation_pile_value[nation]
    );
    screen_draw_text(screen, text, x, y);
    y += SCREEN_MENU_STATUS_LINE;

    SDL_snprintf(
        text, sizeof(text), "Agents: food %d%%, water %d%%, rest %d%%",
        (int)(view.food * 100.0f), (int)(view.water * 100.0f), (int)(view.energy * 100.0f)
    );
    screen_draw_text(screen, text, x, y);
    y += SCREEN_MENU_STATUS_LINE;

    if (ship->row_count > 0)
    {
        const s32 until_open = trade_steps_until_open(population, nation);

        if (until_open == 0)
        {
            SDL_snprintf(
                text, sizeof(text), "Ship: open, %d rations, %d water",
                (int)ship->ration_stock[nation], (int)ship->water_stock[nation]
            );
        }
        else
        {
            SDL_snprintf(
                text, sizeof(text), "Ship: %s, opens in %ds",
                SHIP_PHASE_NAME[ship->phase[nation]], (int)((f64)until_open * FIXED_FRAME_TIME_64)
            );
        }

        screen_draw_text(screen, text, x, y);
    }

    // The other judges, short enough to fit in the first column.
    f32 other_y = layout->page.y + SCREEN_MENU_JUDGES_TOP;

    for (s32 other = 0; other < NATION_TYPE_COUNT; ++other)
    {
        if (other != nation)
        {
            SDL_snprintf(
                text, sizeof(text), "%s: %s T-%d R%d W%d",
                NATION_TYPE_NAME[other], RULE_TABLE[population->nation_rule[other]].name,
                (int)population->nation_scavenge_floor[other],
                (int)population->nation_rations[other], (int)population->nation_water[other]
            );
            screen_draw_text(screen, text, layout->page.x + SCREEN_MENU_PADDING, other_y);
            other_y += SCREEN_MENU_STATUS_LINE;
        }
    }
}

// ----------------------------------------------------------------------------
// Function: screen_draw_menu
// Purpose:  Adds the primary menu: a frame centered on the screen, a row of
//           tabs with the current page's tab highlighted and joined to the page
//           below it, the page itself and its buttons.
// Params:   screen - screen state
//           menu   - state of the primary menu
//           population - source of the rule of the judge's nation, and of what
//                        the judge wears and carries
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  nothing
// Reads:    menu, MENU_PAGE_TABLE, MENU_BUTTON_TABLE, population.nation_rule,
//           population.equipment, population.inventory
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
    const f32 tab_width = layout.tabs.width / (f32)MENU_PAGE_COUNT;

    screen_draw_panel(screen, layout.frame.x, layout.frame.y, layout.frame.width, layout.frame.height, SCREEN_COLOR_MENU_FRAME);
    s32 page;
    screen_draw_panel(screen, layout.page.x, layout.page.y, layout.page.width, layout.page.height, SCREEN_COLOR_MENU_PAGE);

    for (page = 0; page < MENU_PAGE_COUNT; ++page)
    {
        const f32 tab_x = layout.tabs.x + (f32)page * tab_width;
        const int is_current = page == (s32)menu->page;

        screen_draw_panel(
            screen,
            tab_x + SCREEN_MENU_TAB_GAP,
            layout.tabs.y,
            tab_width - 2.0f * SCREEN_MENU_TAB_GAP,
            layout.tabs.height - (is_current ? 0.0f : SCREEN_MENU_TAB_GAP),
            is_current ? SCREEN_COLOR_MENU_PAGE : SCREEN_COLOR_MENU_TAB
        );

        screen_draw_text(screen, MENU_PAGE_TABLE[page].tab_text, tab_x + SCREEN_MENU_PADDING, layout.tabs.y + SCREEN_MENU_TEXT_INSET);
    }

    screen_draw_text(screen, MENU_PAGE_TABLE[menu->page].name, layout.page.x + SCREEN_MENU_PADDING, layout.page.y + SCREEN_MENU_PADDING);
    screen_draw_text(screen, "1 2 3  change page     Tab  close", layout.page.x + SCREEN_MENU_PADDING, layout.page.y + layout.page.height - layout.tabs.height);

    if (menu->page == MENU_PAGE_JUDGE)
    {
        screen_draw_judge_page(screen, &layout, population);
    }

    if (menu->page == MENU_PAGE_RULE)
    {
        char rule_text[SCREEN_LABEL_TEXT_CAPACITY];

        SDL_snprintf(rule_text, sizeof(rule_text), "Current rule: %s", RULE_TABLE[rule_get_judge_rule(population)].name);

        screen_draw_text(screen, rule_text, layout.page.x + SCREEN_MENU_RULE_TEXT_X, layout.page.y + SCREEN_MENU_PADDING);
        screen_draw_rule_status(screen, &layout, population, width, height);
    }

    for (s32 button = 0; button < MENU_BUTTON_COUNT; ++button)
    {
        if (MENU_BUTTON_TABLE[button].page == menu->page)
        {
            const MenuRect rect = menu_get_button_rect(button, width, height);
            const int is_hover = menu->hover_button == button;
            const int is_pressed = is_hover && menu->pressed_button == button;

            screen_draw_panel(
                screen,
                rect.x, rect.y, rect.width, rect.height,
                is_pressed ? SCREEN_COLOR_MENU_BUTTON_PRESSED : (is_hover ? SCREEN_COLOR_MENU_BUTTON_HOVER : SCREEN_COLOR_MENU_BUTTON)
            );

            screen_draw_text(screen, MENU_BUTTON_TABLE[button].text, rect.x + SCREEN_MENU_PADDING, rect.y + SCREEN_MENU_TEXT_INSET);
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

// Documented in src/app/screen.h.
void
screen_update(Screen *screen,
              const Control *control,
              const Menu *menu,
              const Population *population,
              const f32 width,
              const f32 height,
              const int show_debug_info)
{
    screen->label.row_count = 0;
    screen->panel.row_count = 0;

    if (menu->is_open)
    {
        screen_draw_menu(screen, menu, population, width, height);
    }
    else if (show_debug_info)
    {
        screen_draw_debug_info(screen, control);
    }

    screen_draw_messages(screen, &population->message, width, height);
}

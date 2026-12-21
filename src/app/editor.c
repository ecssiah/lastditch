// ============================================================================
// File:    src/app/editor.c
// Layer:   app
// Purpose: Implementation of the design editor declared in app/editor.h.
// ============================================================================

#include "app/editor.h"

#include <math.h>
#include <string.h>

#include "app/constants.h"
#include "app/direction.h"

// Proportions of the editor, in screen pixels.
// Gap between the editor's bands and the edges of the screen.
#define EDITOR_MARGIN 24.0f
// Gap between the editor's bands.
#define EDITOR_GAP 16.0f
// Height of the header.
#define EDITOR_HEADER_HEIGHT 100.0f
// Height of the footer.
#define EDITOR_FOOTER_HEIGHT 76.0f
// Distance of the side column's content from its edges.
#define EDITOR_SIDE_PADDING 20.0f
// Edge of a swatch.
#define EDITOR_SWATCH_SIZE 38.0f
// Gap between swatches.
#define EDITOR_SWATCH_GAP 8.0f
// Distance of the current color from the top of the side column, below its label.
#define EDITOR_CURRENT_COLOR_TOP 56.0f
// Height of the current color.
#define EDITOR_CURRENT_COLOR_HEIGHT 36.0f
// Distance of the first row of swatches below the current color.
#define EDITOR_SWATCH_TOP_GAP 16.0f
// Distance of the first tool below the last row of swatches, leaving room for the
// label of the tools.
#define EDITOR_TOOL_TOP_GAP 56.0f
// Height of a tool button.
#define EDITOR_TOOL_HEIGHT 44.0f
// Gap between tool buttons.
#define EDITOR_TOOL_GAP 10.0f
// Width of a footer button.
#define EDITOR_FOOTER_BUTTON_WIDTH 140.0f
// Height of a footer button.
#define EDITOR_FOOTER_BUTTON_HEIGHT 52.0f
// Distance of the color picker's shade square from the top of its column, below
// its label.
#define EDITOR_SHADE_TOP 56.0f
// Gap between the shade square and the hue bar.
#define EDITOR_HUE_GAP 16.0f
// Height of the hue bar.
#define EDITOR_HUE_HEIGHT 28.0f
// Distance of the first button of the picker's column below the hue bar, leaving
// room for the color's code.
#define EDITOR_PICKER_BUTTON_GAP 64.0f
// Gap between the canvas and the edges of the work area.
#define EDITOR_CANVAS_INSET 16.0f
// Height of the point the camera looks at above the head slot, in cells: the
// middle of something worn on the head.
#define EDITOR_CAMERA_TARGET_HEIGHT (10.0f / (f32)CELL_SIZE_IN_PIXELS)
// Distance of the camera when the editor opens, in cells.
#define EDITOR_CAMERA_DISTANCE_START 1.4f
// Heading of the camera when the editor opens: in front of the wearer and to its
// left.
#define EDITOR_CAMERA_YAW_START 35.0f
// Height of the camera when the editor opens.
#define EDITOR_CAMERA_PITCH_START 25.0f
// Nearest the camera's view reaches, in cells.
#define EDITOR_CAMERA_NEAR_PLANE 0.02f
// Farthest the camera's view reaches, in cells.
#define EDITOR_CAMERA_FAR_PLANE 50.0f

// The buttons of the editor. Adding a button is adding a row.
const EditorButtonRecord EDITOR_BUTTON_TABLE[EDITOR_BUTTON_COUNT] =
{
    // text            action                        place                       pattern voxel
    { "Paint",        EDITOR_ACTION_TOOL_PAINT,     EDITOR_BUTTON_PLACE_TOOL,   1, 1 },
    { "Pick",         EDITOR_ACTION_TOOL_PICK,      EDITOR_BUTTON_PLACE_TOOL,   1, 1 },
    { "Fill",         EDITOR_ACTION_TOOL_FILL,      EDITOR_BUTTON_PLACE_TOOL,   1, 1 },
    { "Save",         EDITOR_ACTION_SAVE,           EDITOR_BUTTON_PLACE_FOOTER, 1, 1 },
    { "Template",     EDITOR_ACTION_TEMPLATE,       EDITOR_BUTTON_PLACE_FOOTER, 1, 1 },
    { "Back",         EDITOR_ACTION_BACK,           EDITOR_BUTTON_PLACE_FOOTER, 1, 1 },
    { "Redo",         EDITOR_ACTION_REDO,           EDITOR_BUTTON_PLACE_FOOTER, 1, 1 },
    { "Undo",         EDITOR_ACTION_UNDO,           EDITOR_BUTTON_PLACE_FOOTER, 1, 1 },
    { "Reset Colors", EDITOR_ACTION_RESET_PALETTE,  EDITOR_BUTTON_PLACE_PICKER, 1, 1 }
};

// Tests whether a point lies in a rectangle.
static int
editor_rect_contains(const MenuRect rect,
                     const f32 x,
                     const f32 y)
{
    return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

// Records that something drawn on the canvas changed.
static void
editor_touch(Editor *editor)
{
    editor->view_revision += 1;
}

// Records that the copy of the design changed.
static void
editor_change(Editor *editor)
{
    editor->revision += 1;
    editor->is_modified = true;
    editor->has_unkept_change = true;

    editor_touch(editor);
}

// Copies the copy of the design to or from a state of the history.
static void
editor_history_copy(Editor *editor,
                    const s32 position,
                    const int is_store)
{
    const s32 row = (editor->history_first + position) % EDITOR_HISTORY_CAPACITY;

    // Only the kind of design that is open is kept.
    if (editor_get_kind(editor) == DESIGN_KIND_VOXEL)
    {
        if (is_store)
        {
            memcpy(&editor->history_voxel[row], &editor->voxel, sizeof(editor->voxel));
        }
        else
        {
            memcpy(&editor->voxel, &editor->history_voxel[row], sizeof(editor->voxel));
        }
    }
    else if (is_store)
    {
        memcpy(&editor->history_pattern[row], &editor->pattern, sizeof(editor->pattern));
    }
    else
    {
        memcpy(&editor->pattern, &editor->history_pattern[row], sizeof(editor->pattern));
    }
}

// Keeps the copy's state in the history after a change, in place of whatever undo had gone back
// over. The oldest state is dropped when the history is full.
static void
editor_keep(Editor *editor)
{
    editor->history_count = editor->history_cursor + 1;

    if (editor->history_count == EDITOR_HISTORY_CAPACITY)
    {
        editor->history_first = (editor->history_first + 1) % EDITOR_HISTORY_CAPACITY;
        editor->history_count -= 1;
        editor->history_cursor -= 1;
    }

    editor->history_cursor += 1;
    editor->history_count += 1;
    editor->has_unkept_change = false;

    editor_history_copy(editor, editor->history_cursor, true);
}

// Makes one state of the history the copy of the design.
static void
editor_show_history(Editor *editor,
                    const s32 position)
{
    editor->history_cursor = position;

    editor_history_copy(editor, position, false);

    editor->revision += 1;
    editor->is_modified = true;

    editor_touch(editor);
}

// Takes the copy back to the state it had before its last change.
int
editor_undo(Editor *editor)
{
    // A change not kept yet, such as a stroke still being painted, is a step too.
    if (editor->has_unkept_change)
    {
        editor_keep(editor);
    }

    if (editor->history_cursor == 0)
    {
        return false;
    }

    editor_show_history(editor, editor->history_cursor - 1);

    return true;
}

// Makes again the last change undone, if no new change came since.
int
editor_redo(Editor *editor)
{
    if (editor->has_unkept_change || editor->history_cursor >= editor->history_count - 1)
    {
        return false;
    }

    editor_show_history(editor, editor->history_cursor + 1);

    return true;
}

// Converts a hue, saturation and brightness to red, green and blue.
void
editor_hsv_to_rgb(const f32 hue,
                  const f32 saturation,
                  const f32 value,
                  u8 *color)
{
    const f32 sector = (hue - floorf(hue)) * 6.0f;
    const s32 index = (s32)sector % 6;
    const f32 part = sector - floorf(sector);
    const f32 low = value * (1.0f - saturation);
    const f32 falling = value * (1.0f - saturation * part);
    const f32 rising = value * (1.0f - saturation * (1.0f - part));
    f32 channel[3];

    switch (index)
    {
        case 0:  channel[0] = value;   channel[1] = rising;  channel[2] = low;     break;
        case 1:  channel[0] = falling; channel[1] = value;   channel[2] = low;     break;
        case 2:  channel[0] = low;     channel[1] = value;   channel[2] = rising;  break;
        case 3:  channel[0] = low;     channel[1] = falling; channel[2] = value;   break;
        case 4:  channel[0] = rising;  channel[1] = low;     channel[2] = value;   break;
        default: channel[0] = value;   channel[1] = low;     channel[2] = falling; break;
    }

    for (s32 row = 0; row < 3; ++row)
    {
        color[row] = (u8)f32_clamp(channel[row] * 255.0f + 0.5f, 0.0f, 255.0f);
    }
}

// Finds the hue, saturation and brightness of the color in hand. A gray has no hue of its own, so
// it keeps the one the picker had.
static void
editor_find_hsv(Editor *editor)
{
    const f32 red = (f32)editor->color[0] / 255.0f;
    const f32 green = (f32)editor->color[1] / 255.0f;
    const f32 blue = (f32)editor->color[2] / 255.0f;
    const f32 high = f32_max(red, f32_max(green, blue));
    const f32 low = f32_min(red, f32_min(green, blue));
    const f32 spread = high - low;

    editor->value = high;
    editor->saturation = high > 0.0f ? spread / high : 0.0f;

    if (spread > 0.0f)
    {
        f32 hue = high == red
            ? (green - blue) / spread
            : (high == green ? 2.0f + (blue - red) / spread : 4.0f + (red - green) / spread);

        hue /= 6.0f;

        editor->hue = hue < 0.0f ? hue + 1.0f : hue;
    }
}

// Puts a color in hand, and finds the swatch it is, if any.
static void
editor_set_color(Editor *editor,
                 const u8 *color)
{
    memmove(editor->color, color, DESIGN_COLOR_CHANNELS);

    editor->swatch = INDEX_NONE;

    for (s32 row = 0; row < DESIGN_PALETTE_COUNT; ++row)
    {
        if (memcmp(editor->palette[row], color, DESIGN_COLOR_CHANNELS) == 0)
        {
            editor->swatch = row;
            break;
        }
    }

    editor_find_hsv(editor);
    editor_touch(editor);
}

// Puts the color of a hue, saturation and brightness in hand, and gives it to the swatch in hand,
// if there is one.
void
editor_mix_color(Editor *editor,
                 const f32 hue,
                 const f32 saturation,
                 const f32 value)
{
    editor->hue = f32_clamp(hue, 0.0f, 1.0f);
    editor->saturation = f32_clamp(saturation, 0.0f, 1.0f);
    editor->value = f32_clamp(value, 0.0f, 1.0f);

    editor_hsv_to_rgb(editor->hue, editor->saturation, editor->value, editor->color);

    if (editor->swatch != INDEX_NONE)
    {
        memcpy(editor->palette[editor->swatch], editor->color, DESIGN_COLOR_CHANNELS);
        editor->is_palette_modified = true;
    }

    editor_touch(editor);
}

// Reads the player's palette: one line of "<red> <green> <blue>" per swatch, in order. Returns true
// when the file held a color for every swatch; otherwise the palette is left as it was.
int
editor_load_palette(Editor *editor,
                    const char *path)
{
    u8 palette[DESIGN_PALETTE_COUNT][DESIGN_COLOR_CHANNELS];
    s32 row = 0;
    char *file_data = (char *)SDL_LoadFile(path, NULL);

    if (file_data == NULL)
    {
        return false;
    }

    for (char *line = file_data; line != NULL && *line != '\0' && row < DESIGN_PALETTE_COUNT; )
    {
        char *next_line = SDL_strchr(line, '\n');
        int red = 0;
        int green = 0;
        int blue = 0;

        if (next_line != NULL)
        {
            *next_line = '\0';
            ++next_line;
        }

        if (SDL_sscanf(line, "%d %d %d", &red, &green, &blue) == 3)
        {
            palette[row][0] = (u8)SDL_clamp(red, 0, 255);
            palette[row][1] = (u8)SDL_clamp(green, 0, 255);
            palette[row][2] = (u8)SDL_clamp(blue, 0, 255);
            ++row;
        }

        line = next_line;
    }

    SDL_free(file_data);

    if (row < DESIGN_PALETTE_COUNT)
    {
        return false;
    }

    memcpy(editor->palette, palette, sizeof(editor->palette));

    return true;
}

// Writes the player's palette in the format editor_load_palette reads.
int
editor_save_palette(Editor *editor,
                    const char *path)
{
    SDL_IOStream *stream = SDL_IOFromFile(path, "w");
    int is_written = stream != NULL;

    for (s32 row = 0; is_written && row < DESIGN_PALETTE_COUNT; ++row)
    {
        is_written = SDL_IOprintf(
            stream, "%d %d %d\n",
            (int)editor->palette[row][0], (int)editor->palette[row][1], (int)editor->palette[row][2]
        ) > 0;
    }

    if (stream != NULL)
    {
        is_written = SDL_CloseIO(stream) && is_written;
    }

    if (is_written)
    {
        editor->is_palette_modified = false;
    }

    return is_written;
}

// Puts a tool in hand.
static void
editor_set_tool(Editor *editor,
                const EditorTool tool)
{
    editor->tool = tool;

    editor_touch(editor);
}

// Closes the editor and gives the palette the colors of DESIGN_PALETTE.
void
editor_init(Editor *editor)
{
    memset(editor, 0, sizeof(*editor));

    editor->is_open = false;
    editor->swatch = INDEX_NONE;
    editor->hover_button = INDEX_NONE;
    editor->pressed_button = INDEX_NONE;
    editor->action = EDITOR_ACTION_NONE;
    editor->view_matrix = mat4_diagonal(1.0f);
    editor->projection_matrix = mat4_diagonal(1.0f);

    memcpy(editor->palette, DESIGN_PALETTE, sizeof(editor->palette));
}

// Opens the editor on a copy of the design a nation has for a target, with the first swatch's
// color, the Paint tool, the camera in front of the design and a history of only the state it
// opened in.
void
editor_open(Editor *editor,
            const DesignTarget target,
            const NationType nation_type,
            Culture *culture)
{
    const VoxelDesign *voxel = culture_get_voxel_design(culture, target, nation_type);
    const PatternDesign *pattern = culture_get_pattern_design(culture, target, nation_type);

    editor->is_open = true;
    editor->target = target;
    editor->nation_type = nation_type;

    if (voxel != NULL)
    {
        memcpy(&editor->voxel, voxel, sizeof(editor->voxel));
    }
    else
    {
        voxel_design_clear(&editor->voxel);
    }

    if (pattern != NULL)
    {
        memcpy(&editor->pattern, pattern, sizeof(editor->pattern));
    }
    else
    {
        memset(&editor->pattern, 0, sizeof(editor->pattern));
    }

    editor->revision += 1;
    editor->is_modified = false;
    editor->tool = EDITOR_TOOL_PAINT;
    editor->camera_yaw = EDITOR_CAMERA_YAW_START;
    editor->camera_pitch = EDITOR_CAMERA_PITCH_START;
    editor->camera_distance = EDITOR_CAMERA_DISTANCE_START;
    editor->has_hover = false;
    editor->hover_button = INDEX_NONE;
    editor->pressed_button = INDEX_NONE;
    editor->is_stroking = false;
    editor->has_erase_hover = false;
    editor->has_face = false;
    editor->is_erasing = false;
    editor->mix = EDITOR_MIX_NONE;
    editor->action = EDITOR_ACTION_NONE;

    // The history starts with the state the design opened in.
    editor->history_first = 0;
    editor->history_count = 1;
    editor->history_cursor = 0;
    editor->has_unkept_change = false;

    editor_history_copy(editor, 0, true);

    editor_set_color(editor, editor->palette[0]);
}

// Finds what the open design is made of.
DesignKind
editor_get_kind(const Editor *editor)
{
    return DESIGN_TARGET_TABLE[editor->target].kind;
}

// Tests whether a button is shown for the open design.
int
editor_button_is_shown(const Editor *editor,
                       const s32 button)
{
    return editor_get_kind(editor) == DESIGN_KIND_VOXEL
        ? EDITOR_BUTTON_TABLE[button].is_for_voxel != 0
        : EDITOR_BUTTON_TABLE[button].is_for_pattern != 0;
}

// Computes where the parts of the editor lie on a screen.
EditorLayout
editor_get_layout(const f32 width,
                  const f32 height)
{
    EditorLayout layout;

    layout.header.x = EDITOR_MARGIN;
    layout.header.y = EDITOR_MARGIN;
    layout.header.width = width - 2.0f * EDITOR_MARGIN;
    layout.header.height = EDITOR_HEADER_HEIGHT;

    layout.footer.x = EDITOR_MARGIN;
    layout.footer.height = EDITOR_FOOTER_HEIGHT;
    layout.footer.y = height - EDITOR_MARGIN - layout.footer.height;
    layout.footer.width = layout.header.width;

    layout.side.x = EDITOR_MARGIN;
    layout.side.y = layout.header.y + layout.header.height + EDITOR_GAP;
    layout.side.width = (
        2.0f * EDITOR_SIDE_PADDING +
        (f32)EDITOR_SWATCH_COLUMNS * EDITOR_SWATCH_SIZE +
        (f32)(EDITOR_SWATCH_COLUMNS - 1) * EDITOR_SWATCH_GAP
    );
    layout.side.height = f32_max(0.0f, layout.footer.y - EDITOR_GAP - layout.side.y);

    layout.picker.width = layout.side.width;
    layout.picker.height = layout.side.height;
    layout.picker.x = width - EDITOR_MARGIN - layout.picker.width;
    layout.picker.y = layout.side.y;

    layout.shade.x = layout.picker.x + EDITOR_SIDE_PADDING;
    layout.shade.y = layout.picker.y + EDITOR_SHADE_TOP;
    layout.shade.width = layout.picker.width - 2.0f * EDITOR_SIDE_PADDING;
    layout.shade.height = layout.shade.width;

    layout.hue.x = layout.shade.x;
    layout.hue.y = layout.shade.y + layout.shade.height + EDITOR_HUE_GAP;
    layout.hue.width = layout.shade.width;
    layout.hue.height = EDITOR_HUE_HEIGHT;

    layout.work.x = layout.side.x + layout.side.width + EDITOR_GAP;
    layout.work.y = layout.side.y;
    layout.work.width = f32_max(1.0f, layout.picker.x - EDITOR_GAP - layout.work.x);
    layout.work.height = f32_max(1.0f, layout.side.height);

    layout.current_color.x = layout.side.x + EDITOR_SIDE_PADDING;
    layout.current_color.y = layout.side.y + EDITOR_CURRENT_COLOR_TOP;
    layout.current_color.width = layout.side.width - 2.0f * EDITOR_SIDE_PADDING;
    layout.current_color.height = EDITOR_CURRENT_COLOR_HEIGHT;

    // A whole number of screen pixels to a pattern pixel keeps every pixel the same
    // size.
    const f32 room = f32_min(layout.work.width, layout.work.height) - 2.0f * EDITOR_CANVAS_INSET;
    const f32 scale = f32_max(1.0f, floorf(room / (f32)PATTERN_DESIGN_SIZE));
    const f32 canvas_size = scale * (f32)PATTERN_DESIGN_SIZE;

    layout.canvas.width = canvas_size;
    layout.canvas.height = canvas_size;
    layout.canvas.x = floorf(layout.work.x + (layout.work.width - canvas_size) / 2.0f);
    layout.canvas.y = floorf(layout.work.y + (layout.work.height - canvas_size) / 2.0f);

    return layout;
}

// Computes where a swatch of the palette lies on a screen, in a grid of EDITOR_SWATCH_COLUMNS below
// the current color.
MenuRect
editor_get_swatch_rect(const s32 swatch,
                       const f32 width,
                       const f32 height)
{
    const EditorLayout layout = editor_get_layout(width, height);
    const s32 column = swatch % EDITOR_SWATCH_COLUMNS;
    const s32 row = swatch / EDITOR_SWATCH_COLUMNS;

    MenuRect rect;
    rect.x = layout.current_color.x + (f32)column * (EDITOR_SWATCH_SIZE + EDITOR_SWATCH_GAP);
    rect.y = layout.current_color.y + layout.current_color.height + EDITOR_SWATCH_TOP_GAP +
        (f32)row * (EDITOR_SWATCH_SIZE + EDITOR_SWATCH_GAP);
    rect.width = EDITOR_SWATCH_SIZE;
    rect.height = EDITOR_SWATCH_SIZE;

    return rect;
}

// Computes where a button lies on a screen: a tool after the tools before it in the table, or a
// footer button after those before it from the right. Buttons that are not shown take no room.
MenuRect
editor_get_button_rect(const Editor *editor,
                       const s32 button,
                       const f32 width,
                       const f32 height)
{
    const EditorLayout layout = editor_get_layout(width, height);
    const EditorButtonPlace place = EDITOR_BUTTON_TABLE[button].place;
    s32 position = 0;

    for (s32 row = 0; row < button; ++row)
    {
        position += EDITOR_BUTTON_TABLE[row].place == place && editor_button_is_shown(editor, row);
    }

    MenuRect rect;

    if (place == EDITOR_BUTTON_PLACE_TOOL)
    {
        const MenuRect last_swatch = editor_get_swatch_rect(
            DESIGN_PALETTE_COUNT - 1,
            width,
            height
        );

        rect.x = layout.current_color.x;
        rect.y = (
            last_swatch.y +
            last_swatch.height +
            EDITOR_TOOL_TOP_GAP +
            (f32)position * (EDITOR_TOOL_HEIGHT + EDITOR_TOOL_GAP)
        );
        rect.width = layout.current_color.width;
        rect.height = EDITOR_TOOL_HEIGHT;
    }
    else if (place == EDITOR_BUTTON_PLACE_PICKER)
    {
        rect.x = layout.shade.x;
        rect.y = (
            layout.hue.y +
            layout.hue.height +
            EDITOR_PICKER_BUTTON_GAP +
            (f32)position * (EDITOR_TOOL_HEIGHT + EDITOR_TOOL_GAP)
        );
        rect.width = layout.shade.width;
        rect.height = EDITOR_TOOL_HEIGHT;
    }
    else
    {
        const f32 inset = (layout.footer.height - EDITOR_FOOTER_BUTTON_HEIGHT) / 2.0f;

        rect.width = EDITOR_FOOTER_BUTTON_WIDTH;
        rect.height = EDITOR_FOOTER_BUTTON_HEIGHT;
        rect.x = (
            layout.footer.x +
            layout.footer.width -
            inset -
            (f32)(position + 1) * rect.width -
            (f32)position * inset
        );
        rect.y = layout.footer.y + inset;
    }

    return rect;
}

// Finds the action of the button that selects a tool.
EditorAction
editor_get_tool_action(const EditorTool tool)
{
    switch (tool)
    {
        case EDITOR_TOOL_PICK:
            return EDITOR_ACTION_TOOL_PICK;

        case EDITOR_TOOL_FILL:
            return EDITOR_ACTION_TOOL_FILL;

        default:
            return EDITOR_ACTION_TOOL_PAINT;
    }
}

// Follows a ray through the voxels of a design, voxel by voxel, to the first filled voxel or voxel
// of the wearer's head it meets. A ray that leaves the volume before it meets anything meets
// nothing, and nothing is placed against the outside of the volume.
EditorRayHit
editor_cast_ray(const VoxelDesign *design,
                const Vec3 origin,
                const Vec3 direction)
{
    static const s32 volume_min[AXIS_COUNT] = {
        VOXEL_DESIGN_MIN_X,
        VOXEL_DESIGN_MIN_Y,
        VOXEL_DESIGN_MIN_Z
    };

    static const s32 volume_size[AXIS_COUNT] = {
        VOXEL_DESIGN_SIZE_X,
        VOXEL_DESIGN_SIZE_Y,
        VOXEL_DESIGN_SIZE_Z
    };

    EditorRayHit hit;
    memset(&hit, 0, sizeof(hit));

    const f32 start[AXIS_COUNT] = { origin.x, origin.y, origin.z };
    const f32 step_direction[AXIS_COUNT] = { direction.x, direction.y, direction.z };

    // Where the ray enters and leaves the volume, as distances along it.
    f32 t_enter = 0.0f;
    f32 t_exit = 1e30f;

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        const f32 low = (f32)volume_min[axis];
        const f32 high = (f32)(volume_min[axis] + volume_size[axis]);

        if (fabsf(step_direction[axis]) < EPSILON)
        {
            if (start[axis] < low || start[axis] >= high)
            {
                return hit;
            }

            continue;
        }

        f32 t_low = (low - start[axis]) / step_direction[axis];
        f32 t_high = (high - start[axis]) / step_direction[axis];

        if (t_low > t_high)
        {
            const f32 swap = t_low;
            t_low = t_high;
            t_high = swap;
        }

        t_enter = f32_max(t_enter, t_low);
        t_exit = f32_min(t_exit, t_high);
    }

    if (t_enter >= t_exit)
    {
        return hit;
    }

    // Voxel by voxel from where the ray enters (Amanatides and Woo): t_next is how
    // far along the ray the next boundary on each axis lies, t_delta how far apart
    // the boundaries of one axis are.
    s32 cell[AXIS_COUNT];
    s32 step[AXIS_COUNT];
    f32 t_next[AXIS_COUNT];
    f32 t_delta[AXIS_COUNT];

    for (s32 axis = 0; axis < AXIS_COUNT; ++axis)
    {
        const f32 entry = start[axis] + step_direction[axis] * (t_enter + 1e-4f);
        const s32 last = volume_min[axis] + volume_size[axis] - 1;

        cell[axis] = (s32)floorf(entry);
        cell[axis] = cell[axis] < volume_min[axis]
            ? volume_min[axis]
            : (cell[axis] > last ? last : cell[axis]);

        if (step_direction[axis] > 0.0f)
        {
            step[axis] = 1;
            t_next[axis] = ((f32)(cell[axis] + 1) - start[axis]) / step_direction[axis];
            t_delta[axis] = 1.0f / step_direction[axis];
        }
        else if (step_direction[axis] < 0.0f)
        {
            step[axis] = -1;
            t_next[axis] = ((f32)cell[axis] - start[axis]) / step_direction[axis];
            t_delta[axis] = -1.0f / step_direction[axis];
        }
        else
        {
            step[axis] = 0;
            t_next[axis] = 1e30f;
            t_delta[axis] = 1e30f;
        }
    }

    int has_previous = false;
    s32 previous[AXIS_COUNT] = { 0, 0, 0 };

    while (voxel_design_contains(cell[AXIS_X], cell[AXIS_Y], cell[AXIS_Z]))
    {
        const int is_voxel = voxel_design_get(
            design,
            cell[AXIS_X],
            cell[AXIS_Y],
            cell[AXIS_Z]
        ) != 0;
        const int is_head = voxel_design_is_head(cell[AXIS_X], cell[AXIS_Y], cell[AXIS_Z]);

        if (is_voxel || is_head)
        {
            if (is_voxel)
            {
                hit.is_voxel = true;
                memcpy(hit.voxel, cell, sizeof(hit.voxel));
            }

            if (has_previous)
            {
                hit.has_place = true;
                memcpy(hit.place, previous, sizeof(hit.place));
                memcpy(hit.cell, cell, sizeof(hit.cell));

                // The side faces the voxel the ray came from.
                for (s32 side = 0; side < DIRECTION_COUNT; ++side)
                {
                    if (DIRECTION_NORMAL[side][AXIS_X] == previous[AXIS_X] - cell[AXIS_X] &&
                        DIRECTION_NORMAL[side][AXIS_Y] == previous[AXIS_Y] - cell[AXIS_Y] &&
                        DIRECTION_NORMAL[side][AXIS_Z] == previous[AXIS_Z] - cell[AXIS_Z])
                    {
                        hit.face = side;
                    }
                }
            }

            return hit;
        }

        has_previous = true;
        memcpy(previous, cell, sizeof(previous));

        const s32 axis = t_next[AXIS_X] < t_next[AXIS_Y]
            ? (t_next[AXIS_X] < t_next[AXIS_Z] ? AXIS_X : AXIS_Z)
            : (t_next[AXIS_Y] < t_next[AXIS_Z] ? AXIS_Y : AXIS_Z);

        cell[axis] += step[axis];
        t_next[axis] += t_delta[axis];
    }

    return hit;
}

// Turns the camera and moves it nearer or farther as the input says, then recomputes its position
// and matrices for the work area.
static void
editor_update_camera(Editor *editor,
                     const Platform *platform,
                     const EditorLayout *layout)
{
    const f32 key_turn = EDITOR_CAMERA_KEY_SPEED * (f32)platform->frame_time;

    if (platform_button_is_down(platform, BUTTON_TYPE_MOUSE_2))
    {
        editor->camera_yaw -= EDITOR_CAMERA_DRAG_SPEED * (f32)platform->pointer_delta_x;
        editor->camera_pitch += EDITOR_CAMERA_DRAG_SPEED * (f32)platform->pointer_delta_y;
    }

    editor->camera_yaw += platform_button_is_down(platform, BUTTON_TYPE_A) ? key_turn : 0.0f;
    editor->camera_yaw -= platform_button_is_down(platform, BUTTON_TYPE_D) ? key_turn : 0.0f;
    editor->camera_pitch += platform_button_is_down(platform, BUTTON_TYPE_W) ? key_turn : 0.0f;
    editor->camera_pitch -= platform_button_is_down(platform, BUTTON_TYPE_S) ? key_turn : 0.0f;

    editor->camera_yaw = fmodf(editor->camera_yaw, 360.0f);
    editor->camera_pitch = f32_clamp(
        editor->camera_pitch,
        -EDITOR_CAMERA_PITCH_LIMIT,
        EDITOR_CAMERA_PITCH_LIMIT
    );
    editor->camera_distance = f32_clamp(
        editor->camera_distance * powf(EDITOR_CAMERA_ZOOM_STEP, platform->wheel_delta),
        EDITOR_CAMERA_DISTANCE_MIN,
        EDITOR_CAMERA_DISTANCE_MAX
    );

    const f32 yaw = f32_to_radians(editor->camera_yaw);
    const f32 pitch = f32_to_radians(editor->camera_pitch);
    const Vec3 target = vec3_make(0.0f, 0.0f, EDITOR_CAMERA_TARGET_HEIGHT);

    editor->camera_position = vec3_add(
        target,
        vec3_scale(
            editor->camera_distance,
            vec3_make(cosf(pitch) * cosf(yaw), cosf(pitch) * sinf(yaw), sinf(pitch))
        )
    );

    editor->view_matrix = mat4_look_at(
        editor->camera_position,
        target,
        vec3_make(0.0f, 0.0f, 1.0f)
    );
    editor->projection_matrix = mat4_projection(
        f32_to_radians(EDITOR_CAMERA_FIELD_OF_VIEW),
        layout->work.width / layout->work.height,
        EDITOR_CAMERA_NEAR_PLANE,
        EDITOR_CAMERA_FAR_PLANE
    );
}

// Finds the pixel or voxel the tool would act on under the pointer.
static void
editor_find_hover(Editor *editor,
                  const Platform *platform,
                  const EditorLayout *layout)
{
    int has_hover = false;
    s32 hover[AXIS_COUNT] = { 0, 0, 0 };

    editor->has_erase_hover = false;
    editor->has_face = false;

    if (editor_get_kind(editor) == DESIGN_KIND_PATTERN)
    {
        if (editor_rect_contains(layout->canvas, platform->pointer_x, platform->pointer_y))
        {
            const f32 scale = layout->canvas.width / (f32)PATTERN_DESIGN_SIZE;

            has_hover = true;
            hover[AXIS_X] = s32_min(
                s32_max((s32)((platform->pointer_x - layout->canvas.x) / scale), 0),
                PATTERN_DESIGN_SIZE - 1
            );
            hover[AXIS_Y] = s32_min(
                s32_max((s32)((platform->pointer_y - layout->canvas.y) / scale), 0),
                PATTERN_DESIGN_SIZE - 1
            );
        }
    }
    else if (editor_rect_contains(layout->work, platform->pointer_x, platform->pointer_y))
    {
        // The ray through the pointer, from the camera's own axes and field of view.
        const Vec3 target = vec3_make(0.0f, 0.0f, EDITOR_CAMERA_TARGET_HEIGHT);
        const Vec3 forward = vec3_normalize(vec3_subtract(target, editor->camera_position));
        const Vec3 right = vec3_normalize(vec3_cross(forward, vec3_make(0.0f, 0.0f, 1.0f)));
        const Vec3 up = vec3_cross(right, forward);
        const f32 tan_half = tanf(f32_to_radians(EDITOR_CAMERA_FIELD_OF_VIEW) / 2.0f);
        const f32 aspect = layout->work.width / layout->work.height;
        const f32 ndc_x = 2.0f * (platform->pointer_x - layout->work.x) / layout->work.width - 1.0f;
        const f32 ndc_y = (
            1.0f - 2.0f * (platform->pointer_y - layout->work.y) / layout->work.height
        );

        const Vec3 direction = vec3_normalize(
            vec3_add(
                forward,
                vec3_add(
                    vec3_scale(ndc_x * tan_half * aspect, right),
                    vec3_scale(ndc_y * tan_half, up)
                )
            )
        );

        const EditorRayHit hit = editor_cast_ray(
            &editor->voxel,
            vec3_scale((f32)CELL_SIZE_IN_PIXELS, editor->camera_position),
            direction
        );

        if (hit.has_place)
        {
            editor->has_face = true;
            editor->face_direction = hit.face;
            memcpy(editor->face_cell, hit.cell, sizeof(editor->face_cell));
        }

        if (hit.is_voxel)
        {
            editor->has_erase_hover = true;
            memcpy(editor->erase_hover, hit.voxel, sizeof(editor->erase_hover));
        }

        if (editor->tool == EDITOR_TOOL_PAINT && hit.has_place)
        {
            has_hover = true;
            memcpy(hover, hit.place, sizeof(hover));
        }
        else if (editor->tool != EDITOR_TOOL_PAINT && hit.is_voxel)
        {
            has_hover = true;
            memcpy(hover, hit.voxel, sizeof(hover));
        }
    }

    if (has_hover != editor->has_hover || memcmp(hover, editor->hover, sizeof(hover)) != 0)
    {
        editor->has_hover = has_hover;
        memcpy(editor->hover, hover, sizeof(hover));

        editor_touch(editor);
    }
}

// Uses the tool in hand on the pixel or voxel pointed at.
static void
editor_use_tool(Editor *editor)
{
    const s32 x = editor->hover[AXIS_X];
    const s32 y = editor->hover[AXIS_Y];
    const s32 z = editor->hover[AXIS_Z];

    if (!editor->has_hover)
    {
        return;
    }

    if (editor_get_kind(editor) == DESIGN_KIND_PATTERN)
    {
        if (editor->tool == EDITOR_TOOL_PICK)
        {
            editor_set_color(editor, pattern_design_get(&editor->pattern, x, y));
            editor_set_tool(editor, EDITOR_TOOL_PAINT);
        }
        else if (
            editor->tool == EDITOR_TOOL_PAINT &&
            pattern_design_paint(&editor->pattern, x, y, editor->color)
        )
        {
            editor_change(editor);
        }
        else if (
            editor->tool == EDITOR_TOOL_FILL &&
            pattern_design_fill(&editor->pattern, x, y, editor->color) > 0
        )
        {
            editor_change(editor);
        }

        return;
    }

    switch (editor->tool)
    {
        case EDITOR_TOOL_PAINT:
            if (voxel_design_paint(&editor->voxel, x, y, z, editor->color))
            {
                editor_change(editor);
            }
            break;

        case EDITOR_TOOL_FILL:
            if (voxel_design_fill(&editor->voxel, x, y, z, editor->color) > 0)
            {
                editor_change(editor);
            }
            break;

        case EDITOR_TOOL_PICK:
        {
            const s32 number = voxel_design_get(&editor->voxel, x, y, z);

            if (number != 0)
            {
                editor_set_color(editor, editor->voxel.color[number - 1]);
                editor_set_tool(editor, EDITOR_TOOL_PAINT);
            }
            break;
        }

        default:
            break;
    }
}

// Finds the shown button under the pointer and returns its row, or INDEX_NONE if there is none.
static s32
editor_find_hover_button(const Editor *editor,
                         const Platform *platform)
{
    for (s32 row = 0; row < EDITOR_BUTTON_COUNT; ++row)
    {
        const MenuRect rect = editor_get_button_rect(
            editor,
            row,
            (f32)platform->window_width,
            (f32)platform->window_height
        );

        if (
            editor_button_is_shown(editor, row) &&
            editor_rect_contains(rect, platform->pointer_x, platform->pointer_y)
        )
        {
            return row;
        }
    }

    return INDEX_NONE;
}

// Finds the swatch under the pointer and returns its row of DESIGN_PALETTE, or INDEX_NONE if
// there is none.
static s32
editor_find_swatch(const Platform *platform)
{
    for (s32 row = 0; row < DESIGN_PALETTE_COUNT; ++row)
    {
        const MenuRect rect = editor_get_swatch_rect(
            row,
            (f32)platform->window_width,
            (f32)platform->window_height
        );

        if (editor_rect_contains(rect, platform->pointer_x, platform->pointer_y))
        {
            return row;
        }
    }

    return INDEX_NONE;
}

// Does what a button asked for, apart from saving, which is for the application.
static void
editor_carry_out(Editor *editor,
                 const EditorAction action,
                 const char *asset_directory)
{
    switch (action)
    {
        case EDITOR_ACTION_TOOL_PAINT:
            editor_set_tool(editor, EDITOR_TOOL_PAINT);
            break;

        case EDITOR_ACTION_TOOL_PICK:
            editor_set_tool(editor, EDITOR_TOOL_PICK);
            break;

        case EDITOR_ACTION_TOOL_FILL:
            editor_set_tool(editor, EDITOR_TOOL_FILL);
            break;

        case EDITOR_ACTION_UNDO:
            editor_undo(editor);
            break;

        case EDITOR_ACTION_REDO:
            editor_redo(editor);
            break;

        case EDITOR_ACTION_RESET_PALETTE:
            memcpy(editor->palette, DESIGN_PALETTE, sizeof(editor->palette));
            editor->is_palette_modified = true;

            if (editor->swatch != INDEX_NONE)
            {
                editor_set_color(editor, editor->palette[editor->swatch]);
            }
            break;

        case EDITOR_ACTION_TEMPLATE:
            if (
                culture_load_template(
                    editor->target,
                    editor->nation_type,
                    asset_directory,
                    &editor->voxel,
                    &editor->pattern
                )
            )
            {
                editor_change(editor);
            }
            break;

        case EDITOR_ACTION_BACK:
            editor->is_open = false;
            editor->is_stroking = false;
            editor->is_erasing = false;
            editor->pressed_button = INDEX_NONE;
            break;

        default:
            break;
    }
}

// Runs one frame of the editor while it is open. The tab button or Back leaves it, the mouse works
// the swatches and buttons and the color picker, the right mouse button dragged (or W A S D) turns
// the camera around a voxel design and the wheel moves it nearer or farther. The left mouse button
// uses the tool on the design: on a pattern, holding it paints a stroke, and on a voxel design each
// press acts once, while a short right click erases the voxel it was pressed on. Undo and Redo, or
// Control (Command) with Z, and with Shift and Z or with Y, step through the history, a whole
// stroke being one step. Template starts the copy over from the tribe's template.
void
editor_update(Editor *editor,
              const Platform *platform,
              const char *asset_directory)
{
    editor->action = EDITOR_ACTION_NONE;

    if (!editor->is_open)
    {
        return;
    }

    const EditorLayout layout = editor_get_layout(
        (f32)platform->window_width,
        (f32)platform->window_height
    );

    if (editor_get_kind(editor) == DESIGN_KIND_VOXEL)
    {
        editor_update_camera(editor, platform, &layout);
    }

    editor_find_hover(editor, platform, &layout);

    editor->hover_button = editor_find_hover_button(editor, platform);

    if (platform_button_is_pressed(platform, BUTTON_TYPE_MOUSE_1))
    {
        const s32 swatch = editor_find_swatch(platform);

        editor->pressed_button = editor->hover_button;

        if (swatch != INDEX_NONE)
        {
            editor_set_color(editor, editor->palette[swatch]);

            // Choosing a color is choosing to paint with it.
            editor_set_tool(editor, EDITOR_TOOL_PAINT);
        }
        else if (editor_rect_contains(layout.shade, platform->pointer_x, platform->pointer_y))
        {
            editor->mix = EDITOR_MIX_SHADE;
        }
        else if (editor_rect_contains(layout.hue, platform->pointer_x, platform->pointer_y))
        {
            editor->mix = EDITOR_MIX_HUE;
        }
        else if (editor->hover_button == INDEX_NONE && editor->has_hover)
        {
            editor->is_stroking = true;

            editor_use_tool(editor);
        }
    }
    else if (editor->is_stroking && platform_button_is_down(platform, BUTTON_TYPE_MOUSE_1))
    {
        // A stroke paints every pixel it passes over; a voxel is placed once per
        // press, since a new voxel is itself something to place against.
        if (editor_get_kind(editor) == DESIGN_KIND_PATTERN && editor->tool == EDITOR_TOOL_PAINT)
        {
            editor_use_tool(editor);
        }
    }

    // A press in the picker mixes for as long as it is held, even off the picker.
    if (editor->mix != EDITOR_MIX_NONE && platform_button_is_down(platform, BUTTON_TYPE_MOUSE_1))
    {
        const f32 across = f32_clamp(
            (platform->pointer_x - layout.shade.x) / layout.shade.width,
            0.0f,
            1.0f
        );

        if (editor->mix == EDITOR_MIX_SHADE)
        {
            const f32 down = f32_clamp(
                (platform->pointer_y - layout.shade.y) / layout.shade.height,
                0.0f,
                1.0f
            );

            editor_mix_color(editor, editor->hue, across, 1.0f - down);
        }
        else
        {
            editor_mix_color(editor, across, editor->saturation, editor->value);
        }
    }

    // A right click erases; a right drag only turns the camera.
    if (editor_get_kind(editor) == DESIGN_KIND_VOXEL)
    {
        if (platform_button_is_pressed(platform, BUTTON_TYPE_MOUSE_2))
        {
            editor->is_erasing = editor->has_erase_hover;
            editor->drag_distance = 0.0f;
            memcpy(editor->erase_target, editor->erase_hover, sizeof(editor->erase_target));
        }
        else if (platform_button_is_down(platform, BUTTON_TYPE_MOUSE_2))
        {
            editor->drag_distance += (
                fabsf((f32)platform->pointer_delta_x) +
                fabsf((f32)platform->pointer_delta_y)
            );

            if (editor->drag_distance > EDITOR_CLICK_DRAG_LIMIT)
            {
                editor->is_erasing = false;
            }
        }

        if (platform_button_is_released(platform, BUTTON_TYPE_MOUSE_2))
        {
            if (
                editor->is_erasing &&
                voxel_design_erase(
                    &editor->voxel,
                    editor->erase_target[AXIS_X],
                    editor->erase_target[AXIS_Y],
                    editor->erase_target[AXIS_Z]
                )
            )
            {
                editor_change(editor);
            }

            editor->is_erasing = false;
        }
    }

    if (platform_button_is_released(platform, BUTTON_TYPE_MOUSE_1))
    {
        if (
            editor->pressed_button != INDEX_NONE &&
            editor->pressed_button == editor->hover_button
        )
        {
            editor->action = EDITOR_BUTTON_TABLE[editor->pressed_button].action;
        }

        editor->pressed_button = INDEX_NONE;
        editor->is_stroking = false;
        editor->mix = EDITOR_MIX_NONE;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_TAB))
    {
        editor->action = EDITOR_ACTION_BACK;
    }

    if (platform_button_is_down(platform, BUTTON_TYPE_CONTROL))
    {
        if (platform_button_is_pressed(platform, BUTTON_TYPE_Z))
        {
            editor->action = platform_button_is_down(platform, BUTTON_TYPE_SHIFT)
                ? EDITOR_ACTION_REDO
                : EDITOR_ACTION_UNDO;
        }
        else if (platform_button_is_pressed(platform, BUTTON_TYPE_Y))
        {
            editor->action = EDITOR_ACTION_REDO;
        }
    }

    editor_carry_out(editor, editor->action, asset_directory);

    // A change is kept once the press that made it is let go: a stroke is one step.
    if (editor->is_open && editor->has_unkept_change && !editor->is_stroking)
    {
        editor_keep(editor);
    }
}

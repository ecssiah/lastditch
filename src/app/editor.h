#ifndef APP_EDITOR_H
#define APP_EDITOR_H

#include "app/culture.h"
#include "app/design.h"
#include "app/menu.h"
#include "core/geometry.h"
#include "core/types.h"
#include "platform/platform.h"

#define EDITOR_BUTTON_COUNT 9
#define EDITOR_SWATCH_COLUMNS 4
#define EDITOR_HISTORY_CAPACITY 32
#define EDITOR_SHADE_BAND_COUNT 12
#define EDITOR_HUE_BAND_COUNT 6
#define EDITOR_PALETTE_SAVE_NAME "palette.txt"

#define EDITOR_CAMERA_FIELD_OF_VIEW 40.0f
#define EDITOR_CAMERA_DRAG_SPEED 0.4f
#define EDITOR_CAMERA_KEY_SPEED 90.0f
#define EDITOR_CAMERA_PITCH_LIMIT 85.0f
#define EDITOR_CAMERA_ZOOM_STEP 0.9f
#define EDITOR_CAMERA_DISTANCE_MIN 0.4f
#define EDITOR_CAMERA_DISTANCE_MAX 4.0f
#define EDITOR_CLICK_DRAG_LIMIT 6.0f

typedef enum EditorTool
{
    EDITOR_TOOL_PAINT,
    EDITOR_TOOL_PICK,
    EDITOR_TOOL_FILL,
    EDITOR_TOOL_COUNT
} EditorTool;

typedef enum EditorAction
{
    EDITOR_ACTION_NONE,
    EDITOR_ACTION_TOOL_PAINT,
    EDITOR_ACTION_TOOL_PICK,
    EDITOR_ACTION_TOOL_FILL,
    EDITOR_ACTION_UNDO,
    EDITOR_ACTION_REDO,
    EDITOR_ACTION_RESET_PALETTE,
    EDITOR_ACTION_TEMPLATE,
    EDITOR_ACTION_SAVE,
    EDITOR_ACTION_BACK
} EditorAction;

typedef enum EditorButtonPlace
{
    EDITOR_BUTTON_PLACE_TOOL,
    EDITOR_BUTTON_PLACE_FOOTER,
    EDITOR_BUTTON_PLACE_PICKER
} EditorButtonPlace;

typedef struct EditorButtonRecord
{
    const char *text;
    EditorAction action;
    EditorButtonPlace place;
    u8 is_for_pattern;
    u8 is_for_voxel;
} EditorButtonRecord;

extern const EditorButtonRecord EDITOR_BUTTON_RECORD[EDITOR_BUTTON_COUNT];

typedef struct EditorLayout
{
    MenuRect header;
    MenuRect side;
    MenuRect picker;
    MenuRect shade;
    MenuRect hue;
    MenuRect footer;
    MenuRect work;
    MenuRect canvas;
    MenuRect current_color;
} EditorLayout;

typedef struct EditorRayHit
{
    int is_voxel;
    s32 voxel[AXIS_COUNT];
    int has_place;
    s32 place[AXIS_COUNT];
    s32 cell[AXIS_COUNT];
    s32 face;
} EditorRayHit;

typedef enum EditorMix
{
    EDITOR_MIX_NONE,
    EDITOR_MIX_SHADE,
    EDITOR_MIX_HUE
} EditorMix;

typedef struct Editor
{
    int is_open;
    DesignTarget target;
    NationType nation_type;
    VoxelDesign voxel;
    PatternDesign pattern;
    s32 revision;
    s32 view_revision;
    int is_modified;
    u8 color[DESIGN_COLOR_CHANNELS];
    s32 swatch;
    u8 palette[DESIGN_PALETTE_COUNT][DESIGN_COLOR_CHANNELS];
    int is_palette_modified;
    f32 hue;
    f32 saturation;
    f32 value;
    EditorMix mix;
    VoxelDesign history_voxel[EDITOR_HISTORY_CAPACITY];
    PatternDesign history_pattern[EDITOR_HISTORY_CAPACITY];
    s32 history_first;
    s32 history_count;
    s32 history_cursor;
    int has_unkept_change;
    EditorTool tool;
    f32 camera_yaw;
    f32 camera_pitch;
    f32 camera_distance;
    Vec3 camera_position;
    Mat4 view_matrix;
    Mat4 projection_matrix;
    int has_hover;
    s32 hover[AXIS_COUNT];
    int has_erase_hover;
    s32 erase_hover[AXIS_COUNT];
    int has_face;
    s32 face_cell[AXIS_COUNT];
    s32 face_direction;
    int is_erasing;
    s32 erase_target[AXIS_COUNT];
    f32 drag_distance;
    s32 hover_button;
    s32 pressed_button;
    int is_stroking;
    EditorAction action;
} Editor;

void editor_init(Editor *editor);

int editor_undo(Editor *editor);

int editor_redo(Editor *editor);

void editor_mix_color(Editor *editor,
                      f32 hue,
                      f32 saturation,
                      f32 value);

void editor_hsv_to_rgb(f32 hue,
                       f32 saturation,
                       f32 value,
                       u8 *color);

int editor_load_palette(Editor *editor,
                        const char *path);

int editor_save_palette(Editor *editor,
                        const char *path);

void editor_open(Editor *editor,
                 DesignTarget target,
                 NationType nation_type,
                 Culture *culture);

DesignKind editor_get_kind(const Editor *editor);

int editor_button_is_shown(const Editor *editor,
                           s32 button);

EditorLayout editor_get_layout(f32 width,
                               f32 height);

MenuRect editor_get_swatch_rect(s32 swatch,
                                f32 width,
                                f32 height);

MenuRect editor_get_button_rect(const Editor *editor,
                                s32 button,
                                f32 width,
                                f32 height);

EditorAction editor_get_tool_action(EditorTool tool);

EditorRayHit editor_cast_ray(const VoxelDesign *design,
                             Vec3 origin,
                             Vec3 direction);

void editor_update(Editor *editor,
                   const Platform *platform,
                   const char *asset_directory);

#endif

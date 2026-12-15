// ============================================================================
// File:    src/app/editor.h
// Layer:   app
// Purpose: The design editor: where the player makes one of their tribe's designs
//          (app/design.h), told what it is for as they make it. A pattern is
//          painted pixel by pixel on a flat canvas; a voxel design is built voxel
//          by voxel on the head of a figure the player turns around. Either way the
//          player works on a copy: the tribe takes it on only when it is saved.
//          The editor's state, layout and input are here; drawing it is the job of
//          app/screen.h and app/render.h.
// ============================================================================

#ifndef APP_EDITOR_H
#define APP_EDITOR_H

#include "app/culture.h"
#include "app/design.h"
#include "app/menu.h"
#include "core/geometry.h"
#include "core/types.h"
#include "platform/platform.h"

// ----------------------------------------------------------------------------
// Constants: editor table sizes
// Purpose:   Row counts of the editor reference tables whose size is not given by
//            an enum.
// ----------------------------------------------------------------------------
// Rows of EDITOR_BUTTON_TABLE.
#define EDITOR_BUTTON_COUNT 9
// Columns of the palette's grid of swatches.
#define EDITOR_SWATCH_COLUMNS 4
// States of a design the editor keeps to undo back to, the current one included.
#define EDITOR_HISTORY_CAPACITY 32
// Bands the color picker's shade square is drawn in, across its width.
#define EDITOR_SHADE_BAND_COUNT 12
// Bands the color picker's hue bar is drawn in: one per sixth of the color wheel.
#define EDITOR_HUE_BAND_COUNT 6
// Name of the file the player's palette is kept in, in their own directory.
#define EDITOR_PALETTE_SAVE_NAME "palette.txt"

// ----------------------------------------------------------------------------
// Constants: editor camera
// Purpose:   How the camera that looks at a voxel design moves, in degrees and
//            cells.
// ----------------------------------------------------------------------------
// Vertical field of view, in degrees.
#define EDITOR_CAMERA_FIELD_OF_VIEW 40.0f
// Degrees the camera turns per pixel the pointer is dragged.
#define EDITOR_CAMERA_DRAG_SPEED 0.4f
// Degrees the camera turns per second while a key turns it.
#define EDITOR_CAMERA_KEY_SPEED 90.0f
// Steepest the camera looks up or down at the design.
#define EDITOR_CAMERA_PITCH_LIMIT 85.0f
// Share of its distance the camera keeps for each step of the mouse wheel.
#define EDITOR_CAMERA_ZOOM_STEP 0.9f
// Nearest the camera comes to the design.
#define EDITOR_CAMERA_DISTANCE_MIN 0.4f
// Farthest the camera goes from the design.
#define EDITOR_CAMERA_DISTANCE_MAX 4.0f
// Farthest the pointer may move, in pixels, between pressing and releasing the
// right mouse button for the press to erase rather than turn the camera.
#define EDITOR_CLICK_DRAG_LIMIT 6.0f

// ----------------------------------------------------------------------------
// Enum:    EditorTool
// Purpose: What a left click on the design does. A right click on a voxel design
//          always erases the voxel pointed at.
// ----------------------------------------------------------------------------
typedef enum EditorTool
{
    // Fill a pixel, or the voxel against the face pointed at, with the color.
    EDITOR_TOOL_PAINT,
    // Take the color of the pixel or voxel pointed at, then paint with it.
    EDITOR_TOOL_PICK,
    // Give the color to the pixel or voxel pointed at and to every one joined to
    // it, side to side, through pixels or voxels of the color it had.
    EDITOR_TOOL_FILL,
    // Number of tools.
    EDITOR_TOOL_COUNT
} EditorTool;

// ----------------------------------------------------------------------------
// Enum:    EditorAction
// Purpose: What an editor button asks for.
// ----------------------------------------------------------------------------
typedef enum EditorAction
{
    // Nothing.
    EDITOR_ACTION_NONE,
    // Use the Paint tool.
    EDITOR_ACTION_TOOL_PAINT,
    // Use the Pick tool.
    EDITOR_ACTION_TOOL_PICK,
    // Use the Fill tool.
    EDITOR_ACTION_TOOL_FILL,
    // Go back one change of the design.
    EDITOR_ACTION_UNDO,
    // Go forward again one change that was undone.
    EDITOR_ACTION_REDO,
    // Give every swatch of the palette its color from DESIGN_PALETTE again.
    EDITOR_ACTION_RESET_PALETTE,
    // Start the design over from the tribe's template.
    EDITOR_ACTION_TEMPLATE,
    // Give the design to the tribe, for the application to carry out.
    EDITOR_ACTION_SAVE,
    // Leave the editor, dropping what was not saved.
    EDITOR_ACTION_BACK
} EditorAction;

// ----------------------------------------------------------------------------
// Enum:    EditorButtonPlace
// Purpose: Where an editor button sits.
// ----------------------------------------------------------------------------
typedef enum EditorButtonPlace
{
    // In the row of tools, below the palette.
    EDITOR_BUTTON_PLACE_TOOL,
    // In the footer, from the right edge of the screen.
    EDITOR_BUTTON_PLACE_FOOTER,
    // In the color picker's column, below the picker.
    EDITOR_BUTTON_PLACE_PICKER
} EditorButtonPlace;

// ----------------------------------------------------------------------------
// Record:  EditorButtonRecord
// Purpose: Row type of EDITOR_BUTTON_TABLE.
// ----------------------------------------------------------------------------
typedef struct EditorButtonRecord
{
    // Text shown on the button.
    const char *text;

    // What pressing the button does.
    EditorAction action;

    // Where the button sits.
    EditorButtonPlace place;

    // Non-zero when the button is shown for a pattern.
    u8 is_for_pattern;

    // Non-zero when the button is shown for a voxel design.
    u8 is_for_voxel;
} EditorButtonRecord;

// ----------------------------------------------------------------------------
// Reference: EDITOR_BUTTON_TABLE
// Purpose:   The buttons of the editor. Adding a button is adding a row.
// Key:       row number
// Order:     tools from the top, then the footer's buttons from the right, then the
//            picker's
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const EditorButtonRecord EDITOR_BUTTON_TABLE[EDITOR_BUTTON_COUNT];

// ----------------------------------------------------------------------------
// Record:  EditorLayout
// Purpose: Where the parts of the editor lie on a screen of a given size, shared by
//          drawing and by testing where the pointer is.
// ----------------------------------------------------------------------------
typedef struct EditorLayout
{
    // The band across the top: the design's name and purpose.
    MenuRect header;

    // The column at the left: the palette and the tools.
    MenuRect side;

    // The column at the right: the color picker.
    MenuRect picker;

    // The picker's square of shades of one hue: saturation grows to the right and
    // brightness upward.
    MenuRect shade;

    // The picker's bar of hues, from red at the left around the color wheel.
    MenuRect hue;

    // The band across the bottom: how to work and the footer's buttons.
    MenuRect footer;

    // What is left: the view of a voxel design, or the room around a pattern.
    MenuRect work;

    // The pattern's canvas: the largest square in the work area that is a whole
    // number of screen pixels to a pattern pixel.
    MenuRect canvas;

    // The current color, above the swatches.
    MenuRect current_color;
} EditorLayout;

// ----------------------------------------------------------------------------
// Record:  EditorRayHit
// Purpose: What a ray from the camera meets in a voxel design.
// ----------------------------------------------------------------------------
typedef struct EditorRayHit
{
    // Non-zero when the ray meets a filled voxel.
    int is_voxel;

    // The filled voxel met.
    s32 voxel[AXIS_COUNT];

    // Non-zero when an empty voxel lies against what the ray met, a filled voxel
    // or the wearer's head, on the side the ray came from.
    int has_place;

    // That empty voxel: where painting puts a new voxel.
    s32 place[AXIS_COUNT];

    // The voxel met, filled or of the head, when has_place is set.
    s32 cell[AXIS_COUNT];

    // [FK -> Direction] The side of cell the ray came in through, which faces
    // place, when has_place is set.
    s32 face;
} EditorRayHit;

// ----------------------------------------------------------------------------
// Enum:    EditorMix
// Purpose: Which part of the color picker a held mouse press is dragging.
// ----------------------------------------------------------------------------
typedef enum EditorMix
{
    // None.
    EDITOR_MIX_NONE,
    // The shade square: saturation and brightness.
    EDITOR_MIX_SHADE,
    // The hue bar.
    EDITOR_MIX_HUE
} EditorMix;

// ----------------------------------------------------------------------------
// State:   Editor
// Purpose: State of the design editor: which design is open, the copy being worked
//          on, the color and tool in hand, the camera and what the pointer is on.
//          Two revisions are counted for those who show the editor: revision when
//          the design changes, view_revision when anything drawn on the canvas does.
//          The history keeps the states of the copy to undo back to: a ring of
//          history_count states from history_first, of which history_cursor is the
//          one shown, and those after it are what undo has gone back over. The
//          palette is the player's own, edited with the color picker.
// ----------------------------------------------------------------------------
typedef struct Editor
{
    // True while the editor is shown and holds the player's input.
    int is_open;

    // What the open design is for.
    DesignTarget target;

    // Nation whose design is open: the player's.
    NationType nation_type;

    // The copy of a voxel design being worked on.
    VoxelDesign voxel;

    // The copy of a pattern being worked on.
    PatternDesign pattern;

    // Counted up whenever the copy changes.
    s32 revision;

    // Counted up whenever the copy, the pixel pointed at, the color or the tool
    // changes.
    s32 view_revision;

    // True when the copy has changes that were not saved.
    int is_modified;

    // Color in hand: red, green and blue.
    u8 color[DESIGN_COLOR_CHANNELS];

    // [FK -> palette row] Swatch of the color in hand, or TABLE_ROW_NONE for a
    // color picked from the design.
    s32 swatch;

    // The player's palette: red, green and blue of each swatch.
    u8 palette[DESIGN_PALETTE_COUNT][DESIGN_COLOR_CHANNELS];

    // True when the palette has changes that were not written to its file.
    int is_palette_modified;

    // Hue of the color in hand, from 0 to 1 around the color wheel. Kept apart
    // from color so that a gray keeps the hue it was mixed from.
    f32 hue;

    // Saturation of the color in hand, from 0 to 1.
    f32 saturation;

    // Brightness of the color in hand, from 0 to 1.
    f32 value;

    // Which part of the color picker a held press is dragging.
    EditorMix mix;

    // States of a voxel design to undo back to; a ring, see history_first.
    VoxelDesign history_voxel[EDITOR_HISTORY_CAPACITY];

    // States of a pattern to undo back to; a ring, see history_first.
    PatternDesign history_pattern[EDITOR_HISTORY_CAPACITY];

    // Row of the oldest state kept.
    s32 history_first;

    // States kept.
    s32 history_count;

    // Position of the state shown, counted from the oldest.
    s32 history_cursor;

    // True when the copy has changed since its state was last kept: during a
    // stroke, until the press is let go.
    int has_unkept_change;

    // Tool in hand.
    EditorTool tool;

    // Heading of the camera around the design, in degrees: 0 looks from +X.
    f32 camera_yaw;

    // Height of the camera above the design, in degrees.
    f32 camera_pitch;

    // Distance of the camera from the point it looks at, in cells.
    f32 camera_distance;

    // Camera position, in cells from the point the design stands on.
    Vec3 camera_position;

    // Design-to-view transform of the camera.
    Mat4 view_matrix;

    // View-to-clip transform of the camera, for the work area.
    Mat4 projection_matrix;

    // True when the pointer is on a pixel or voxel the tool would act on.
    int has_hover;

    // That pixel (x, y) or voxel (x, y, z).
    s32 hover[AXIS_COUNT];

    // True when the pointer is on a filled voxel, which a right click erases.
    int has_erase_hover;

    // That voxel.
    s32 erase_hover[AXIS_COUNT];

    // True when the pointer is on a side of a voxel of the design or of the head
    // that a new voxel can be put against: the side shown highlighted.
    int has_face;

    // The voxel, filled or of the head, whose side the pointer is on.
    s32 face_cell[AXIS_COUNT];

    // [FK -> Direction] Which side of it.
    s32 face_direction;

    // True while a right mouse press that began on a filled voxel is held and has
    // not yet moved far enough to be a drag.
    int is_erasing;

    // The voxel that press erases when it is released.
    s32 erase_target[AXIS_COUNT];

    // Distance the pointer has moved, in pixels, since the right mouse button went
    // down.
    f32 drag_distance;

    // [FK -> EDITOR_BUTTON_TABLE row] Button under the pointer, or TABLE_ROW_NONE.
    s32 hover_button;

    // [FK -> EDITOR_BUTTON_TABLE row] Button the held mouse press began on, or
    // TABLE_ROW_NONE.
    s32 pressed_button;

    // True while a mouse press that began on the design is held.
    int is_stroking;

    // What a button asked for this frame, for the application to carry out.
    EditorAction action;
} Editor;

// ----------------------------------------------------------------------------
// Function: editor_init
// Purpose:  Closes the editor and gives the palette the colors of DESIGN_PALETTE.
// Params:   editor - editor state to initialise
// Returns:  nothing
// Reads:    DESIGN_PALETTE
// Writes:   editor
// ----------------------------------------------------------------------------
void editor_init(Editor *editor);

// ----------------------------------------------------------------------------
// Function: editor_undo
// Purpose:  Takes the copy back to the state it had before its last change.
// Params:   editor - editor state
// Returns:  true when there was a change to undo.
// Reads:    editor's history
// Writes:   editor: the copy, history_cursor, revisions, is_modified
// ----------------------------------------------------------------------------
int editor_undo(Editor *editor);

// ----------------------------------------------------------------------------
// Function: editor_redo
// Purpose:  Makes again the last change undone, if no new change came since.
// Params:   editor - editor state
// Returns:  true when there was a change to redo.
// Reads:    editor's history
// Writes:   editor: the copy, history_cursor, revisions, is_modified
// ----------------------------------------------------------------------------
int editor_redo(Editor *editor);

// ----------------------------------------------------------------------------
// Function: editor_mix_color
// Purpose:  Puts the color of a hue, saturation and brightness in hand, and gives it
//           to the swatch in hand, if there is one.
// Params:   editor     - editor state
//           hue        - from 0 to 1 around the color wheel, red at 0
//           saturation - from 0 to 1
//           value      - brightness, from 0 to 1
// Returns:  nothing
// Reads:    editor.swatch
// Writes:   editor: hue, saturation, value, color, palette, is_palette_modified,
//           view_revision
// ----------------------------------------------------------------------------
void editor_mix_color(Editor *editor,
                      f32 hue,
                      f32 saturation,
                      f32 value);

// ----------------------------------------------------------------------------
// Function: editor_hsv_to_rgb
// Purpose:  Converts a hue, saturation and brightness to red, green and blue.
// Params:   hue        - from 0 to 1 around the color wheel, red at 0
//           saturation - from 0 to 1
//           value      - from 0 to 1
//           color      - receives red, green and blue, from 0 to 255
// Returns:  nothing
// Reads:    arguments only
// Writes:   color
// ----------------------------------------------------------------------------
void editor_hsv_to_rgb(f32 hue,
                       f32 saturation,
                       f32 value,
                       u8 *color);

// ----------------------------------------------------------------------------
// Function: editor_load_palette
// Purpose:  Reads the player's palette: one line of "<red> <green> <blue>" per
//           swatch, in order.
// Params:   editor - editor state
//           path   - path of the file
// Returns:  true when the file held a color for every swatch; the palette is left
//           as it was otherwise.
// Reads:    the file at path
// Writes:   editor.palette
// ----------------------------------------------------------------------------
int editor_load_palette(Editor *editor,
                        const char *path);

// ----------------------------------------------------------------------------
// Function: editor_save_palette
// Purpose:  Writes the player's palette in the format editor_load_palette reads.
// Params:   editor - editor state
//           path   - path of the file; replaced if it exists
// Returns:  true when the file was written.
// Reads:    editor.palette
// Writes:   the file at path; editor.is_palette_modified
// ----------------------------------------------------------------------------
int editor_save_palette(Editor *editor,
                        const char *path);

// ----------------------------------------------------------------------------
// Function: editor_open
// Purpose:  Opens the editor on a copy of the design a nation has for a target,
//           with the first swatch's color, the Paint tool, the camera in front of
//           the design and a history of only the state it opened in.
// Params:   editor      - editor state
//           target      - what the design is for
//           nation_type - nation whose design is opened
//           culture     - source of the design
// Returns:  nothing
// Reads:    culture, editor.palette
// Writes:   editor
// ----------------------------------------------------------------------------
void editor_open(Editor *editor,
                 DesignTarget target,
                 NationType nation_type,
                 Culture *culture);

// ----------------------------------------------------------------------------
// Function: editor_get_kind
// Purpose:  Finds what the open design is made of.
// Params:   editor - editor state
// Returns:  The kind of the open design's target.
// Reads:    editor.target, DESIGN_TARGET_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
DesignKind editor_get_kind(const Editor *editor);

// ----------------------------------------------------------------------------
// Function: editor_button_is_shown
// Purpose:  Tests whether a button is shown for the open design.
// Params:   editor - editor state
//           button - row of EDITOR_BUTTON_TABLE
// Returns:  true when the button is shown.
// Reads:    editor.target, EDITOR_BUTTON_TABLE, DESIGN_TARGET_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
int editor_button_is_shown(const Editor *editor,
                           s32 button);

// ----------------------------------------------------------------------------
// Function: editor_get_layout
// Purpose:  Computes where the parts of the editor lie on a screen.
// Params:   width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  The layout.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
EditorLayout editor_get_layout(f32 width,
                               f32 height);

// ----------------------------------------------------------------------------
// Function: editor_get_swatch_rect
// Purpose:  Computes where a swatch of the palette lies on a screen, in a grid of
//           EDITOR_SWATCH_COLUMNS below the current color.
// Params:   swatch - row of DESIGN_PALETTE
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  The swatch's rectangle.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
MenuRect editor_get_swatch_rect(s32 swatch,
                                f32 width,
                                f32 height);

// ----------------------------------------------------------------------------
// Function: editor_get_button_rect
// Purpose:  Computes where a button lies on a screen: a tool after the tools before
//           it in the table, or a footer button after those before it from the
//           right. Buttons that are not shown take no room.
// Params:   editor - editor state, for which buttons are shown
//           button - row of EDITOR_BUTTON_TABLE
//           width  - width of the screen, in pixels
//           height - height of the screen, in pixels
// Returns:  The button's rectangle.
// Reads:    editor.target, EDITOR_BUTTON_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
MenuRect editor_get_button_rect(const Editor *editor,
                                s32 button,
                                f32 width,
                                f32 height);

// ----------------------------------------------------------------------------
// Function: editor_get_tool_action
// Purpose:  Finds the action of the button that selects a tool.
// Params:   tool - the tool
// Returns:  The action.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
EditorAction editor_get_tool_action(EditorTool tool);

// ----------------------------------------------------------------------------
// Function: editor_cast_ray
// Purpose:  Follows a ray through the voxels of a design, voxel by voxel, to the
//           first filled voxel or voxel of the wearer's head it meets.
// Params:   design    - design to look into
//           origin    - start of the ray, in pixels of the design's coordinates
//           direction - unit vector the ray runs along
// Returns:  What the ray meets.
// Reads:    design.voxel, DESIGN_HEAD_BOX
// Writes:   nothing
// Notes:    A ray that leaves the volume before it meets anything meets nothing;
//           nothing is placed against the outside of the volume.
// ----------------------------------------------------------------------------
EditorRayHit editor_cast_ray(const VoxelDesign *design,
                             Vec3 origin,
                             Vec3 direction);

// ----------------------------------------------------------------------------
// Function: editor_update
// Purpose:  Runs one frame of the editor while it is open: BUTTON_TYPE_TAB or Back
//           leaves it, the mouse works the swatches and buttons, the right mouse
//           button dragged (or W A S D) turns the camera around a voxel design and
//           the wheel brings it nearer or farther, and the left mouse button uses
//           the tool on the design. On a pattern, holding it paints a stroke; on a
//           voxel design, each press acts once. Dragging in the color picker
//           mixes the color in hand. Undo and Redo, or Control (Command) with Z, and
//           with Shift and Z or with Y, step through the history; a whole stroke is
//           one step. On a voxel design, a right click
//           (pressed and released within EDITOR_CLICK_DRAG_LIMIT) erases the voxel
//           it was pressed on. Template starts the copy over from the tribe's
//           template.
// Params:   editor          - editor state
//           platform        - source of button, pointer and wheel input, of the
//                             drawable size and of the frame time
//           asset_directory - the assets directory, ending with a separator, where
//                             the templates are
// Returns:  nothing
// Reads:    platform; editor.palette, DESIGN_PALETTE, EDITOR_BUTTON_TABLE, the
//           template files
// Writes:   editor
// ----------------------------------------------------------------------------
void editor_update(Editor *editor,
                   const Platform *platform,
                   const char *asset_directory);

#endif

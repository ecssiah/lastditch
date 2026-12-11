// ============================================================================
// File:    src/app/debug.h
// Layer:   app
// Purpose: Debug mode: a control scheme for development, kept apart from the
//          game. The ~ key enters and leaves it. In it the player still drives the
//          judge, so its actions can be watched up close, and a command line
//          turns debug options on and off ("set flying 1"): the free camera, the
//          overlay lines of the areas and links and of the routes, and the text
//          that says where the camera is. It also spawns what the camera looks at
//          ("spawn agent lion military"): any block, any station, a tribe's agent
//          of any class, or a raider of any level, so that what they do can be
//          watched without waiting for it to happen in play. Nothing here is
//          reached without DEBUG_TOOLS_ENABLED.
// ============================================================================

#ifndef APP_DEBUG_H
#define APP_DEBUG_H

#include "app/data/render/vertex.h"
#include "app/population.h"
#include "app/world.h"
#include "core/color.h"
#include "core/geometry.h"
#include "core/types.h"
#include "platform/platform.h"

// ----------------------------------------------------------------------------
// Table:    DebugVertexTable
// Purpose:  The debug lines to draw, stored directly in the vertex format
//           the renderer uploads: two consecutive rows are the two end
//           points of one line. The lines of the areas and links come first
//           and never change; the lines of the routes follow them and are
//           rebuilt every frame.
// Key:      row number; line L owns rows 2L and 2L + 1
// Order:    the order in which the lines were added
// Lifetime: storage taken from the renderer's arena by debug_init, which also
//           fills the lines of the areas; debug_update refills the routes every
//           frame, leaving out what does not fit; read by the renderer every frame
// ----------------------------------------------------------------------------
typedef struct DebugVertexTable
{
    // Number of vertices stored; always even.
    s32 row_count;
    // Number of vertices the column can hold.
    s32 row_capacity;
    // End point position and color, in GPU layout.
    DebugVertex *vertex;
} DebugVertexTable;

// ----------------------------------------------------------------------------
// Constants: debug command line
// Purpose:   Longest texts of the command line.
// ----------------------------------------------------------------------------
// Longest command, with terminator.
#define DEBUG_COMMAND_CAPACITY 64
// Longest answer to a command, with terminator.
#define DEBUG_REPLY_CAPACITY 96
// Farthest the camera can look to spawn something, in cells.
#define DEBUG_SPAWN_RANGE 48.0f

// ----------------------------------------------------------------------------
// Enum:    DebugSpawnKind
// Purpose: Domain of DebugSpawnRequest.kind: what the "spawn" command asked for.
// ----------------------------------------------------------------------------
typedef enum DebugSpawnKind
{
    // Nothing waits to be spawned.
    DEBUG_SPAWN_KIND_NONE,
    // A block, in the empty cell in front of the one looked at.
    DEBUG_SPAWN_KIND_BLOCK,
    // A station's block, where a block would go.
    DEBUG_SPAWN_KIND_STATION,
    // An agent of a tribe, standing on the floor looked at.
    DEBUG_SPAWN_KIND_AGENT,
    // A raider, standing on the floor looked at.
    DEBUG_SPAWN_KIND_RAIDER,
    // A raider riding in on a hoverbike, to the breach nearest where the camera
    // looks.
    DEBUG_SPAWN_KIND_HOVERBIKE
} DebugSpawnKind;

// ----------------------------------------------------------------------------
// Record:  DebugSpawnRequest
// Purpose: What the "spawn" command asked for, waiting for debug_apply_spawn to
//          put it in the world where the camera looks.
// ----------------------------------------------------------------------------
typedef struct DebugSpawnRequest
{
    // DebugSpawnKind of the request.
    u8 kind;
    // Block of a block or station.
    BlockType block_type;
    // Nation of an agent.
    NationType nation;
    // SpecializationType of an agent, or SPECIALIZATION_NONE.
    u8 specialization;
    // Level of a raider, or 0 for the level of the floor it is put on.
    s32 level;
    // Non-zero for an agent or raider that holds its ground where it is put.
    u8 stays_put;
} DebugSpawnRequest;

// ----------------------------------------------------------------------------
// Enum:    DebugOption
// Purpose: The options of debug mode. Key of DEBUG_OPTION_TABLE and Debug.option.
// ----------------------------------------------------------------------------
typedef enum DebugOption
{
    // Let go of the judge and fly the camera freely.
    DEBUG_OPTION_FLYING,
    // Draw the outlines of the areas and links.
    DEBUG_OPTION_AREAS,
    // Draw the routes agents are walking.
    DEBUG_OPTION_ROUTES,
    // Show where the camera is, at the top left of the screen.
    DEBUG_OPTION_INFO,
    // Mark the breaches in the tower's outer walls, and every hoverbike on its way to
    // or from one, with a line to its breach.
    DEBUG_OPTION_BREACHES,
    // Number of options.
    DEBUG_OPTION_COUNT
} DebugOption;

// ----------------------------------------------------------------------------
// Record:  DebugOptionRecord
// Purpose: Row type of DEBUG_OPTION_TABLE.
// ----------------------------------------------------------------------------
typedef struct DebugOptionRecord
{
    // Name the command line knows the option by.
    const char *name;
    // Non-zero when the option is on when the game starts.
    u8 is_on_at_start;
} DebugOptionRecord;

// ----------------------------------------------------------------------------
// Reference: DEBUG_OPTION_TABLE
// Purpose:   The options of debug mode. Adding an option is adding a row.
// Key:       DebugOption
// Order:     rows in DebugOption order, which is the order "list" reports them in
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const DebugOptionRecord DEBUG_OPTION_TABLE[DEBUG_OPTION_COUNT];

// ----------------------------------------------------------------------------
// State:   Debug
// Purpose: State of debug mode and of its overlay.
// ----------------------------------------------------------------------------
typedef struct Debug
{
    // The lines of the overlay.
    DebugVertexTable line;
    // Rows of line that debug_init filled and debug_update keeps.
    s32 static_row_count;
    // Non-zero while in debug mode.
    int is_visible;
    // Non-zero for each option that is on, keyed by DebugOption. Options keep
    // their setting while debug mode is left, but act only in it.
    u8 option[DEBUG_OPTION_COUNT];
    // Non-zero while a command is being typed; the player's other input waits.
    int is_typing;
    // The command typed so far, null-terminated UTF-8.
    char command[DEBUG_COMMAND_CAPACITY];
    // What the last command answered, null-terminated UTF-8.
    char reply[DEBUG_REPLY_CAPACITY];
    // Time of day the "time" command asked for, as a share of the day from 0 up to
    // 1, or negative when none is waiting. The application moves the world's clock
    // to it and clears it.
    f32 time_request;
    // What the "spawn" command asked for; debug_apply_spawn puts it in the world.
    DebugSpawnRequest spawn_request;
} Debug;

// ----------------------------------------------------------------------------
// Function: debug_init
// Purpose:  Starts debug mode left, with every option as DEBUG_OPTION_TABLE
//           says, and builds the overlay of the areas: a red box around every
//           area of the floors listed in DEBUG_FLOOR_TABLE and a cyan box at every
//           link that touches such an area.
// Params:   debug - debug state to fill
//           arena - arena of the renderer, which the overlay's lines are taken from:
//                   as many as the boxes need, and DEBUG_ROUTE_VERTEX_CAPACITY
//                   more for the routes
//           world - world whose areas and links are visualised
// Returns:  nothing
// Reads:    world.area, world.link, world.area_floor_index,
//           world.area_link_index
// Writes:   debug; arena.used
// ----------------------------------------------------------------------------
void debug_init(Debug *debug,
                MemoryArena *arena,
                const World *world);

// ----------------------------------------------------------------------------
// Function: debug_update_input
// Purpose:  Runs one frame of debug mode's own input. The ~ key enters or leaves
//           debug mode, and leaving stops any typing. In debug mode Enter starts
//           typing a command, unless can_start_typing is false; while typing, the frame's text is added (without ~
//           or `), Backspace deletes, Enter runs the command and stops typing, and
//           Escape stops typing without running it. Does nothing without
//           DEBUG_TOOLS_ENABLED.
// Params:   debug            - debug state
//           platform         - source of the buttons and the typed text
//           can_start_typing - false while the command line is not shown, as
//                              when the menu is open
// Returns:  nothing
// Reads:    platform: BUTTON_TYPE_GRAVE, BUTTON_TYPE_RETURN, BUTTON_TYPE_ESCAPE,
//           text, text_backspace_count
// Writes:   debug.is_visible, debug.is_typing, debug.command, debug.option,
//           debug.reply
// Notes:    Typed text arrives a frame after typing starts, once the caller has
//           turned the platform's text input on (platform_set_text_input).
// ----------------------------------------------------------------------------
void debug_update_input(Debug *debug,
                        const Platform *platform,
                        int can_start_typing);

// ----------------------------------------------------------------------------
// Function: debug_run_command
// Purpose:  Carries out one command and answers it in debug.reply:
//           "set <option> 0|1" turns an option off or on, "list" reports every
//           option, "time <share>" asks for the time of day to move on to a
//           share of the day from 0 (midnight) up to 1, "spawn" asks for something
//           to be put where the camera looks, and "help" names the commands. Words
//           are separated by spaces and are not case sensitive; an empty command
//           does nothing. The kinds of spawn are:
//             spawn block <name>                       any block, by its name
//             spawn station storage|plating            a station's block
//             spawn agent <nation> [class] [free]      a tribe's agent
//             spawn raider [level] [free]              a raider
//             spawn hoverbike                          a raider riding in
//           An agent or raider holds its ground where it is put, watching every
//           way, unless "free" is given, when it goes about its business as any
//           other does. A raider's level is its floor's unless one is given.
// Params:   debug   - debug state
//           command - the command
// Returns:  nothing
// Reads:    DEBUG_OPTION_TABLE, BLOCK_TYPE_NAME, STATION_TABLE, NATION_TYPE_NAME,
//           SPECIALIZATION_NAME
// Writes:   debug.option, debug.reply, debug.time_request, debug.spawn_request
// ----------------------------------------------------------------------------
void debug_run_command(Debug *debug,
                       const char *command);

// ----------------------------------------------------------------------------
// Function: debug_apply_spawn
// Purpose:  Puts what the "spawn" command asked for where the camera looks, and says
//           in debug.reply what came of it. A block or station goes in the empty
//           cell in front of the first block the camera's ray meets; an agent or
//           raider stands in that cell, which must be one an actor can stand
//           in, facing the camera. A raider keeps to the floor it is put on. A
//           hoverbike is sent to the breach nearest that cell, on its floor, with a
//           new raider of the floor aboard, even to a floor that is full.
// Params:   debug      - debug state; its request is cleared
//           world      - the world to put it in
//           population - population database
//           eye        - where the camera is
//           forward    - unit vector the camera looks along
// Returns:  nothing
// Reads:    debug.spawn_request, world.cell.block_type, actor.position
// Writes:   debug.spawn_request, debug.reply; world blocks, or the new actor's rows
//           (see population_spawn_agent and raider_spawn_at_level)
// ----------------------------------------------------------------------------
void debug_apply_spawn(Debug *debug,
                       World *world,
                       Population *population,
                       Vec3 eye,
                       Vec3 forward);

// ----------------------------------------------------------------------------
// Function: debug_option_is_active
// Purpose:  Tests whether an option acts now: in debug mode, with it turned on.
// Params:   debug  - debug state
//           option - option to test
// Returns:  true when it acts.
// Reads:    debug.is_visible, debug.option
// Writes:   nothing
// ----------------------------------------------------------------------------
int debug_option_is_active(const Debug *debug,
                           DebugOption option);

// ----------------------------------------------------------------------------
// Function: debug_get_first_line_row
// Purpose:  Finds where the lines to draw start: at the first row while the areas
//           option acts, else after the lines of the areas.
// Params:   debug - debug state
// Returns:  The first row of debug.line to draw; rows from it to row_count are
//           drawn.
// Reads:    debug.static_row_count, debug.is_visible, debug.option
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 debug_get_first_line_row(const Debug *debug);

// ----------------------------------------------------------------------------
// Function: debug_update
// Purpose:  Rebuilds the lines of this frame that move. While the breaches option
//           acts, every breach in the outer walls has an orange box about its
//           opening, and every hoverbike in flight a white box about it and a line
//           to its breach. While the routes option acts, every route in progress is
//           drawn through the waypoints its actor really follows: yellow straight
//           lines for walking, green for floor changes, and a magenta box at its
//           goal.
// Params:   debug      - debug state
//           world      - world whose breaches are drawn
//           population - population whose hoverbikes and routes are drawn
// Returns:  nothing
// Reads:    world.breach, population.hoverbike, population.path, actor.position
// Writes:   debug.line
// ----------------------------------------------------------------------------
void debug_update(Debug *debug,
                  const World *world,
                  const Population *population);

// ----------------------------------------------------------------------------
// Function: debug_quit
// Purpose:  Resets debug mode; the overlay's storage goes with the renderer's arena.
// Params:   debug - debug state
// Returns:  nothing
// Reads:    debug
// Writes:   debug
// ----------------------------------------------------------------------------
void debug_quit(Debug *debug);

#endif

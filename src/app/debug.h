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

#include "app/mesh.h"
#include "app/population.h"
#include "app/world.h"
#include "core/color.h"
#include "core/geometry.h"
#include "core/types.h"
#include "platform/platform.h"

// The debug lines to draw, stored directly in the vertex format the renderer uploads: two
// consecutive rows are the two end points of one line. The lines of the areas and links come first
// and never change; the lines of the routes follow them and are rebuilt every frame.
typedef struct DebugVertexTable
{
    // Number of vertices stored; always even.
    s32 row_count;
    // Number of vertices the column can hold.
    s32 row_capacity;
    // End point position and color, in GPU layout.
    DebugVertex *vertex;
} DebugVertexTable;

// Longest texts of the command line.
// Longest command, with terminator.
#define DEBUG_COMMAND_CAPACITY 64
// Longest answer to a command, with terminator.
#define DEBUG_REPLY_CAPACITY 96
// Farthest the camera can look to spawn something, in cells.
#define DEBUG_SPAWN_RANGE 48.0f

// Domain of DebugSpawnRequest.kind: what the "spawn" command asked for.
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

// What the "spawn" command asked for, waiting for debug_apply_spawn to put it in the world where
// the camera looks.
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

// The options of debug mode. Key of DEBUG_OPTION_TABLE and Debug.option.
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

// Row type of DEBUG_OPTION_TABLE.
typedef struct DebugOptionRecord
{
    // Name the command line knows the option by.
    const char *name;
    // Non-zero when the option is on when the game starts.
    u8 is_on_at_start;
} DebugOptionRecord;

extern const DebugOptionRecord DEBUG_OPTION_TABLE[DEBUG_OPTION_COUNT];

// State of debug mode and of its overlay.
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

void debug_init(Debug *debug,
                MemoryArena *arena,
                const World *world);

void debug_update_input(Debug *debug,
                        const Platform *platform,
                        int can_start_typing);

void debug_run_command(Debug *debug,
                       const char *command);

void debug_apply_spawn(Debug *debug,
                       World *world,
                       Population *population,
                       Vec3 eye,
                       Vec3 forward);

int debug_option_is_active(const Debug *debug,
                           DebugOption option);

s32 debug_get_first_line_row(const Debug *debug);

void debug_update(Debug *debug,
                  const World *world,
                  const Population *population);

void debug_quit(Debug *debug);

#endif

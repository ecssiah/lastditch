#ifndef APP_DEBUG_H
#define APP_DEBUG_H

#include "app/admin.h"
#include "app/mesh.h"
#include "app/population.h"
#include "app/world.h"
#include "core/color.h"
#include "core/geometry.h"
#include "core/types.h"
#include "platform/platform.h"

typedef struct DebugLineList
{
    DebugVertex *vertex;
    s32 count;
    s32 capacity;
} DebugLineList;

#define DEBUG_COMMAND_CAPACITY 64
#define DEBUG_REPLY_CAPACITY 96
#define DEBUG_SPAWN_RANGE 48.0f

typedef enum DebugSpawnKind
{
    DEBUG_SPAWN_KIND_NONE,
    DEBUG_SPAWN_KIND_BLOCK,
    DEBUG_SPAWN_KIND_STATION,
    DEBUG_SPAWN_KIND_AGENT,
    DEBUG_SPAWN_KIND_RAIDER,
    DEBUG_SPAWN_KIND_SHUTTLE
} DebugSpawnKind;

typedef struct DebugSpawnRequest
{
    u8 kind;
    BlockType block_type;
    NationType nation;
    u8 class_type;
    s32 level;
    u8 stays_put;
} DebugSpawnRequest;

typedef enum DebugOption
{
    DEBUG_OPTION_FLYING,
    DEBUG_OPTION_AREAS,
    DEBUG_OPTION_ROUTES,
    DEBUG_OPTION_INFO,
    DEBUG_OPTION_BREACHES,
    DEBUG_OPTION_COUNT
} DebugOption;

typedef struct DebugOptionRecord
{
    const char *name;
    u8 is_on_at_start;
} DebugOptionRecord;

extern const DebugOptionRecord DEBUG_OPTION_RECORD[DEBUG_OPTION_COUNT];

typedef struct Debug
{
    DebugLineList line;
    s32 static_vertex_count;
    u32 area_revision;
    u32 link_revision;
    int is_visible;
    u8 option[DEBUG_OPTION_COUNT];
    int is_typing;
    u8 has_inspected;
    s32 inspected_id;
    Admin admin;
    char command[DEBUG_COMMAND_CAPACITY];
    char reply[DEBUG_REPLY_CAPACITY];
    u8 is_help_open;
    u8 is_completing;
    u8 complete_kind;
    s32 complete_index;
    s32 complete_start;
    char complete_stem[DEBUG_COMMAND_CAPACITY];
    char complete_result[DEBUG_COMMAND_CAPACITY];
    f32 time_request;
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

void debug_complete(Debug *debug);

void debug_format_hint(const Debug *debug,
                       char *text,
                       size_t capacity);

s32 debug_get_help_line_count(void);

void debug_format_help_line(s32 index,
                            char *text,
                            size_t capacity);

int debug_option_is_active(const Debug *debug,
                           DebugOption option);

s32 debug_get_first_line_vertex(const Debug *debug);

void debug_update(Debug *debug,
                  const World *world,
                  const Population *population);

void debug_quit(Debug *debug);

#endif

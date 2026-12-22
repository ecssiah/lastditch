#include "app/debug.h"

#include <string.h>

#include <SDL3/SDL_stdinc.h>

#include "app/constants.h"
#include "app/block.h"
#include "app/held_block.h"
#include "app/raider.h"

#define DEBUG_COMMAND_WORD_MAX 6

const DebugOptionRecord DEBUG_OPTION_RECORD[DEBUG_OPTION_COUNT] =
{
    { "flying",  0 },
    { "areas",   1 },
    { "routes",  1 },
    { "info",    1 },
    { "breaches", 1 }
};

#define DEBUG_FLOOR_COUNT (ROOF_FLOOR_NUMBER + TEMPLE_FLOOR_COUNT)
#define DEBUG_BOX_VERTEX_COUNT 24
#define DEBUG_ROUTE_VERTEX_CAPACITY 65536
#define DEBUG_SPARE_BOX_CAPACITY 8192

static const Color DEBUG_COLOR_BREACH = { 1.0f, 0.55f, 0.0f, 1.0f };
static const Color DEBUG_COLOR_SHUTTLE = { 1.0f, 1.0f, 1.0f, 1.0f };

static void
debug_add_line(Debug *debug,
               const Vec3 a,
               const Vec3 b,
               const Color color)
{
    DebugLineList *line = &debug->line;

    if (line->count + 2 > line->capacity)
    {
        return;
    }

    DebugVertex *vertex = &line->vertex[line->count];

    vertex[0].position[0] = a.x;
    vertex[0].position[1] = a.y;
    vertex[0].position[2] = a.z;
    vertex[0].color[0] = color.r;
    vertex[0].color[1] = color.g;
    vertex[0].color[2] = color.b;

    vertex[1].position[0] = b.x;
    vertex[1].position[1] = b.y;
    vertex[1].position[2] = b.z;
    vertex[1].color[0] = color.r;
    vertex[1].color[1] = color.g;
    vertex[1].color[2] = color.b;

    line->count += 2;
}

static void
debug_add_box(Debug *debug,
              const Vec3 min,
              const Vec3 max,
              const Color color)
{
    const Vec3 v000 = vec3_make(min.x, min.y, min.z);
    const Vec3 v100 = vec3_make(max.x, min.y, min.z);
    const Vec3 v010 = vec3_make(min.x, max.y, min.z);
    const Vec3 v110 = vec3_make(max.x, max.y, min.z);

    const Vec3 v001 = vec3_make(min.x, min.y, max.z);
    const Vec3 v101 = vec3_make(max.x, min.y, max.z);
    const Vec3 v011 = vec3_make(min.x, max.y, max.z);
    const Vec3 v111 = vec3_make(max.x, max.y, max.z);

    debug_add_line(debug, v000, v100, color);
    debug_add_line(debug, v100, v110, color);
    debug_add_line(debug, v110, v010, color);
    debug_add_line(debug, v010, v000, color);

    debug_add_line(debug, v001, v101, color);
    debug_add_line(debug, v101, v111, color);
    debug_add_line(debug, v111, v011, color);
    debug_add_line(debug, v011, v001, color);

    debug_add_line(debug, v000, v001, color);
    debug_add_line(debug, v100, v101, color);
    debug_add_line(debug, v110, v111, color);
    debug_add_line(debug, v010, v011, color);
}

static void
debug_build_areas(Debug *debug,
                  const World *world)
{
    const AreaList *area = &world->area;
    const LinkList *link = &world->link;

    debug->line.count = 0;

    for (s32 floor_number = 0; floor_number < DEBUG_FLOOR_COUNT; ++floor_number)
    {
        s32 area_count;
        const s32 *area_index_array = area_floor_index_get_indices(
            &world->area_floor_index,
            area,
            floor_number,
            &area_count
        );

        for (s32 area_index = 0; area_index < area_count; ++area_index)
        {
            const Area *area_entry = &area->area[area_index_array[area_index]];
            const IBounds2 bounds = area_entry->bounds;
            const f32 floor_z = (f32)world_get_height(area_entry->floor_number);
            s32 link_count;
            const s32 *link_index_array =
                area_link_index_get_indices(
                    &world->area_link_index,
                    area,
                    link,
                    area_entry,
                    &link_count
                );

            debug_add_box(
                debug,
                vec3_make((f32)bounds.min.x, (f32)bounds.min.y, floor_z),
                vec3_make((f32)bounds.max.x, (f32)bounds.max.y, floor_z + 2.0f),
                COLOR_RED
            );

            for (s32 link_index = 0; link_index < link_count; ++link_index)
            {
                const Link *link_entry = &link->link[link_index_array[link_index]];
                const f32 link_x = (f32)link_entry->position.x;
                const f32 link_y = (f32)link_entry->position.y;

                if (link_entry->axis == AXIS_X)
                {
                    debug_add_box(
                        debug,
                        vec3_make(link_x, link_y, floor_z + 1.0f),
                        vec3_make(link_x + 1.0f, link_y + 2.0f, floor_z + 3.0f),
                        COLOR_CYAN
                    );
                }
                else if (link_entry->axis == AXIS_Y)
                {
                    debug_add_box(
                        debug,
                        vec3_make(link_x, link_y, floor_z + 1.0f),
                        vec3_make(link_x + 2.0f, link_y + 1.0f, floor_z + 3.0f),
                        COLOR_CYAN
                    );
                }
                else
                {
                    debug_add_box(
                        debug,
                        vec3_make(link_x, link_y, floor_z + 1.0f),
                        vec3_make(link_x + 1.0f, link_y + 1.0f, floor_z + 3.0f),
                        COLOR_CYAN
                    );
                }
            }
        }
    }

    debug->static_vertex_count = debug->line.count;
    debug->area_revision = area->revision;
    debug->link_revision = link->revision;
}

void
debug_init(Debug *debug,
           MemoryArena *arena,
           const World *world)
{
    const AreaList *area = &world->area;
    const LinkList *link = &world->link;
    s32 box_count = 0;

    for (s32 floor_number = 0; floor_number < DEBUG_FLOOR_COUNT; ++floor_number)
    {
        s32 area_count;
        const s32 *area_index_array = area_floor_index_get_indices(
            &world->area_floor_index,
            area,
            floor_number,
            &area_count
        );

        for (s32 area_index = 0; area_index < area_count; ++area_index)
        {
            s32 link_count;

            area_link_index_get_indices(
                &world->area_link_index,
                area,
                link,
                &area->area[area_index_array[area_index]],
                &link_count
            );

            box_count += 1 + link_count;
        }
    }

    debug->line.count = 0;
    debug->line.capacity = (
        (box_count + DEBUG_SPARE_BOX_CAPACITY) * DEBUG_BOX_VERTEX_COUNT +
        DEBUG_ROUTE_VERTEX_CAPACITY
    );
    debug->line.vertex = (DebugVertex *)memory_arena_push(
        arena,
        sizeof(DebugVertex),
        debug->line.capacity
    );

    debug->is_visible = DEBUG_TOOLS_ENABLED && DEBUG_VISIBLE_AT_START;
    debug->is_typing = false;
    debug->command[0] = '\0';
    debug->reply[0] = '\0';
    debug->time_request = -1.0f;
    debug->spawn_request.kind = (u8)DEBUG_SPAWN_KIND_NONE;

    for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
    {
        debug->option[option] = DEBUG_OPTION_RECORD[option].is_on_at_start;
    }

    debug_build_areas(debug, world);
}

static f32
debug_route_height(const s32 floor_number)
{
    return (f32)world_get_height(floor_number) + 1.2f;
}

static void
debug_add_route(Debug *debug,
                const Agent *agent)
{
    const Path *path = &agent->path;
    const f32 goal_x = (f32)path->goal_x;
    const f32 goal_y = (f32)path->goal_y;
    const f32 goal_z = debug_route_height(path->goal_floor);
    Vec3 point = agent->position;

    for (s32 index = path->waypoint_index; index < path->waypoint_count; ++index)
    {
        const Vec3 next = vec3_make(
            path->waypoint_x[index],
            path->waypoint_y[index],
            debug_route_height(path->waypoint_floor[index])
        );

        debug_add_line(
            debug,
            point,
            next,
            path->waypoint_kind[index] == WAYPOINT_KIND_CLIMB ? COLOR_GREEN : COLOR_YELLOW
        );

        point = next;
    }

    debug_add_box(
        debug,
        vec3_make(goal_x, goal_y, goal_z - 0.2f),
        vec3_make(goal_x + 1.0f, goal_y + 1.0f, goal_z + 0.8f),
        COLOR_MAGENTA
    );
}

static s32
debug_split_command(char *text,
                    char *word[DEBUG_COMMAND_WORD_MAX])
{
    s32 count = 0;
    char *cursor = text;

    while (*cursor != '\0' && count < DEBUG_COMMAND_WORD_MAX)
    {
        while (*cursor == ' ')
        {
            ++cursor;
        }

        if (*cursor == '\0')
        {
            break;
        }

        word[count] = cursor;
        ++count;

        while (*cursor != '\0' && *cursor != ' ')
        {
            ++cursor;
        }

        if (*cursor == ' ' && count < DEBUG_COMMAND_WORD_MAX)
        {
            *cursor = '\0';
            ++cursor;
        }
    }

    return count;
}

typedef enum DebugArgument
{
    DEBUG_ARGUMENT_NONE,
    DEBUG_ARGUMENT_COMMAND,
    DEBUG_ARGUMENT_STATE,
    DEBUG_ARGUMENT_BLOCK,
    DEBUG_ARGUMENT_STATION,
    DEBUG_ARGUMENT_NATION,
    DEBUG_ARGUMENT_CLASS,
    DEBUG_ARGUMENT_FREE,
    DEBUG_ARGUMENT_TIME
} DebugArgument;

typedef enum DebugCommand
{
    DEBUG_COMMAND_HELP,
    DEBUG_COMMAND_LIST,
    DEBUG_COMMAND_TIME,
    DEBUG_COMMAND_BLOCK,
    DEBUG_COMMAND_STATION,
    DEBUG_COMMAND_AGENT,
    DEBUG_COMMAND_RAIDER,
    DEBUG_COMMAND_SHUTTLE,
    DEBUG_COMMAND_COUNT
} DebugCommand;

#define DEBUG_ARGUMENT_MAX 3

typedef struct DebugCommandRecord
{
    const char *name;
    const char *usage;
    const char *text;
    u8 argument[DEBUG_ARGUMENT_MAX];
} DebugCommandRecord;

static const DebugCommandRecord DEBUG_COMMAND_RECORD[DEBUG_COMMAND_COUNT] =
{
    {
        "help", "help [command]", "Show every command, or how to use one",
        { DEBUG_ARGUMENT_COMMAND }
    },
    { "list", "list", "Show each option and whether it is on", { DEBUG_ARGUMENT_NONE } },
    {
        "time", "time <dawn|noon|dusk|midnight|0 to 1>", "Set the time of day",
        { DEBUG_ARGUMENT_TIME }
    },
    {
        "block", "block <name>", "Place a block, as block server3",
        { DEBUG_ARGUMENT_BLOCK }
    },
    {
        "station", "station <name>", "Place a station of that kind",
        { DEBUG_ARGUMENT_STATION }
    },
    {
        "agent", "agent <nation> [class] [free]", "Spawn a tribe's agent",
        { DEBUG_ARGUMENT_NATION, DEBUG_ARGUMENT_CLASS, DEBUG_ARGUMENT_CLASS }
    },
    {
        "raider", "raider [level] [free]", "Spawn a raider",
        { DEBUG_ARGUMENT_FREE, DEBUG_ARGUMENT_FREE }
    },
    {
        "shuttle", "shuttle", "Send a raider in on a shuttle",
        { DEBUG_ARGUMENT_NONE }
    }
};

typedef struct DebugTimeRecord
{
    const char *name;
    f32 share;
} DebugTimeRecord;

static const DebugTimeRecord DEBUG_TIME_RECORD[] =
{
    { "midnight", 0.0f },
    { "dawn", 0.25f },
    { "noon", 0.5f },
    { "dusk", 0.75f }
};

#define DEBUG_TIME_COUNT ((s32)(sizeof(DEBUG_TIME_RECORD) / sizeof(DEBUG_TIME_RECORD[0])))
#define DEBUG_STATE_COUNT 2
#define DEBUG_HINT_COUNT_MAX 12
#define DEBUG_HINT_CAPACITY 192

static const char *
debug_get_candidate(const DebugArgument kind,
                    const s32 index)
{
    static const char *const STATE_NAME[DEBUG_STATE_COUNT] = { "on", "off" };
    s32 left = index;

    switch (kind)
    {
        case DEBUG_ARGUMENT_COMMAND:
            if (left < DEBUG_COMMAND_COUNT)
            {
                return DEBUG_COMMAND_RECORD[left].name;
            }

            left -= DEBUG_COMMAND_COUNT;

            return left < DEBUG_OPTION_COUNT ? DEBUG_OPTION_RECORD[left].name : NULL;

        case DEBUG_ARGUMENT_STATE:
            return left < DEBUG_STATE_COUNT ? STATE_NAME[left] : NULL;

        case DEBUG_ARGUMENT_BLOCK:
            for (s32 block = 0; block < BLOCK_TYPE_COUNT; ++block)
            {
                if (block != BLOCK_TYPE_NONE && left-- == 0)
                {
                    return BLOCK_TYPE_NAME[block];
                }
            }

            return NULL;

        case DEBUG_ARGUMENT_STATION:
            return left < STATION_TYPE_COUNT ? STATION_RECORD[left].name : NULL;

        case DEBUG_ARGUMENT_NATION:
            return left < NATION_TYPE_COUNT ? NATION_TYPE_NAME[left] : NULL;

        case DEBUG_ARGUMENT_CLASS:
            if (left < CLASS_COUNT)
            {
                return CLASS_NAME[left];
            }

            return left == CLASS_COUNT ? "free" : NULL;

        case DEBUG_ARGUMENT_FREE:
            return left == 0 ? "free" : NULL;

        case DEBUG_ARGUMENT_TIME:
            return left < DEBUG_TIME_COUNT ? DEBUG_TIME_RECORD[left].name : NULL;

        default:
            return NULL;
    }
}

static s32
debug_match(const DebugArgument kind,
            const char *word)
{
    const size_t length = SDL_strlen(word);
    s32 found = INDEX_NONE;
    s32 count = 0;

    for (s32 index = 0; debug_get_candidate(kind, index) != NULL; ++index)
    {
        const char *candidate = debug_get_candidate(kind, index);

        if (SDL_strcasecmp(candidate, word) == 0)
        {
            return index;
        }

        if (length > 0 && SDL_strncasecmp(candidate, word, length) == 0)
        {
            found = index;
            ++count;
        }
    }

    return count == 1 ? found : INDEX_NONE;
}

static void
debug_reply_usage(Debug *debug,
                  const char *usage)
{
    SDL_snprintf(debug->reply, sizeof(debug->reply), "Usage: %s", usage);
}

static const char *
debug_get_usage(const s32 command)
{
    return command < DEBUG_COMMAND_COUNT ? DEBUG_COMMAND_RECORD[command].usage : "<option> [on|off]";
}

static void
debug_run_option(Debug *debug,
                 const DebugOption option,
                 char *word[DEBUG_COMMAND_WORD_MAX],
                 const s32 word_count)
{
    int is_on = !debug->option[option];

    if (word_count > 1)
    {
        const s32 state = (
            SDL_strcmp(word[1], "1") == 0 ? 0 : (
                SDL_strcmp(word[1], "0") == 0 ? 1 : debug_match(DEBUG_ARGUMENT_STATE, word[1])
            )
        );

        if (word_count > 2 || state == INDEX_NONE)
        {
            debug_reply_usage(debug, debug_get_usage(DEBUG_COMMAND_COUNT));

            return;
        }

        is_on = state == 0;
    }

    debug->option[option] = (u8)is_on;

    SDL_snprintf(
        debug->reply,
        sizeof(debug->reply),
        "%s %s",
        DEBUG_OPTION_RECORD[option].name,
        is_on ? "on" : "off"
    );
}

static void
debug_run_spawn(Debug *debug,
                const DebugCommand command,
                char *word[DEBUG_COMMAND_WORD_MAX],
                const s32 word_count)
{
    DebugSpawnRequest request;
    int is_valid = true;

    SDL_zero(request);
    request.class_type = (u8)CLASS_NONE;
    request.stays_put = 1;

    switch (command)
    {
        case DEBUG_COMMAND_BLOCK:
            is_valid = false;

            for (s32 block = 0; word_count == 2 && block < BLOCK_TYPE_COUNT; ++block)
            {
                if (block != BLOCK_TYPE_NONE && SDL_strcasecmp(word[1], BLOCK_TYPE_NAME[block]) == 0)
                {
                    request.kind = (u8)DEBUG_SPAWN_KIND_BLOCK;
                    request.block_type = (BlockType)block;
                    is_valid = true;
                }
            }

            break;

        case DEBUG_COMMAND_STATION:
        {
            const s32 station = word_count == 2 ? debug_match(DEBUG_ARGUMENT_STATION, word[1]) : -1;

            is_valid = station != INDEX_NONE;

            if (is_valid)
            {
                request.kind = (u8)DEBUG_SPAWN_KIND_STATION;
                request.block_type = STATION_RECORD[station].block_type;
            }

            break;
        }

        case DEBUG_COMMAND_AGENT:
        {
            const s32 nation = word_count >= 2 ? debug_match(DEBUG_ARGUMENT_NATION, word[1]) : -1;

            is_valid = nation != INDEX_NONE;
            request.kind = (u8)DEBUG_SPAWN_KIND_AGENT;
            request.nation = is_valid ? (NationType)nation : NATION_TYPE_NONE;

            for (s32 index = 2; index < word_count && is_valid; ++index)
            {
                const s32 match = debug_match(DEBUG_ARGUMENT_CLASS, word[index]);

                if (match == CLASS_COUNT)
                {
                    request.stays_put = 0;
                }
                else if (match != INDEX_NONE)
                {
                    request.class_type = (u8)match;
                }

                is_valid = match != INDEX_NONE;
            }

            break;
        }

        case DEBUG_COMMAND_RAIDER:
            request.kind = (u8)DEBUG_SPAWN_KIND_RAIDER;
            request.nation = NATION_TYPE_NONE;

            for (s32 index = 1; index < word_count && is_valid; ++index)
            {
                char *end = NULL;
                const long level = SDL_strtol(word[index], &end, 10);

                if (debug_match(DEBUG_ARGUMENT_FREE, word[index]) == 0)
                {
                    request.stays_put = 0;
                }
                else if (end != word[index] && *end == '\0' && level >= 1 && level <= 99)
                {
                    request.level = (s32)level;
                }
                else
                {
                    is_valid = false;
                }
            }

            break;

        default:
            request.kind = (u8)DEBUG_SPAWN_KIND_SHUTTLE;
            is_valid = word_count == 1;
            break;
    }

    if (!is_valid)
    {
        debug_reply_usage(debug, DEBUG_COMMAND_RECORD[command].usage);

        return;
    }

    debug->spawn_request = request;
    debug->reply[0] = '\0';
}

void
debug_apply_spawn(Debug *debug,
                  World *world,
                  Population *population,
                  const Vec3 eye,
                  const Vec3 forward)
{
    const DebugSpawnRequest request = debug->spawn_request;

    if (request.kind == DEBUG_SPAWN_KIND_NONE)
    {
        return;
    }

    debug->spawn_request.kind = (u8)DEBUG_SPAWN_KIND_NONE;

    const f32 distance = world_cast_ray(world, eye, forward, DEBUG_SPAWN_RANGE);

    if (distance >= DEBUG_SPAWN_RANGE)
    {
        SDL_snprintf(
            debug->reply,
            sizeof(debug->reply),
            "Look at a block within %d cells",
            (int)DEBUG_SPAWN_RANGE
        );

        return;
    }

    const Vec3 point = vec3_add(eye, vec3_scale(f32_max(0.0f, distance - 0.05f), forward));
    const IVec3 cell = world_position_to_cell_coordinate(point.x, point.y, point.z);

    if (
        !world_cell_coordinate_is_valid(cell.x, cell.y, cell.z) ||
        world_is_solid(world, cell.x, cell.y, cell.z)
    )
    {
        SDL_strlcpy(debug->reply, "No room there", sizeof(debug->reply));

        return;
    }

    if (request.kind == DEBUG_SPAWN_KIND_BLOCK || request.kind == DEBUG_SPAWN_KIND_STATION)
    {
        if (
            held_block_cell_is_occupied(
                &population->agents,
                &population->actor_grid,
                cell.x,
                cell.y,
                cell.z
            )
        )
        {
            SDL_strlcpy(debug->reply, "Someone stands there", sizeof(debug->reply));

            return;
        }

        world_edit_block(world, cell.x, cell.y, cell.z, request.block_type);

        SDL_snprintf(
            debug->reply,
            sizeof(debug->reply),
            "Spawned %s at %d %d %d",
            BLOCK_TYPE_NAME[request.block_type],
            (int)cell.x,
            (int)cell.y,
            (int)cell.z
        );

        return;
    }

    const s32 floor_number = world_get_floor(cell.z);

    if (request.kind == DEBUG_SPAWN_KIND_SHUTTLE)
    {
        const s32 floor_used = (
            floor_number < TOWER_FLOOR_COUNT ? floor_number : TOWER_FLOOR_COUNT - 1
        );
        s32 nearest = floor_used * BREACHES_PER_FLOOR;
        s32 nearest_distance = 0x7FFFFFFF;

        for (
            s32 breach_index = floor_used * BREACHES_PER_FLOOR;
            breach_index < (floor_used + 1) * BREACHES_PER_FLOOR;
            ++breach_index
        )
        {
            const s32 dx = world->breach[breach_index].x - cell.x;
            const s32 dy = world->breach[breach_index].y - cell.y;

            if (dx * dx + dy * dy < nearest_distance)
            {
                nearest = breach_index;
                nearest_distance = dx * dx + dy * dy;
            }
        }

        if (!raider_send_shuttle(world, population, nearest))
        {
            SDL_strlcpy(
                debug->reply,
                "No shuttle to send: every one is out, or no room for another actor",
                sizeof(debug->reply)
            );

            return;
        }

        SDL_snprintf(
            debug->reply,
            sizeof(debug->reply),
            "Shuttle on its way to the breach at %d %d on floor %d",
            (int)world->breach[nearest].x,
            (int)world->breach[nearest].y,
            (int)floor_used
        );

        return;
    }

    if (
        !population_has_room_for_actor(
            population,
            request.kind == DEBUG_SPAWN_KIND_AGENT ? request.nation : NATION_TYPE_NONE)
    )
    {
        SDL_snprintf(
            debug->reply,
            sizeof(debug->reply),
            "No room for another actor: %d is the most",
            (int)AGENT_CAPACITY
        );

        return;
    }

    if (!world_is_standable(world, cell.x, cell.y, floor_number))
    {
        SDL_strlcpy(debug->reply, "Nothing to stand on there", sizeof(debug->reply));

        return;
    }

    f32 yaw = f32_to_degrees(f32_atan2(-forward.y, -forward.x));

    yaw = yaw < 0.0f ? yaw + 360.0f : yaw;

    Agent *agent;

    if (request.kind == DEBUG_SPAWN_KIND_AGENT)
    {
        const Vec3 position = vec3_make(
            (f32)cell.x + 0.5f,
            (f32)cell.y + 0.5f,
            (f32)(world_get_height(floor_number) + 1) + 0.90f
        );

        agent = population_spawn_agent(population, request.nation, position, yaw);

        if (request.class_type < CLASS_COUNT)
        {
            population_set_class(
                population,
                agent,
                (ClassType)request.class_type
            );
        }
    }
    else
    {
        const s32 level = (
            request.level > 0
            ? request.level
            : (
                floor_number < ROOF_FLOOR_NUMBER
                ? raider_get_floor_level(floor_number)
                : RAIDER_LEVEL_BASE
            )
        );

        agent = raider_spawn_at_level(population, floor_number, cell.x, cell.y, yaw, level);
    }

    agent->stays_put = request.stays_put;

    char what[DEBUG_REPLY_CAPACITY];

    if (request.kind == DEBUG_SPAWN_KIND_AGENT)
    {
        SDL_snprintf(
            what,
            sizeof(what),
            "%s %s agent",
            NATION_TYPE_NAME[request.nation],
            (
                request.class_type < CLASS_COUNT
                ? CLASS_NAME[request.class_type]
                : "classless"
            )
        );
    }
    else
    {
        SDL_snprintf(what, sizeof(what), "level %d raider", (int)agent->level);
    }

    SDL_snprintf(
        debug->reply, sizeof(debug->reply), "Spawned %s, %s, at %d %d on floor %d",
        what, request.stays_put ? "holding" : "free", (int)cell.x, (int)cell.y, (int)floor_number
    );
}

static void
debug_run_time(Debug *debug,
               char *word[DEBUG_COMMAND_WORD_MAX],
               const s32 word_count)
{
    char *end = NULL;
    const s32 named = word_count == 2 ? debug_match(DEBUG_ARGUMENT_TIME, word[1]) : INDEX_NONE;
    const f64 share = (
        named != INDEX_NONE
            ? (f64)DEBUG_TIME_RECORD[named].share
            : (word_count == 2 ? SDL_strtod(word[1], &end) : -1.0)
    );

    if (
        word_count != 2 ||
        (named == INDEX_NONE && (end == word[1] || *end != '\0')) ||
        share < 0.0 ||
        share >= 1.0
    )
    {
        debug_reply_usage(debug, DEBUG_COMMAND_RECORD[DEBUG_COMMAND_TIME].usage);

        return;
    }

    debug->time_request = (f32)share;

    if (named != INDEX_NONE)
    {
        SDL_snprintf(debug->reply, sizeof(debug->reply), "time %s", DEBUG_TIME_RECORD[named].name);
    }
    else
    {
        SDL_snprintf(debug->reply, sizeof(debug->reply), "time %.2f", share);
    }
}

s32
debug_get_help_line_count(void)
{
    return DEBUG_COMMAND_COUNT + 3;
}

void
debug_format_help_line(const s32 index,
                       char *text,
                       const size_t capacity)
{
    text[0] = '\0';

    if (index == 0)
    {
        SDL_strlcpy(
            text,
            "Tab completes a word and cycles the choices. A short form works: ag lion war",
            capacity
        );
    }
    else if (index <= DEBUG_COMMAND_COUNT)
    {
        const DebugCommandRecord *record = &DEBUG_COMMAND_RECORD[index - 1];

        SDL_snprintf(text, capacity, "%s: %s", record->usage, record->text);
    }
    else if (index == DEBUG_COMMAND_COUNT + 1)
    {
        SDL_strlcpy(text, "<option> [on|off]: Toggle, or set, one of", capacity);

        for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
        {
            SDL_strlcat(text, option == 0 ? " " : ", ", capacity);
            SDL_strlcat(text, DEBUG_OPTION_RECORD[option].name, capacity);
        }
    }
    else if (index == DEBUG_COMMAND_COUNT + 2)
    {
        SDL_strlcpy(text, "Blocks, stations and spawns go where the crosshair points", capacity);
    }
}

static void
debug_run_help(Debug *debug,
               char *word[DEBUG_COMMAND_WORD_MAX],
               const s32 word_count)
{
    if (word_count == 1)
    {
        debug->is_help_open = !debug->is_help_open;
        debug->reply[0] = '\0';

        return;
    }

    const s32 command = debug_match(DEBUG_ARGUMENT_COMMAND, word[1]);

    if (word_count > 2 || command == INDEX_NONE)
    {
        debug_reply_usage(debug, DEBUG_COMMAND_RECORD[DEBUG_COMMAND_HELP].usage);

        return;
    }

    if (command < DEBUG_COMMAND_COUNT)
    {
        SDL_snprintf(
            debug->reply,
            sizeof(debug->reply),
            "%s: %s",
            DEBUG_COMMAND_RECORD[command].usage,
            DEBUG_COMMAND_RECORD[command].text
        );
    }
    else
    {
        debug_reply_usage(debug, debug_get_usage(command));
    }
}

void
debug_run_command(Debug *debug,
                  const char *command)
{
    char text[DEBUG_COMMAND_CAPACITY];
    char *word[DEBUG_COMMAND_WORD_MAX];

    SDL_strlcpy(text, command, sizeof(text));

    s32 word_count = debug_split_command(text, word);

    if (word_count == 0)
    {
        return;
    }

    if (
        word_count > 1 &&
        (SDL_strcasecmp(word[0], "set") == 0 || SDL_strcasecmp(word[0], "spawn") == 0)
    )
    {
        for (s32 index = 1; index < word_count; ++index)
        {
            word[index - 1] = word[index];
        }

        --word_count;
    }

    const s32 match = debug_match(DEBUG_ARGUMENT_COMMAND, word[0]);

    if (match == INDEX_NONE)
    {
        SDL_snprintf(
            debug->reply,
            sizeof(debug->reply),
            "Unknown command: %s (help lists them)",
            word[0]
        );

        return;
    }

    if (match >= DEBUG_COMMAND_COUNT)
    {
        debug_run_option(debug, (DebugOption)(match - DEBUG_COMMAND_COUNT), word, word_count);

        return;
    }

    switch ((DebugCommand)match)
    {
        case DEBUG_COMMAND_HELP:
            debug_run_help(debug, word, word_count);
            break;

        case DEBUG_COMMAND_LIST:
            if (word_count != 1)
            {
                debug_reply_usage(debug, DEBUG_COMMAND_RECORD[match].usage);

                break;
            }

            debug->reply[0] = '\0';

            for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
            {
                char entry[DEBUG_REPLY_CAPACITY];

                SDL_snprintf(
                    entry,
                    sizeof(entry),
                    "%s%s %s",
                    option > 0 ? "  " : "",
                    DEBUG_OPTION_RECORD[option].name,
                    debug->option[option] ? "on" : "off"
                );
                SDL_strlcat(debug->reply, entry, sizeof(debug->reply));
            }

            break;

        case DEBUG_COMMAND_TIME:
            debug_run_time(debug, word, word_count);
            break;

        default:
            debug_run_spawn(debug, (DebugCommand)match, word, word_count);
            break;
    }
}

typedef struct DebugCompletion
{
    DebugArgument kind;
    char partial[DEBUG_COMMAND_CAPACITY];
    s32 start;
    s32 command;
} DebugCompletion;

static void
debug_read_completion(const Debug *debug,
                      DebugCompletion *completion)
{
    char text[DEBUG_COMMAND_CAPACITY];
    char *word[DEBUG_COMMAND_WORD_MAX];
    const size_t length = SDL_strlen(debug->command);
    const int ends_with_space = length == 0 || debug->command[length - 1] == ' ';

    SDL_strlcpy(text, debug->command, sizeof(text));

    const s32 word_count = debug_split_command(text, word);
    const s32 current = ends_with_space ? word_count : word_count - 1;
    s32 first = 0;

    SDL_zerop(completion);
    completion->kind = DEBUG_ARGUMENT_NONE;
    completion->command = INDEX_NONE;

    if (word_count >= DEBUG_COMMAND_WORD_MAX && ends_with_space)
    {
        return;
    }

    if (!ends_with_space)
    {
        SDL_strlcpy(completion->partial, word[word_count - 1], sizeof(completion->partial));
    }

    completion->start = (s32)(length - SDL_strlen(completion->partial));

    if (
        current > 0 &&
        (SDL_strcasecmp(word[0], "set") == 0 || SDL_strcasecmp(word[0], "spawn") == 0)
    )
    {
        first = 1;
    }

    if (current == first)
    {
        completion->kind = DEBUG_ARGUMENT_COMMAND;

        return;
    }

    completion->command = debug_match(DEBUG_ARGUMENT_COMMAND, word[first]);

    if (completion->command == INDEX_NONE)
    {
        return;
    }

    const s32 position = current - first - 1;

    if (completion->command >= DEBUG_COMMAND_COUNT)
    {
        completion->kind = position == 0 ? DEBUG_ARGUMENT_STATE : DEBUG_ARGUMENT_NONE;
    }
    else if (position < DEBUG_ARGUMENT_MAX)
    {
        completion->kind = (DebugArgument)DEBUG_COMMAND_RECORD[completion->command].argument[position];
    }
}

static s32
debug_find_completions(const DebugCompletion *completion,
                       const char *partial,
                       s32 *match,
                       const s32 capacity)
{
    const size_t length = SDL_strlen(partial);
    s32 count = 0;

    for (s32 index = 0; debug_get_candidate(completion->kind, index) != NULL; ++index)
    {
        if (
            count < capacity &&
            SDL_strncasecmp(debug_get_candidate(completion->kind, index), partial, length) == 0
        )
        {
            match[count] = index;
            ++count;
        }
    }

    return count;
}

#define DEBUG_COMPLETION_CAPACITY 256

static void
debug_write_candidate(char *text,
                      const size_t capacity,
                      const DebugArgument kind,
                      const s32 index)
{
    SDL_strlcpy(text, debug_get_candidate(kind, index), capacity);

    for (char *cursor = text; *cursor != '\0'; ++cursor)
    {
        *cursor = (char)SDL_tolower((unsigned char)*cursor);
    }
}

void
debug_complete(Debug *debug)
{
    DebugCompletion completion;
    s32 match[DEBUG_COMPLETION_CAPACITY];
    char word[DEBUG_COMMAND_CAPACITY];

    if (!debug->is_typing)
    {
        return;
    }

    if (debug->is_completing && SDL_strcmp(debug->command, debug->complete_result) == 0)
    {
        completion.kind = (DebugArgument)debug->complete_kind;
        completion.start = debug->complete_start;
        SDL_strlcpy(completion.partial, debug->complete_stem, sizeof(completion.partial));
    }
    else
    {
        debug_read_completion(debug, &completion);

        debug->is_completing = false;
        debug->complete_index = 0;
        debug->complete_kind = (u8)completion.kind;
        debug->complete_start = completion.start;
        SDL_strlcpy(debug->complete_stem, completion.partial, sizeof(debug->complete_stem));
    }

    const s32 count = debug_find_completions(
        &completion, completion.partial, match, DEBUG_COMPLETION_CAPACITY
    );

    if (count == 0)
    {
        return;
    }

    char result[DEBUG_COMMAND_CAPACITY];
    const size_t partial_length = SDL_strlen(completion.partial);

    SDL_strlcpy(result, debug->command, sizeof(result));
    result[completion.start] = '\0';

    if (count == 1)
    {
        debug_write_candidate(word, sizeof(word), completion.kind, match[0]);
        SDL_strlcat(result, word, sizeof(result));
        SDL_strlcat(result, " ", sizeof(result));
        debug->is_completing = false;
        SDL_strlcpy(debug->command, result, sizeof(debug->command));

        return;
    }

    s32 shared = 0;
    char first[DEBUG_COMMAND_CAPACITY];

    debug_write_candidate(first, sizeof(first), completion.kind, match[0]);
    shared = (s32)SDL_strlen(first);

    for (s32 index = 1; index < count; ++index)
    {
        char other[DEBUG_COMMAND_CAPACITY];
        s32 same = 0;

        debug_write_candidate(other, sizeof(other), completion.kind, match[index]);

        while (same < shared && first[same] == other[same])
        {
            ++same;
        }

        shared = same;
    }

    if (!debug->is_completing && (size_t)shared > partial_length)
    {
        first[shared] = '\0';
        SDL_strlcat(result, first, sizeof(result));
        debug->complete_index = 0;
    }
    else
    {
        debug_write_candidate(
            word, sizeof(word), completion.kind, match[debug->complete_index % count]
        );
        SDL_strlcat(result, word, sizeof(result));
        ++debug->complete_index;
    }

    debug->is_completing = true;
    SDL_strlcpy(debug->command, result, sizeof(debug->command));
    SDL_strlcpy(debug->complete_result, result, sizeof(debug->complete_result));
}

void
debug_format_hint(const Debug *debug,
                  char *text,
                  const size_t capacity)
{
    DebugCompletion completion;
    s32 match[DEBUG_COMPLETION_CAPACITY];

    text[0] = '\0';

    debug_read_completion(debug, &completion);

    if (completion.command != INDEX_NONE)
    {
        SDL_strlcpy(text, debug_get_usage(completion.command), capacity);
    }

    const s32 count = debug_find_completions(
        &completion, completion.partial, match, DEBUG_COMPLETION_CAPACITY
    );

    for (s32 index = 0; index < count && index < DEBUG_HINT_COUNT_MAX; ++index)
    {
        char word[DEBUG_COMMAND_CAPACITY];

        debug_write_candidate(word, sizeof(word), completion.kind, match[index]);
        SDL_strlcat(text, index == 0 ? (text[0] != '\0' ? "   " : "") : "  ", capacity);
        SDL_strlcat(text, word, capacity);
    }

    if (count > DEBUG_HINT_COUNT_MAX)
    {
        SDL_strlcat(text, "  ...", capacity);
    }
}

static void
debug_type(Debug *debug,
           const Platform *platform)
{
    size_t length = SDL_strlen(debug->command);

    if (platform->text_backspace_count > 0 || platform->text[0] != '\0')
    {
        debug->is_completing = false;
    }

    for (s32 count = 0; count < platform->text_backspace_count && length > 0; ++count)
    {
        --length;
    }

    for (
        const char *cursor = platform->text;
        *cursor != '\0' && length + 1 < DEBUG_COMMAND_CAPACITY;
        ++cursor
    )
    {
        if (*cursor != '~' && *cursor != '`')
        {
            debug->command[length] = *cursor;
            ++length;
        }
    }

    debug->command[length] = '\0';
}

void
debug_update_input(Debug *debug,
                   const Platform *platform,
                   const int can_start_typing)
{
    if (!DEBUG_TOOLS_ENABLED)
    {
        return;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_GRAVE))
    {
        debug->is_visible = !debug->is_visible;
        debug->is_typing = false;
        debug->is_help_open = false;
        debug->is_completing = false;
        debug->command[0] = '\0';

        return;
    }

    if (!debug->is_visible)
    {
        return;
    }

    if (!debug->is_typing)
    {
        if (can_start_typing && platform_button_is_pressed(platform, BUTTON_TYPE_RETURN))
        {
            debug->is_typing = true;
            debug->is_completing = false;
            debug->command[0] = '\0';
        }

        return;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_ESCAPE))
    {
        debug->is_typing = false;
        debug->command[0] = '\0';

        return;
    }

    if (platform_button_is_pressed(platform, BUTTON_TYPE_TAB))
    {
        debug_complete(debug);

        return;
    }

    debug_type(debug, platform);

    if (platform_button_is_pressed(platform, BUTTON_TYPE_RETURN))
    {
        debug_run_command(debug, debug->command);

        debug->is_typing = false;
        debug->is_completing = false;
        debug->command[0] = '\0';
    }
}

int
debug_option_is_active(const Debug *debug,
                       const DebugOption option)
{
    return DEBUG_TOOLS_ENABLED && debug->is_visible && debug->option[option];
}

s32
debug_get_first_line_vertex(const Debug *debug)
{
    return debug_option_is_active(debug, DEBUG_OPTION_AREAS) ? 0 : debug->static_vertex_count;
}

static void
debug_add_breaches(Debug *debug,
                   const World *world,
                   const Population *population)
{
    const Breach *breach = world->breach;

    for (s32 breach_index = 0; breach_index < world->breach_count; ++breach_index)
    {
        const s32 *normal = DIRECTION_NORMAL[breach[breach_index].direction];
        const int runs_y = normal[AXIS_X] != 0;
        const f32 floor_z = (f32)world_get_height(breach[breach_index].floor_number);
        const f32 wall_x = (f32)(breach[breach_index].x + normal[AXIS_X]);
        const f32 wall_y = (f32)(breach[breach_index].y + normal[AXIS_Y]);

        debug_add_box(
            debug,
            vec3_make(wall_x, wall_y, floor_z + 1.0f),
            vec3_make(
                wall_x + (runs_y ? 1.0f : (f32)BREACH_WIDTH),
                wall_y + (runs_y ? (f32)BREACH_WIDTH : 1.0f),
                floor_z + (f32)FLOOR_HEIGHT
            ),
            DEBUG_COLOR_BREACH
        );
    }

    for (s32 slot = 0; slot < SHUTTLE_CAPACITY; ++slot)
    {
        const Shuttle *shuttle = &population->shuttle[slot];

        if (!shuttle->is_active)
        {
            continue;
        }

        const ShuttleRoute route = raider_get_route(world, shuttle->breach);

        debug_add_line(debug, route.start, route.approach, DEBUG_COLOR_SHUTTLE);
        debug_add_line(debug, route.approach, route.hover, DEBUG_COLOR_SHUTTLE);
        debug_add_line(debug, route.hover, route.departure, DEBUG_COLOR_SHUTTLE);
        debug_add_line(debug, route.departure, route.end, DEBUG_COLOR_SHUTTLE);
    }
}

void
debug_update(Debug *debug,
             const World *world,
             const Population *population)
{
    if (
        debug_option_is_active(debug, DEBUG_OPTION_AREAS) &&
        (
            debug->area_revision != world->area.revision ||
            debug->link_revision != world->link.revision
        )
    )
    {
        debug_build_areas(debug, world);
    }

    debug->line.count = debug->static_vertex_count;

    if (debug_option_is_active(debug, DEBUG_OPTION_BREACHES))
    {
        debug_add_breaches(debug, world, population);
    }

    if (!debug_option_is_active(debug, DEBUG_OPTION_ROUTES))
    {
        return;
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        const Agent *agent = &population->agents.agent[index];

        if (agent->path.status == PATH_STATUS_READY)
        {
            debug_add_route(debug, agent);
        }
    }
}

void
debug_quit(Debug *debug)
{
    memset(debug, 0, sizeof(*debug));
}

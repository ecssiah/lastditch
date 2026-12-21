// ============================================================================
// File:    src/app/debug.c
// Layer:   app
// Purpose: Implementation of the debug overlay declared in app/debug.h.
// ============================================================================

#include "app/debug.h"

#include <string.h>

#include <SDL3/SDL_stdinc.h>

#include "app/constants.h"
#include "app/block.h"
#include "app/held_block.h"
#include "app/raider.h"

// Most words a command is split into.
#define DEBUG_COMMAND_WORD_MAX 6

// The options of debug mode. Adding an option is adding a row.
const DebugOptionRecord DEBUG_OPTION_TABLE[DEBUG_OPTION_COUNT] =
{
    // name      on at start
    { "flying",  0 },
    { "areas",   1 },
    { "routes",  1 },
    { "info",    1 },
    { "breaches", 1 }
};

// How much of the world the overlay covers.
// Floors the overlay shows: every floor of the tower, the roof and the temples above it.
#define DEBUG_FLOOR_COUNT (ROOF_FLOOR_NUMBER + TEMPLE_FLOOR_COUNT)
// Vertices of one box of the overlay: its twelve edges.
#define DEBUG_BOX_VERTEX_COUNT 24
// Vertices the overlay keeps for the routes each frame: room for a few hundred
// routes, past which the rest are left out.
#define DEBUG_ROUTE_VERTEX_CAPACITY 65536

static const Color DEBUG_COLOR_BREACH = { 1.0f, 0.55f, 0.0f, 1.0f };
static const Color DEBUG_COLOR_HOVERBIKE = { 1.0f, 1.0f, 1.0f, 1.0f };

// Appends one line to the overlay.
static void
debug_add_line(Debug *debug,
               const Vec3 a,
               const Vec3 b,
               const Color color)
{
    DebugVertexTable *line = &debug->line;

    // With the overlay full, a line is left out: it is only ever drawn, and a few
    // missing routes cost nothing.
    if (line->row_count + 2 > line->row_capacity)
    {
        return;
    }

    DebugVertex *vertex = &line->vertex[line->row_count];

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

    line->row_count += 2;
}

// Appends the twelve edges of an axis-aligned box to the overlay.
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

// Starts debug mode left, with every option as DEBUG_OPTION_TABLE says, and builds the overlay of
// the areas: a red box around every area of the floors listed in DEBUG_FLOOR_TABLE and a cyan box
// at every link that touches such an area.
void
debug_init(Debug *debug,
           MemoryArena *arena,
           const World *world)
{
    const AreaList *area = &world->area;
    const LinkList *link = &world->link;
    s32 box_count = 0;

    // A box for every area of the floors shown and for every link it has, each box
    // of DEBUG_BOX_VERTEX_COUNT vertices, then room for the routes.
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

    debug->line.row_count = 0;
    debug->line.row_capacity = box_count * DEBUG_BOX_VERTEX_COUNT + DEBUG_ROUTE_VERTEX_CAPACITY;
    debug->line.vertex = (DebugVertex *)memory_arena_push(
        arena,
        sizeof(DebugVertex),
        debug->line.row_capacity
    );

    debug->is_visible = DEBUG_TOOLS_ENABLED && DEBUG_VISIBLE_AT_START;
    debug->is_typing = false;
    debug->command[0] = '\0';
    debug->reply[0] = '\0';
    debug->time_request = -1.0f;
    debug->spawn_request.kind = (u8)DEBUG_SPAWN_KIND_NONE;

    for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
    {
        debug->option[option] = DEBUG_OPTION_TABLE[option].is_on_at_start;
    }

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

                // A doorway is two cells wide across the border it pierces.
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
                    // A vertical link joins the floor to its neighbour at one column.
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

    debug->static_row_count = debug->line.row_count;
}

// Finds the height at which route lines are drawn on a floor: just above the floor, so that they do
// not sink into it.
static f32
debug_route_height(const s32 floor_number)
{
    return (f32)world_get_height(floor_number) + 1.2f;
}

// Appends the lines of one route in progress: straight lines through the waypoints the agent has
// yet to reach, which are the waypoints it really follows.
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

// Splits a command into the words between its spaces.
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

// Looks an option up by name and returns it, or DEBUG_OPTION_COUNT when there is none by that name.
static DebugOption
debug_find_option(const char *name)
{
    for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
    {
        if (SDL_strcasecmp(name, DEBUG_OPTION_TABLE[option].name) == 0)
        {
            return (DebugOption)option;
        }
    }

    return DEBUG_OPTION_COUNT;
}

// Reads a "spawn" command into debug.spawn_request, or says in debug.reply how it is used.
static void
debug_parse_spawn(Debug *debug,
                  char *word[DEBUG_COMMAND_WORD_MAX],
                  const s32 word_count)
{
    DebugSpawnRequest request;

    SDL_zero(request);
    request.specialization = (u8)SPECIALIZATION_NONE;
    request.stays_put = 1;

    const char *kind = word_count > 1 ? word[1] : "";

    if (SDL_strcasecmp(kind, "block") == 0 || SDL_strcasecmp(kind, "station") == 0)
    {
        const int is_station = SDL_strcasecmp(kind, "station") == 0;

        for (s32 row = 0; word_count == 3 && !is_station && row < BLOCK_TYPE_COUNT; ++row)
        {
            if (row != BLOCK_TYPE_NONE && SDL_strcasecmp(word[2], BLOCK_TYPE_NAME[row]) == 0)
            {
                request.kind = (u8)DEBUG_SPAWN_KIND_BLOCK;
                request.block_type = (BlockType)row;
            }
        }

        for (s32 row = 0; word_count == 3 && is_station && row < STATION_TYPE_COUNT; ++row)
        {
            if (SDL_strcasecmp(word[2], STATION_TABLE[row].name) == 0)
            {
                request.kind = (u8)DEBUG_SPAWN_KIND_STATION;
                request.block_type = STATION_TABLE[row].block_type;
            }
        }

        if (request.kind == DEBUG_SPAWN_KIND_NONE)
        {
            SDL_strlcpy(
                debug->reply,
                is_station
                ? "Usage: spawn station storage|plating"
                : "Usage: spawn block <name>, as spawn block server3",
                sizeof(debug->reply)
            );

            return;
        }
    }
    else if (SDL_strcasecmp(kind, "agent") == 0 || SDL_strcasecmp(kind, "raider") == 0)
    {
        const int is_agent = SDL_strcasecmp(kind, "agent") == 0;
        int is_valid = !is_agent || word_count >= 3;
        s32 next = 2;

        request.kind = (u8)(is_agent ? DEBUG_SPAWN_KIND_AGENT : DEBUG_SPAWN_KIND_RAIDER);
        request.nation = NATION_TYPE_NONE;

        if (is_agent && is_valid)
        {
            for (s32 row = 0; row < NATION_TYPE_COUNT; ++row)
            {
                request.nation = (
                    SDL_strcasecmp(word[2], NATION_TYPE_NAME[row]) == 0
                    ? (NationType)row
                    : request.nation
                );
            }

            is_valid = request.nation != NATION_TYPE_NONE;
            next = 3;
        }

        // What may follow, in any order: a class or a level, and "free".
        for (s32 index = next; index < word_count && is_valid; ++index)
        {
            char *end = NULL;
            const long level = SDL_strtol(word[index], &end, 10);
            int is_known = false;

            if (SDL_strcasecmp(word[index], "free") == 0)
            {
                request.stays_put = 0;
                is_known = true;
            }

            for (s32 row = 0; is_agent && !is_known && row < SPECIALIZATION_COUNT; ++row)
            {
                if (SDL_strcasecmp(word[index], SPECIALIZATION_NAME[row]) == 0)
                {
                    request.specialization = (u8)row;
                    is_known = true;
                }
            }

            if (
                !is_agent &&
                !is_known &&
                end != word[index] &&
                *end == '\0' &&
                level >= 1 &&
                level <= 99
            )
            {
                request.level = (s32)level;
                is_known = true;
            }

            is_valid = is_known;
        }

        if (!is_valid)
        {
            SDL_strlcpy(
                debug->reply,
                is_agent
                ? "Usage: spawn agent bear|eagle|lion|wolf [military|religious|economic] [free]"
                : "Usage: spawn raider [level] [free]",
                sizeof(debug->reply)
            );

            return;
        }
    }
    else if (SDL_strcasecmp(kind, "hoverbike") == 0 && word_count == 2)
    {
        request.kind = (u8)DEBUG_SPAWN_KIND_HOVERBIKE;
    }
    else
    {
        SDL_strlcpy(
            debug->reply,
            "Usage: spawn block|station|agent|raider|hoverbike ...",
            sizeof(debug->reply)
        );

        return;
    }

    debug->spawn_request = request;
    debug->reply[0] = '\0';
}

// Puts what the "spawn" command asked for where the camera looks, and says in debug.reply what came
// of it. A block or station goes in the empty cell in front of the first block the camera's ray
// meets; an agent or raider stands in that cell, which must be one an actor can stand in, facing
// the camera. A hoverbike is sent to the breach nearest that cell, on its floor, with a new raider
// of the floor aboard, even to a floor that is full.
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

    // The empty cell just in front of the face the ray meets.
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

    if (request.kind == DEBUG_SPAWN_KIND_HOVERBIKE)
    {
        // The breach of the floor looked at nearest the cell; below the tower's top
        // floor only, as there are none higher.
        const s32 floor_used = (
            floor_number < TOWER_FLOOR_COUNT ? floor_number : TOWER_FLOOR_COUNT - 1
        );
        s32 nearest = floor_used * BREACHES_PER_FLOOR;
        s32 nearest_distance = 0x7FFFFFFF;

        for (
            s32 row = floor_used * BREACHES_PER_FLOOR;
            row < (floor_used + 1) * BREACHES_PER_FLOOR;
            ++row
        )
        {
            const s32 dx = world->breach[row].x - cell.x;
            const s32 dy = world->breach[row].y - cell.y;

            if (dx * dx + dy * dy < nearest_distance)
            {
                nearest = row;
                nearest_distance = dx * dx + dy * dy;
            }
        }

        if (!raider_send_hoverbike(world, population, nearest))
        {
            SDL_strlcpy(
                debug->reply,
                "No hoverbike to send: every one is out, or no room for another actor",
                sizeof(debug->reply)
            );

            return;
        }

        SDL_snprintf(
            debug->reply,
            sizeof(debug->reply),
            "Hoverbike on its way to the breach at %d %d on floor %d",
            (int)world->breach[nearest].x,
            (int)world->breach[nearest].y,
            (int)floor_used
        );

        return;
    }

    if (!population_has_room_for_actor(population))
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

    // It faces the camera.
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

        if (request.specialization < SPECIALIZATION_COUNT)
        {
            population_set_specialization(
                population,
                agent,
                (SpecializationType)request.specialization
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
                request.specialization < SPECIALIZATION_COUNT
                ? SPECIALIZATION_NAME[request.specialization]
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

// Carries out one command and answers it in debug.reply. The commands are "set <option> 0|1",
// "list", "time <share>" (the time of day to move on to, from 0 for midnight up to 1), "spawn" and
// "help"; words are separated by spaces and are not case sensitive, and an empty command does
// nothing. The kinds of spawn are block <name>, station storage|plating, agent <nation> [class]
// [free], raider [level] [free] and hoverbike. An agent or raider holds its ground where it is put,
// watching every way, unless "free" is given; a raider's level is its floor's unless one is given.
void
debug_run_command(Debug *debug,
                  const char *command)
{
    char text[DEBUG_COMMAND_CAPACITY];
    char *word[DEBUG_COMMAND_WORD_MAX];

    SDL_strlcpy(text, command, sizeof(text));

    const s32 word_count = debug_split_command(text, word);

    if (word_count == 0)
    {
        return;
    }

    if (SDL_strcasecmp(word[0], "set") == 0)
    {
        if (word_count != 3)
        {
            SDL_strlcpy(debug->reply, "Usage: set <option> 0|1", sizeof(debug->reply));

            return;
        }

        const DebugOption option = debug_find_option(word[1]);

        if (option == DEBUG_OPTION_COUNT)
        {
            SDL_snprintf(debug->reply, sizeof(debug->reply), "Unknown option: %s", word[1]);

            return;
        }

        if (SDL_strcmp(word[2], "0") != 0 && SDL_strcmp(word[2], "1") != 0)
        {
            SDL_snprintf(
                debug->reply,
                sizeof(debug->reply),
                "Use 0 or 1: set %s 1",
                DEBUG_OPTION_TABLE[option].name
            );

            return;
        }

        debug->option[option] = word[2][0] == '1';

        SDL_snprintf(
            debug->reply,
            sizeof(debug->reply),
            "%s %d",
            DEBUG_OPTION_TABLE[option].name,
            (int)debug->option[option]
        );

        return;
    }

    if (SDL_strcasecmp(word[0], "list") == 0 && word_count == 1)
    {
        debug->reply[0] = '\0';

        for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
        {
            char entry[DEBUG_REPLY_CAPACITY];

            SDL_snprintf(
                entry,
                sizeof(entry),
                "%s%s %d",
                option > 0 ? "  " : "",
                DEBUG_OPTION_TABLE[option].name,
                (int)debug->option[option]
            );
            SDL_strlcat(debug->reply, entry, sizeof(debug->reply));
        }

        return;
    }

    if (SDL_strcasecmp(word[0], "time") == 0)
    {
        char *end = NULL;
        const f64 share = word_count == 2 ? SDL_strtod(word[1], &end) : -1.0;

        if (word_count != 2 || end == word[1] || *end != '\0' || share < 0.0 || share >= 1.0)
        {
            SDL_strlcpy(
                debug->reply,
                "Usage: time <share of the day, 0 midnight up to 1>",
                sizeof(debug->reply)
            );

            return;
        }

        debug->time_request = (f32)share;

        SDL_snprintf(debug->reply, sizeof(debug->reply), "time %.2f", share);

        return;
    }

    if (SDL_strcasecmp(word[0], "spawn") == 0)
    {
        debug_parse_spawn(debug, word, word_count);

        return;
    }

    if (SDL_strcasecmp(word[0], "help") == 0 && word_count == 1)
    {
        SDL_strlcpy(
            debug->reply,
            "Commands: set <option> 0|1, list, time <share>, spawn <kind> ..., help",
            sizeof(debug->reply)
        );

        return;
    }

    SDL_snprintf(debug->reply, sizeof(debug->reply), "Unknown command: %s", word[0]);
}

// Adds a frame's typing to the command: deletes a character for each backspace, then appends the
// text, leaving out ~ and `, the key that leaves debug mode. A backspace deletes one byte, so the
// command is best typed in ASCII.
static void
debug_type(Debug *debug,
           const Platform *platform)
{
    size_t length = SDL_strlen(debug->command);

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

// Runs one frame of debug mode's own input, and does nothing without DEBUG_TOOLS_ENABLED. The ~ key
// enters or leaves debug mode. In debug mode Enter starts typing a command (unless can_start_typing
// is false), Enter again runs it and Escape drops it. Typed text arrives a frame after typing
// starts, once the caller has turned the platform's text input on (platform_set_text_input).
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

    debug_type(debug, platform);

    if (platform_button_is_pressed(platform, BUTTON_TYPE_RETURN))
    {
        debug_run_command(debug, debug->command);

        debug->is_typing = false;
        debug->command[0] = '\0';
    }
}

// Tests whether an option acts now: in debug mode, with it turned on.
int
debug_option_is_active(const Debug *debug,
                       const DebugOption option)
{
    return DEBUG_TOOLS_ENABLED && debug->is_visible && debug->option[option];
}

// Finds where the lines to draw start: at the first row while the areas option acts, else after the
// lines of the areas.
s32
debug_get_first_line_row(const Debug *debug)
{
    return debug_option_is_active(debug, DEBUG_OPTION_AREAS) ? 0 : debug->static_row_count;
}

// Adds an orange box about the opening of every breach in the outer walls, and a white box about
// every hoverbike in flight with a line from it to the cell just inside its breach.
static void
debug_add_breaches(Debug *debug,
                   const World *world,
                   const Population *population)
{
    const Breach *breach = world->breach;

    for (s32 row = 0; row < world->breach_count; ++row)
    {
        const s32 *normal = DIRECTION_NORMAL[breach[row].direction];
        const int runs_y = normal[AXIS_X] != 0;
        const f32 floor_z = (f32)world_get_height(breach[row].floor_number);
        const f32 wall_x = (f32)(breach[row].x + normal[AXIS_X]);
        const f32 wall_y = (f32)(breach[row].y + normal[AXIS_Y]);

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

    for (s32 slot = 0; slot < HOVERBIKE_CAPACITY; ++slot)
    {
        const Hoverbike *hoverbike = &population->hoverbike[slot];

        if (!hoverbike->is_active)
        {
            continue;
        }

        const s32 row = hoverbike->breach;
        const Vec3 at = hoverbike->position;
        const Vec3 inside = vec3_make(
            (f32)breach[row].x + 0.5f,
            (f32)breach[row].y + 0.5f,
            (f32)world_get_height(breach[row].floor_number) + 1.5f
        );

        // The box holds the whole hoverbike whichever way it is turned.
        debug_add_box(
            debug,
            vec3_make(at.x - 2.5f, at.y - 2.5f, at.z),
            vec3_make(at.x + 2.5f, at.y + 2.5f, at.z + 4.0f),
            DEBUG_COLOR_HOVERBIKE
        );
        debug_add_line(debug, vec3_make(at.x, at.y, at.z + 1.0f), inside, DEBUG_COLOR_HOVERBIKE);
    }
}

// Rebuilds the lines of this frame that move. While the breaches option acts, every breach in the
// outer walls has an orange box about its opening and every hoverbike in flight a white box and a
// line to its breach. While the routes option acts, every route in progress is drawn through the
// waypoints its actor really follows: yellow for walking, green for floor changes, and a magenta
// box at its goal.
void
debug_update(Debug *debug,
             const World *world,
             const Population *population)
{
    debug->line.row_count = debug->static_row_count;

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

// Resets debug mode; the overlay's storage goes with the renderer's arena.
void
debug_quit(Debug *debug)
{
    memset(debug, 0, sizeof(*debug));
}

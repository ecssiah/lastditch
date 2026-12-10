// ============================================================================
// File:    src/app/debug.c
// Layer:   app
// Purpose: Implementation of the debug overlay declared in app/debug.h.
// ============================================================================

#include "app/debug.h"

#include <string.h>

#include <SDL3/SDL_stdinc.h>

#include "app/data/constants.h"
#include "core/table.h"

// ----------------------------------------------------------------------------
// Constants: debug command words
// Purpose:   Most words a command is split into.
// ----------------------------------------------------------------------------
#define DEBUG_COMMAND_WORD_MAX 4

const DebugOptionRecord DEBUG_OPTION_TABLE[DEBUG_OPTION_COUNT] =
{
    // name      on at start
    { "flying",  0 },
    { "areas",   1 },
    { "routes",  1 },
    { "info",    1 }
};

// ----------------------------------------------------------------------------
// Constants: debug overlay size
// Purpose:   How much of the world the overlay covers.
// ----------------------------------------------------------------------------
// Floors the overlay shows: every floor of the tower, the roof and the temples above it.
#define DEBUG_FLOOR_COUNT (ROOF_FLOOR_NUMBER + TEMPLE_FLOOR_COUNT)

// ----------------------------------------------------------------------------
// Function: debug_add_line
// Purpose:  Appends one line to the overlay.
// Params:   debug - debug state
//           a     - first end point, in world space
//           b     - second end point, in world space
//           color - color of the line
// Returns:  nothing
// Reads:    arguments only
// Writes:   debug.line
// ----------------------------------------------------------------------------
static void
debug_add_line(Debug *debug,
               const Vec3 a,
               const Vec3 b,
               const Color color)
{
    DebugVertexTable *line = &debug->line;
    const s32 capacity = table_grow_capacity(line->row_capacity, line->row_count + 2);
    DebugVertex *vertex;

    if (capacity != line->row_capacity)
    {
        line->vertex = (DebugVertex *)column_resize(line->vertex, sizeof(DebugVertex), capacity);
        line->row_capacity = capacity;
    }

    vertex = &line->vertex[line->row_count];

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

// ----------------------------------------------------------------------------
// Function: debug_add_box
// Purpose:  Appends the twelve edges of an axis-aligned box to the overlay.
// Params:   debug - debug state
//           min   - lower corner of the box, in world space
//           max   - upper corner of the box, in world space
//           color - color of the edges
// Returns:  nothing
// Reads:    arguments only
// Writes:   debug.line
// ----------------------------------------------------------------------------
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

// Documented in src/app/debug.h.
void
debug_init(Debug *debug,
           const World *world)
{
    const AreaTable *area = &world->area;
    const LinkTable *link = &world->link;

    debug->is_visible = DEBUG_TOOLS_ENABLED && DEBUG_VISIBLE_AT_START;
    debug->is_typing = false;
    debug->command[0] = '\0';
    debug->reply[0] = '\0';
    debug->time_request = -1.0f;

    for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
    {
        debug->option[option] = DEBUG_OPTION_TABLE[option].is_on_at_start;
    }

    for (s32 floor_number = 0; floor_number < DEBUG_FLOOR_COUNT; ++floor_number)
    {
        s32 area_count;
        const s32 *area_row_array =
            area_floor_index_get_rows(&world->area_floor_index, area, floor_number, &area_count);

        for (s32 area_index = 0; area_index < area_count; ++area_index)
        {
            const s32 area_row = area_row_array[area_index];
            const IBounds2 bounds = area_table_get_bounds(area, area_row);
            const f32 floor_z = (f32)world_get_height(area->floor_number[area_row]);
            s32 link_count;
            const s32 *link_row_array =
                area_link_index_get_rows(&world->area_link_index, area, link, area_row, &link_count);

            debug_add_box(
                debug,
                vec3_make((f32)bounds.min.x, (f32)bounds.min.y, floor_z),
                vec3_make((f32)bounds.max.x, (f32)bounds.max.y, floor_z + 2.0f),
                COLOR_RED
            );

            for (s32 link_index = 0; link_index < link_count; ++link_index)
            {
                const s32 link_row = link_row_array[link_index];
                const f32 link_x = (f32)link->position[AXIS_X][link_row];
                const f32 link_y = (f32)link->position[AXIS_Y][link_row];

                // A doorway is two cells wide across the border it pierces.
                if (link->axis[link_row] == AXIS_X)
                {
                    debug_add_box(
                        debug,
                        vec3_make(link_x, link_y, floor_z + 1.0f),
                        vec3_make(link_x + 1.0f, link_y + 2.0f, floor_z + 3.0f),
                        COLOR_CYAN
                    );
                }
                else if (link->axis[link_row] == AXIS_Y)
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

// ----------------------------------------------------------------------------
// Function: debug_route_height
// Purpose:  Finds the height at which route lines are drawn on a floor: just
//           above the floor, so that they do not sink into it.
// Params:   floor_number - floor of the line
// Returns:  The height in world space.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static f32
debug_route_height(const s32 floor_number)
{
    return (f32)world_get_height(floor_number) + 1.2f;
}

// ----------------------------------------------------------------------------
// Function: debug_add_route
// Purpose:  Appends the lines of one route in progress: straight lines through
//           the waypoints the actor has yet to reach, which are the waypoints
//           it really follows.
// Params:   debug     - debug state
//           actor     - actor table to read
//           path      - path table to read
//           path_row  - row of the route
//           actor_row - row of the route's actor
// Returns:  nothing
// Reads:    path, actor.position
// Writes:   debug.line
// ----------------------------------------------------------------------------
static void
debug_add_route(Debug *debug,
                const ActorTable *actor,
                const PathTable *path,
                const s32 path_row,
                const s32 actor_row)
{
    const f32 goal_x = (f32)path->goal_x[path_row];
    const f32 goal_y = (f32)path->goal_y[path_row];
    const f32 goal_z = debug_route_height(path->goal_floor[path_row]);
    Vec3 point = vec3_make(
        actor->position[AXIS_X][actor_row],
        actor->position[AXIS_Y][actor_row],
        actor->position[AXIS_Z][actor_row]
    );

    for (s32 index = path->waypoint_index[path_row]; index < path->waypoint_count[path_row]; ++index)
    {
        const s32 offset = path_row * PATH_WAYPOINT_CAPACITY + index;
        const Vec3 next = vec3_make(path->waypoint[0][offset], path->waypoint[1][offset], debug_route_height(path->waypoint_floor[offset]));

        debug_add_line(debug, point, next, path->waypoint_kind[offset] == WAYPOINT_KIND_CLIMB ? COLOR_GREEN : COLOR_YELLOW);

        point = next;
    }

    debug_add_box(
        debug,
        vec3_make(goal_x, goal_y, goal_z - 0.2f),
        vec3_make(goal_x + 1.0f, goal_y + 1.0f, goal_z + 0.8f),
        COLOR_MAGENTA
    );
}

// ----------------------------------------------------------------------------
// Function: debug_split_command
// Purpose:  Splits a command into the words between its spaces.
// Params:   text       - copy of the command; spaces in it are overwritten
//           word       - receives the start of each word, inside text
// Returns:  The number of words, at most DEBUG_COMMAND_WORD_MAX; words past that
//           are left in the last.
// Reads:    text
// Writes:   text, word
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: debug_find_option
// Purpose:  Looks an option up by name.
// Params:   name - name of the option, in any case
// Returns:  The option, or DEBUG_OPTION_COUNT when there is none by that name.
// Reads:    DEBUG_OPTION_TABLE
// Writes:   nothing
// ----------------------------------------------------------------------------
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

// Documented in src/app/debug.h.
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
            SDL_snprintf(debug->reply, sizeof(debug->reply), "Use 0 or 1: set %s 1", DEBUG_OPTION_TABLE[option].name);

            return;
        }

        debug->option[option] = word[2][0] == '1';

        SDL_snprintf(debug->reply, sizeof(debug->reply), "%s %d", DEBUG_OPTION_TABLE[option].name, (int)debug->option[option]);

        return;
    }

    if (SDL_strcasecmp(word[0], "list") == 0 && word_count == 1)
    {
        debug->reply[0] = '\0';

        for (s32 option = 0; option < DEBUG_OPTION_COUNT; ++option)
        {
            char entry[DEBUG_REPLY_CAPACITY];

            SDL_snprintf(entry, sizeof(entry), "%s%s %d", option > 0 ? "  " : "", DEBUG_OPTION_TABLE[option].name, (int)debug->option[option]);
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
            SDL_strlcpy(debug->reply, "Usage: time <share of the day, 0 midnight up to 1>", sizeof(debug->reply));

            return;
        }

        debug->time_request = (f32)share;

        SDL_snprintf(debug->reply, sizeof(debug->reply), "time %.2f", share);

        return;
    }

    if (SDL_strcasecmp(word[0], "help") == 0 && word_count == 1)
    {
        SDL_strlcpy(debug->reply, "Commands: set <option> 0|1, list, time <share>, help", sizeof(debug->reply));

        return;
    }

    SDL_snprintf(debug->reply, sizeof(debug->reply), "Unknown command: %s", word[0]);
}

// ----------------------------------------------------------------------------
// Function: debug_type
// Purpose:  Adds a frame's typing to the command: deletes a character for each
//           backspace, then appends the text, leaving out ~ and `, the key that
//           leaves debug mode.
// Params:   debug    - debug state
//           platform - source of the typed text
// Returns:  nothing
// Reads:    platform.text, platform.text_backspace_count
// Writes:   debug.command
// Notes:    A backspace deletes one byte, so the command is best typed in ASCII.
// ----------------------------------------------------------------------------
static void
debug_type(Debug *debug,
           const Platform *platform)
{
    size_t length = SDL_strlen(debug->command);

    for (s32 count = 0; count < platform->text_backspace_count && length > 0; ++count)
    {
        --length;
    }

    for (const char *cursor = platform->text; *cursor != '\0' && length + 1 < DEBUG_COMMAND_CAPACITY; ++cursor)
    {
        if (*cursor != '~' && *cursor != '`')
        {
            debug->command[length] = *cursor;
            ++length;
        }
    }

    debug->command[length] = '\0';
}

// Documented in src/app/debug.h.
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

// Documented in src/app/debug.h.
int
debug_option_is_active(const Debug *debug,
                       const DebugOption option)
{
    return DEBUG_TOOLS_ENABLED && debug->is_visible && debug->option[option];
}

// Documented in src/app/debug.h.
s32
debug_get_first_line_row(const Debug *debug)
{
    return debug_option_is_active(debug, DEBUG_OPTION_AREAS) ? 0 : debug->static_row_count;
}

// Documented in src/app/debug.h.
void
debug_update(Debug *debug,
             const Population *population)
{
    const PathTable *path = &population->path;

    debug->line.row_count = debug->static_row_count;

    if (!debug_option_is_active(debug, DEBUG_OPTION_ROUTES))
    {
        return;
    }

    for (s32 row = 0; row < path->row_count; ++row)
    {
        if (path->status[row] == PATH_STATUS_READY)
        {
            const s32 actor_row = actor_table_find_row(&population->actor, path->actor_id[row]);

            debug_add_route(debug, &population->actor, path, row, actor_row);
        }
    }
}

// Documented in src/app/debug.h.
void
debug_quit(Debug *debug)
{
    column_free(debug->line.vertex);

    memset(debug, 0, sizeof(*debug));
}

// ============================================================================
// File:    src/app/save.c
// Layer:   app
// Purpose: Implementation of the saved games declared in app/save.h.
// ============================================================================

#include "app/save.h"

#include <string.h>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include "app/clock.h"
#include "core/snapshot.h"

// ----------------------------------------------------------------------------
// Constants: save magic
// Purpose:   What every saved game starts with.
// ----------------------------------------------------------------------------
// The magic of a saved game.
#define SAVE_MAGIC "LDSAVE"

// ----------------------------------------------------------------------------
// Function: save_fill_header
// Purpose:  Fills in the header of a game about to be written, but for its size.
// Params:   header     - header to fill
//           nation     - tribe the player rules
//           world      - the world, for its arena and its clock
//           population - the population, for its arena
// Returns:  nothing
// Reads:    world.memory, world.clock, population.memory
// Writes:   header
// ----------------------------------------------------------------------------
static void
save_fill_header(SaveHeader *header,
                 const NationType nation,
                 const World *world,
                 const Population *population)
{
    SDL_Time now = 0;

    memset(header, 0, sizeof(*header));
    memcpy(header->magic, SAVE_MAGIC, sizeof(SAVE_MAGIC) - 1);

    SDL_GetCurrentTime(&now);

    header->version = SAVE_FORMAT_VERSION;
    header->nation = nation;
    header->action_size = sizeof(Action);
    header->culture_size = sizeof(Culture);
    header->world_size = sizeof(World);
    header->population_size = sizeof(Population);
    header->world_used = world->memory.used;
    header->population_used = population->memory.used;
    header->saved_time = (s64)now;

    calendar_format(clock_get_date(&world->clock), header->date, sizeof(header->date));
}

// Documented in src/app/save.h.
int
save_get_directory(const char *pref_path,
                   char *directory,
                   const size_t capacity)
{
    if (pref_path == NULL)
    {
        return false;
    }

    SDL_snprintf(directory, capacity, "%s%s", pref_path, SAVE_DIRECTORY_NAME);

    return true;
}

// Documented in src/app/save.h.
void
save_make_name(char *name,
               const size_t capacity,
               const NationType nation,
               const SDL_Time time)
{
    SDL_DateTime date;

    SDL_zero(date);
    SDL_TimeToDateTime(time, &date, true);

    SDL_snprintf(
        name,
        capacity,
        "%s_%04d%02d%02d_%02d%02d%02d%s",
        NATION_TYPE_NAME[nation],
        date.year,
        date.month,
        date.day,
        date.hour,
        date.minute,
        date.second,
        SAVE_FILE_EXTENSION
    );
}

// Documented in src/app/save.h.
int
save_write_stream(SDL_IOStream *stream,
                  const NationType nation,
                  const Action *action,
                  const World *world,
                  const Population *population,
                  const Culture *culture)
{
    SaveHeader header;

    save_fill_header(&header, nation, world, population);

    const int is_written =
        SDL_WriteIO(stream, &header, sizeof(header)) == sizeof(header) &&
        SDL_WriteIO(stream, action, sizeof(*action)) == sizeof(*action) &&
        SDL_WriteIO(stream, culture, sizeof(*culture)) == sizeof(*culture) &&
        snapshot_write(stream, world, sizeof(*world), &world->memory) &&
        snapshot_write(stream, population, sizeof(*population), &population->memory);

    if (!is_written)
    {
        return false;
    }

    // The size goes in last, once it is known.
    const Sint64 size = SDL_TellIO(stream);

    header.file_size = (u64)size;

    return size > 0 &&
        SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET) == 0 &&
        SDL_WriteIO(stream, &header, sizeof(header)) == sizeof(header) &&
        SDL_SeekIO(stream, size, SDL_IO_SEEK_SET) == size;
}

// Documented in src/app/save.h.
int
save_write_game(const char *path,
                const NationType nation,
                const Action *action,
                const World *world,
                const Population *population,
                const Culture *culture)
{
    char partial[CULTURE_PATH_CAPACITY];
    char directory[CULTURE_PATH_CAPACITY];

    SDL_snprintf(partial, sizeof(partial), "%s.partial", path);
    SDL_snprintf(directory, sizeof(directory), "%s", path);

    // The directory the file goes in, made if it is missing.
    char *slash = SDL_strrchr(directory, '/');

    if (slash != NULL)
    {
        *slash = '\0';
        SDL_CreateDirectory(directory);
    }

    SDL_IOStream *stream = SDL_IOFromFile(partial, "wb");

    if (stream == NULL)
    {
        return false;
    }

    const int is_written = save_write_stream(stream, nation, action, world, population, culture);
    const int is_closed = SDL_CloseIO(stream);

    if (!is_written || !is_closed)
    {
        SDL_RemovePath(partial);

        return false;
    }

    return SDL_RenamePath(partial, path);
}

// Documented in src/app/save.h.
int
save_read_header(SDL_IOStream *stream,
                 SaveHeader *header)
{
    const Sint64 size = SDL_GetIOSize(stream);

    if (SDL_ReadIO(stream, header, sizeof(*header)) != sizeof(*header))
    {
        return false;
    }

    // The date is shown, so it must end within its field whatever the file says.
    header->date[sizeof(header->date) - 1] = '\0';

    return memcmp(header->magic, SAVE_MAGIC, sizeof(SAVE_MAGIC) - 1) == 0 &&
        header->version == SAVE_FORMAT_VERSION &&
        header->nation < NATION_TYPE_COUNT &&
        header->action_size == sizeof(Action) &&
        header->culture_size == sizeof(Culture) &&
        header->world_size == sizeof(World) &&
        header->population_size == sizeof(Population) &&
        size >= 0 && header->file_size == (u64)size;
}

// Documented in src/app/save.h.
SaveReadResult
save_read_stream(SDL_IOStream *stream,
                 Action *action,
                 World *world,
                 Population *population,
                 Culture *culture,
                 NationType *nation)
{
    SaveHeader header;

    if (!save_read_header(stream, &header))
    {
        return SAVE_READ_REFUSED;
    }

    // Set up afresh, each database's arena is laid out as the saved one was; the
    // used size is checked again by its snapshot.
    world_quit(world);
    world_init_tables(world);
    population_quit(population);
    population_init_tables(population);

    if (
        header.world_used != world->memory.used ||
        header.population_used != population->memory.used
    )
    {
        return SAVE_READ_FAILED;
    }

    const int is_read =
        SDL_ReadIO(stream, action, sizeof(*action)) == sizeof(*action) &&
        SDL_ReadIO(stream, culture, sizeof(*culture)) == sizeof(*culture) &&
        snapshot_read(stream, world, sizeof(*world), &world->memory) &&
        snapshot_read(stream, population, sizeof(*population), &population->memory);

    // The renderer has meshes of the world in hand, not of this one.
    memset(world->sector_dirty, 1, sizeof(world->sector_dirty));

    *nation = (NationType)header.nation;

    return is_read ? SAVE_READ_DONE : SAVE_READ_FAILED;
}

// Documented in src/app/save.h.
SaveReadResult
save_read_game(const char *path,
               Action *action,
               World *world,
               Population *population,
               Culture *culture,
               NationType *nation)
{
    SDL_IOStream *stream = SDL_IOFromFile(path, "rb");

    if (stream == NULL)
    {
        return SAVE_READ_REFUSED;
    }

    const SaveReadResult result = save_read_stream(
        stream,
        action,
        world,
        population,
        culture,
        nation
    );

    SDL_CloseIO(stream);

    return result;
}

// ----------------------------------------------------------------------------
// Record:  SaveScan
// Purpose: What save_list_scan passes to save_list_add for each file it finds.
// ----------------------------------------------------------------------------
typedef struct SaveScan
{
    // The list being filled.
    SaveList *list;
    // The saves directory, ending with a separator.
    const char *directory;
} SaveScan;

// ----------------------------------------------------------------------------
// Function: save_list_add
// Purpose:  Adds a file of the saves directory to the list, in order of when it
//           was saved, if it is a game this build can load and is among the latest.
// Params:   userdata  - the SaveScan
//           directory - the directory, as SDL_EnumerateDirectory gives it
//           name      - name of the file
// Returns:  SDL_ENUM_CONTINUE, to look at every file.
// Reads:    the file's header
// Writes:   the list
// ----------------------------------------------------------------------------
static SDL_EnumerationResult SDLCALL
save_list_add(void *userdata,
              const char *directory,
              const char *name)
{
    const SaveScan *scan = (const SaveScan *)userdata;
    SaveList *list = scan->list;
    const size_t name_length = SDL_strlen(name);
    const size_t extension_length = sizeof(SAVE_FILE_EXTENSION) - 1;
    char path[CULTURE_PATH_CAPACITY];
    SaveHeader header;

    (void)directory;

    if (name_length <= extension_length || name_length >= SAVE_NAME_CAPACITY ||
        SDL_strcmp(name + name_length - extension_length, SAVE_FILE_EXTENSION) != 0)
    {
        return SDL_ENUM_CONTINUE;
    }

    SDL_snprintf(path, sizeof(path), "%s%s", scan->directory, name);

    SDL_IOStream *stream = SDL_IOFromFile(path, "rb");

    if (stream == NULL)
    {
        return SDL_ENUM_CONTINUE;
    }

    const int is_loadable = save_read_header(stream, &header);

    SDL_CloseIO(stream);

    if (!is_loadable)
    {
        return SDL_ENUM_CONTINUE;
    }

    // Where it goes among the rows, the latest first.
    s32 row = 0;

    while (row < list->row_count && list->saved_time[row] >= header.saved_time)
    {
        ++row;
    }

    if (row >= SAVE_LIST_CAPACITY)
    {
        return SDL_ENUM_CONTINUE;
    }

    const s32 last = (
        list->row_count < SAVE_LIST_CAPACITY
            ? list->row_count
            : SAVE_LIST_CAPACITY - 1
    );

    for (s32 other = last; other > row; --other)
    {
        memcpy(list->name[other], list->name[other - 1], sizeof(list->name[other]));
        memcpy(list->date[other], list->date[other - 1], sizeof(list->date[other]));
        list->nation[other] = list->nation[other - 1];
        list->saved_time[other] = list->saved_time[other - 1];
    }

    SDL_strlcpy(list->name[row], name, sizeof(list->name[row]));
    SDL_strlcpy(list->date[row], header.date, sizeof(list->date[row]));
    list->nation[row] = (u8)header.nation;
    list->saved_time[row] = header.saved_time;
    list->row_count = last + 1;

    return SDL_ENUM_CONTINUE;
}

// Documented in src/app/save.h.
void
save_list_scan(SaveList *list,
               const char *directory)
{
    SaveScan scan;

    list->row_count = 0;

    if (directory == NULL)
    {
        return;
    }

    scan.list = list;
    scan.directory = directory;

    SDL_EnumerateDirectory(directory, save_list_add, &scan);
}

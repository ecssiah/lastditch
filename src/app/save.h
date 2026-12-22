#ifndef APP_SAVE_H
#define APP_SAVE_H

#include <stddef.h>

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_time.h>

#include "app/action.h"
#include "app/calendar.h"
#include "app/culture.h"
#include "app/nation.h"
#include "app/population.h"
#include "app/world.h"
#include "core/types.h"

#define SAVE_FORMAT_VERSION 13
#define SAVE_DIRECTORY_NAME "saves/"
#define SAVE_FILE_EXTENSION ".ldsave"
#define SAVE_NAME_CAPACITY 128
#define SAVE_LIST_CAPACITY 6

typedef enum SaveReadResult
{
    SAVE_READ_DONE,
    SAVE_READ_REFUSED,
    SAVE_READ_FAILED
} SaveReadResult;

typedef struct SaveHeader
{
    char magic[8];
    u32 version;
    u32 nation;
    u64 action_size;
    u64 culture_size;
    u64 world_size;
    u64 population_size;
    u64 world_used;
    u64 population_used;
    u64 file_size;
    s64 saved_time;
    char date[CALENDAR_TEXT_CAPACITY];
} SaveHeader;

typedef struct SavedGame
{
    char name[SAVE_NAME_CAPACITY];
    u8 nation;
    s64 saved_time;
    char date[CALENDAR_TEXT_CAPACITY];
} SavedGame;

typedef struct SaveList
{
    s32 count;
    SavedGame save[SAVE_LIST_CAPACITY];
} SaveList;

int save_get_directory(const char *pref_path,
                       char *directory,
                       size_t capacity);

void save_make_name(char *name,
                    size_t capacity,
                    NationType nation,
                    SDL_Time time);

int save_write_stream(SDL_IOStream *stream,
                      NationType nation,
                      const Action *action,
                      const World *world,
                      const Population *population,
                      const Culture *culture);

int save_write_game(const char *path,
                    NationType nation,
                    const Action *action,
                    const World *world,
                    const Population *population,
                    const Culture *culture);

int save_read_header(SDL_IOStream *stream,
                     SaveHeader *header);

SaveReadResult save_read_stream(SDL_IOStream *stream,
                     Action *action,
                     World *world,
                     Population *population,
                     Culture *culture,
                     NationType *nation);

SaveReadResult save_read_game(const char *path,
                   Action *action,
                   World *world,
                   Population *population,
                   Culture *culture,
                   NationType *nation);

void save_list_scan(SaveList *list,
                    const char *directory);

#endif

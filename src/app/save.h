// ============================================================================
// File:    src/app/save.h
// Layer:   app
// Purpose: Saved games: a file that holds everything a game is, its world, its
//          population, the designs of every tribe and the schedule's random stream,
//          and the list of the saved games in the player's own directory. A game is
//          written as snapshots of its databases (core/snapshot.h), behind a header
//          that says which tribe the player rules, when it was saved, and the sizes
//          of everything, so that a file written by another build is refused before
//          anything of the game in hand is touched.
// ============================================================================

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

// ----------------------------------------------------------------------------
// Constants: saved games
// Purpose:   Where saved games are kept and how many are listed.
// ----------------------------------------------------------------------------
// Version of the file format; a file of any other version is refused.
#define SAVE_FORMAT_VERSION 12
// Directory of the saved games inside the player's own directory.
#define SAVE_DIRECTORY_NAME "saves/"
// Ending of the name of every saved game.
#define SAVE_FILE_EXTENSION ".ldsave"
// Longest name of a saved game's file, with its terminator.
#define SAVE_NAME_CAPACITY 128
// Most saved games listed to load, the latest first.
#define SAVE_LIST_CAPACITY 6

// ----------------------------------------------------------------------------
// Enum:    SaveReadResult
// Purpose: How reading a saved game went, and so what is left of the game in hand.
// ----------------------------------------------------------------------------
typedef enum SaveReadResult
{
    // The saved game was read in place of the game in hand.
    SAVE_READ_DONE,
    // The file is not a game this build can load; the game in hand is untouched.
    SAVE_READ_REFUSED,
    // The file was spoiled past its header; the game in hand is lost, and the
    // databases hold nothing to go on with.
    SAVE_READ_FAILED
} SaveReadResult;

// ----------------------------------------------------------------------------
// Record:  SaveHeader
// Purpose: The start of a saved game: what it is, which tribe the player rules
//          in it, when it was saved and how large each part of it is.
// ----------------------------------------------------------------------------
typedef struct SaveHeader
{
    // "LDSAVE", padded with zeros.
    char magic[8];

    // SAVE_FORMAT_VERSION of the file.
    u32 version;

    // [FK -> NationTypeId] Tribe whose judge the player embodies.
    u32 nation;

    // Size of the Action struct saved.
    u64 action_size;

    // Size of the Culture struct saved.
    u64 culture_size;

    // Size of the World struct saved.
    u64 world_size;

    // Size of the Population struct saved.
    u64 population_size;

    // Bytes of the world's arena in use.
    u64 world_used;

    // Bytes of the population's arena in use.
    u64 population_used;

    // Size of the whole file, header included, so that a file cut short is refused
    // before the game in hand is replaced.
    u64 file_size;

    // When the game was saved, as SDL_Time.
    s64 saved_time;

    // The date in the world when it was saved, as calendar_format writes it.
    char date[CALENDAR_TEXT_CAPACITY];
} SaveHeader;

// ----------------------------------------------------------------------------
// Table:    SaveList
// Purpose:  The saved games found in the saves directory, one row each, to choose
//           from when loading.
// Key:      row number
// Order:    latest saved first
// Lifetime: filled by save_list_scan, whenever the list is about to be shown;
//           fixed arrays, never allocated or released
// ----------------------------------------------------------------------------
typedef struct SaveList
{
    // Number of rows stored.
    s32 row_count;

    // Name of the file, in the saves directory.
    char name[SAVE_LIST_CAPACITY][SAVE_NAME_CAPACITY];

    // [FK -> NationTypeId] Tribe the player rules in the game.
    u8 nation[SAVE_LIST_CAPACITY];

    // When it was saved, as SDL_Time.
    s64 saved_time[SAVE_LIST_CAPACITY];

    // The date in the world when it was saved.
    char date[SAVE_LIST_CAPACITY][CALENDAR_TEXT_CAPACITY];
} SaveList;

// ----------------------------------------------------------------------------
// Function: save_get_directory
// Purpose:  Gives the directory saved games are kept in, inside the player's own.
// Params:   pref_path - the player's own directory, ending with a separator, or NULL
//           directory - receives the directory, ending with a separator
//           capacity  - size of directory, in bytes
// Returns:  true when there is one; false without a directory of the player's.
// Reads:    arguments only
// Writes:   directory
// ----------------------------------------------------------------------------
int save_get_directory(const char *pref_path,
                       char *directory,
                       size_t capacity);

// ----------------------------------------------------------------------------
// Function: save_make_name
// Purpose:  Names the file of a new game: its tribe and the time it was begun,
//           so that no two games share a file.
// Params:   name     - receives the name
//           capacity - size of name, in bytes
//           nation   - tribe the player rules
//           time     - when the game was begun
// Returns:  nothing
// Reads:    NATION_TYPE_NAME
// Writes:   name
// ----------------------------------------------------------------------------
void save_make_name(char *name,
                    size_t capacity,
                    NationType nation,
                    SDL_Time time);

// ----------------------------------------------------------------------------
// Function: save_write_stream
// Purpose:  Writes a game to a stream: the header, then the schedule, the designs,
//           and snapshots of the world and the population.
// Params:   stream     - stream to write to, from its start; it must allow seeking,
//                        to fill in the size of the file at the end
//           nation     - tribe the player rules
//           action     - the schedule
//           world      - the world
//           population - the population
//           culture    - every tribe's designs
// Returns:  true when all of it was written.
// Reads:    action, world, population, culture
// Writes:   stream
// ----------------------------------------------------------------------------
int save_write_stream(SDL_IOStream *stream,
                      NationType nation,
                      const Action *action,
                      const World *world,
                      const Population *population,
                      const Culture *culture);

// ----------------------------------------------------------------------------
// Function: save_write_game
// Purpose:  Writes a game to a file, making the directory if need be. It is
//           written beside the file and moved over it once complete, so that a
//           save cut short never spoils the one before.
// Params:   path       - path of the file
//           nation     - tribe the player rules
//           action     - the schedule
//           world      - the world
//           population - the population
//           culture    - every tribe's designs
// Returns:  true when the file was written.
// Reads:    action, world, population, culture
// Writes:   the file
// ----------------------------------------------------------------------------
int save_write_game(const char *path,
                    NationType nation,
                    const Action *action,
                    const World *world,
                    const Population *population,
                    const Culture *culture);

// ----------------------------------------------------------------------------
// Function: save_read_header
// Purpose:  Reads the header of a saved game and checks that this build can load
//           it: its magic, version and sizes, and that the stream holds the whole
//           file.
// Params:   stream - stream to read from, at the start of the file
//           header - receives the header
// Returns:  true when the game can be loaded.
// Reads:    stream
// Writes:   header
// ----------------------------------------------------------------------------
int save_read_header(SDL_IOStream *stream,
                     SaveHeader *header);

// ----------------------------------------------------------------------------
// Function: save_read_stream
// Purpose:  Reads a game from a stream in place of the game in hand. The header is
//           checked first and nothing is replaced if it fails. Then the world and
//           the population are set up afresh and their snapshots read into them,
//           and every sector of the world is marked to be meshed again.
// Params:   stream     - stream to read from, at its start
//           action     - schedule to replace
//           world      - world to replace
//           population - population to replace
//           culture    - designs to replace
//           nation     - receives the tribe the player rules
// Returns:  How it went.
// Reads:    stream
// Writes:   action, world, population, culture, nation
// ----------------------------------------------------------------------------
SaveReadResult save_read_stream(SDL_IOStream *stream,
                     Action *action,
                     World *world,
                     Population *population,
                     Culture *culture,
                     NationType *nation);

// ----------------------------------------------------------------------------
// Function: save_read_game
// Purpose:  Reads a game from a file in place of the game in hand; see
//           save_read_stream.
// Params:   path       - path of the file
//           action     - schedule to replace
//           world      - world to replace
//           population - population to replace
//           culture    - designs to replace
//           nation     - receives the tribe the player rules
// Returns:  How it went; SAVE_READ_REFUSED when the file cannot be opened.
// Reads:    the file
// Writes:   action, world, population, culture, nation
// ----------------------------------------------------------------------------
SaveReadResult save_read_game(const char *path,
                   Action *action,
                   World *world,
                   Population *population,
                   Culture *culture,
                   NationType *nation);

// ----------------------------------------------------------------------------
// Function: save_list_scan
// Purpose:  Lists the saved games in a directory that this build can load, the
//           SAVE_LIST_CAPACITY latest saved.
// Params:   list      - list to fill
//           directory - the saves directory, ending with a separator, or NULL for
//                       none
// Returns:  nothing
// Reads:    the directory and the headers of its saved games
// Writes:   list
// ----------------------------------------------------------------------------
void save_list_scan(SaveList *list,
                    const char *directory);

#endif

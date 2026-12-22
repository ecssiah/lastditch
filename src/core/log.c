#include "core/log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#define LOG_PATH_CAPACITY 1024
#define LOG_MESSAGE_CAPACITY 4096
#define LOG_TIMESTAMP_CAPACITY 32

#ifdef NDEBUG
#define LOG_BUILD_CONFIGURATION "RELEASE"
#else
#define LOG_BUILD_CONFIGURATION "DEBUG"
#endif

typedef struct LogState
{
    FILE *file;
    FILE *repository_file;
    LogLevel console_level;
} LogState;

static LogState log_state;

static const char *
log_level_to_string(const LogLevel level)
{
    switch (level)
    {
        case LOG_LEVEL_TRACE:  return "TRACE";
        case LOG_LEVEL_INFO:   return "INFO";
        case LOG_LEVEL_WARN:   return "WARN";
        case LOG_LEVEL_ERROR:  return "ERROR";
        case LOG_LEVEL_FATAL:  return "FATAL";
        default:               return "UNKNOWN";
    }
}

static int
log_path_exists(const char *path)
{
    if (path[0] == '\0')
    {
        return false;
    }

    return SDL_GetPathInfo(path, NULL) ? true : false;
}

static int
log_path_is_separator(const char character)
{
    return character == '/' || character == '\\';
}

static int
log_path_to_parent(char *directory)
{
    size_t length = strlen(directory);

    if (length > 0 && log_path_is_separator(directory[length - 1]))
    {
        --length;
    }

    while (length > 0 && !log_path_is_separator(directory[length - 1]))
    {
        --length;
    }

    if (length == 0)
    {
        return false;
    }

    directory[length] = '\0';

    return true;
}

static void
log_find_repository_root(char *root,
                         const size_t root_capacity,
                         int *is_working_directory)
{
    root[0] = '\0';
    *is_working_directory = false;

    char *working_directory = SDL_GetCurrentDirectory();

    if (working_directory == NULL)
    {
        return;
    }

    char candidate[LOG_PATH_CAPACITY];
    if (strlen(working_directory) >= sizeof(candidate) - 8)
    {
        SDL_free(working_directory);
        return;
    }

    strcpy(candidate, working_directory);
    SDL_free(working_directory);

    int is_first = true;

    char marker[LOG_PATH_CAPACITY];
    for (;;)
    {
        strcpy(marker, candidate);
        strcat(marker, ".git");

        if (log_path_exists(marker))
        {
            if (strlen(candidate) < root_capacity)
            {
                strcpy(root, candidate);
                *is_working_directory = is_first;
            }

            return;
        }

        if (!log_path_to_parent(candidate))
        {
            return;
        }

        is_first = false;
    }
}

static void
log_format_path(char *path,
                const char *directory,
                const char *prefix,
                const u32 sequence)
{
    if (directory[0] == '\0')
    {
        path[0] = '\0';
        return;
    }

    int length;
    if (sequence == 0)
    {
        length = SDL_snprintf(path, LOG_PATH_CAPACITY, "%s%s.log", directory, prefix);
    }
    else
    {
        length = SDL_snprintf(
            path,
            LOG_PATH_CAPACITY,
            "%s%s_%u.log",
            directory,
            prefix,
            (unsigned int)sequence
        );
    }

    if (length < 0 || length >= LOG_PATH_CAPACITY)
    {
        path[0] = '\0';
    }
}

void
log_set_console_level(const LogLevel level)
{
    log_state.console_level = level;
}

void
log_init(void)
{
    static const char log_directory[] = "logs/";

    SDL_CreateDirectory(log_directory);

    time_t now = time(NULL);
    const struct tm *time_info = localtime(&now);

    char session_timestamp[LOG_TIMESTAMP_CAPACITY];
    session_timestamp[0] = '\0';

    if (time_info != NULL)
    {
        strftime(session_timestamp, sizeof(session_timestamp), "%Y_%m_%d_%H_%M_%S", time_info);
    }

    char filename_prefix[LOG_TIMESTAMP_CAPACITY + 8];
    strcpy(filename_prefix, "engine_");
    strcat(filename_prefix, session_timestamp);

    char repository_log_directory[LOG_PATH_CAPACITY];
    repository_log_directory[0] = '\0';

    char repository_root[LOG_PATH_CAPACITY];
    int root_is_working_directory;
    log_find_repository_root(
        repository_root,
        sizeof(repository_root) - 8,
        &root_is_working_directory
    );

    if (repository_root[0] != '\0')
    {
        strcpy(repository_log_directory, repository_root);
        strcat(repository_log_directory, "logs/");

        SDL_CreateDirectory(repository_log_directory);

        if (root_is_working_directory)
        {
            repository_log_directory[0] = '\0';
        }
    }

    char path[LOG_PATH_CAPACITY];
    log_format_path(path, log_directory, filename_prefix, 0);
    char repository_path[LOG_PATH_CAPACITY];
    log_format_path(repository_path, repository_log_directory, filename_prefix, 0);

    for (u32 sequence = 2; log_path_exists(path) || log_path_exists(repository_path); ++sequence)
    {
        log_format_path(path, log_directory, filename_prefix, sequence);
        log_format_path(repository_path, repository_log_directory, filename_prefix, sequence);
    }

    log_state.file = path[0] != '\0' ? fopen(path, "w") : NULL;
    log_state.repository_file = repository_path[0] != '\0' ? fopen(repository_path, "w") : NULL;

    LOG_INFO("\n\nLOG INIT (%s)\n", LOG_BUILD_CONFIGURATION);
}

void
log_write(const LogLevel level,
          const char *file,
          const int line,
          const char *format,
          ...)
{
    time_t now = time(NULL);
    const struct tm *time_info = localtime(&now);

    char timestamp[LOG_TIMESTAMP_CAPACITY];
    timestamp[0] = '\0';

    if (time_info != NULL)
    {
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", time_info);
    }

    const char *filename = file != NULL ? file : "";
    const char *last_slash = strrchr(filename, '/');

    if (last_slash != NULL)
    {
        filename = last_slash + 1;
    }

    va_list arguments;
    va_start(arguments, format);
    char message[LOG_MESSAGE_CAPACITY];
    SDL_vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);

    const char *level_string = log_level_to_string(level);

    FILE *stream_array[3];
    stream_array[0] = (
        level < log_state.console_level
            ? NULL
            : (level >= LOG_LEVEL_WARN ? stderr : stdout)
    );
    stream_array[1] = log_state.file;
    stream_array[2] = log_state.repository_file;

    for (s32 stream_index = 0; stream_index < ARRAY_COUNT(stream_array); ++stream_index)
    {
        FILE *stream = stream_array[stream_index];

        if (stream == NULL)
        {
            continue;
        }

        fprintf(stream, "[%s] [%s] (%s:%d) ", timestamp, level_string, filename, line);
        fputs(message, stream);
        fputs("\n", stream);

        if (stream_index > 0 || level == LOG_LEVEL_FATAL)
        {
            fflush(stream);
        }
    }

    if (level == LOG_LEVEL_FATAL)
    {
        exit(EXIT_FAILURE);
    }
}

void
log_quit(void)
{
    LOG_INFO("\n\nLOG CLOSE\n");

    if (log_state.file != NULL)
    {
        fclose(log_state.file);
        log_state.file = NULL;
    }

    if (log_state.repository_file != NULL)
    {
        fclose(log_state.repository_file);
        log_state.repository_file = NULL;
    }
}

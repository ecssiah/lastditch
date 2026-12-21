// ============================================================================
// File:    src/core/log.h
// Layer:   core
// Purpose: Session logging to the console and to timestamped log files. One
//          log file is written to "logs" under the working directory and,
//          when the program runs from a different directory inside a
//          repository checkout, a second copy is written to the "logs"
//          directory at the repository root.
// ============================================================================

#ifndef CORE_LOG_H
#define CORE_LOG_H

#include "core/types.h"

// Severity of a log message, in increasing order. Messages at LOG_LEVEL_WARN and above go to
// stderr, the rest to stdout.
typedef enum LogLevel
{
    // Fine-grained diagnostic output.
    LOG_LEVEL_TRACE,
    // Normal progress messages.
    LOG_LEVEL_INFO,
    // Something unexpected but recoverable.
    LOG_LEVEL_WARN,
    // An operation failed.
    LOG_LEVEL_ERROR,
    // Unrecoverable; the process exits after logging.
    LOG_LEVEL_FATAL
} LogLevel;

// Write one formatted message at the named severity, tagged with the source file and line of the
// call. Used exactly like printf: LOG_INFO("Loaded %d rows", row_count);
#define LOG_TRACE(...) log_write(LOG_LEVEL_TRACE, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_INFO(...)  log_write(LOG_LEVEL_INFO,  __FILE__, __LINE__, __VA_ARGS__)
#define LOG_WARN(...)  log_write(LOG_LEVEL_WARN,  __FILE__, __LINE__, __VA_ARGS__)
#define LOG_ERROR(...) log_write(LOG_LEVEL_ERROR, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_FATAL(...) log_write(LOG_LEVEL_FATAL, __FILE__, __LINE__, __VA_ARGS__)

void log_init(void);

void log_quit(void);

void log_write(LogLevel level,
               const char *file,
               int line,
               const char *format,
               ...);

void log_set_console_level(LogLevel level);

#endif

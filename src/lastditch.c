// ============================================================================
// File:    src/lastditch.c
// Layer:   app
// Purpose: Program entry point: creates the application and runs its frame
//          loop until the user quits, or, given --headless, runs the simulation
//          alone with no window and reports on it (app/headless.h).
// ============================================================================

#include <stdio.h>
#include <stdlib.h>

#include "app/app.h"
#include "app/headless.h"

#include "core/log.h"

// ----------------------------------------------------------------------------
// State:   lastditch_app
// Purpose: The one instance of the application. It has static storage
//          because it is far too large for the stack and lives for the
//          whole run; static storage also zero-initialises it, which
//          app_init requires.
// ----------------------------------------------------------------------------
static App lastditch_app;

// ----------------------------------------------------------------------------
// Function: lastditch_run_headless
// Purpose:  Runs the simulation headless, as the command line's options say, in the
//           application's own storage for the world, population and schedule, and
//           writes its reports to standard output. The log's messages go to its
//           files, and only warnings and worse to the console.
// Params:   argc - number of arguments, the program's name among them
//           argv - the arguments
// Returns:  EXIT_SUCCESS, or EXIT_FAILURE for options it does not understand.
// Reads:    argv
// Writes:   lastditch_app.world, lastditch_app.population, lastditch_app.action,
//           standard output, the log
// ----------------------------------------------------------------------------
static int
lastditch_run_headless(const int argc,
                       char **argv)
{
    HeadlessOptions options;
    char error[128];

    if (!headless_parse_options(&options, argc, argv, error, sizeof(error)))
    {
        fprintf(stderr, "lastditch: %s\n", error);
        headless_write_usage(stderr);

        return EXIT_FAILURE;
    }

    log_set_console_level(LOG_LEVEL_WARN);
    log_init();

    headless_run(
        &options,
        &lastditch_app.world,
        &lastditch_app.population,
        &lastditch_app.action,
        stdout,
        NULL
    );

    population_quit(&lastditch_app.population);
    world_quit(&lastditch_app.world);

    log_quit();

    return EXIT_SUCCESS;
}

// ----------------------------------------------------------------------------
// Function: main
// Purpose:  Runs the application, or a headless run if the command line asks
//           for one with --headless.
// Params:   argc - number of arguments, the program's name among them
//           argv - the arguments
// Returns:  0 when the application exits normally; see lastditch_run_headless.
// Reads:    argv
// Writes:   lastditch_app
// ----------------------------------------------------------------------------
int
main(int argc,
     char **argv)
{
    if (headless_is_requested(argc, argv))
    {
        return lastditch_run_headless(argc, argv);
    }

    app_init(&lastditch_app);

    while (app_is_active(&lastditch_app))
    {
        app_update(&lastditch_app);
    }

    app_quit(&lastditch_app);

    return 0;
}

#include <stdio.h>
#include <stdlib.h>

#include "app/app.h"
#include "app/headless.h"

#include "core/log.h"

static App lastditch_app;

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

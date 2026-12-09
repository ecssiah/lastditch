// ============================================================================
// File:    src/app/app.c
// Layer:   app
// Purpose: Implementation of the application entry points declared in
//          app/app.h.
// ============================================================================

#include "app/app.h"

#include "app/data/constants.h"
#include "app/interact.h"
#include "app/rule.h"
#include "core/log.h"

// Documented in src/app/app.h.
void
app_init(App *app)
{
    app->is_evolving = true;
    app->simulation_time = 0.0;

    log_init();

    platform_init(&app->platform);

    world_init(&app->world);
    population_init(&app->population);

    action_init(&app->action);

    control_init(&app->control, &app->population);
    menu_init(&app->menu);
    render_init(&app->render, &app->platform, &app->control, &app->world);
}

// Documented in src/app/app.h.
void
app_update(App *app)
{
    platform_begin_frame(&app->platform);

    app->simulation_time += app->platform.frame_time;

    while (app->simulation_time >= FIXED_FRAME_TIME_64)
    {
        action_update(&app->action, &app->world, &app->population);

        app->simulation_time -= FIXED_FRAME_TIME_64;
    }

    Debug *debug = &app->render.debug;

    // Debug mode's own keys come first: while a command is being typed, the
    // menu, the judge and interaction take none of the keys.
    debug_update_input(debug, &app->platform, !app->menu.is_open);
    platform_set_text_input(&app->platform, debug->is_typing);

    if (debug->is_typing)
    {
        app->menu.action = MENU_ACTION_NONE;
    }
    else
    {
        menu_update(&app->menu, &app->platform);
    }

    const int input_enabled = !app->menu.is_open && !debug->is_typing;

    // The cursor is free exactly while the menu is open.
    platform_set_pointer_captured(&app->platform, !app->menu.is_open);

    switch (app->menu.action)
    {
        case MENU_ACTION_QUIT:
            platform_request_quit(&app->platform);
            break;

        case MENU_ACTION_RULE_REST:
            rule_set_judge_rule(&app->world, &app->population, RULE_REST);
            break;

        case MENU_ACTION_RULE_SCAVENGE:
            rule_set_judge_rule(&app->world, &app->population, RULE_SCAVENGE);
            break;

        case MENU_ACTION_RULE_TRADE:
            rule_set_judge_rule(&app->world, &app->population, RULE_TRADE);
            break;

        case MENU_ACTION_FLOOR_DEEPER:
        case MENU_ACTION_FLOOR_HIGHER:
        {
            const NationType nation = rule_get_judge_nation(&app->population);
            const s32 change = app->menu.action == MENU_ACTION_FLOOR_DEEPER ? -1 : 1;

            rule_set_nation_scavenge_floor(&app->world, &app->population, nation, app->population.nation_scavenge_floor[nation] + change);
            break;
        }

        case MENU_ACTION_MILITARY_FEWER:
            rule_remove_specialization(&app->world, &app->population, rule_get_judge_nation(&app->population), SPECIALIZATION_MILITARY);
            break;

        case MENU_ACTION_RELIGIOUS_FEWER:
            rule_remove_specialization(&app->world, &app->population, rule_get_judge_nation(&app->population), SPECIALIZATION_RELIGIOUS);
            break;

        case MENU_ACTION_ECONOMIC_FEWER:
            rule_remove_specialization(&app->world, &app->population, rule_get_judge_nation(&app->population), SPECIALIZATION_ECONOMIC);
            break;

        case MENU_ACTION_MILITARY_MORE:
            rule_add_specialization(&app->world, &app->population, rule_get_judge_nation(&app->population), SPECIALIZATION_MILITARY);
            break;

        case MENU_ACTION_RELIGIOUS_MORE:
            rule_add_specialization(&app->world, &app->population, rule_get_judge_nation(&app->population), SPECIALIZATION_RELIGIOUS);
            break;

        case MENU_ACTION_ECONOMIC_MORE:
            rule_add_specialization(&app->world, &app->population, rule_get_judge_nation(&app->population), SPECIALIZATION_ECONOMIC);
            break;

        default:
            break;
    }

    // The free camera is a debug option: debug mode alone keeps the judge in hand.
    control_update(&app->control, &app->platform, &app->population, input_enabled, debug_option_is_active(debug, DEBUG_OPTION_FLYING));
    interact_update(&app->world, &app->population, &app->control, &app->platform, input_enabled);
    render_update(&app->render, &app->control, &app->menu, &app->world, &app->population);
}

// Documented in src/app/app.h.
void
app_quit(App *app)
{
    render_quit(&app->render);
    platform_quit(&app->platform);

    population_quit(&app->population);
    world_quit(&app->world);

    log_quit();
}

// Documented in src/app/app.h.
int
app_is_active(const App *app)
{
    return app->platform.active;
}
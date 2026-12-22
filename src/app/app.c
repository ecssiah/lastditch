#include "app/app.h"

#include <SDL3/SDL_time.h>

#include "app/admin.h"
#include "app/construction.h"
#include "app/constants.h"
#include "app/interact.h"
#include "app/judge.h"
#include "core/log.h"

static void
app_keep_palette(App *app)
{
    char path[CULTURE_PATH_CAPACITY];

    if (!app->editor.is_palette_modified || app->platform.pref_path == NULL)
    {
        return;
    }

    SDL_snprintf(path, sizeof(path), "%s%s", app->platform.pref_path, EDITOR_PALETTE_SAVE_NAME);

    if (!editor_save_palette(&app->editor, path))
    {
        LOG_ERROR("Failed to save palette %s: %s", path, SDL_GetError());
    }
}

static void
app_save_design(App *app)
{
    Editor *editor = &app->editor;
    int is_kept = false;

    if (
        DESIGN_TARGET_RECORD[editor->target].kind == DESIGN_KIND_PATTERN &&
        construction_block_is_built(
            &app->population,
            culture_get_pattern_block(&app->culture, editor->target, editor->nation_type)
        )
    )
    {
        culture_begin_generation(&app->culture, editor->target, editor->nation_type);
    }

    culture_adopt(
        &app->culture,
        editor->target,
        editor->nation_type,
        &editor->voxel,
        &editor->pattern
    );

    app->population.nation_insignia_block[editor->nation_type] = culture_get_pattern_block(
        &app->culture,
        DESIGN_TARGET_INSIGNIA,
        editor->nation_type
    );
    app->population.nation_corner_post_block[editor->nation_type] = culture_get_pattern_block(
        &app->culture,
        DESIGN_TARGET_CORNER_POST,
        editor->nation_type
    );

    if (app->platform.pref_path != NULL)
    {
        is_kept = culture_save(
            &app->culture,
            editor->target,
            editor->nation_type,
            app->platform.pref_path
        );
    }

    editor->is_modified = false;

    message_log_send(
        &app->population.message,
        is_kept
        ? DESIGN_TARGET_RECORD[editor->target].adopted_message
        : "The design is in use, but could not be kept for the next game."
    );
}

static void
app_report_fast_forward(App *app,
                        const char *heading)
{
    char date[CALENDAR_TEXT_CAPACITY];
    char text[MESSAGE_TEXT_CAPACITY];

    calendar_format(clock_get_date(&app->world.clock), date, sizeof(date));
    SDL_snprintf(text, sizeof(text), "%s %s.", heading, date);

    message_log_send(&app->population.message, text);
}

static void
app_update_fast_forward(App *app)
{
    if (platform_button_is_pressed(&app->platform, BUTTON_TYPE_TAB))
    {
        fast_forward_stop(&app->fast_forward);
        app_report_fast_forward(app, "Fast forward stopped at");
    }
    else
    {
        fast_forward_run(
            &app->fast_forward, &app->action, &app->world, &app->population,
            app->platform.frame_time, FAST_FORWARD_FRAME_BUDGET
        );

        if (!app->fast_forward.is_running)
        {
            app_report_fast_forward(app, "Fast forward reached");
        }
    }

    if (!app->fast_forward.is_running)
    {
        app->simulation_time = 0.0;
        fast_forward_init(&app->fast_forward, &app->world.clock);

        return;
    }

    render_update_fast_forward(&app->render, &app->fast_forward, &app->world);
}

static void
app_list_saves(App *app)
{
    char directory[CULTURE_PATH_CAPACITY];
    const int has_directory = save_get_directory(
        app->platform.pref_path,
        directory,
        sizeof(directory)
    );

    save_list_scan(&app->saves, has_directory ? directory : NULL);
}

static void
app_enter_game(App *app)
{
    app->title.is_open = false;
    app->title.is_in_game = false;
    app->is_evolving = true;
    app->simulation_time = 0.0;

    control_init(&app->control, &app->population);
    menu_init(&app->menu);
    fast_forward_init(&app->fast_forward, &app->world.clock);
}

static void
app_begin_game(App *app,
               const NationType nation)
{
    char directory[CULTURE_PATH_CAPACITY];
    char name[SAVE_NAME_CAPACITY];
    char text[MESSAGE_TEXT_CAPACITY];
    SDL_Time now = 0;

    population_choose_nation(&app->population, nation);

    app->save_path[0] = '\0';

    if (app->platform.pref_path != NULL)
    {
        for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
        {
            culture_load_saved(
                &app->culture,
                (DesignTarget)target,
                nation,
                app->platform.pref_path
            );
        }
    }

    if (save_get_directory(app->platform.pref_path, directory, sizeof(directory)))
    {
        SDL_GetCurrentTime(&now);
        save_make_name(name, sizeof(name), nation, now);
        SDL_snprintf(app->save_path, sizeof(app->save_path), "%s%s", directory, name);
    }

    app_enter_game(app);

    SDL_snprintf(
        text,
        sizeof(text),
        "You are the judge of the %c%s tribe.",
        SDL_toupper(NATION_TYPE_NAME[nation][0]),
        NATION_TYPE_NAME[nation] + 1
    );
    message_log_send(&app->population.message, text);
}

static void
app_restart(App *app)
{
    world_quit(&app->world);
    population_quit(&app->population);

    world_init(&app->world);
    population_init(&app->population);
    action_init(&app->action);
    culture_init(&app->culture, app->asset_directory);
    title_init(&app->title);
    control_init(&app->control, &app->population);
    render_reload_designs(&app->render, &app->culture);

    app->is_evolving = false;
    app->save_path[0] = '\0';
}

static void
app_load_game(App *app,
              const s32 save_index)
{
    char directory[CULTURE_PATH_CAPACITY];
    char path[CULTURE_PATH_CAPACITY];
    NationType nation = NATION_TYPE_COUNT;

    if (
        save_index < 0 ||
        save_index >= app->saves.count ||
        !save_get_directory(app->platform.pref_path, directory, sizeof(directory))
    )
    {
        return;
    }

    SDL_snprintf(path, sizeof(path), "%s%s", directory, app->saves.save[save_index].name);

    switch (
        save_read_game(
            path,
            &app->action,
            &app->world,
            &app->population,
            &app->culture,
            &nation
        )
    )
    {
        case SAVE_READ_DONE:
            SDL_strlcpy(app->save_path, path, sizeof(app->save_path));
            render_reload_designs(&app->render, &app->culture);
            app_enter_game(app);
            message_log_send(&app->population.message, "Game loaded.");
            break;

        case SAVE_READ_REFUSED:
            message_log_send(&app->population.message, "That game could not be loaded.");
            break;

        case SAVE_READ_FAILED:
        default:
            app_restart(app);
            message_log_send(
                &app->population.message,
                "That game was damaged, and could not be loaded."
            );
            break;
    }
}

static void
app_save_game(App *app)
{
    if (app->save_path[0] == '\0')
    {
        message_log_send(&app->population.message, "There is nowhere to keep a saved game.");
        return;
    }

    const int is_saved = save_write_game(
        app->save_path, judge_get_nation(&app->population),
        &app->action, &app->world, &app->population, &app->culture
    );

    message_log_send(
        &app->population.message,
        is_saved ? "Game saved." : "The game could not be saved."
    );
}

static void
app_update_title(App *app)
{
    Title *title = &app->title;

    platform_set_pointer_captured(&app->platform, false);
    title_update(title, &app->platform);

    switch (title->action)
    {
        case TITLE_ACTION_NEW_GAME:
            app_begin_game(app, title->tribe);
            break;

        case TITLE_ACTION_SHOW_SAVES:
            app_list_saves(app);
            title_show_saves(title, app->saves.count, false);
            break;

        case TITLE_ACTION_LOAD_SAVE:
            app_load_game(app, title->action_index);
            break;

        case TITLE_ACTION_EXIT:
            platform_request_quit(&app->platform);
            break;

        default:
            break;
    }

    if (title->is_open && !title->is_in_game)
    {
        app->overview_time += app->platform.frame_time;
        control_view_overview(&app->control, &app->platform, app->overview_time);
    }

    render_update(
        &app->render, &app->control, &app->menu, title->is_open ? title : NULL, &app->saves,
        &app->world, &app->population, &app->culture, &app->editor, &app->fast_forward,
        (f32)(app->simulation_time / FIXED_FRAME_TIME_64)
    );
}

void
app_init(App *app)
{
    app->is_evolving = false;
    app->simulation_time = 0.0;
    app->overview_time = 0.0;
    app->save_path[0] = '\0';

    log_init();

    platform_init(&app->platform);

    world_init(&app->world);
    population_init(&app->population);

    action_init(&app->action);
    fast_forward_init(&app->fast_forward, &app->world.clock);

    control_init(&app->control, &app->population);
    menu_init(&app->menu);
    title_init(&app->title);
    editor_init(&app->editor);

    platform_resolve_path(
        &app->platform,
        "assets/",
        app->asset_directory,
        sizeof(app->asset_directory)
    );
    culture_init(&app->culture, app->asset_directory);

    if (app->platform.pref_path != NULL)
    {
        char path[CULTURE_PATH_CAPACITY];

        SDL_snprintf(path, sizeof(path), "%s%s", app->platform.pref_path, EDITOR_PALETTE_SAVE_NAME);
        editor_load_palette(&app->editor, path);
    }

    control_view_overview(&app->control, &app->platform, app->overview_time);
    render_init(&app->render, &app->platform, &app->control, &app->world);
}

void
app_update(App *app)
{
    platform_begin_frame(&app->platform);

    if (app->title.is_open)
    {
        app_update_title(app);
        return;
    }

    if (app->fast_forward.is_running)
    {
        app_update_fast_forward(app);
        return;
    }

    app->simulation_time += app->is_evolving ? app->platform.frame_time : 0.0;

    while (app->simulation_time >= FIXED_FRAME_TIME_64)
    {
        action_update(&app->action, &app->world, &app->population);

        app->simulation_time -= FIXED_FRAME_TIME_64;
    }

    Debug *debug = &app->render.debug;

    const int admin_was_open = debug->admin.is_open;

    debug_update_input(debug, &app->platform, !app->menu.is_open && !admin_was_open);
    admin_update(
        &debug->admin,
        &app->platform,
        &app->population,
        (
            DEBUG_TOOLS_ENABLED &&
            debug->is_visible &&
            !debug->is_typing &&
            !app->menu.is_open &&
            !app->editor.is_open
        )
    );
    platform_set_text_input(&app->platform, debug->is_typing);

    if (debug->time_request >= 0.0f)
    {
        clock_move_to_day_share(&app->world.clock, debug->time_request);
        debug->time_request = -1.0f;
    }

    debug_apply_spawn(
        debug,
        &app->world,
        &app->population,
        app->control.position,
        quaternion_get_forward(app->control.orientation)
    );

    app->menu.action = MENU_ACTION_NONE;
    app->editor.action = EDITOR_ACTION_NONE;

    if (!debug->is_typing && app->editor.is_open)
    {
        editor_update(&app->editor, &app->platform, app->asset_directory);
    }
    else if (!debug->is_typing && !admin_was_open)
    {
        menu_update(&app->menu, &app->platform);
    }

    if (app->editor.action == EDITOR_ACTION_SAVE)
    {
        app_save_design(app);
    }

    if (app->editor.action == EDITOR_ACTION_SAVE || app->editor.action == EDITOR_ACTION_BACK)
    {
        app_keep_palette(app);
    }

    const int input_enabled = (
        !app->menu.is_open &&
        !debug->is_typing &&
        !debug->admin.is_open
    );

    platform_set_pointer_captured(&app->platform, !app->menu.is_open);

    switch (app->menu.action)
    {
        case MENU_ACTION_QUIT:
            platform_request_quit(&app->platform);
            break;

        case MENU_ACTION_SAVE_GAME:
            app_save_game(app);
            break;

        case MENU_ACTION_SHOW_SAVES:
            app_list_saves(app);
            title_show_saves(&app->title, app->saves.count, true);
            break;

        case MENU_ACTION_DESIGN_JUDGE_CROWN:
        case MENU_ACTION_DESIGN_MILITARY_CAP:
        case MENU_ACTION_DESIGN_MERCHANT_CAP:
        case MENU_ACTION_DESIGN_HEAD_WRAP:
        case MENU_ACTION_DESIGN_INSIGNIA:
        case MENU_ACTION_DESIGN_CORNER_POST:
            editor_open(
                &app->editor,
                menu_get_design_target(app->menu.action),
                judge_get_nation(&app->population),
                &app->culture
            );
            break;

        case MENU_ACTION_FAST_FORWARD:
            if (fast_forward_start(&app->fast_forward, &app->world.clock))
            {
                app->menu.is_open = false;
                app->simulation_time = 0.0;
            }
            else
            {
                message_log_send(
                    &app->population.message,
                    "The fast forward target must lie ahead of now."
                );
            }
            break;

        default:
        {
            s32 change = 0;
            const FastForwardField field = menu_get_target_change(app->menu.action, &change);

            if (field != FAST_FORWARD_FIELD_COUNT)
            {
                fast_forward_adjust_target(&app->fast_forward, field, change);
            }
            break;
        }
    }

    const f32 blend = (f32)(app->simulation_time / FIXED_FRAME_TIME_64);

    control_update(
        &app->control,
        &app->platform,
        &app->population,
        input_enabled,
        debug_option_is_active(debug, DEBUG_OPTION_FLYING),
        blend
    );
    interact_update(&app->world, &app->population, &app->control, &app->platform, input_enabled);

    if (debug->is_visible && app->population.dialog.is_open)
    {
        debug->has_inspected = true;
        debug->inspected_id = app->population.dialog.speaker_id;
    }

    render_update(
        &app->render, &app->control, &app->menu, NULL, &app->saves,
        &app->world, &app->population, &app->culture, &app->editor, &app->fast_forward, blend
    );
}

void
app_quit(App *app)
{
    app_keep_palette(app);

    render_quit(&app->render);
    platform_quit(&app->platform);

    population_quit(&app->population);
    world_quit(&app->world);

    log_quit();
}

int
app_is_active(const App *app)
{
    return app->platform.active;
}

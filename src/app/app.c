// ============================================================================
// File:    src/app/app.c
// Layer:   app
// Purpose: Implementation of the application entry points declared in
//          app/app.h.
// ============================================================================

#include "app/app.h"

#include "app/construction.h"
#include "app/data/constants.h"
#include "app/interact.h"
#include "app/rule.h"
#include "core/log.h"

// ----------------------------------------------------------------------------
// Function: app_keep_palette
// Purpose:  Writes the player's palette to their own directory, if it changed, so
//           that the next game starts with it.
// Params:   app - application state
// Returns:  nothing
// Reads:    app.editor.palette, app.editor.is_palette_modified,
//           app.platform.pref_path
// Writes:   the palette file, app.editor.is_palette_modified
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Function: app_save_design
// Purpose:  Gives the design open in the editor to the player's tribe, writes it
//           to the player's own directory so that the next game starts with it,
//           and tells the player.
// Params:   app - application state
// Returns:  nothing
// Reads:    app.editor, app.platform.pref_path
// Writes:   app.culture, app.editor.is_modified, app.population.message; the
//           design's save file
// ----------------------------------------------------------------------------
static void
app_save_design(App *app)
{
    Editor *editor = &app->editor;
    int is_kept = false;

    // Once the tribe has built with an insignia, what it built keeps that generation,
    // and the new design starts the next. Until then there is nothing to keep it for.
    if (editor->target == DESIGN_TARGET_INSIGNIA &&
        construction_block_is_built(&app->population, culture_get_insignia_block(&app->culture, editor->nation_type)))
    {
        culture_begin_generation(&app->culture, editor->target, editor->nation_type);
    }

    culture_adopt(&app->culture, editor->target, editor->nation_type, &editor->voxel, &editor->pattern);

    app->population.nation_insignia_block[editor->nation_type] = culture_get_insignia_block(&app->culture, editor->nation_type);

    if (app->platform.pref_path != NULL)
    {
        is_kept = culture_save(&app->culture, editor->target, editor->nation_type, app->platform.pref_path);
    }

    editor->is_modified = false;

    message_table_send(
        &app->population.message,
        is_kept ? DESIGN_TARGET_TABLE[editor->target].adopted_message : "The design is in use, but could not be kept for the next game."
    );
}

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
    editor_init(&app->editor);

    platform_resolve_path(&app->platform, "assets/", app->asset_directory, sizeof(app->asset_directory));
    culture_init(&app->culture, app->asset_directory);

    // The player's tribe takes on what the player designed in earlier games, and
    // the player gets back the palette they mixed.
    if (app->platform.pref_path != NULL)
    {
        char path[CULTURE_PATH_CAPACITY];

        SDL_snprintf(path, sizeof(path), "%s%s", app->platform.pref_path, EDITOR_PALETTE_SAVE_NAME);
        editor_load_palette(&app->editor, path);

        for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
        {
            culture_load_saved(&app->culture, (DesignTarget)target, rule_get_judge_nation(&app->population), app->platform.pref_path);
        }
    }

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

    app->menu.action = MENU_ACTION_NONE;
    app->editor.action = EDITOR_ACTION_NONE;

    // The editor stands in for the menu it was opened from, and leaving it goes
    // back there.
    if (!debug->is_typing && app->editor.is_open)
    {
        editor_update(&app->editor, &app->platform, app->asset_directory);
    }
    else if (!debug->is_typing)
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

        case MENU_ACTION_RULE_DEVELOP:
            rule_set_judge_rule(&app->world, &app->population, RULE_DEVELOP);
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

        case MENU_ACTION_DESIGN_JUDGE_CROWN:
        case MENU_ACTION_DESIGN_MILITARY_CAP:
        case MENU_ACTION_DESIGN_MERCHANT_CAP:
        case MENU_ACTION_DESIGN_HEAD_WRAP:
        case MENU_ACTION_DESIGN_INSIGNIA:
            // Only the player's own tribe's design is opened, and only it changes.
            editor_open(&app->editor, menu_get_design_target(app->menu.action), rule_get_judge_nation(&app->population), &app->culture);
            break;

        default:
            break;
    }

    // The free camera is a debug option: debug mode alone keeps the judge in hand.
    control_update(&app->control, &app->platform, &app->population, input_enabled, debug_option_is_active(debug, DEBUG_OPTION_FLYING));
    interact_update(&app->world, &app->population, &app->control, &app->platform, input_enabled);
    render_update(&app->render, &app->control, &app->menu, &app->world, &app->population, &app->culture, &app->editor);
}

// Documented in src/app/app.h.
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

// Documented in src/app/app.h.
int
app_is_active(const App *app)
{
    return app->platform.active;
}
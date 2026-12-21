// ============================================================================
// File:    src/app/app.h
// Layer:   app
// Purpose: The application: the composition of every subsystem's state and
//          the three entry points that start it, run one frame and shut it
//          down.
// ============================================================================

#ifndef APP_APP_H
#define APP_APP_H

#include "app/action.h"
#include "app/control.h"
#include "app/culture.h"
#include "app/editor.h"
#include "app/fast_forward.h"
#include "app/menu.h"
#include "app/population.h"
#include "app/render.h"
#include "app/save.h"
#include "app/title.h"
#include "app/world.h"
#include "core/types.h"
#include "platform/platform.h"

// All state of the running application. The world and population are the simulation's databases;
// the other members are the systems that read and update them.
typedef struct App
{
    // True while the simulation advances: from when a game is begun or loaded. Time
    // stands still before that, and while the saved games are listed in play.
    int is_evolving;

    // Real time the view from above the tower has been shown, in seconds, which
    // moves its camera about the tower.
    f64 overview_time;

    // Real time not yet consumed by simulation steps, in seconds.
    f64 simulation_time;

    // Window, clock and input.
    Platform platform;

    // Fixed-step simulation driver.
    Action action;

    // World database.
    World world;

    // Population database.
    Population population;

    // Player control and camera.
    Control control;

    // The primary menu.
    Menu menu;

    // The window at the start of a session, and the list of saved games in play.
    Title title;

    // The saved games last listed.
    SaveList saves;

    // File the game in hand is saved to: named when it is begun, or the file it was
    // loaded from; empty when there is no directory of the player's to keep it in.
    char save_path[CULTURE_PATH_CAPACITY];

    // The designs every tribe has adopted.
    Culture culture;

    // The design editor, opened from the menu's Design page.
    Editor editor;

    // Fast forwarding: the target set on the menu's Time page, and the run to it.
    FastForward fast_forward;

    // The assets directory, ending with a separator: where the design templates are.
    char asset_directory[CULTURE_PATH_CAPACITY];

    // Renderer.
    Render render;
} App;

void app_init(App *app);

void app_update(App *app);

void app_quit(App *app);

int app_is_active(const App *app);

#endif

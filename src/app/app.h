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
#include "app/menu.h"
#include "app/population.h"
#include "app/render.h"
#include "app/world.h"
#include "core/types.h"
#include "platform/platform.h"

// ----------------------------------------------------------------------------
// State:   App
// Purpose: All state of the running application. The world and population
//          are the simulation's databases; the other members are the
//          systems that read and update them.
// ----------------------------------------------------------------------------
typedef struct App
{
    int is_evolving;                // True while the simulation advances; reserved for pausing.
    f64 simulation_time;            // Real time not yet consumed by simulation steps, in seconds.
    Platform platform;              // Window, clock and input.
    Action action;                  // Fixed-step simulation driver.
    World world;                    // World database.
    Population population;          // Population database.
    Control control;                // Player control and camera.
    Menu menu;                      // The primary menu.
    // The designs every tribe has adopted.
    Culture culture;
    // The design editor, opened from the menu's Design page.
    Editor editor;
    // The assets directory, ending with a separator: where the design templates are.
    char asset_directory[CULTURE_PATH_CAPACITY];
    Render render;                  // Renderer.
} App;

// ----------------------------------------------------------------------------
// Function: app_init
// Purpose:  Starts the application: logging, the platform, world
//           generation, the initial population, the simulation driver,
//           player control, the tribes' cultures (with the designs the player
//           saved in an earlier game) and the renderer, in that order.
// Params:   app - application state to initialise; must be zero-initialised
// Returns:  nothing
// Reads:    the asset files and reference tables, through the subsystems
// Writes:   app
// ----------------------------------------------------------------------------
void app_init(App *app);

// ----------------------------------------------------------------------------
// Function: app_update
// Purpose:  Runs one frame: gathers input, advances the simulation by as
//           many fixed steps as the elapsed time covers, runs the menu or the
//           design editor, applies player control and draws. A design saved in
//           the editor becomes the player's tribe's alone and is written to the
//           player's own directory, as is the palette when the editor is left or
//           saved from.
// Params:   app - application state
// Returns:  nothing
// Reads:    app
// Writes:   app
// ----------------------------------------------------------------------------
void app_update(App *app);

// ----------------------------------------------------------------------------
// Function: app_quit
// Purpose:  Keeps the player's palette, if it changed, then shuts the application
//           down and releases everything it owns.
// Params:   app - application state
// Returns:  nothing
// Reads:    app
// Writes:   app
// ----------------------------------------------------------------------------
void app_quit(App *app);

// ----------------------------------------------------------------------------
// Function: app_is_active
// Purpose:  Tests whether the application should keep running.
// Params:   app - application state
// Returns:  false once the user has asked to quit.
// Reads:    app.platform.active
// Writes:   nothing
// ----------------------------------------------------------------------------
int app_is_active(const App *app);

#endif

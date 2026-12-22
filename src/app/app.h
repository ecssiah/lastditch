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

typedef struct App
{
    int is_evolving;
    f64 overview_time;
    f64 simulation_time;
    Platform platform;
    Action action;
    World world;
    Population population;
    Control control;
    Menu menu;
    Title title;
    SaveList saves;
    char save_path[CULTURE_PATH_CAPACITY];
    Culture culture;
    Editor editor;
    FastForward fast_forward;
    char asset_directory[CULTURE_PATH_CAPACITY];
    Render render;
} App;

void app_init(App *app);

void app_update(App *app);

void app_quit(App *app);

int app_is_active(const App *app);

#endif

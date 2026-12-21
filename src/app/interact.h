// ============================================================================
// File:    src/app/interact.h
// Layer:   app
// Purpose: The judge's interactions with the actors around it. The interact key
//          (BUTTON_TYPE_F) acts on what the judge is looking at: the first thing a
//          ray cast from its eyes along its view meets, within INTERACT_RANGE. For
//          now that means talking to an agent, a judge or a trader, which answers
//          under its name: an agent of the judge's nation says in one sentence what
//          it needs most, the judge's own trader speaks of trade, and the words go
//          into the dialog (app/dialog.h). This is how the player learns how its
//          agents are: by asking them, never by reading their needs off a menu.
// ============================================================================

#ifndef APP_INTERACT_H
#define APP_INTERACT_H

#include "app/control.h"
#include "app/population.h"
#include "app/world.h"
#include "core/geometry.h"
#include "core/types.h"
#include "platform/platform.h"

const char *interact_describe_needs(f32 food,
                                    f32 water,
                                    f32 energy);

Agent *interact_find_target(const World *world,
                            Population *population,
                            Vec3 eye,
                            Vec3 forward);

void interact_update(const World *world,
                     Population *population,
                     const Control *control,
                     const Platform *platform,
                     int input_enabled);

#endif

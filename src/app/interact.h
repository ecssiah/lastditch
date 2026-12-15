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

// ----------------------------------------------------------------------------
// Function: interact_describe_needs
// Purpose:  Puts an agent's most pressing need into the one sentence it says to
//           its judge: its lowest need, and how badly it is off for it. An agent
//           with every need at NEED_CONSUME_BELOW or above says it is well.
// Params:   food   - how fed the agent is
//           water  - how watered the agent is
//           energy - how rested the agent is
// Returns:  The sentence; a compiled in string.
// Reads:    INTERACT_NEED_LINE
// Writes:   nothing
// Notes:    A tie goes to the need named first: food, then water, then rest.
// ----------------------------------------------------------------------------
const char *interact_describe_needs(f32 food,
                                    f32 water,
                                    f32 energy);

// ----------------------------------------------------------------------------
// Function: interact_find_target
// Purpose:  Finds the actor the judge is looking at: the first agent, judge or trader,
//           other than the player's own judge, whose collider a ray from its eyes
//           along its view meets, within INTERACT_RANGE and before the ray meets a
//           block.
// Params:   world      - the world to look through
//           population - population database
//           eye        - start of the ray: the judge's eyes, in world space
//           forward    - unit vector the judge looks along
// Returns:  The actor's row in the actor table, or TABLE_ROW_NONE.
// Reads:    population.actor_grid, population.judge_id, actor.actor_id,
//           actor.actor_type, actor.position,
//           actor.collider_radius,
//           world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 interact_find_target(const World *world,
                         const Population *population,
                         Vec3 eye,
                         Vec3 forward);

// ----------------------------------------------------------------------------
// Function: interact_update
// Purpose:  Runs one frame of interaction. While the player drives the judge, a
//           press of the interact key opens the dialog with what the agent it
//           looks at says, or closes the dialog when it looks at nobody or at the
//           agent it is already talking to. The dialog also closes once the speaker is
//           INTERACT_CLOSE_RANGE away, and whenever the player is not driving the
//           judge.
// Params:   world         - the world to look through
//           population    - population database
//           control       - the camera, at the judge's eyes while it is driven
//           platform      - source of button input
//           input_enabled - false while the menu holds the player's input
// Returns:  nothing
// Reads:    control.actor_id, control.position, control.orientation,
//           population.judge_id, population.need, actor.nation_type,
//           actor.specialization, actor.position
// Writes:   population.dialog
// ----------------------------------------------------------------------------
void interact_update(const World *world,
                     Population *population,
                     const Control *control,
                     const Platform *platform,
                     int input_enabled);

#endif

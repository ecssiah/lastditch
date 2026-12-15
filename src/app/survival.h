// ============================================================================
// File:    src/app/survival.h
// Layer:   app
// Purpose: What an agent does when nobody asks anything more of it: keep itself and
//          its tribe going, in the way its judge's focus shapes. Whenever its task
//          list runs out, an agent looks at its own needs and at what its tribe has,
//          and sets itself to an activity: resting when it is worn out or wants to
//          eat, dealing with the trader when it is economic and the store is short,
//          scavenging while the tribe's reserve is low, worshipping at the temple
//          while the tribe's devotion is short of its aim, and putting up the
//          buildings its focus allows. The focus (FOCUS_TABLE) sets how tired it lets
//          itself get, how much store and reserve it wants and how far it builds; a
//          tribe in unrest builds nothing. Left alone under any focus, a tribe keeps
//          itself going.
// ============================================================================

#ifndef APP_SURVIVAL_H
#define APP_SURVIVAL_H

#include "app/actor.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Record:  ActivityRecord
// Purpose: Row type of ACTIVITY_TABLE.
// ----------------------------------------------------------------------------
typedef struct ActivityRecord
{
    // Name of the activity, as the log gives it.
    const char *name;
    // Change in an agent's rest per simulation step at the activity.
    f32 energy_per_step;
} ActivityRecord;

// ----------------------------------------------------------------------------
// Reference: ACTIVITY_TABLE
// Purpose:   What each activity means. Adding an activity is adding a row.
// Key:       ActivityType
// Order:     rows in ActivityType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const ActivityRecord ACTIVITY_TABLE[ACTIVITY_COUNT];

// ----------------------------------------------------------------------------
// Function: survival_choose_activity
// Purpose:  Decides what an agent sets itself to next, by the levers of its
//           judge's focus. It rests when its rest is below the focus's rest_below,
//           or below its rest_until (fully, in unrest) while it is already resting,
//           and when it wants food or water its store has. An economic agent then
//           deals with the trader when the store holds less than the focus's
//           stock_per_agent of either per agent, the ship has something to sell, the
//           tribe can pay and the trader opens within SURVIVAL_TRADE_LEAD_STEPS.
//           Anyone scavenges while the tribe has less than the focus's
//           reserve_per_agent components per agent, in credit, in its piles and in
//           its agents' hands, and room in its yard. A religious agent worships while
//           the tribe's devotion is below the focus's devotion_aim. Anyone builds
//           while the tribe has building left within its limit and is not in unrest,
//           and under a focus where everyone worships, worships after that.
//           Otherwise it rests. A child always rests.
// Params:   population - population database
//           actor_row  - row of the agent in the actor table
// Returns:  The activity.
// Reads:    population.need, actor.activity, actor.nation_type, actor.specialization,
//           population.nation_agent_count, population.nation_focus, FOCUS_TABLE,
//           population.nation_stability, population.nation_devotion, the nation's
//           store, credit, piles, yard, ship and buildings
// Writes:   nothing
// ----------------------------------------------------------------------------
ActivityType survival_choose_activity(const struct Population *population,
                                      s32 actor_row);

// ----------------------------------------------------------------------------
// Function: survival_plan
// Purpose:  Gives an agent with no tasks its next ones: it chooses its activity
//           with survival_choose_activity, and then takes the next step of it.
//           Plating it carries goes back to its tribe unless it builds. Resting is
//           putting away the block it holds, if there is room for it at home, and
//           the provisions it carries, or else consuming what it wants from the
//           storage block, or else getting home and wandering there, pausing after
//           each leg. Worshipping is standing in prayer at a spot in the temple. An
//           agent with nothing left to build rests.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    see survival_choose_activity, scavenge_plan, trade_plan and
//           construction_plan
// Writes:   actor.activity, population.tasks, population.random; see scavenge_plan,
//           trade_plan and construction_plan
// ----------------------------------------------------------------------------
void survival_plan(struct World *world,
                   struct Population *population,
                   s32 row,
                   s32 actor_row);

#endif

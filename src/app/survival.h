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

#include "app/agent.h"
#include "core/types.h"

struct Agent;
struct World;
struct Population;

// Row type of ACTIVITY_TABLE.
typedef struct ActivityRecord
{
    // Name of the activity, as the log gives it.
    const char *name;
    
    // Change in an agent's rest per simulation step at the activity.
    f32 energy_per_step;
    
} ActivityRecord;

extern const ActivityRecord ACTIVITY_TABLE[ACTIVITY_COUNT];

ActivityType survival_choose_activity(const struct Population *population,
                                      const struct Agent *agent);

void survival_plan(struct World *world,
                   struct Population *population,
                   struct Agent *agent);

#endif

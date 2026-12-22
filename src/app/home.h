#ifndef APP_HOME_H
#define APP_HOME_H

#include "app/nation.h"
#include "app/task.h"

#include "core/geometry.h"
#include "core/types.h"

struct Agent;
struct World;
struct Population;
struct Structure;

#define HOME_SLOT_STORAGE 0

typedef struct Household
{
    u8 nation_type;
    s32 structure_id;
    s32 ration_count;
    s32 water_count;
} Household;

void home_update_pairs(struct Population *population,
                       s64 now,
                       f32 years);

s32 home_count_members(const struct Population *population,
                       s32 household_id);

int home_structure_is_home(const struct Population *population,
                           s32 structure_id);

struct Structure *home_get_structure(const struct Population *population,
                                     const struct Agent *agent);

int home_get_cell(const struct Structure *structure,
                  s32 slot,
                  IVec3 *cell);

s32 home_get_bed_slot(const struct Population *population,
                      const struct Agent *agent);

int home_find_bed(const struct World *world,
                  const struct Population *population,
                  const struct Agent *agent,
                  IVec3 *cell);

int home_has_work(const struct World *world,
                  const struct Population *population,
                  const struct Agent *agent);

void home_plan(const struct World *world,
               const struct Population *population,
               struct Agent *agent);

int home_append_sleep(const struct World *world,
                      const struct Population *population,
                      struct Agent *agent);

TaskStatus home_update_furnish(struct World *world,
                               struct Population *population,
                               struct Agent *agent);

TaskStatus home_update_pantry(struct World *world,
                              struct Population *population,
                              struct Agent *agent);

TaskStatus home_update_sleep(struct World *world,
                             struct Population *population,
                             struct Agent *agent);

#endif

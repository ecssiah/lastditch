#ifndef APP_RULE_H
#define APP_RULE_H

#include "app/agent.h"
#include "app/nation.h"

#include "core/types.h"

struct World;
struct Population;

typedef enum FocusType
{
    FOCUS_EXPANSION,
    FOCUS_DEVOTION,
    FOCUS_STABILITY,
    FOCUS_COUNT
} FocusType;

typedef struct FocusRecord
{
    const char *name;
    f32 rest_below;
    f32 rest_until;
    s32 stock_per_agent;
    s32 reserve_per_agent;
    s32 structure_limit;
    f32 devotion_aim;
    int everyone_worships;
    f32 stability_shift;
    f32 devotion_per_minute;
    f32 births_per_woman;
    s32 specialization_count[SPECIALIZATION_COUNT];
} FocusRecord;

extern const FocusRecord FOCUS_RECORD[FOCUS_COUNT];

void rule_set_focus(struct Population *population,
                    NationType nation,
                    FocusType focus);

void rule_follow_focus(struct World *world,
                       struct Population *population,
                       NationType nation);

s32 rule_count_specialization(const struct Population *population,
                              NationType nation,
                              SpecializationType specialization);

int rule_add_specialization(struct World *world,
                            struct Population *population,
                            NationType nation,
                            SpecializationType specialization);

int rule_remove_specialization(struct World *world,
                               struct Population *population,
                               NationType nation,
                               SpecializationType specialization);

NationType rule_get_judge_nation(const struct Population *population);

#endif

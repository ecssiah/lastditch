#ifndef APP_PRODUCTION_H
#define APP_PRODUCTION_H

#include "app/block.h"
#include "app/item.h"
#include "app/nation.h"
#include "app/task.h"

#include "core/types.h"

struct Agent;
struct World;
struct Population;

typedef enum ProvisionType
{
    PROVISION_FOOD,
    PROVISION_WATER,
    PROVISION_COUNT,
    PROVISION_NONE = PROVISION_COUNT
} ProvisionType;

typedef struct ProvisionRecord
{
    ItemType item_type;
    BlockType block_type;
} ProvisionRecord;

typedef struct Batch
{
    s32 owner_id;
    s32 amount;
    u64 ready_step;
} Batch;

extern const ProvisionRecord PROVISION_RECORD[PROVISION_COUNT];

s32 production_count_coming(const struct Population *population,
                            const struct Agent *agent,
                            ProvisionType provision);

int production_has_work(const struct World *world,
                        struct Population *population,
                        const struct Agent *agent);

void production_plan(const struct World *world,
                     struct Population *population,
                     struct Agent *agent);

TaskStatus production_update_load(struct World *world,
                                  struct Population *population,
                                  struct Agent *agent);

TaskStatus production_update_collect(struct World *world,
                                     struct Population *population,
                                     struct Agent *agent);

#endif

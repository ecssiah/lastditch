#ifndef APP_ADMIN_H
#define APP_ADMIN_H

#include "app/agent.h"
#include "app/nation.h"
#include "app/population.h"
#include "core/types.h"
#include "platform/platform.h"

#define ADMIN_PAGE_COUNT (NATION_TYPE_COUNT + 1)
#define ADMIN_PAGE_RAIDERS NATION_TYPE_COUNT
#define ADMIN_VISIBLE_ROWS 14
#define ADMIN_LINE_CAPACITY 96
#define ADMIN_SUMMARY_LINE_COUNT 3

typedef struct Admin
{
    u8 is_open;
    u8 is_detail;
    s32 page;
    s32 row;
    s32 top;
    f64 hold_seconds;
} Admin;

void admin_update(Admin *admin,
                  const Platform *platform,
                  const Population *population,
                  int is_allowed);

s32 admin_count_page(const Population *population,
                     s32 page);

const Agent *admin_find_row(const Population *population,
                            s32 page,
                            s32 row);

void admin_format_row(const Population *population,
                      const Agent *agent,
                      s64 now,
                      char *text,
                      size_t capacity);

void admin_format_summary(const Population *population,
                          s32 page,
                          char line[ADMIN_SUMMARY_LINE_COUNT][ADMIN_LINE_CAPACITY]);

#endif

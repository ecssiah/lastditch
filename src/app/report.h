#ifndef APP_REPORT_H
#define APP_REPORT_H

#include "app/population.h"

#include "core/types.h"

#define REPORT_COLUMN_COUNT 2
#define REPORT_LINE_CAPACITY 22
#define REPORT_TEXT_CAPACITY 96
#define REPORT_RELATIVE_CAPACITY 16
#define REPORT_WRAP_LENGTH 64

typedef struct Report
{
    char line[REPORT_COLUMN_COUNT][REPORT_LINE_CAPACITY][REPORT_TEXT_CAPACITY];
    s32 line_count[REPORT_COLUMN_COUNT];
} Report;

void report_fill(Report *report,
                 const Population *population,
                 const Agent *agent);

#endif

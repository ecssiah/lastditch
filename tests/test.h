#ifndef TESTS_TEST_H
#define TESTS_TEST_H

#include "app/population.h"
#include "app/world.h"
#include "core/types.h"

#define TEST_CHECK(condition) test_check((condition) ? true : false, #condition, __FILE__, __LINE__)
#define TEST_CHECK_S32(actual, expected) \
    test_check_s32((s32)(actual), (s32)(expected), #actual, __FILE__, __LINE__)
#define TEST_CHECK_F32(actual, expected, tolerance) \
    test_check_f32( \
        (f32)(actual), \
        (f32)(expected), \
        (f32)(tolerance), \
        #actual, \
        __FILE__, \
        __LINE__ \
    )

#define TEST_TALLY_BEGIN() test_tally_begin(__FILE__, __LINE__)
#define TEST_TALLY_END() test_tally_end()

typedef void (*TestSuiteFunction)(void);

void test_check(int passed,
                const char *expression,
                const char *file,
                int line);

void test_check_s32(s32 actual,
                    s32 expected,
                    const char *expression,
                    const char *file,
                    int line);

void test_check_f32(f32 actual,
                    f32 expected,
                    f32 tolerance,
                    const char *expression,
                    const char *file,
                    int line);

void test_tally_begin(const char *file,
                      int line);

void test_tally_end(void);

u64 test_hash_bytes(u64 hash,
                    const void *data,
                    size_t size);

u64 test_hash_begin(void);

MemoryArena *test_get_arena(void);

void test_init_population(Population *population);

void test_leave_homes(Population *population);

void test_clear_yard_stock(World *world);

void test_enrich_platform(World *world,
                          NationType nation);

void test_stock_components(Population *population,
                           NationType nation);

void test_keep_tribes_home(Population *population);

World *test_get_world(void);

const char *test_get_asset_directory(void);

void test_core_run(void);

void test_lists_run(void);

void test_world_run(void);

void test_navigation_run(void);

void test_construction_run(void);

void test_combat_run(void);

void test_life_run(void);

void test_society_run(void);

void test_simulation_run(void);

void test_presentation_run(void);

#endif

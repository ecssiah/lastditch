// ============================================================================
// File:    tests/test.h
// Layer:   test
// Purpose: The test program's small framework: check macros that record
//          failures without stopping, the shared fixtures and the entry
//          points of the test suites.
// ============================================================================

#ifndef TESTS_TEST_H
#define TESTS_TEST_H

#include "app/population.h"
#include "app/world.h"
#include "core/types.h"

// Record the outcome of one expectation, tagged with the source line. TEST_CHECK takes a condition;
// TEST_CHECK_S32 compares two integers and reports both on failure; TEST_CHECK_F32 compares two
// floating point values within a tolerance. A failed check does not stop the test, so one run
// reports every failure.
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

// Gather the checks of a loop into one. Between the two, every check, those of the helpers the loop
// calls included, is tallied instead of counted, and TEST_TALLY_END asserts the tally once: one
// check that passes when none of them failed, and that reports how many failed and the first
// failure when any did. A loop over thousands of cells or steps then counts as the one rule it
// checks, and a broken rule reports one line. Tallies may nest; only the outermost one counts.
#define TEST_TALLY_BEGIN() test_tally_begin(__FILE__, __LINE__)
#define TEST_TALLY_END() test_tally_end()

// Signature of a test suite: a function that runs the checks of one area of the code base.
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

void test_clear_yard_stock(World *world);

void test_keep_tribes_home(Population *population);

World *test_get_world(void);

const char *test_get_asset_directory(void);

void test_core_run(void);

void test_tables_run(void);

void test_world_run(void);

void test_navigation_run(void);

void test_construction_run(void);

void test_combat_run(void);

void test_life_run(void);

void test_ruling_run(void);

void test_simulation_run(void);

void test_presentation_run(void);

#endif

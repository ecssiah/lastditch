// ============================================================================
// File:    tests/test_main.c
// Layer:   test
// Purpose: Entry point and framework of the test program. Runs every suite
//          listed in TEST_SUITE_TABLE and reports the number of failed
//          checks through the exit status.
// ============================================================================

#include "test.h"

#include <stdio.h>
#include <string.h>

#include "app/rule.h"
#include "app/scavenge.h"
#include "core/geometry.h"

// ----------------------------------------------------------------------------
// Constants: test program limits
// Purpose:   Fixed sizes used by the test framework.
// ----------------------------------------------------------------------------
// Rows of TEST_SUITE_TABLE.
#define TEST_SUITE_COUNT 10
// Size of the scratch arena of test_get_arena: room for a world's cells and more.
#define TEST_ARENA_BYTES ((size_t)64 << 20)
// Longest asset directory, with terminator.
#define TEST_PATH_CAPACITY 1024
// Longest report of a failed check kept by a tally, with terminator.
#define TEST_FAILURE_TEXT_CAPACITY 256
// Components test_keep_tribes_home gives each tribe: far more than it could spend in any
// test.
#define TEST_RICH_COMPONENTS 1000000
// Rations, and as many water, test_keep_tribes_home puts in each tribe's store: more
// than its agents could eat in any test.
#define TEST_RICH_STORE 100000

// ----------------------------------------------------------------------------
// Record:  TestSuiteRecord
// Purpose: Row type of TEST_SUITE_TABLE.
// ----------------------------------------------------------------------------
typedef struct TestSuiteRecord
{
    // Name printed when the suite runs.
    const char *name;
    // The suite.
    TestSuiteFunction run;
} TestSuiteRecord;

// ----------------------------------------------------------------------------
// State:   TestState
// Purpose: What the framework remembers across checks and suites.
// ----------------------------------------------------------------------------
typedef struct TestState
{
    // Checks evaluated so far.
    s32 check_count;

    // Checks that failed so far.
    s32 failure_count;

    // Tallies open, one inside another; 0 when checks count one by one.
    s32 tally_depth;

    // Source file of the outermost open tally.
    const char *tally_file;

    // Source line of the outermost open tally.
    s32 tally_line;

    // Checks gathered by the outermost open tally.
    s32 tally_check_count;

    // Gathered checks that failed.
    s32 tally_failure_count;

    // Report of the first gathered check that failed.
    char tally_first_failure[TEST_FAILURE_TEXT_CAPACITY];

    // Whether the shared world has been generated.
    int world_is_generated;

    // The shared world fixture.
    World world;

    // Scratch arena the tests set their own tables up from; see test_get_arena.
    MemoryArena arena;

    // Asset directory, ending with a separator.
    char asset_directory[TEST_PATH_CAPACITY];
} TestState;

// ----------------------------------------------------------------------------
// Reference: TEST_SUITE_TABLE
// Purpose:   Every test suite, in the order in which they run.
// Key:       name
// Order:     execution order: lower layers first
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
static const TestSuiteRecord TEST_SUITE_TABLE[TEST_SUITE_COUNT] =
{
    { "core",         test_core_run },
    { "tables",       test_tables_run },
    { "world",        test_world_run },
    { "simulation",   test_simulation_run },
    { "navigation",   test_navigation_run },
    { "ruling",       test_ruling_run },
    { "life",         test_life_run },
    { "construction", test_construction_run },
    { "combat",       test_combat_run },
    { "presentation", test_presentation_run }
};

// ----------------------------------------------------------------------------
// State:   test_state
// Purpose: The one instance of the framework state.
// ----------------------------------------------------------------------------
static TestState test_state;

// ----------------------------------------------------------------------------
// Function: test_record
// Purpose:  Counts the outcome of one check, or adds it to the open tally.
// Params:   failure - report of the failure, or NULL when the check passed
// Returns:  nothing
// Reads:    the tally state
// Writes:   the check counters or the tally; stderr on a failure outside a tally
// ----------------------------------------------------------------------------
static void
test_record(const char *failure)
{
    if (test_state.tally_depth > 0)
    {
        test_state.tally_check_count++;

        if (failure != NULL && test_state.tally_failure_count++ == 0)
        {
            snprintf(
                test_state.tally_first_failure,
                sizeof(test_state.tally_first_failure),
                "%s",
                failure);
        }

        return;
    }

    test_state.check_count++;

    if (failure != NULL)
    {
        test_state.failure_count++;

        fprintf(stderr, "FAILED %s\n", failure);
    }
}

// Documented in tests/test.h.
void
test_check(const int passed,
           const char *expression,
           const char *file,
           const int line)
{
    char failure[TEST_FAILURE_TEXT_CAPACITY];

    if (passed)
    {
        test_record(NULL);
        return;
    }

    snprintf(failure, sizeof(failure), "%s:%d: %s", file, line, expression);
    test_record(failure);
}

// Documented in tests/test.h.
void
test_check_s32(const s32 actual,
               const s32 expected,
               const char *expression,
               const char *file,
               const int line)
{
    char failure[TEST_FAILURE_TEXT_CAPACITY];

    if (actual == expected)
    {
        test_record(NULL);
        return;
    }

    snprintf(
        failure,
        sizeof(failure),
        "%s:%d: %s is %ld, expected %ld",
        file,
        line,
        expression,
        (long)actual,
        (long)expected);
    test_record(failure);
}

// Documented in tests/test.h.
void
test_check_f32(const f32 actual,
               const f32 expected,
               const f32 tolerance,
               const char *expression,
               const char *file,
               const int line)
{
    char failure[TEST_FAILURE_TEXT_CAPACITY];

    // Written so that a NaN fails the check.
    if (f32_abs(actual - expected) <= tolerance)
    {
        test_record(NULL);
        return;
    }

    snprintf(
        failure,
        sizeof(failure),
        "%s:%d: %s is %.9g, expected %.9g",
        file,
        line,
        expression,
        (double)actual,
        (double)expected);
    test_record(failure);
}

// Documented in tests/test.h.
void
test_tally_begin(const char *file,
                 const int line)
{
    if (test_state.tally_depth++ > 0)
    {
        return;
    }

    test_state.tally_file = file;
    test_state.tally_line = line;
    test_state.tally_check_count = 0;
    test_state.tally_failure_count = 0;
    test_state.tally_first_failure[0] = '\0';
}

// Documented in tests/test.h.
void
test_tally_end(void)
{
    char failure[TEST_FAILURE_TEXT_CAPACITY * 2];

    if (test_state.tally_depth <= 0 || --test_state.tally_depth > 0)
    {
        return;
    }

    if (test_state.tally_failure_count == 0)
    {
        test_record(NULL);
        return;
    }

    snprintf(
        failure,
        sizeof(failure),
        "%s:%d: %ld of %ld checks gathered here failed; the first: %s",
        test_state.tally_file,
        (int)test_state.tally_line,
        (long)test_state.tally_failure_count,
        (long)test_state.tally_check_count,
        test_state.tally_first_failure
    );
    test_record(failure);
}

// Documented in tests/test.h.
u64
test_hash_begin(void)
{
    return 0xCBF29CE484222325ULL;
}

// Documented in tests/test.h.
u64
test_hash_bytes(u64 hash,
                const void *data,
                const size_t size)
{
    const u64 prime = 0x00000100000001B3ULL;
    const u8 *bytes = (const u8 *)data;

    for (size_t index = 0; index < size; ++index)
    {
        hash ^= bytes[index];
        hash *= prime;
    }

    return hash;
}

// Documented in tests/test.h.
void
test_init_population(Population *population)
{
    population_init(population);
    population_choose_nation(population, NATION_TYPE_LION);
}

// Documented in tests/test.h.
void
test_clear_yard_stock(World *world)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        for (s32 spot = 0; spot < YARD_STOCK_PILE_COUNT; ++spot)
        {
            s32 x;
            s32 y;

            if (scavenge_get_stash_spot((NationType)nation, spot, &x, &y))
            {
                for (s32 level = 0; level < YARD_STOCK_PILE_HEIGHT; ++level)
                {
                    world_edit_block(world, x, y, ROOF_Z + 1 + level, BLOCK_TYPE_NONE);
                }
            }
        }
    }
}

// Documented in tests/test.h.
void
test_keep_tribes_home(Population *population)
{
    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        population->nation_components[nation] = TEST_RICH_COMPONENTS;
        population->nation_rations[nation] = TEST_RICH_STORE;
        population->nation_water[nation] = TEST_RICH_STORE;
        population->nation_structure_limit[nation] = 0;
        population->nation_focus[nation] = FOCUS_STABILITY;
        population->nation_devotion[nation] = 1.0f;
    }
}

// Documented in tests/test.h.
World *
test_get_world(void)
{
    if (!test_state.world_is_generated)
    {
        world_init(&test_state.world);

        test_state.world_is_generated = true;
    }

    return &test_state.world;
}

// Documented in tests/test.h.
MemoryArena *
test_get_arena(void)
{
    if (test_state.arena.base == NULL)
    {
        memory_arena_init(&test_state.arena, "test", TEST_ARENA_BYTES);
    }
    else
    {
        memory_arena_reset(&test_state.arena);
    }

    return &test_state.arena;
}

// Documented in tests/test.h.
const char *
test_get_asset_directory(void)
{
    return test_state.asset_directory;
}

// ----------------------------------------------------------------------------
// Function: main
// Purpose:  Runs every test suite.
// Params:   argc - number of command line arguments
//           argv - command line; argv[1], when present, is the directory
//                  that holds the game's assets
// Returns:  0 when every check passed, 1 otherwise.
// Reads:    TEST_SUITE_TABLE
// Writes:   test_state; stdout and stderr
// ----------------------------------------------------------------------------
int
main(int argc,
     char **argv)
{
    const char *asset_directory = argc > 1 ? argv[1] : "assets";
    size_t length = strlen(asset_directory);

    if (length + 2 > sizeof(test_state.asset_directory))
    {
        fprintf(stderr, "asset directory path is too long\n");

        return 1;
    }

    strcpy(test_state.asset_directory, asset_directory);

    if (length > 0 && asset_directory[length - 1] != '/' && asset_directory[length - 1] != '\\')
    {
        strcat(test_state.asset_directory, "/");
    }

    for (s32 row = 0; row < TEST_SUITE_COUNT; ++row)
    {
        const s32 failures_before = test_state.failure_count;
        const s32 checks_before = test_state.check_count;

        TEST_SUITE_TABLE[row].run();

        // A tally left open, by a return out of the middle of its loop, would swallow
        // every check after it.
        if (test_state.tally_depth != 0)
        {
            test_state.tally_depth = 0;
            test_state.check_count++;
            test_state.failure_count++;

            fprintf(
                stderr,
                "FAILED %s:%d: tally left open\n",
                test_state.tally_file,
                (int)test_state.tally_line);
        }

        printf(
            "suite %-12s %6ld checks, %ld failed\n",
            TEST_SUITE_TABLE[row].name,
            (long)(test_state.check_count - checks_before),
            (long)(test_state.failure_count - failures_before)
        );
    }

    if (test_state.world_is_generated)
    {
        world_quit(&test_state.world);
    }

    printf(
        "total %ld checks, %ld failed\n",
        (long)test_state.check_count,
        (long)test_state.failure_count);

    return test_state.failure_count == 0 ? 0 : 1;
}

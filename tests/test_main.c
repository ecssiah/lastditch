#include "test.h"

#include <stdio.h>
#include <string.h>

#include "app/scavenge.h"
#include "core/geometry.h"

#define TEST_SUITE_COUNT 10
#define TEST_ARENA_BYTES ((size_t)64 << 20)
#define TEST_PATH_CAPACITY 1024
#define TEST_FAILURE_TEXT_CAPACITY 256
#define TEST_RICH_PROVISIONS 100000

typedef struct TestSuiteRecord
{
    const char *name;
    TestSuiteFunction run;
} TestSuiteRecord;

typedef struct TestState
{
    s32 check_count;
    s32 failure_count;
    s32 tally_depth;
    const char *tally_file;
    s32 tally_line;
    s32 tally_check_count;
    s32 tally_failure_count;
    char tally_first_failure[TEST_FAILURE_TEXT_CAPACITY];
    int world_is_generated;
    World world;
    MemoryArena arena;
    char asset_directory[TEST_PATH_CAPACITY];
} TestState;

static const TestSuiteRecord TEST_SUITE_RECORD[TEST_SUITE_COUNT] =
{
    { "core",         test_core_run },
    { "lists",        test_lists_run },
    { "world",        test_world_run },
    { "simulation",   test_simulation_run },
    { "navigation",   test_navigation_run },
    { "society",      test_society_run },
    { "life",         test_life_run },
    { "construction", test_construction_run },
    { "combat",       test_combat_run },
    { "presentation", test_presentation_run }
};

static TestState test_state;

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

void
test_check_f32(const f32 actual,
               const f32 expected,
               const f32 tolerance,
               const char *expression,
               const char *file,
               const int line)
{
    char failure[TEST_FAILURE_TEXT_CAPACITY];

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

u64
test_hash_begin(void)
{
    return 0xCBF29CE484222325ULL;
}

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

void
test_init_population(Population *population)
{
    population_init(population);
    population_choose_nation(population, NATION_TYPE_LION);
    population->immigration_is_enabled = 0;
}

void
test_leave_homes(Population *population)
{
    population->homes_are_enabled = 0;

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        population->agents.agent[index].household_id = INDEX_NONE;
    }
}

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

void
test_enrich_platform(World *world,
                     const NationType nation)
{
    const IBounds2 platform = nation_get_platform_bounds(nation);

    for (s32 y = platform.min.y; y < platform.max.y; ++y)
    {
        for (s32 x = platform.min.x; x < platform.max.x; ++x)
        {
            for (s32 level = 0; level < STASH_HEIGHT_MAX; ++level)
            {
                const s32 z = ROOF_Z + 1 + level;

                if (block_get_value(world_get_block_type(world, x, y, z)) > 0)
                {
                    world_edit_block(world, x, y, z, BLOCK_TYPE_SERVER7);
                }
            }
        }
    }
}

void
test_stock_components(Population *population,
                      const NationType nation)
{
    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (agent->role == AGENT_ROLE_MEMBER && agent->nation_type == nation)
        {
            agent->component[COMPONENT_TYPE_8] = TEST_RICH_PROVISIONS;
        }
    }
}

void
test_keep_tribes_home(Population *population)
{
    test_leave_homes(population);

    for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
    {
        population->nation_yard_is_full[nation] = 1;
        population->nation_pile_value[nation] = 0;
        population->nation_structure_limit[nation] = 0;
        population->nation_devotion[nation] = 1.0f;
    }

    for (s32 index = 0; index < population->agents.count; ++index)
    {
        Agent *agent = &population->agents.agent[index];

        if (agent->role != AGENT_ROLE_MEMBER)
        {
            continue;
        }

        agent->currency = 0;

        for (s32 type = 0; type < COMPONENT_TYPE_COUNT; ++type)
        {
            agent->component[type] = 0;
        }

        agent->component[COMPONENT_TYPE_1] = AGENT_COMPONENT_WANTED;

        for (s32 item = 0; item < agent->item_count; ++item)
        {
            agent->item[item].quantity = TEST_RICH_PROVISIONS;
        }
    }
}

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

const char *
test_get_asset_directory(void)
{
    return test_state.asset_directory;
}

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

    for (s32 i = 0; i < TEST_SUITE_COUNT; ++i)
    {
        const s32 failures_before = test_state.failure_count;
        const s32 checks_before = test_state.check_count;

        TEST_SUITE_RECORD[i].run();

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
            TEST_SUITE_RECORD[i].name,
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

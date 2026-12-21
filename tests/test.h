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

// ----------------------------------------------------------------------------
// Macro:   TEST_CHECK, TEST_CHECK_S32, TEST_CHECK_F32
// Purpose: Record the outcome of one expectation, tagged with the source
//          line. TEST_CHECK takes a condition; TEST_CHECK_S32 compares two
//          integers and reports both on failure; TEST_CHECK_F32 compares
//          two floating point values within a tolerance. A failed check
//          does not stop the test, so one run reports every failure.
// ----------------------------------------------------------------------------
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

// ----------------------------------------------------------------------------
// Macro:   TEST_TALLY_BEGIN, TEST_TALLY_END
// Purpose: Gather the checks of a loop into one. Between the two, every check,
//          those of the helpers the loop calls included, is tallied instead of
//          counted, and TEST_TALLY_END asserts the tally once: one check that
//          passes when none of them failed, and that reports how many failed and
//          the first failure when any did. A loop over thousands of cells or steps
//          then counts as the one rule it checks, and a broken rule reports one
//          line. Tallies may nest; only the outermost one counts.
// ----------------------------------------------------------------------------
#define TEST_TALLY_BEGIN() test_tally_begin(__FILE__, __LINE__)
#define TEST_TALLY_END() test_tally_end()

// ----------------------------------------------------------------------------
// Type:    TestSuiteFunction
// Purpose: Signature of a test suite: a function that runs the checks of
//          one area of the code base.
// ----------------------------------------------------------------------------
typedef void (*TestSuiteFunction)(void);

// ----------------------------------------------------------------------------
// Function: test_check
// Purpose:  Records the outcome of one expectation and reports a failure.
// Params:   passed     - true when the expectation held
//           expression - source text of the expectation
//           file       - source file of the check
//           line       - source line of the check
// Returns:  nothing
// Reads:    arguments only
// Writes:   the check counters; stderr on failure
// ----------------------------------------------------------------------------
void test_check(int passed,
                const char *expression,
                const char *file,
                int line);

// ----------------------------------------------------------------------------
// Function: test_check_s32
// Purpose:  Records the outcome of an integer comparison.
// Params:   actual     - value computed by the code under test
//           expected   - value it should have
//           expression - source text of the actual value
//           file       - source file of the check
//           line       - source line of the check
// Returns:  nothing
// Reads:    arguments only
// Writes:   the check counters; stderr on failure
// ----------------------------------------------------------------------------
void test_check_s32(s32 actual,
                    s32 expected,
                    const char *expression,
                    const char *file,
                    int line);

// ----------------------------------------------------------------------------
// Function: test_check_f32
// Purpose:  Records the outcome of a floating point comparison.
// Params:   actual     - value computed by the code under test
//           expected   - value it should have
//           tolerance  - largest acceptable absolute difference
//           expression - source text of the actual value
//           file       - source file of the check
//           line       - source line of the check
// Returns:  nothing
// Reads:    arguments only
// Writes:   the check counters; stderr on failure
// ----------------------------------------------------------------------------
void test_check_f32(f32 actual,
                    f32 expected,
                    f32 tolerance,
                    const char *expression,
                    const char *file,
                    int line);

// ----------------------------------------------------------------------------
// Function: test_tally_begin
// Purpose:  Starts gathering checks into a tally, or goes one tally deeper when
//           one is already open.
// Params:   file - source file of the tally
//           line - source line of the tally
// Returns:  nothing
// Reads:    the tally state
// Writes:   the tally state
// ----------------------------------------------------------------------------
void test_tally_begin(const char *file,
                      int line);

// ----------------------------------------------------------------------------
// Function: test_tally_end
// Purpose:  Closes the innermost tally. Closing the outermost asserts it as one
//           check, reporting the number of gathered checks that failed and the
//           first of them.
// Params:   none
// Returns:  nothing
// Reads:    the tally state
// Writes:   the tally state, the check counters; stderr on failure
// ----------------------------------------------------------------------------
void test_tally_end(void);

// ----------------------------------------------------------------------------
// Function: test_hash_bytes
// Purpose:  Folds a run of bytes into a 64-bit FNV-1a hash, used to compare
//           whole table columns against recorded values.
// Params:   hash - hash so far; start with test_hash_begin()
//           data - bytes to fold in
//           size - number of bytes
// Returns:  The updated hash.
// Reads:    data
// Writes:   nothing
// ----------------------------------------------------------------------------
u64 test_hash_bytes(u64 hash,
                    const void *data,
                    size_t size);

// ----------------------------------------------------------------------------
// Function: test_hash_begin
// Purpose:  Produces the initial value of an FNV-1a hash.
// Params:   none
// Returns:  The FNV-1a offset basis.
// Reads:    nothing
// Writes:   nothing
// ----------------------------------------------------------------------------
u64 test_hash_begin(void);

// ----------------------------------------------------------------------------
// Function: test_get_arena
// Purpose:  Gives a test an empty arena to set its own tables up from: the one
//           scratch arena of the test program, taken back whole each time it is
//           asked for, so that a test's tables never outlive the test.
// Params:   none
// Returns:  The arena, empty.
// Reads:    the test program's state
// Writes:   the scratch arena
// ----------------------------------------------------------------------------
MemoryArena *test_get_arena(void);

// ----------------------------------------------------------------------------
// Function: test_init_population
// Purpose:  Spawns the initial population and gives the player the Lion tribe, as a
//           new game as the Lion begins: what most tests start from.
// Params:   population - population to fill; must be zero-initialised
// Returns:  nothing
// Reads:    see population_init
// Writes:   population; see population_init and population_choose_nation
// ----------------------------------------------------------------------------
void test_init_population(Population *population);

// ----------------------------------------------------------------------------
// Function: test_clear_yard_stock
// Purpose:  Takes away the server blocks every nation's yard starts with, for a test
//           about how agents fill an empty yard or what a tribe has to trade.
// Params:   world - world to edit, freshly generated
// Returns:  nothing
// Reads:    the stash spots of scavenge_get_stash_spot
// Writes:   world.cell.block_type, through world_edit_block
// ----------------------------------------------------------------------------
void test_clear_yard_stock(World *world);

// ----------------------------------------------------------------------------
// Function: test_keep_tribes_home
// Purpose:  Leaves every tribe well off, with a full store and nothing to build, under
//           Stability and fully devout, so that its agents decide to rest at home: for a test about
//           something else that must not see them scavenge, build or go to worship, or
//           change a shared world.
// Params:   population - population to edit
// Returns:  nothing
// Reads:    nothing
// Writes:   population.nation_components, population.nation_rations,
//           population.nation_water, population.nation_structure_limit,
//           population.nation_focus, population.nation_devotion
// ----------------------------------------------------------------------------
void test_keep_tribes_home(Population *population);

// ----------------------------------------------------------------------------
// Function: test_get_world
// Purpose:  Provides the generated world shared by the suites. Generating
//           the world takes about a second, so it is done once, on first
//           use.
// Params:   none
// Returns:  The world as world_init left it. It is not const because the
//           work functions take a mutable world, but suites must not
//           modify it.
// Reads:    the shared world
// Writes:   the shared world, on first use
// ----------------------------------------------------------------------------
World *test_get_world(void);

// ----------------------------------------------------------------------------
// Function: test_get_asset_directory
// Purpose:  Provides the location of the game's assets for suites that
//           load files.
// Params:   none
// Returns:  The asset directory given on the command line, ending with a
//           separator, or "assets/" when none was given.
// Reads:    the command line, as recorded by main
// Writes:   nothing
// ----------------------------------------------------------------------------
const char *test_get_asset_directory(void);

// ----------------------------------------------------------------------------
// Function: test_core_run
// Purpose:  Runs the checks of the core layer: table primitives, random
//           numbers and geometry.
// Params:   none
// Returns:  nothing
// Reads:    nothing
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_core_run(void);

// ----------------------------------------------------------------------------
// Function: test_tables_run
// Purpose:  Runs the checks of the tables: the runtime tables, their
//           indexes and the reference tables.
// Params:   none
// Returns:  nothing
// Reads:    the reference tables
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_tables_run(void);

// ----------------------------------------------------------------------------
// Function: test_world_run
// Purpose:  Runs the checks of world generation and of the world queries.
// Params:   none
// Returns:  nothing
// Reads:    the shared world
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_world_run(void);

// ----------------------------------------------------------------------------
// Function: test_navigation_run
// Purpose:  Runs the checks of the navigation system.
// Params:   none
// Returns:  nothing
// Reads:    the shared world fixture
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_navigation_run(void);

// ----------------------------------------------------------------------------
// Function: test_construction_run
// Purpose:  Tests the plating station, the buildings nations put up under the Develop
//           rule, and the generations of the insignia they show.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_construction_run(void);

// ----------------------------------------------------------------------------
// Function: test_combat_run
// Purpose:  Tests the fighting in the tower: firearms and shields, the breaches in
//           the outer walls, the raiders of each floor and the hoverbikes that
//           bring more, fights between them and the tribes' agents, and looting.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_combat_run(void);

// ----------------------------------------------------------------------------
// Function: test_life_run
// Purpose:  Runs the checks of the actors' lives: their ages at the start, children
//           born, growing up and only resting, old age, and how many a tribe grows or
//           holds to over a century under each focus.
// Params:   none
// Returns:  nothing
// Reads:    the code under test
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_life_run(void);

// ----------------------------------------------------------------------------
// Function: test_ruling_run
// Purpose:  Runs the checks of the ruling system: server block values, needs, the
//           trading ships, the Trade and Rest rules and the judges' minds.
// Params:   none
// Returns:  nothing
// Reads:    the shared world fixture
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_ruling_run(void);

// ----------------------------------------------------------------------------
// Function: test_simulation_run
// Purpose:  Runs the checks of the simulation: population, physics, the
//           work schedule and player control.
// Params:   none
// Returns:  nothing
// Reads:    the shared world
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_simulation_run(void);

// ----------------------------------------------------------------------------
// Function: test_presentation_run
// Purpose:  Runs the checks of the CPU side of presentation: screen labels,
//           the debug overlay, sector meshing and model loading.
// Params:   none
// Returns:  nothing
// Reads:    the shared world, the asset files
// Writes:   the check counters
// ----------------------------------------------------------------------------
void test_presentation_run(void);

#endif

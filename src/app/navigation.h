// ============================================================================
// File:    src/app/navigation.h
// Layer:   app
// Purpose: The navigation system: path requests, the corridor searches over
//          the link graph, the consolidation of a corridor into the waypoints
//          an actor will walk, and the following of those waypoints.
// ============================================================================

#ifndef APP_NAVIGATION_H
#define APP_NAVIGATION_H

#include "app/data/area.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Function: navigation_request
// Purpose:  Asks for a route from an actor's current position to a goal cell,
//           replacing any route it has. The search runs in a later
//           navigation_update.
// Params:   population - population database
//           actor_id   - actor to route; must have a row in the path table
//           goal_x     - goal cell along X
//           goal_y     - goal cell along Y
//           goal_floor - floor of the goal cell
// Returns:  nothing
// Reads:    population.path.actor_id
// Writes:   population.path: status, stage, goal, corridor and waypoint state
// Notes:    An actor in the middle of a floor change finishes it first: the
//           request replaces the route when it lands.
// ----------------------------------------------------------------------------
void navigation_request(struct Population* population, s32 actor_id, s32 goal_x, s32 goal_y, s32 goal_floor);

// ----------------------------------------------------------------------------
// Function: navigation_update
// Purpose:  Runs waiting path searches and builds their waypoints, in
//           round-robin order over the path table, until a budget is spent.
// Params:   world            - the world to search
//           population       - population database
//           expansion_budget - search nodes and line samples after which no
//                              new search starts
// Returns:  nothing
// Reads:    world.area, world.link and their indexes, world.cell.block_type;
//           actor.position
// Writes:   population.path, population.search
// Notes:    Each search runs to completion, because one search is short. The
//           budget counts work rather than time so that the simulation stays
//           deterministic.
// ----------------------------------------------------------------------------
void navigation_update(const struct World* world, struct Population* population, s32 expansion_budget);

// ----------------------------------------------------------------------------
// Function: navigation_follow
// Purpose:  Steers every actor with a path row one simulation step along its
//           waypoints: walks to the next one, moves the actor along vertical
//           links, and re-requests a route when it stops making progress.
// Params:   population - population database
// Returns:  nothing
// Reads:    population.path; actor.position, actor.move_speed,
//           actor.is_grounded, actor.collider_radius
// Writes:   population.path; actor.velocity, actor.rotation_target[AXIS_Z],
//           actor.is_kinematic, and actor.position during a floor change
// ----------------------------------------------------------------------------
void navigation_follow(struct Population* population);

// ----------------------------------------------------------------------------
// Function: navigation_choose_random_goal
// Purpose:  Gives an actor a route to a random walkable cell on a random floor
//           that has areas.
// Params:   world      - the world to choose from
//           population - population database
//           actor_id   - actor to route; must have a row in the path table
// Returns:  nothing
// Reads:    world.area, world.area_floor_index, world.cell.block_type
// Writes:   population.random, population.path
// Notes:    Makes a bounded number of attempts; the actor's route is unchanged
//           if none finds a walkable cell.
// ----------------------------------------------------------------------------
void navigation_choose_random_goal(const struct World* world, struct Population* population, s32 actor_id);

// ----------------------------------------------------------------------------
// Function: navigation_update_path_test
// Purpose:  The path test: while population.path_test_active is set, gives
//           every actor without a route a new random one, so that all of them
//           keep choosing and walking routes for as long as the test runs.
//           Turning the test off leaves routes in progress to finish.
// Params:   world      - the world to choose from
//           population - population database
// Returns:  nothing
// Reads:    population.path_test_active, population.path.status
// Writes:   population.random, population.path
// ----------------------------------------------------------------------------
void navigation_update_path_test(const struct World* world, struct Population* population);

// ----------------------------------------------------------------------------
// Function: navigation_link_middle
// Purpose:  Computes the middle of a link in the horizontal plane: the center
//           of a vertical link's column, or the middle of the two cells across
//           a border.
// Params:   link     - link table to read
//           link_row - row of the link
//           x        - receives the position along X
//           y        - receives the position along Y
// Returns:  nothing
// Reads:    link.position, link.axis, link.link_type
// Writes:   x, y
// ----------------------------------------------------------------------------
void navigation_link_middle(const LinkTable* link, s32 link_row, f32* x, f32* y);

#endif

// ============================================================================
// File:    src/app/scavenge.h
// Layer:   app
// Purpose: The tasks of scavenging: agents go down the elevator, wander a floor
//          until they see a resource, pick it up, carry it to their yard behind the
//          temple and stack it with similar blocks they can see there, or start a new
//          pile in the backmost free spot.
// ============================================================================

#ifndef APP_SCAVENGE_H
#define APP_SCAVENGE_H

#include "app/data/actor.h"
#include "app/data/actor_reference.h"

#include "app/task.h"
#include "core/types.h"

struct World;
struct Population;

// ----------------------------------------------------------------------------
// Constants: wandering limits
// Purpose:   Value of a limit that lets an agent go anywhere it can see.
// ----------------------------------------------------------------------------
// No limit on how far an agent may go.
#define SCAVENGE_LIMIT_NONE (-1)

// ----------------------------------------------------------------------------
// Enum:    SearchPhase
// Purpose: What the current task's phase means while the task looks for somewhere
//          to walk.
// ----------------------------------------------------------------------------
typedef enum SearchPhase
{
    // Looking ahead for somewhere to walk.
    SEARCH_PHASE_LOOKING,
    // Found nowhere: turning around to look the other way.
    SEARCH_PHASE_TURNING,
    // Found somewhere and walking there, for a task that ends on arrival.
    SEARCH_PHASE_WALKING
} SearchPhase;

// ----------------------------------------------------------------------------
// Function: scavenge_plan
// Purpose:  What the Scavenge rule asks of an agent with no tasks: put away the
//           block it holds and the provisions it carries, or else search one of the
//           floors from the roof down to its nation's lowest floor: the one it is on
//           if it can, or a random one that it first goes to.
// Params:   world      - the world to read
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  nothing
// Reads:    actor.held_block, actor.position, actor.nation_type,
//           population.nation_scavenge_floor, population.inventory
// Writes:   population.tasks, population.random
// ----------------------------------------------------------------------------
void scavenge_plan(struct World *world,
                   struct Population *population,
                   s32 row,
                   s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_append_stash_tasks
// Purpose:  Adds the tasks that put a held block away, if the yard has room for it:
//           walking along the main path to the middle of the yard, from where the
//           agent can see what is stacked there, and then choosing a spot and placing
//           the block there.
// Params:   world      - the world, for the yard
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  false, adding nothing, when the yard has no room for the block; the
//           agent then keeps it.
// Reads:    actor.nation_type, actor.held_block, NATION_DIRECTION; see
//           scavenge_yard_has_room
// Writes:   population.tasks
// ----------------------------------------------------------------------------
int scavenge_append_stash_tasks(const struct World *world,
                                struct Population *population,
                                s32 row,
                                s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_yard_has_room
// Purpose:  Tells whether a nation's yard can take a block: on a pile of the same
//           block with room on top, or on a spot clear of crossings where nobody
//           has started a pile yet.
// Params:   world      - the world to read
//           nation     - nation whose yard is meant
//           block_type - block to put away, or BLOCK_TYPE_NONE to ask only whether
//                        a new pile could be started
// Returns:  true when there is room.
// Reads:    world.cell.block_type, world.link; see world_is_on_crossing
// Writes:   nothing
// ----------------------------------------------------------------------------
int scavenge_yard_has_room(const struct World *world,
                           NationType nation,
                           BlockType block_type);

// ----------------------------------------------------------------------------
// Function: scavenge_line_of_sight
// Purpose:  Tests whether an agent can see a column on its floor: no block
//           stands between them in the layer of cells it walks in.
// Params:   world        - the world to look through
//           floor_number - floor of the line
//           from_x       - eye along X
//           from_y       - eye along Y
//           to_x         - column looked at along X
//           to_y         - column looked at along Y
// Returns:  true when the line reaches the column.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
int scavenge_line_of_sight(const struct World *world,
                           s32 floor_number,
                           f32 from_x,
                           f32 from_y,
                           s32 to_x,
                           s32 to_y);

// ----------------------------------------------------------------------------
// Function: scavenge_can_see
// Purpose:  Tests whether a column is in an agent's view: within
//           SCAVENGE_SIGHT_RADIUS, within VIEW_HALF_ANGLE of its heading and with
//           a line of sight.
// Params:   world        - the world to look through
//           actor        - actor table to read
//           actor_row    - row of the agent
//           floor_number - floor the agent is on
//           x            - point looked at along X
//           y            - point looked at along Y
// Returns:  true when the agent sees it.
// Reads:    actor.position, actor.movement_yaw, world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
int scavenge_can_see(const struct World *world,
                     const ActorTable *actor,
                     s32 actor_row,
                     s32 floor_number,
                     f32 x,
                     f32 y);

// ----------------------------------------------------------------------------
// Function: scavenge_wander
// Purpose:  Has an agent choose somewhere to walk by shooting a fan of
//           VIEW_SHOT_COUNT lines of sight across its forward view. Each shot runs
//           until it meets anything an agent cannot walk on, reaches
//           SCAVENGE_SIGHT_RADIUS or would leave the limit. The agent walks to the
//           far end of a random one of the shots that got anywhere.
// Params:   world        - the world to look through
//           population   - population database
//           actor_id     - agent to route
//           actor_row    - row of the agent in the actor table
//           floor_number - floor the agent is on
//           limit_x      - column along X the agent must stay near
//           limit_y      - column along Y the agent must stay near
//           limit        - farthest from there the agent may go along each axis, or
//                          SCAVENGE_LIMIT_NONE
// Returns:  false, sending the agent nowhere, when no shot got anywhere.
// Reads:    actor.position, actor.movement_yaw, world.cell.block_type, world.area,
//           world.area_floor_index
// Writes:   population.path, population.random
// ----------------------------------------------------------------------------
int scavenge_wander(const struct World *world,
                    struct Population *population,
                    s32 actor_id,
                    s32 actor_row,
                    s32 floor_number,
                    s32 limit_x,
                    s32 limit_y,
                    s32 limit);

// ----------------------------------------------------------------------------
// Function: scavenge_search_move
// Purpose:  Moves on an agent that has no route: it looks ahead for somewhere to
//           walk. If there is nowhere it turns around to face what it has not
//           checked and looks again, and if there is still nowhere its current
//           task is replaced by standing idle.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
//           limit_x    - column along X the agent must stay near
//           limit_y    - column along Y the agent must stay near
//           limit      - farthest from there the agent may go along each axis, or
//                        SCAVENGE_LIMIT_NONE
// Returns:  true when the agent was sent somewhere.
// Reads:    the task's phase, actor.movement_yaw, actor.rotation_target; see
//           scavenge_wander
// Writes:   population.tasks, actor.rotation_target; see scavenge_wander
// ----------------------------------------------------------------------------
int scavenge_search_move(const struct World *world,
                         struct Population *population,
                         s32 row,
                         s32 actor_row,
                         s32 limit_x,
                         s32 limit_y,
                         s32 limit);

// ----------------------------------------------------------------------------
// Function: scavenge_update_search
// Purpose:  One step of the search task: looks ahead every so often and moves on
//           as scavenge_search_move says. On seeing a resource, the task is
//           replaced by walking beside it and gathering it.
// Params:   world      - the world to look through
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  TASK_STATUS_RUNNING.
// Reads:    actor.position, actor.is_kinematic, world.cell.block_type,
//           world.area, population.path.status
// Writes:   population.tasks, population.path, population.random
// ----------------------------------------------------------------------------
TaskStatus scavenge_update_search(struct World *world,
                                  struct Population *population,
                                  s32 row,
                                  s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_update_gather
// Purpose:  One step of work on a resource, as much as the agent's ability and
//           strength allow. When the work reaches what the block takes on its floor,
//           the agent picks up the top block of the stack.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the block is picked up or the resource has gone, FAILED if
//           it cannot be picked up, else RUNNING.
// Reads:    world.cell.block_type, actor.technical_ability, actor.strength
// Writes:   the task's counter, actor.held_block, world blocks
// ----------------------------------------------------------------------------
TaskStatus scavenge_update_gather(struct World *world,
                                  struct Population *population,
                                  s32 row,
                                  s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_update_stash
// Purpose:  One step of putting a held block away: chooses a spot, walks beside
//           it and places the block. It chooses again only if the spot can no
//           longer take the block; someone standing there only makes it wait.
//           This task finishes when a new rule is given, so an agent never
//           walks off with a block it was about to put down.
// Params:   world      - the world to edit
//           population - population database
//           row        - row of the agent in the task table
//           actor_row  - row of the agent in the actor table
// Returns:  DONE once the agent holds nothing, else RUNNING.
// Reads:    actor.held_block, actor.position, world.cell.block_type,
//           population.tasks
// Writes:   population.tasks, actor.held_block, world blocks
// ----------------------------------------------------------------------------
TaskStatus scavenge_update_stash(struct World *world,
                                 struct Population *population,
                                 s32 row,
                                 s32 actor_row);

// ----------------------------------------------------------------------------
// Function: scavenge_find_top_resource
// Purpose:  Finds the top gatherable block of a column on a floor.
// Params:   world        - the world to read
//           x            - column along X
//           y            - column along Y
//           floor_number - floor to look on
// Returns:  The height of the block, or -1 if the column holds none.
// Reads:    world.cell.block_type
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 scavenge_find_top_resource(const struct World *world,
                               s32 x,
                               s32 y,
                               s32 floor_number);

// ----------------------------------------------------------------------------
// Function: scavenge_find_beside
// Purpose:  Finds the walkable cell beside a column that is nearest to an agent.
// Params:   world        - the world to read
//           actor        - actor table to read
//           actor_row    - row of the agent
//           x            - column along X
//           y            - column along Y
//           floor_number - floor of the column
//           found_x      - receives the cell along X
//           found_y      - receives the cell along Y
// Returns:  false when no cell beside the column is walkable.
// Reads:    world.cell.block_type, actor.position
// Writes:   found_x, found_y
// ----------------------------------------------------------------------------
int scavenge_find_beside(const struct World *world,
                         const ActorTable *actor,
                         s32 actor_row,
                         s32 x,
                         s32 y,
                         s32 floor_number,
                         s32 *found_x,
                         s32 *found_y);

// ----------------------------------------------------------------------------
// Function: scavenge_get_stash_spot
// Purpose:  Finds a stash spot of a nation's yard. Spots are one layout rotated to face
//           the nation's direction, numbered from the back row, farthest from the
//           elevator, to the front, on either side of the main path. They lie two cells
//           apart, so the lanes between them stay walkable however high piles grow.
// Params:   nation_type - nation whose yard is meant
//           spot        - number of the spot,
//                         0 <= spot < STASH_ROW_COUNT * STASH_COLUMN_COUNT
//           x           - receives the spot along X
//           y           - receives the spot along Y
// Returns:  true when the spot can be used, which at present they all can.
// Reads:    NATION_DIRECTION
// Writes:   x, y
// ----------------------------------------------------------------------------
int scavenge_get_stash_spot(NationType nation_type,
                            s32 spot,
                            s32 *x,
                            s32 *y);

#endif

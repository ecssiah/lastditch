// ============================================================================
// File:    src/app/data/constants.h
// Layer:   app
// Purpose: Compile-time parameters of the simulation: seeds, timing, world
//          dimensions, world generation settings and actor tuning. Lengths
//          are in cells unless a name says otherwise; one cell is one world
//          unit.
// ============================================================================

#ifndef APP_DATA_CONSTANTS_H
#define APP_DATA_CONSTANTS_H

#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: tolerances
// Purpose:   Thresholds below which a floating point quantity counts as zero.
// ----------------------------------------------------------------------------
#define EPSILON 1e-5f                           // Tolerance for lengths and input deltas.
#define EPSILON_SQUARED 1e-10f                  // Tolerance for squared lengths.

// ----------------------------------------------------------------------------
// Constants: random seeds
// Purpose:   Seeds of the independent random streams. Every stream derives
//            from PRIMARY_SEED, so changing that one value reseeds the whole
//            simulation.
// ----------------------------------------------------------------------------
#define PRIMARY_SEED 1388u                      // Root seed of the simulation.
#define WORLD_SEED (PRIMARY_SEED + 0u)          // Seed of World.random (world generation).
#define POPULATION_SEED (PRIMARY_SEED + 1u)     // Seed of Population.random (spawning, decisions).
#define WORK_SEED (PRIMARY_SEED + 2u)           // Seed of Action.random (scheduled work).

// ----------------------------------------------------------------------------
// Constants: timing
// Purpose:   The simulation advances in fixed steps that are decoupled from
//            the rendering frame rate.
// ----------------------------------------------------------------------------
#define FRAMES_PER_SECOND 30.0                          // Simulation steps per second.
#define FRAME_TIME_MAX 0.25                             // Longest frame time, in seconds, fed to the simulation.
#define FIXED_FRAME_TIME_64 (1.0 / FRAMES_PER_SECOND)   // Length of one simulation step, in seconds, as f64.
#define FIXED_FRAME_TIME_32 ((f32)FIXED_FRAME_TIME_64)  // Length of one simulation step, in seconds, as f32.

// ----------------------------------------------------------------------------
// Constants: debug view
// Purpose:   Settings of the debug overlay and of the free-flying camera. These
//            are tools for development, not part of the game: they show the player
//            what nobody in the world has seen. Every one of them is reached only
//            through DEBUG_TOOLS_ENABLED, so setting it to zero leaves the game
//            exactly as a player should get it.
// ----------------------------------------------------------------------------
// Non-zero lets the ~ key enter and leave debug mode (app/debug.h). Which debug
// options are on when the game starts is in DEBUG_OPTION_TABLE.
#define DEBUG_TOOLS_ENABLED 1
// Non-zero starts the game in debug mode.
#define DEBUG_VISIBLE_AT_START 0
#define DEBUG_CONTROL_SPEED 10.0f               // Free camera speed, in cells per second.

// ----------------------------------------------------------------------------
// Constants: camera
// Purpose:   Mouse look tuning.
// ----------------------------------------------------------------------------
#define CAMERA_SENSITIVITY_X 0.22f              // Degrees of yaw per unit of horizontal pointer motion.
#define CAMERA_SENSITIVITY_Y 0.22f              // Degrees of pitch per unit of vertical pointer motion.
#define CAMERA_PITCH_LIMIT 89.0f                // Largest pitch, in degrees, up or down.

// ----------------------------------------------------------------------------
// Constants: population
// Purpose:   Initial population layout.
// ----------------------------------------------------------------------------
#define INITIAL_POPULATION_SIZE (1 << 3)        // Agents spawned per nation.
#define NATION_HOME_OFFSET 80                   // Distance of each nation's home from the world center.
#define WANDER_PAUSE_STEPS_MIN 40               // Fewest simulation steps an agent under Rest pauses between walks.
#define WANDER_PAUSE_STEPS_MAX 200              // Most simulation steps an agent under Rest pauses between walks.
#define NATION_WANDER_RADIUS 6                  // Farthest an agent under Rest wanders from its nation's home along each axis.
// How many floors below the roof a nation scavenges until its judge says otherwise.
#define SCAVENGE_FLOOR_RANGE 5
// Farthest an agent can see, in cells: the length of the shots of its view.
#define SCAVENGE_SIGHT_RADIUS 14
// How far to either side of its heading an agent can see, in degrees.
#define VIEW_HALF_ANGLE 70.0f
// Line of sight shots fanned across an agent's view when it looks for somewhere to walk.
#define VIEW_SHOT_COUNT 15
// How close to facing the other way, in degrees, an agent must be to look again.
#define VIEW_TURN_TOLERANCE 5.0f
#define SCAVENGE_SCAN_STEPS 15                  // Simulation steps between two looks around.
#define AGENT_TECHNICAL_ABILITY 1               // Gathering work an agent does per simulation step.
// How much harder a block is to gather at the bottom of the tower than just below the
// roof, in quarters of the work it takes there.
#define GATHER_DEPTH_QUARTERS 5
// Units a task's gathering counter gains per point of work, so that a weakened agent
// makes partial progress.
#define GATHER_WORK_UNITS 100
#define HELD_BLOCK_GAP 0.10f                    // Gap between an actor's collider and the block it holds.
#define HELD_BLOCK_HEIGHT 0.10f                 // Height of a held block's center above the actor's center.
// Highest pile of items on one spot at home.
#define STASH_HEIGHT_MAX (FLOOR_HEIGHT - 1)
// Rows of stash spots in a nation's yard, from back to front.
#define STASH_ROW_COUNT 7
// Stash spots in each row, half on either side of the main path.
#define STASH_COLUMN_COUNT 12
// Distance from the world center of the back row of stash spots.
#define YARD_BACK_DEPTH 106
// Distance between stash spots; the lanes between them stay walkable.
#define YARD_SPACING 2
// Position along the yard of the stash column nearest the main path, on each side: clear
// of the path, which runs ROOF_CENTER_PATH_SIZE wide down the middle of the roof.
#define YARD_PATH_CLEARANCE 10
// Half the edge of the square every item model fits inside.
#define ITEM_FOOTPRINT_RADIUS 0.15f
// Tallest an item model can be, so that it passes for something carried.
#define ITEM_MODEL_HEIGHT_MAX 0.30f
// Half the edge of the square every equipment model fits inside. Equipment is
// worn around an actor's body, so it may be wider than a carried item.
#define EQUIPMENT_FOOTPRINT_RADIUS 0.40f
// Tallest an equipment model can be.
#define EQUIPMENT_MODEL_HEIGHT_MAX 0.60f
// Amount a new item has: how much of it is left, from 0.0 to 1.0.
#define ITEM_AMOUNT_START 1.0f
// Quality a new item has, from 0.0 to 1.0.
#define ITEM_QUALITY_START 1.0f

// ----------------------------------------------------------------------------
// Constants: needs
// Purpose:   How food, water and rest run down and what they do to an agent. A need
//            runs from 0.0, nothing left, to 1.0, full.
// ----------------------------------------------------------------------------
// Simulation steps for a full stomach to run empty: 40 minutes.
#define NEED_FOOD_EMPTY_STEPS 72000
// Simulation steps for full water to run out: 30 minutes.
#define NEED_WATER_EMPTY_STEPS 54000
// Simulation steps of scavenging for a rested agent to wear out: 4 minutes.
#define NEED_SCAVENGE_ENERGY_STEPS 7200
// Simulation steps of waiting at the trader for a rested agent to wear out: 16 minutes.
#define NEED_TRADE_ENERGY_STEPS 28800
// Simulation steps of developing for a rested agent to wear out: 8 minutes.
#define NEED_DEVELOP_ENERGY_STEPS 14400
// Simulation steps of resting for a worn out agent to recover: 1 minute.
#define NEED_REST_ENERGY_STEPS 1800
// How much of its rest an agent gets with food or water at nothing.
#define NEED_STARVING_REST_SCALE 0.25f
// Lowest need at which an agent is at full strength.
#define NEED_WEAK_BELOW 0.35f
// Strength of an agent whose lowest need has run out.
#define NEED_STRENGTH_MIN 0.40f
// Food or water below which a resting agent goes to consume a ration.
#define NEED_CONSUME_BELOW 0.60f
// Simulation steps an agent takes to consume at the storage block.
#define NEED_CONSUME_STEPS 60
// Food one ration gives.
#define NEED_RATION_FOOD 0.50f
// Water one water gives.
#define NEED_WATER_DRINK 0.50f

// ----------------------------------------------------------------------------
// Constants: interaction
// Purpose:   How far the judge's line of sight reaches for something to interact
//            with, and how far it may walk off before a conversation ends.
// ----------------------------------------------------------------------------
// Length of the ray cast from the judge's eyes along its view, in cells: the
// farthest a thing it looks at can be for it to interact with it.
#define INTERACT_RANGE 2.5f
// Distance from the judge's eyes, in cells, at which a conversation ends.
#define INTERACT_CLOSE_RANGE 4.0f
// Need below which an agent says it is badly off: it is weakening.
#define INTERACT_NEED_BAD_BELOW NEED_WEAK_BELOW
// Need below which an agent says it is desperate.
#define INTERACT_NEED_DESPERATE_BELOW 0.10f

// ----------------------------------------------------------------------------
// Constants: nation stores
// Purpose:   What a nation starts with.
// ----------------------------------------------------------------------------
// Rations in a nation's storage block at the start.
#define NATION_RATIONS_START 16
// Water in a nation's storage block at the start.
#define NATION_WATER_START 16
// Distance from the world center of the row of a nation's storage block, in its yard.
#define NATION_STORAGE_DEPTH 100
// Position of a nation's storage block along its yard: past the last stash column.
#define NATION_STORAGE_ALONG 25
// Totems that stand in front of each nation's temple, showing its insignia.
#define TOTEM_COUNT 2
// Distance from the world center of the row of a nation's totems: three cells in
// front of its temple, on the side that faces the tower center.
#define TOTEM_DEPTH 65
// Distance of each totem from the middle of its temple's front, along it: the two
// flank a way six cells wide.
#define TOTEM_ALONG 3
// Blocks in a totem: a stone shaft with the insignia block on top.
#define TOTEM_HEIGHT 3

// ----------------------------------------------------------------------------
// Constants: trade
// Purpose:   The trading ships' round and what they sell. Depths are measured out
//            from the tower edge.
// ----------------------------------------------------------------------------
// Components a ration costs.
#define TRADE_PRICE_RATION 2
// Components a water costs.
#define TRADE_PRICE_WATER 1
// Simulation steps the trader takes to deal with the agent at the front of the line.
#define TRADE_DEAL_STEPS 60
// Distance between the places in line, leaving room for the blocks agents hold.
#define TRADE_LINE_SPACING 2
// Last place in line that has a spot of its own; anyone further back shares it.
#define TRADE_LINE_PLACE_MAX 15
// Rations a ship brings on each visit.
#define SHIP_RATION_STOCK 24
// Water a ship brings on each visit.
#define SHIP_WATER_STOCK 32
// Simulation steps a ship stays away between visits: 3 minutes.
#define SHIP_AWAY_STEPS 5400
// Simulation steps a ship flies when coming in or leaving: 20 seconds.
#define SHIP_FLIGHT_STEPS 600
// Simulation steps the trader takes between the ship's hold and its post: 6 seconds,
// the first and last of it standing still in the hold.
#define SHIP_TRADER_WALK_STEPS 180
// Simulation steps the trader stays at its post: 2 minutes.
#define SHIP_OPEN_STEPS 3600
// Simulation steps until the first ship's first arrival: 30 seconds.
#define SHIP_FIRST_ARRIVAL_STEPS 900
// Simulation steps between the first arrivals at one platform and the next: 45 seconds.
#define SHIP_ARRIVAL_STAGGER_STEPS 1350
// How far out from the tower edge a docked ship is centered: its cargo door, 4 cells
// from its center, touches the outer edge of the platform, and its deck, one cell above
// its bottom, is level with it.
#define SHIP_DOCK_DEPTH (PLATFORM_SIZE_Y + 4)
// How far along the platform's edge a ship starts and ends its flight: past the corner
// of the tower, on either side.
#define SHIP_FLIGHT_DISTANCE 150.0f
// How far above its dock a ship starts and ends its flight.
#define SHIP_FLIGHT_HEIGHT 12.0f
// Share of the walk the trader spends standing still in the hold.
#define TRADER_HOLD_SHARE (1.0f / 6.0f)
// How far out from the tower edge the trader stands.
#define TRADER_STAND_DEPTH 6
// Height of a standing trader's center above the floor it stands on: 58 pixels.
#define TRADER_CENTER_HEIGHT 0.90625f

// ----------------------------------------------------------------------------
// Constants: construction
// Purpose:   What a nation's plating station takes and gives, how an agent works
//            with it and the shape of the buildings a nation raises. Exchange
//            rates are generous, so that a little scavenging goes a long way.
// ----------------------------------------------------------------------------
// Distance from the world center of the row of a nation's plating station, in its yard.
#define PLATING_STATION_DEPTH 100
// Position of a nation's plating station along its yard: past the first stash column,
// opposite the storage block.
#define PLATING_STATION_ALONG (-26)
// Server blocks it takes to raise a plating station.
#define PLATING_STATION_PARTS 2
// Metal plating recovered per server component of a server block.
#define PLATING_PER_COMPONENT 32
// Metal plating one block of a building takes, whichever metal it is.
#define PLATING_PER_BLOCK 1
// Agents of a nation that fetch server blocks at once while there are blocks to fetch.
#define CONSTRUCTION_FETCHERS_MAX 3
// Simulation steps it takes to work a server block into a new plating station.
#define CONSTRUCTION_RAISE_STEPS 60
// Simulation steps it takes to recover plating from a server block.
#define CONSTRUCTION_RECOVER_STEPS 90
// Simulation steps it takes to form the parts of a slice from plating.
#define CONSTRUCTION_FORM_STEPS 30
// Simulation steps an agent takes over each block or cell of ladder of a slice.
#define CONSTRUCTION_SET_STEPS 20
// Simulation steps an agent waits for someone standing where a block goes.
#define CONSTRUCTION_WAIT_STEPS 15
// Times an agent waits for a cell before it chooses another.
#define CONSTRUCTION_WAIT_MAX 8
// Simulation steps an agent with nothing to do on a building waits before it looks again.
#define CONSTRUCTION_IDLE_STEPS 45
// Plots near its temple on which a nation builds, one building to a plot.
#define CONSTRUCTION_PLOT_COUNT 4
// Edge of a plot: exactly one area of the roof, so that routes around and through a
// building never leave the area they are searched in.
#define CONSTRUCTION_PLOT_SIZE (TOWER_SIZE / 8)
// Width of the clear strip kept around a building, inside its plot.
#define CONSTRUCTION_PLOT_MARGIN 2
// Rooms in a building, at most, on the roof.
#define CONSTRUCTION_ROOM_MAX 3
// Smallest edge of the first room of a building, walls included.
#define CONSTRUCTION_FIRST_ROOM_MIN 6
// Largest edge of the first room of a building, walls included.
#define CONSTRUCTION_FIRST_ROOM_MAX 7
// Smallest edge of a room added on to a building, walls included.
#define CONSTRUCTION_ROOM_MIN 6
// Largest edge of a room added on to a building, walls included.
#define CONSTRUCTION_ROOM_MAX_SIZE 7
// Fewest interior cells two rooms must share along a wall to have a door in it.
#define CONSTRUCTION_ROOM_OVERLAP_MIN 4
// Attempts made to fit each room added on to a building.
#define CONSTRUCTION_ROOM_ATTEMPTS 24
// Height of a door; what is left of the wall above it is still built.
#define CONSTRUCTION_DOOR_HEIGHT 3
// Width of a door.
#define CONSTRUCTION_DOOR_WIDTH 2
// Height above a floor's walkable layer at which an insignia is set into a wall.
#define CONSTRUCTION_INSIGNIA_LAYER 2
// Chance, in percent, that a building has an upper room.
#define CONSTRUCTION_UPPER_ROOM_PERCENT 30
// Chance, in percent, that a room after the first shows the insignia.
#define CONSTRUCTION_INSIGNIA_PERCENT 50

// ----------------------------------------------------------------------------
// Constants: judges
// Purpose:   How the judges the player does not embody think.
// ----------------------------------------------------------------------------
// Simulation steps between a judge's decisions.
#define JUDGE_DECISION_STEPS 150
// While its stores are short, how much building time a judge must be owed before it
// starts a building shift, long enough to fetch server blocks and build with them:
// 2 minutes.
#define JUDGE_DEVELOP_SHIFT_STEPS 3600
// How long before its trader opens a judge sends agents to the platform: 45 seconds.
#define JUDGE_TRADE_LEAD_STEPS 1350

// ----------------------------------------------------------------------------
// Constants: world dimensions
// Purpose:   Size of the voxel grid. The world is a square of sectors; a
//            sector is a column of cells that is meshed and drawn as one
//            unit. All sizes are powers of two so that coordinates can be
//            split with shifts and masks.
// ----------------------------------------------------------------------------
#define CELL_SIZE 1.0f                                                          // Edge length of a cell in world units.
#define SECTOR_SIZE_IN_CELLS_LOG2 5                                             // log2 of the sector edge length.
#define SECTOR_SIZE_IN_CELLS (1 << (1 * SECTOR_SIZE_IN_CELLS_LOG2))             // Sector edge length along X and Y.
#define SECTOR_HEIGHT_IN_CELLS_LOG2 8                                           // log2 of the sector height.
#define SECTOR_HEIGHT_IN_CELLS (1 << (1 * SECTOR_HEIGHT_IN_CELLS_LOG2))         // Sector (and world) height along Z.
#define SECTOR_AREA_IN_CELLS (1 << (2 * SECTOR_SIZE_IN_CELLS_LOG2))             // Cells in one horizontal slice of a sector.
#define SECTOR_VOLUME_IN_CELLS (SECTOR_AREA_IN_CELLS * SECTOR_HEIGHT_IN_CELLS)  // Cells in one sector.
#define WORLD_SIZE_IN_SECTORS_LOG2 3                                            // log2 of the world edge length in sectors.
#define WORLD_SIZE_IN_SECTORS (1 << (1 * WORLD_SIZE_IN_SECTORS_LOG2))           // World edge length in sectors.
#define WORLD_AREA_IN_SECTORS (1 << (2 * WORLD_SIZE_IN_SECTORS_LOG2))           // Number of sectors in the world.
#define WORLD_SIZE_IN_CELLS_LOG2 (SECTOR_SIZE_IN_CELLS_LOG2 + WORLD_SIZE_IN_SECTORS_LOG2) // log2 of the world edge length.
#define WORLD_SIZE_IN_CELLS (1 << (1 * WORLD_SIZE_IN_CELLS_LOG2))               // World edge length along X and Y.
#define WORLD_AREA_IN_CELLS (1 << (2 * WORLD_SIZE_IN_CELLS_LOG2))               // Cells in one horizontal slice of the world.
#define WORLD_VOLUME_IN_CELLS (WORLD_AREA_IN_CELLS * SECTOR_HEIGHT_IN_CELLS)    // Rows of the cell table.
#define WORLD_STRIDE_X 1                                                        // Cell index distance between X neighbours.
#define WORLD_STRIDE_Y WORLD_SIZE_IN_CELLS                                      // Cell index distance between Y neighbours.
#define WORLD_STRIDE_Z WORLD_AREA_IN_CELLS                                      // Cell index distance between Z neighbours.
#define WORLD_CENTER_S32 (WORLD_SIZE_IN_CELLS / 2)                              // Center coordinate along X and Y, as s32.
#define WORLD_CENTER_F32 ((f32)WORLD_SIZE_IN_CELLS / 2.0f)                      // Center coordinate along X and Y, as f32.

// ----------------------------------------------------------------------------
// Constants: floors
// Purpose:   The world is divided vertically into floors of equal height.
//            Floor numbers key the floor index of the area table.
// ----------------------------------------------------------------------------
// Cells of open height on a floor, from the slab it stands on up to the slab above it.
#define FLOOR_HEIGHT 5
// Distance between two floors: the open height and the one slab that is the ceiling of
// the floor below and the floor of the floor above.
#define FLOOR_SIZE_Z (FLOOR_HEIGHT + 1)
#define FLOOR_COUNT (SECTOR_HEIGHT_IN_CELLS / FLOOR_SIZE_Z) // Number of floors in the world.

// ----------------------------------------------------------------------------
// Constants: tower
// Purpose:   Layout of the tower, the building that occupies the lower
//            floors. Each tower floor is a grid of five bands per axis: an
//            outer hall, a quadrant of rooms, the center hall, a second
//            quadrant and the opposite outer hall.
// ----------------------------------------------------------------------------
#define TOWER_BORDER 16                                     // Gap between the world edge and the tower.
// Number of floors inside the tower.
#define TOWER_FLOOR_COUNT 16
#define TOWER_SIZE (WORLD_SIZE_IN_CELLS - 2 * TOWER_BORDER) // Tower edge length along X and Y.
#define TOWER_CENTER_HALL_SIZE 24                           // Width of the hall through the tower center.
#define TOWER_OUTER_HALL_SIZE 6                             // Width of the hall along the tower walls.
#define TOWER_QUADRANT_SIZE (TOWER_SIZE / 2 - TOWER_OUTER_HALL_SIZE - TOWER_CENTER_HALL_SIZE / 2) // Edge length of a room quadrant.
#define AREA_EXPANSION_ITERATIONS 5                         // Rounds of splitting applied to the room areas.
#define AREA_EXPANSION_SIZE_MIN 8                           // Shortest edge a room may have and still be split.

// ----------------------------------------------------------------------------
// Constants: roof
// Purpose:   Layout of the roof, the open floor on top of the tower where
//            the nations have their temples and platforms.
// ----------------------------------------------------------------------------
#define ROOF_Z (TOWER_FLOOR_COUNT * FLOOR_SIZE_Z)           // Z coordinate of the roof floor.
#define ROOF_FLOOR_COUNT (FLOOR_COUNT - TOWER_FLOOR_COUNT)  // Number of floors from the roof upwards.
#define ROOF_FLOOR_NUMBER TOWER_FLOOR_COUNT                 // Floor number of the roof.
#define ROOF_CENTER_PATH_SIZE 18                            // Width of the paths crossing the roof.
#define PLATFORM_SIZE_X 24                                  // Long edge of a nation's platform.
#define PLATFORM_SIZE_Y 16                                  // Short edge of a nation's platform.
#define TEMPLE_SIZE_X 30                                    // Long edge of a nation's temple.
#define TEMPLE_SIZE_Y 20                                    // Short edge of a nation's temple.
#define TEMPLE_BORDER_OFFSET 24                             // Distance of a temple from the tower edge.
// Storeys of a temple. Each stands on the one below.
#define TEMPLE_FLOOR_COUNT 3
// How much smaller a temple storey is than the one below, on every side: the width of the
// patio around it.
#define TEMPLE_FLOOR_INSET 3
// Ladders inside a temple storey, up through its ceiling to the next.
#define TEMPLE_LADDERS_PER_FLOOR 2
// Distance of the ladders from the middle of the temple along it, on the lowest storey.
#define TEMPLE_LADDER_ALONG 8
// How much closer to the middle the ladders of each storey are than those below, so that
// they do not run into one another.
#define TEMPLE_LADDER_ALONG_STEP 4
#define ELEVATOR_SIZE 16                                    // Edge length of the elevator shaft.
#define ELEVATOR_SHAFT_INSET 3                              // Width of the rim between the elevator's walls and its open shaft.
// Access points of the elevator shaft: one on each side, each with a ladder and a
// vertical link for every floor transition.
#define ELEVATOR_ACCESS_COUNT 4
// First column of the open shaft, along either axis.
#define ELEVATOR_SHAFT_MIN (WORLD_CENTER_S32 - ELEVATOR_SIZE / 2 + ELEVATOR_SHAFT_INSET)
// Last column of the open shaft, along either axis.
#define ELEVATOR_SHAFT_MAX (WORLD_CENTER_S32 + ELEVATOR_SIZE / 2 - ELEVATOR_SHAFT_INSET - 1)
// Column along X of the south access point: the middle of the south edge.
#define ELEVATOR_LINK_X WORLD_CENTER_S32
// Column along Y of the south access point: the first row of the shaft.
#define ELEVATOR_LINK_Y ELEVATOR_SHAFT_MIN
#define PLACE_ROOM_CONTENT 1                                // Non-zero scatters stacks of server blocks through the tower's rooms.
// Bands of the tower by how valuable the content of their rooms is.
#define CONTENT_LEVEL_COUNT 3
// Tallest stack of server blocks in a tower room, low enough for an agent to reach.
#define ROOM_CONTENT_HEIGHT_MAX (FLOOR_HEIGHT - 2)

// ----------------------------------------------------------------------------
// Constants: walkability
// Purpose:   What navigation requires of the cells an agent stands in and of
//            the borders it passes through.
// ----------------------------------------------------------------------------
#define WALK_CLEARANCE_Z 2                                  // Empty cells an agent needs above the floor it stands on.
#define ROOM_LINK_BORDER_MIN 3                              // Shortest shared border through which a room door opens into both areas.
#define WALK_RADIUS 0.40f                                   // Horizontal half extent of the collider a route must leave room for.

// ----------------------------------------------------------------------------
// Constants: navigation
// Purpose:   Tuning of the route search and of movement between floors.
// ----------------------------------------------------------------------------
#define NAVIGATION_EXPANSION_BUDGET 20000                   // Search nodes after which no new search starts in a simulation step.
// Route cost of one floor change: the cells climbed, as on par with walking them.
#define NAVIGATION_FLOOR_COST ((f32)FLOOR_SIZE_Z)

// ----------------------------------------------------------------------------
// Constants: actors
// Purpose:   Default movement tuning of actors.
// ----------------------------------------------------------------------------
#define ACTOR_DEFAULT_MOVE_SPEED 3.0f           // Agent walking speed, in cells per second.
#define ACTOR_DEFAULT_TURN_SPEED 5.0f           // Agent turning rate (exponential smoothing rate).
#define ACTOR_DEFAULT_JUMP_SPEED 28.0f          // Upward speed given by a jump, in cells per second.
// Speed of climbing a ladder, in cells per second.
#define LADDER_CLIMB_SPEED 6.0f
#define JUDGE_DEFAULT_MOVE_SPEED 12.0f          // Judge walking speed, in cells per second.
#define JUDGE_DEFAULT_TURN_SPEED 12.0f          // Judge turning rate (exponential smoothing rate).

// ----------------------------------------------------------------------------
// Constants: textures and voxel geometry
// Purpose:   Fixed properties of the art assets and of cube geometry.
// ----------------------------------------------------------------------------
#define FACE_TEXTURE_SIZE 64                    // Edge length of a block face texture, in pixels.
// Pixels along one edge of a cell: the grid that the shape and the texture of every
// ladder, item and actor model lie on, so that all their pixels render at one size.
#define CELL_SIZE_IN_PIXELS FACE_TEXTURE_SIZE
// Edge length of an actor texture, in pixels.
#define ACTOR_TEXTURE_SIZE 256
// Edge length of the ladder texture, in pixels.
#define LADDER_TEXTURE_SIZE 128
// Edge length of an item texture, in pixels.
#define ITEM_TEXTURE_SIZE 128
// Edge length of the ship texture, in pixels.
#define SHIP_TEXTURE_SIZE 256
#define FACE_COUNT_PER_VOXEL 6                  // Faces of a cube; equals DIRECTION_COUNT.
#define VERTEX_COUNT_PER_FACE 4                 // Corners of a cube face.
#define COORDINATES_PER_VERTEX 3                // Coordinates of a corner.

// ----------------------------------------------------------------------------
// Constants: physics
// Purpose:   Tuning of actor motion under gravity.
// ----------------------------------------------------------------------------
#define MAX_VELOCITY 200.0f                     // Largest vertical speed, in cells per second.
#define GRAVITY (-70.0f)                        // Vertical acceleration, in cells per second squared.
#define RISING_GRAVITY_MODIFIER 1.0f            // Gravity multiplier while moving upwards.
#define FALLING_GRAVITY_MODIFIER 1.7f           // Gravity multiplier while moving downwards.

#endif

// ============================================================================
// File:    src/app/constants.h
// Layer:   app
// Purpose: Compile-time parameters of the simulation: seeds, timing, world
//          dimensions, world generation settings and actor tuning. Lengths
//          are in cells unless a name says otherwise; one cell is one world
//          unit.
// ============================================================================

#ifndef APP_CONSTANTS_H
#define APP_CONSTANTS_H

#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: tolerances
// Purpose:   Thresholds below which a floating point quantity counts as zero.
// ----------------------------------------------------------------------------
// Tolerance for lengths and input deltas.
#define EPSILON 1e-5f
// Tolerance for squared lengths.
#define EPSILON_SQUARED 1e-10f

// ----------------------------------------------------------------------------
// Constants: random seeds
// Purpose:   Seeds of the independent random streams. Every stream derives
//            from PRIMARY_SEED, so changing that one value reseeds the whole
//            simulation.
// ----------------------------------------------------------------------------
// Root seed of the simulation.
#define PRIMARY_SEED 1388u
// Seed of World.random (world generation).
#define WORLD_SEED (PRIMARY_SEED + 0u)
// Seed of Population.random (spawning, decisions).
#define POPULATION_SEED (PRIMARY_SEED + 1u)
// Seed of Action.random (scheduled work).
#define WORK_SEED (PRIMARY_SEED + 2u)
// Seed of the breaches in the tower's outer walls, apart from WORLD_SEED so that the
// rest of the world is laid out as it was before there were any.
#define BREACH_SEED (PRIMARY_SEED + 3u)
// Seed of the raiders' arrivals and of every shot fired, apart from
// POPULATION_SEED so that the tribes' own choices do not depend on the fighting.
#define HOSTILE_SEED (PRIMARY_SEED + 4u)
// Seed of the actors' names. Each actor's name is drawn from a stream of its own,
// seeded with this and the actor's key, so naming shifts no other draw.
#define NAME_SEED (PRIMARY_SEED + 5u)
// Seed of the actors' genders, drawn like their names from a stream of each actor's
// own.
#define GENDER_SEED (PRIMARY_SEED + 6u)
// Seed of the actors' ages, of births and of deaths of old age: each actor's age at
// the start from a stream of its own, and births and deaths from
// Population.life_random.
#define LIFE_SEED (PRIMARY_SEED + 7u)

// ----------------------------------------------------------------------------
// Constants: timing
// Purpose:   The simulation advances in fixed steps that are decoupled from
//            the rendering frame rate.
// ----------------------------------------------------------------------------
// Simulation steps per second, a whole number. Every duration below is written in
// seconds and turned into steps by STEPS_FROM_SECONDS or STEPS_FROM_MILLISECONDS, and
// every rate per step is a rate per second divided by it, so that the game runs the
// same in game time at any rate.
#define SIMULATION_STEPS_PER_SECOND 15
// Simulation steps per second, as f64.
#define FRAMES_PER_SECOND ((f64)SIMULATION_STEPS_PER_SECOND)
// Longest frame time, in seconds, fed to the simulation.
#define FRAME_TIME_MAX 0.25
// Length of one simulation step, in seconds, as f64.
#define FIXED_FRAME_TIME_64 (1.0 / FRAMES_PER_SECOND)
// Length of one simulation step, in seconds, as f32.
#define FIXED_FRAME_TIME_32 ((f32)FIXED_FRAME_TIME_64)

// ----------------------------------------------------------------------------
// Macro:   STEPS_FROM_SECONDS, STEPS_FROM_MILLISECONDS
// Purpose: Turn a duration into whole simulation steps: whole seconds exactly, and
//          milliseconds to the nearest step. Both are integer arithmetic only, so a
//          duration comes to the same number of steps with every compiler, and either
//          can size an array or label a case.
// ----------------------------------------------------------------------------
#define STEPS_FROM_SECONDS(seconds) ((seconds) * SIMULATION_STEPS_PER_SECOND)
#define STEPS_FROM_MILLISECONDS(milliseconds) \
    (((milliseconds) * SIMULATION_STEPS_PER_SECOND + 500) / 1000)

// ----------------------------------------------------------------------------
// Constants: decisions
// Purpose:   The slower clock an actor decides on. What an actor does is carried out
//            every step, but what it means to do next while it is busy, such as
//            whether somewhere better has come into view, is decided only on its own
//            decision steps, every DECISION_STEPS. Each actor's fall on a step set by
//            its key, so the decisions are spread evenly across the steps; see
//            population_is_deciding.
// ----------------------------------------------------------------------------
// Simulation steps between two of an actor's decisions: half a second.
#define DECISION_STEPS STEPS_FROM_MILLISECONDS(500)

// ----------------------------------------------------------------------------
// Constants: day
// Purpose:   How long the world's day lasts when the simulation runs in real
//            time.
// ----------------------------------------------------------------------------
// Length of a whole day and night, in seconds: 10 minutes.
#define DAY_LENGTH_SECONDS 600
// Simulation steps in a whole day and night.
#define DAY_STEPS STEPS_FROM_SECONDS(DAY_LENGTH_SECONDS)

// ----------------------------------------------------------------------------
// Constants: calendar
// Purpose:   How the world counts its time. A day has hours, minutes and
//            seconds as usual. A week has 7 days and a month 4 weeks, 28 days,
//            so that every month starts on the first day of a week. A year has
//            13 such months and then the New Year Month, its 14th: one day long,
//            two in a leap year, standing outside the weeks. A year is 365 days,
//            366 in a leap year.
// ----------------------------------------------------------------------------
// Seconds in a minute.
#define CALENDAR_SECONDS_PER_MINUTE 60
// Minutes in an hour.
#define CALENDAR_MINUTES_PER_HOUR 60
// Hours in a day.
#define CALENDAR_HOURS_PER_DAY 24
// Seconds in a day.
#define CALENDAR_SECONDS_PER_DAY \
    (CALENDAR_SECONDS_PER_MINUTE * CALENDAR_MINUTES_PER_HOUR * CALENDAR_HOURS_PER_DAY)
// Days in a week.
#define CALENDAR_DAYS_PER_WEEK 7
// Weeks in each of the ordinary months.
#define CALENDAR_WEEKS_PER_MONTH 4
// Days in each of the ordinary months.
#define CALENDAR_DAYS_PER_MONTH (CALENDAR_DAYS_PER_WEEK * CALENDAR_WEEKS_PER_MONTH)
// Ordinary months in a year: every month but the New Year Month.
#define CALENDAR_ORDINARY_MONTH_COUNT 13
// Months in a year, the New Year Month last.
#define CALENDAR_MONTH_COUNT (CALENDAR_ORDINARY_MONTH_COUNT + 1)
// Month number of the New Year Month, counting from 0.
#define CALENDAR_NEW_YEAR_MONTH CALENDAR_ORDINARY_MONTH_COUNT
// Days of the New Year Month in an ordinary year.
#define CALENDAR_NEW_YEAR_DAYS 1
// Every this many years is a leap year, whose New Year Month has a day more.
#define CALENDAR_LEAP_YEAR_INTERVAL 4
// Days in an ordinary year.
#define CALENDAR_DAYS_PER_YEAR \
    (CALENDAR_ORDINARY_MONTH_COUNT * CALENDAR_DAYS_PER_MONTH + CALENDAR_NEW_YEAR_DAYS)
// Number of the first year.
#define CALENDAR_FIRST_YEAR 1
// Hour of the first day of the first year at which a game begins: early in the
// overcast morning.
#define CALENDAR_START_HOUR 7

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
// Free camera speed, in cells per second.
#define DEBUG_CONTROL_SPEED 10.0f

// ----------------------------------------------------------------------------
// Constants: camera
// Purpose:   Mouse look tuning.
// ----------------------------------------------------------------------------
// Degrees of yaw per unit of horizontal pointer motion.
#define CAMERA_SENSITIVITY_X 0.22f
// Degrees of pitch per unit of vertical pointer motion.
#define CAMERA_SENSITIVITY_Y 0.22f
// Largest pitch, in degrees, up or down.
#define CAMERA_PITCH_LIMIT 89.0f

// ----------------------------------------------------------------------------
// Constants: population
// Purpose:   Initial population layout.
// ----------------------------------------------------------------------------
// Agents spawned per nation.
#define INITIAL_POPULATION_SIZE (1 << 3)
// Distance of each nation's home from the world center.
#define NATION_HOME_OFFSET 80
// Fewest simulation steps an agent under Rest pauses between walks.
#define WANDER_PAUSE_STEPS_MIN STEPS_FROM_MILLISECONDS(1333)
// Most simulation steps an agent under Rest pauses between walks.
#define WANDER_PAUSE_STEPS_MAX STEPS_FROM_MILLISECONDS(6667)
// Farthest a resting agent wanders from its nation's home along each axis.
#define NATION_WANDER_RADIUS 6
// How many floors below the roof the player's nation scavenges.
#define SCAVENGE_FLOOR_RANGE 5
// Farthest an agent can see, in cells: the length of the shots of its view.
#define SCAVENGE_SIGHT_RADIUS 14
// How far to either side of its heading an agent can see, in degrees.
#define VIEW_HALF_ANGLE 70.0f
// Line of sight shots fanned across an agent's view when it looks for somewhere to walk.
#define VIEW_SHOT_COUNT 15
// How close to facing the other way, in degrees, an agent must be to look again.
#define VIEW_TURN_TOLERANCE 5.0f
// Simulation steps between two looks around.
#define SCAVENGE_SCAN_STEPS STEPS_FROM_MILLISECONDS(500)
// Simulation steps an agent with nowhere to walk stands before it decides again:
// 10 seconds.
#define SEARCH_IDLE_STEPS STEPS_FROM_SECONDS(10)
// Simulation steps an agent with a block and no room for it at home waits before it
// looks again: 3 seconds.
#define STASH_WAIT_STEPS STEPS_FROM_SECONDS(3)
// Gathering work an agent does in a second; SIMULATION_STEPS_PER_SECOND must divide it.
#define AGENT_GATHER_WORK_PER_SECOND 30
// Gathering work an agent does per simulation step.
#define AGENT_TECHNICAL_ABILITY (AGENT_GATHER_WORK_PER_SECOND / SIMULATION_STEPS_PER_SECOND)
// How much harder a block is to gather at the bottom of the tower than just below the
// roof, in quarters of the work it takes there.
#define GATHER_DEPTH_QUARTERS 5
// Units a task's gathering counter gains per point of work, so that a weakened agent
// makes partial progress.
#define GATHER_WORK_UNITS 100
// Gap between an actor's collider and the block it holds.
#define HELD_BLOCK_GAP 0.10f
// Height of a held block's center above the actor's center.
#define HELD_BLOCK_HEIGHT 0.10f
// Cells above or below a cell that the center of an actor whose collider reaches into
// it can be: more than any collider's half height.
#define HELD_BLOCK_REACH_Z 2
// Highest pile of items on one spot at home.
#define STASH_HEIGHT_MAX (FLOOR_HEIGHT - 1)
// Rows of stash spots in a nation's yard, from back to front.
#define STASH_ROW_COUNT 7
// Stash spots in each row, half on either side of the main path.
#define STASH_COLUMN_COUNT 12
// Piles of server blocks each nation's yard starts with, on the first stash spots:
// the back row, full, so that a tribe can raise its plating station and its first
// buildings without scavenging first.
#define YARD_STOCK_PILE_COUNT STASH_COLUMN_COUNT
// Server blocks in each pile the yard starts with.
#define YARD_STOCK_PILE_HEIGHT STASH_HEIGHT_MAX
// Distance from the world center of the back row of stash spots.
#define YARD_BACK_DEPTH 106
// Distance between stash spots; the lanes between them stay walkable.
#define YARD_SPACING 2
// Position along the yard of the stash column nearest the main path, on each side: clear
// of the path, which runs ROOF_PATH_WIDTH wide down the middle of the roof.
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
#define NEED_FOOD_EMPTY_STEPS STEPS_FROM_SECONDS(2400)
// Simulation steps for full water to run out: 30 minutes.
#define NEED_WATER_EMPTY_STEPS STEPS_FROM_SECONDS(1800)
// Simulation steps of scavenging for a rested agent to wear out: 4 minutes.
#define NEED_SCAVENGE_ENERGY_STEPS STEPS_FROM_SECONDS(240)
// Simulation steps of waiting at the trader for a rested agent to wear out: 16 minutes.
#define NEED_TRADE_ENERGY_STEPS STEPS_FROM_SECONDS(960)
// Simulation steps of building for a rested agent to wear out: 8 minutes.
#define NEED_BUILD_ENERGY_STEPS STEPS_FROM_SECONDS(480)
// Simulation steps of resting for a worn out agent to recover: 1 minute.
#define NEED_REST_ENERGY_STEPS STEPS_FROM_SECONDS(60)
// How much of its rest an agent gets with food or water at nothing.
#define NEED_STARVING_REST_SCALE 0.25f
// Lowest need at which an agent is at full strength.
#define NEED_WEAK_BELOW 0.35f
// Strength of an agent whose lowest need has run out.
#define NEED_STRENGTH_MIN 0.40f
// Food or water below which a resting agent goes to consume a ration.
#define NEED_CONSUME_BELOW 0.60f
// Simulation steps an agent takes to consume at the storage block.
#define NEED_CONSUME_STEPS STEPS_FROM_SECONDS(2)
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
#define TRADE_DEAL_STEPS STEPS_FROM_SECONDS(2)
// Distance between the places in line, leaving room for the blocks agents hold.
#define TRADE_LINE_SPACING 2
// Last place in line that has a spot of its own; anyone further back shares it.
#define TRADE_LINE_PLACE_MAX 15
// Rations a ship brings on each visit.
#define SHIP_RATION_STOCK 24
// Water a ship brings on each visit.
#define SHIP_WATER_STOCK 32
// Simulation steps a ship stays away between visits: 3 minutes.
#define SHIP_AWAY_STEPS STEPS_FROM_SECONDS(180)
// Simulation steps a ship flies when coming in or leaving: 20 seconds.
#define SHIP_FLIGHT_STEPS STEPS_FROM_SECONDS(20)
// Simulation steps the trader takes between the ship's hold and its post: 6 seconds,
// the first and last of it standing still in the hold.
#define SHIP_TRADER_WALK_STEPS STEPS_FROM_SECONDS(6)
// Simulation steps the trader stays at its post: 2 minutes.
#define SHIP_OPEN_STEPS STEPS_FROM_SECONDS(120)
// Simulation steps until the first ship's first arrival: 30 seconds.
#define SHIP_FIRST_ARRIVAL_STEPS STEPS_FROM_SECONDS(30)
// Simulation steps between the first arrivals at one platform and the next: 45 seconds.
#define SHIP_ARRIVAL_STAGGER_STEPS STEPS_FROM_SECONDS(45)
// How far out from the tower edge a docked ship is centered: its cargo door, 4 cells
// from its center, touches the outer edge of the platform, and its deck, one cell above
// its bottom, is level with it.
#define SHIP_DOCK_DEPTH (PLATFORM_SIZE_Y + 4)
// How far along the platform's edge a ship starts and ends its flight: far down the
// street beside the tower, so far that it is lost in the haze even from the corner of
// the roof nearest to it.
#define SHIP_FLIGHT_DISTANCE (SKYLINE_HAZE_END + (f32)(TOWER_SIZE / 2))
// How far above its dock a ship starts and ends its flight.
#define SHIP_FLIGHT_HEIGHT 12.0f
// Share of the walk the trader spends standing still in the hold.
#define TRADER_HOLD_SHARE (1.0f / 6.0f)
// Share of the walk back the trader spends turning round at its post, to face the
// ship before it walks to it.
#define TRADER_TURN_SHARE (1.0f / 12.0f)
// How far out from the tower edge the trader stands.
#define TRADER_STAND_DEPTH 6
// Height of a standing trader's center above the floor it stands on: 58 pixels.
#define TRADER_CENTER_HEIGHT 0.90625f

// ----------------------------------------------------------------------------
// Constants: construction
// Purpose:   What a nation's plating station takes and gives, how an agent works
//            with it and the shape of the buildings a nation raises. Exchange
//            rates are generous, so that a little scavenging goes a long way: the
//            server blocks of the two floors below the roof are enough to raise
//            sizeable buildings early in the game.
// ----------------------------------------------------------------------------
// Distance from the world center of the row of a nation's plating station, in its yard.
#define PLATING_STATION_DEPTH 100
// Position of a nation's plating station along its yard: past the first stash column,
// opposite the storage block.
#define PLATING_STATION_ALONG (-26)
// Server blocks it takes to raise a plating station.
#define PLATING_STATION_PARTS 2
// Metal plating recovered per server component of a server block: the cheapest block
// gives about two rooms' worth.
#define PLATING_PER_COMPONENT 128
// Metal plating one block of a building takes, whichever metal it is.
#define PLATING_PER_BLOCK 1
// Agents of a nation that fetch server blocks at once while there are blocks to fetch.
#define CONSTRUCTION_FETCHERS_MAX 3
// Simulation steps it takes to work a server block into a new plating station.
#define CONSTRUCTION_RAISE_STEPS STEPS_FROM_SECONDS(2)
// Simulation steps it takes to recover plating from a server block.
#define CONSTRUCTION_RECOVER_STEPS STEPS_FROM_SECONDS(3)
// Plating an agent takes in one trip to the station when its slice is a block of
// floor, so that it lays that many blocks before it goes back.
#define CONSTRUCTION_FLOOR_BATCH 16
// Simulation steps it takes to form the parts of a slice from plating.
#define CONSTRUCTION_FORM_STEPS STEPS_FROM_SECONDS(1)
// Simulation steps an agent takes over each block or cell of ladder of a slice.
#define CONSTRUCTION_SET_STEPS STEPS_FROM_MILLISECONDS(667)
// Simulation steps an agent waits for someone standing where a block goes.
#define CONSTRUCTION_WAIT_STEPS STEPS_FROM_MILLISECONDS(500)
// Times an agent waits for a cell before it chooses another.
#define CONSTRUCTION_WAIT_MAX 8
// Simulation steps an agent with nothing to do on a building waits before it looks again.
#define CONSTRUCTION_IDLE_STEPS STEPS_FROM_MILLISECONDS(1500)
// Smallest edge of a room, walls included.
#define CONSTRUCTION_ROOM_MIN 6
// Largest edge of a room, walls included.
#define CONSTRUCTION_ROOM_MAX_SIZE 9
// Floors of rooms a building reaches, at most, the roof of the tower among them: its
// top stays far below the towers of the city around.
#define CONSTRUCTION_STOREY_MAX 12
// Rooms a nation builds on to its first room before it grows in any other way.
#define CONSTRUCTION_CORE_ROOMS 3
// Weight, among the ways a nation's buildings grow, of a room built on to one on the
// roof.
#define CONSTRUCTION_GROUND_ROOM_WEIGHT 25
// Weight of a room built on the roof of a room.
#define CONSTRUCTION_UPPER_ROOM_WEIGHT 42
// Weight of a hallway between two rooms.
#define CONSTRUCTION_HALLWAY_WEIGHT 25
// Weight of a room on its own, the start of a new building.
#define CONSTRUCTION_NEW_BUILDING_WEIGHT 8
// Simulation steps a nation that has found nowhere to build waits before it looks
// again: a day.
#define CONSTRUCTION_RETRY_STEPS DAY_STEPS
// Layouts tried for each way of growing before the next is tried.
#define CONSTRUCTION_ATTEMPTS 24
// Chance, in percent, that a room on the roof of a room covers it exactly, as the
// floors of a building do.
#define CONSTRUCTION_UPPER_SAME_PERCENT 70
// Chance, in percent, that it reaches out past one side of the room below; otherwise it
// stops short of one side, leaving a patio there.
#define CONSTRUCTION_UPPER_EXTEND_PERCENT 8
// How far, at most, a room on the roof of a room reaches past a side of the room below.
#define CONSTRUCTION_OVERHANG 2
// How deep, at most, the patio is that a room on the roof of a room leaves along one
// side.
#define CONSTRUCTION_PATIO_DEPTH_MAX 3
// Cells every building keeps clear around itself, at every height, of every other
// building, as the crowns of trees do; a hallway that joins two makes them one.
#define CONSTRUCTION_CROWN_GAP 3
// Chance, in percent, that a room built on to one on the roof is a wing, standing a short
// gap apart from it, to be joined to it by a hallway.
#define CONSTRUCTION_WING_PERCENT 35
// Chance, in percent, that a nation with a wing no hallway joins yet tries to join it
// before it grows in any other way.
#define CONSTRUCTION_WING_JOIN_PERCENT 60
// Widest gap between a wing and the room it is built on to.
#define CONSTRUCTION_WING_GAP_MAX 6
// Longest gap a hallway crosses.
#define CONSTRUCTION_HALLWAY_MAX 14
// Width of a hallway: two walls and a walkway as wide as a door, under a ceiling as high
// as a door.
#define CONSTRUCTION_HALLWAY_WIDTH 4
// Cells past the wall a door is walked through, on either side: a hallway is at least
// this long.
#define CONSTRUCTION_DOOR_DEPTH 2
// How far an agent sees the rooms it may build on to.
#define CONSTRUCTION_SIGHT 40
// Cells kept clear of the edge of the tower.
#define CONSTRUCTION_EDGE_MARGIN 3
// Nearest a building comes to the middle of the roof, along its nation's direction: clear
// of the elevator's shaft.
#define CONSTRUCTION_DEPTH_MIN (ELEVATOR_SIZE / 2 + CONSTRUCTION_GROUND_MARGIN)
// Cells kept clear of the edge of a nation's quarter of the roof, where it meets the
// next nation's.
#define CONSTRUCTION_TERRITORY_MARGIN 4
// Cells kept clear around a nation's temple, yard, station, store and totems.
#define CONSTRUCTION_GROUND_MARGIN 3
// How far around a room above the roof the floor is checked for anything it would cut
// off.
#define CONSTRUCTION_CONNECT_WINDOW 24
// Height of a door; what is left of the wall above it is still built.
#define CONSTRUCTION_DOOR_HEIGHT 3
// Width of a door.
#define CONSTRUCTION_DOOR_WIDTH 2
// Height above a floor's walkable layer at which an insignia is set into a wall.
#define CONSTRUCTION_INSIGNIA_LAYER 2
// Chance, in percent, that a room after the first of its building shows the insignia.
#define CONSTRUCTION_INSIGNIA_PERCENT 50
// Width of a window in a room's outer wall.
#define CONSTRUCTION_WINDOW_WIDTH 2
// Height of a window.
#define CONSTRUCTION_WINDOW_HEIGHT 2
// Cells of wall below a window, between it and the floor.
#define CONSTRUCTION_WINDOW_SILL 1

// ----------------------------------------------------------------------------
// Constants: survival
// Purpose:   What an agent left to itself does to keep going, apart from what its
//            judge's focus sets (FOCUS_TABLE).
// ----------------------------------------------------------------------------
// How long before its trader opens an economic agent heads to the platform:
// 45 seconds.
#define SURVIVAL_TRADE_LEAD_STEPS STEPS_FROM_SECONDS(45)
// Simulation steps an agent stands in prayer at its temple: 30 seconds.
#define WORSHIP_STEPS STEPS_FROM_SECONDS(30)
// How far in from the temple's edge a worshipper stands.
#define WORSHIP_INSET 2
// Tries at finding a free spot in the temple before a worshipper takes its middle.
#define WORSHIP_SPOT_TRIES 8

// ----------------------------------------------------------------------------
// Constants: life
// Purpose:   How the actors' lives run, in calendar years: the ages the first of them
//            have, when children grow up, when women and men can have children, how
//            often a woman may, and how old age takes them.
// ----------------------------------------------------------------------------
// Simulation steps between the looks at the actors' lives: a minute of play.
#define LIFE_STEPS STEPS_FROM_SECONDS(60)
// Seconds of world time in a year of age: an ordinary calendar year.
#define LIFE_YEAR_SECONDS ((s64)CALENDAR_DAYS_PER_YEAR * (s64)CALENDAR_SECONDS_PER_DAY)
// Youngest and oldest a first agent is, in years: in its twenties.
#define LIFE_AGENT_AGE_MIN 20
#define LIFE_AGENT_AGE_MAX 29
// Youngest and oldest a judge is at the start: in its early forties.
#define LIFE_JUDGE_AGE_MIN 40
#define LIFE_JUDGE_AGE_MAX 44
// Youngest and oldest a trader is at the start.
#define LIFE_TRADER_AGE_MIN 30
#define LIFE_TRADER_AGE_MAX 45
// Age at which a child grows up.
#define LIFE_ADULT_AGE 13
// Youngest a woman or a man can have a child.
#define LIFE_FERTILE_AGE_MIN 18
// Oldest a woman can have a child.
#define LIFE_MOTHER_AGE_MAX 45
// Oldest a man can father a child.
#define LIFE_FATHER_AGE_MAX 60
// Years a woman waits after a child before she can have another.
#define LIFE_BIRTH_SPACING_YEARS 1
// Age at which old age begins to take people: the chance in a year rises from
// nothing here with the square of the years past it.
#define LIFE_OLD_AGE_START 55
// Age by which old age takes everyone within the year.
#define LIFE_OLD_AGE_END 95
// Half the height of a child, in cells: 38 pixels, its model's half height.
#define LIFE_CHILD_HALF_HEIGHT 0.59375f
// Half the width of a child, in cells.
#define LIFE_CHILD_RADIUS 0.28f
// Half the width of a grown agent, in cells.
#define LIFE_ADULT_RADIUS 0.40f
// Half the height of a grown agent, in cells.
#define LIFE_ADULT_HALF_HEIGHT 0.90f
// Seconds of world time a body lies where it fell before it has decayed and is gone:
// three months.
#define LIFE_BODY_DECAY_SECONDS ((s64)3 * CALENDAR_DAYS_PER_MONTH * (s64)CALENDAR_SECONDS_PER_DAY)

// ----------------------------------------------------------------------------
// Constants: stability and devotion
// Purpose:   How a nation's stability and devotion, each from 0.0 to 1.0, move with
//            its agents' lives and its judge's focus, and what low stability does.
// ----------------------------------------------------------------------------
// Stability a nation starts with.
#define STABILITY_START 0.70f
// Devotion a nation starts with.
#define DEVOTION_START 0.50f
// Stability lost at once to a change of focus.
#define FOCUS_CHANGE_SHOCK 0.15f
// Share of the way a nation's stability moves each minute toward the stability it
// settles at: one half, moved by its agents' wellbeing, its devotion and its focus.
#define STABILITY_RATE 0.05f
// How far each step of the agents' wellbeing above half raises the stability a nation
// settles at, and each below lowers it: wellbeing is the average of each agent's
// lowest need.
#define STABILITY_WELLBEING_WEIGHT 0.30f
// How far each step of devotion above half raises the stability a nation settles at,
// and each below lowers it: faltering faith unsettles a people.
#define STABILITY_DEVOTION_WEIGHT 0.20f
// Devotion gained per minute with every agent at worship, in proportion to the share
// who are.
#define DEVOTION_PER_WORSHIP 0.10f
// Share of its devotion a nation loses each minute, so that it settles where worship
// makes up the loss.
#define DEVOTION_DECAY_RATE 0.06f
// Stability below which a nation is in unrest: its agents build nothing, and rest
// until they are fully rested.
#define STABILITY_UNREST 0.25f
// Stability below which a well agent tells its judge its people are restless.
#define STABILITY_RESTLESS 0.45f
// Devotion below which a well agent tells its judge its faith is fading.
#define DEVOTION_FADING 0.30f

// ----------------------------------------------------------------------------
// Constants: judges
// Purpose:   How often the judges look over their nations.
// ----------------------------------------------------------------------------
// Simulation steps between a judge's looks over its nation.
#define JUDGE_DECISION_STEPS STEPS_FROM_SECONDS(5)

// ----------------------------------------------------------------------------
// Constants: world dimensions
// Purpose:   Size of the voxel grid. The world is a square of sectors; a
//            sector is a column of cells that is meshed and drawn as one
//            unit. All sizes are powers of two so that coordinates can be
//            split with shifts and masks.
// ----------------------------------------------------------------------------
// Edge length of a cell in world units.
#define CELL_SIZE 1.0f
// log2 of the sector edge length.
#define SECTOR_SIZE_IN_CELLS_LOG2 5
// Sector edge length along X and Y.
#define SECTOR_SIZE_IN_CELLS (1 << (1 * SECTOR_SIZE_IN_CELLS_LOG2))
// log2 of the sector height.
#define SECTOR_HEIGHT_IN_CELLS_LOG2 8
// Sector (and world) height along Z.
#define SECTOR_HEIGHT_IN_CELLS (1 << (1 * SECTOR_HEIGHT_IN_CELLS_LOG2))
// Cells in one horizontal slice of a sector.
#define SECTOR_AREA_IN_CELLS (1 << (2 * SECTOR_SIZE_IN_CELLS_LOG2))
// Cells in one sector.
#define SECTOR_VOLUME_IN_CELLS (SECTOR_AREA_IN_CELLS * SECTOR_HEIGHT_IN_CELLS)
// log2 of the world edge length in sectors.
#define WORLD_SIZE_IN_SECTORS_LOG2 3
// World edge length in sectors.
#define WORLD_SIZE_IN_SECTORS (1 << (1 * WORLD_SIZE_IN_SECTORS_LOG2))
// Number of sectors in the world.
#define WORLD_AREA_IN_SECTORS (1 << (2 * WORLD_SIZE_IN_SECTORS_LOG2))
// log2 of the world edge length.
#define WORLD_SIZE_IN_CELLS_LOG2 (SECTOR_SIZE_IN_CELLS_LOG2 + WORLD_SIZE_IN_SECTORS_LOG2)
// World edge length along X and Y.
#define WORLD_SIZE_IN_CELLS (1 << (1 * WORLD_SIZE_IN_CELLS_LOG2))
// Cells in one horizontal slice of the world.
#define WORLD_AREA_IN_CELLS (1 << (2 * WORLD_SIZE_IN_CELLS_LOG2))
// Rows of the cell table.
#define WORLD_VOLUME_IN_CELLS (WORLD_AREA_IN_CELLS * SECTOR_HEIGHT_IN_CELLS)
// Cell index distance between X neighbours.
#define WORLD_STRIDE_X 1
// Cell index distance between Y neighbours.
#define WORLD_STRIDE_Y WORLD_SIZE_IN_CELLS
// Cell index distance between Z neighbours.
#define WORLD_STRIDE_Z WORLD_AREA_IN_CELLS
// Center coordinate along X and Y, as s32.
#define WORLD_CENTER_S32 (WORLD_SIZE_IN_CELLS / 2)
// Center coordinate along X and Y, as f32.
#define WORLD_CENTER_F32 ((f32)WORLD_SIZE_IN_CELLS / 2.0f)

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
// Number of floors in the world.
#define FLOOR_COUNT (SECTOR_HEIGHT_IN_CELLS / FLOOR_SIZE_Z)

// ----------------------------------------------------------------------------
// Constants: tower
// Purpose:   Layout of the tower, the building that occupies the lower
//            floors. Each tower floor is a grid of five bands per axis: an
//            outer hall, a quadrant of rooms, the center hall, a second
//            quadrant and the opposite outer hall.
// ----------------------------------------------------------------------------
// Gap between the world edge and the tower.
#define TOWER_BORDER 16
// Number of floors inside the tower.
#define TOWER_FLOOR_COUNT 16
// Tower edge length along X and Y.
#define TOWER_SIZE (WORLD_SIZE_IN_CELLS - 2 * TOWER_BORDER)
// Width of the hall through the tower center.
#define TOWER_CENTER_HALL_SIZE 24
// Width of the hall along the tower walls.
#define TOWER_OUTER_HALL_SIZE 6
// Edge length of a room quadrant.
#define TOWER_QUADRANT_SIZE (TOWER_SIZE / 2 - TOWER_OUTER_HALL_SIZE - TOWER_CENTER_HALL_SIZE / 2)
// Rounds of splitting applied to the room areas.
#define AREA_EXPANSION_ITERATIONS 5
// Shortest edge a room may have and still be split.
#define AREA_EXPANSION_SIZE_MIN 8

// ----------------------------------------------------------------------------
// Constants: roof
// Purpose:   Layout of the roof, the open floor on top of the tower where
//            the nations have their temples and platforms.
// ----------------------------------------------------------------------------
// Z coordinate of the roof floor.
#define ROOF_Z (TOWER_FLOOR_COUNT * FLOOR_SIZE_Z)
// Number of floors from the roof upwards.
#define ROOF_FLOOR_COUNT (FLOOR_COUNT - TOWER_FLOOR_COUNT)
// Floor number of the roof.
#define ROOF_FLOOR_NUMBER TOWER_FLOOR_COUNT
// Width of the paths crossing the roof through its middle, in cells: the smooth paving
// laid down them, and the path kept open down the middle of each nation's quarter, from
// the elevator's shaft to its temple and on to its platform, where nothing is built.
// Even, so that the path is centred on the world's middle.
#define ROOF_PATH_WIDTH 6
// Long edge of a nation's platform.
#define PLATFORM_SIZE_X 24
// Short edge of a nation's platform.
#define PLATFORM_SIZE_Y 16
// Long edge of a nation's temple.
#define TEMPLE_SIZE_X 30
// Short edge of a nation's temple.
#define TEMPLE_SIZE_Y 20
// Distance of a temple from the tower edge.
#define TEMPLE_BORDER_OFFSET 24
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
// Edge length of the elevator shaft.
#define ELEVATOR_SIZE 16
// Width of the rim between the elevator's walls and its open shaft.
#define ELEVATOR_SHAFT_INSET 3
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
// Non-zero fills the tower's rooms with rows of server racks.
#define PLACE_ROOM_CONTENT 1
// Bands of the tower by how valuable the content of their rooms is.
#define CONTENT_LEVEL_COUNT 3
// Height of the server racks in a tower room, low enough for an agent to reach the top.
#define ROOM_CONTENT_HEIGHT_MAX (FLOOR_HEIGHT - 2)
// Length of a server rack in a tower room, in cells.
#define ROOM_RACK_LENGTH 6
// Gap between two racks of one row, in cells: a way across from aisle to aisle.
#define ROOM_RACK_GAP 2
// Width of the aisle between two rows of racks, in cells.
#define ROOM_RACK_AISLE_WIDTH 2

// ----------------------------------------------------------------------------
// Constants: skyline
// Purpose:   The city around the tower: eight towers on a three by three grid with
//            the tower in its middle square, and the streets between them. They
//            dwarf the tower above and below and hide the distance. They are only
//            ever seen: nothing stands on them, runs into them or knows of them.
//            Distances along X and Y are from the edge of the tower, in cells.
// ----------------------------------------------------------------------------
// Width of the streets between the tower and the towers around it: room enough for a
// ship docked at a platform and for the ships flying in along them.
#define SKYLINE_STREET_WIDTH 48
// Depth of each tower around the tower, away from it. The towers on the corners are
// this wide both ways.
#define SKYLINE_BLOCK_DEPTH 320
// Z of the bottom of every tower of the skyline, and of the base of the tower below
// its lowest floor: so far down that the streets are lost in the haze.
#define SKYLINE_BOTTOM_Z (-1200)
// Distance from the eye at which the haze starts: past the farthest the eye can be
// from any block of the tower while standing on the roof, so that only the city and
// the ships fade into it.
#define SKYLINE_HAZE_START 360.0f
// Distance from the eye at which the haze hides everything in the color of the sky.
#define SKYLINE_HAZE_END 1100.0f

// ----------------------------------------------------------------------------
// Constants: walkability
// Purpose:   What navigation requires of the cells an agent stands in and of
//            the borders it passes through.
// ----------------------------------------------------------------------------
// Empty cells an agent needs above the floor it stands on.
#define WALK_CLEARANCE_Z 2
// Shortest shared border through which a room door opens into both areas.
#define ROOM_LINK_BORDER_MIN 3
// Horizontal half extent of the collider a route must leave room for.
#define WALK_RADIUS 0.40f

// ----------------------------------------------------------------------------
// Constants: navigation
// Purpose:   Tuning of the route search and of movement between floors.
// ----------------------------------------------------------------------------
// Search nodes the route searches may take in a second of game time.
#define NAVIGATION_EXPANSION_BUDGET_PER_SECOND 600000
// Search nodes after which no new search starts in a simulation step.
#define NAVIGATION_EXPANSION_BUDGET \
    (NAVIGATION_EXPANSION_BUDGET_PER_SECOND / SIMULATION_STEPS_PER_SECOND)
// Route cost of one floor change: the cells climbed, as on par with walking them.
#define NAVIGATION_FLOOR_COST ((f32)FLOOR_SIZE_Z)
// Simulation steps an agent stands still after it finds it cannot get where it was
// going, before it decides again what to do: 2 seconds. A search that fails costs
// the most of any, so an agent that cannot reach its goal must not ask again at
// once.
#define NAVIGATION_FAILED_PAUSE_STEPS STEPS_FROM_SECONDS(2)
// Cells a link's crossing keeps clear on each side of its line, along the border:
// room for an agent to pass through it.
#define NAVIGATION_CROSSING_CLEARANCE 1

// ----------------------------------------------------------------------------
// Constants: actors
// Purpose:   Default movement tuning of actors.
// ----------------------------------------------------------------------------
// Agent walking speed, in cells per second.
#define ACTOR_DEFAULT_MOVE_SPEED 3.0f
// Agent turning rate (exponential smoothing rate).
#define ACTOR_DEFAULT_TURN_SPEED 5.0f
// Upward speed given by a jump, in cells per second.
#define ACTOR_DEFAULT_JUMP_SPEED 28.0f
// Speed of climbing a ladder, in cells per second.
#define LADDER_CLIMB_SPEED 6.0f
// Judge walking speed, in cells per second.
#define JUDGE_DEFAULT_MOVE_SPEED 12.0f
// Judge turning rate (exponential smoothing rate).
#define JUDGE_DEFAULT_TURN_SPEED 12.0f

// ----------------------------------------------------------------------------
// Constants: textures and voxel geometry
// Purpose:   Fixed properties of the art assets and of cube geometry.
// ----------------------------------------------------------------------------
// Edge length of a block face texture, in pixels.
#define FACE_TEXTURE_SIZE 64
// Pixels along one edge of a cell: the grid that the shape and the texture of every
// ladder, item and actor model lie on, so that all their pixels render at one size.
#define CELL_SIZE_IN_PIXELS FACE_TEXTURE_SIZE
// Edge length of an actor texture, in pixels.
#define ACTOR_TEXTURE_SIZE 256
// Edge length of the ladder texture, in pixels.
#define LADDER_TEXTURE_SIZE 128
// Edge length of an item texture, in pixels.
#define ITEM_TEXTURE_SIZE 128
// Edge length of the trading ship's texture, in pixels: every face of the ship has
// its own texels, one to a pixel of its surface.
#define SHIP_TEXTURE_SIZE 1024
// Edge length of the hoverbike's texture, in pixels.
#define HOVERBIKE_TEXTURE_SIZE 512
// Faces of a cube; equals DIRECTION_COUNT.
#define FACE_COUNT_PER_VOXEL 6
// Corners of a cube face.
#define VERTEX_COUNT_PER_FACE 4
// Coordinates of a corner.
#define COORDINATES_PER_VERTEX 3

// ----------------------------------------------------------------------------
// Constants: combat
// Purpose:   How the fighting in the tower goes. Every fighter carries a firearm that
//            fires projectiles, and wears a personal shield that takes the hits and
//            loses a little of its charge to each. Once the charge is gone, the next
//            hit kills. What a fighter carries is made at a level: the higher it is,
//            the harder a firearm hits, the truer it shoots and the more a shield
//            takes.
// ----------------------------------------------------------------------------
// Level of the firearms and shields the tribes are issued.
#define COMBAT_TRIBAL_LEVEL 3
// Damage a projectile of a level 1 firearm does.
#define FIREARM_DAMAGE_BASE 6.0f
// Damage each level beyond the first adds, as a share of FIREARM_DAMAGE_BASE.
#define FIREARM_DAMAGE_PER_LEVEL 0.35f
// Accuracy of a level 1 firearm, from 0.0 to 1.0.
#define FIREARM_ACCURACY_BASE 0.55f
// Accuracy each level beyond the first adds.
#define FIREARM_ACCURACY_PER_LEVEL 0.025f
// Best accuracy a firearm can have.
#define FIREARM_ACCURACY_MAX 0.92f
// How far a shot of a firearm of no accuracy at all strays from its aim, at most, in
// degrees, to either side and up or down.
#define FIREARM_SPREAD_DEGREES 14.0f
// Simulation steps between two shots of one firearm: 1.5 seconds.
#define FIREARM_COOLDOWN_STEPS STEPS_FROM_MILLISECONDS(1500)
// Farthest a fighter shoots at what it sees, in cells.
#define FIREARM_RANGE 16.0f
// Speed of a projectile, in cells per second.
#define PROJECTILE_SPEED 32.0f
// Height of the muzzle of a firearm above the center of the one holding it.
#define FIREARM_MUZZLE_HEIGHT 0.10f
// Charge a level 1 shield takes before it gives out, in damage.
#define SHIELD_STRENGTH_BASE 50.0f
// Charge each level beyond the first adds, as a share of SHIELD_STRENGTH_BASE.
#define SHIELD_STRENGTH_PER_LEVEL 0.5f
// Simulation steps a shield must go unhit before it begins to recharge: 30 seconds.
#define SHIELD_RECHARGE_DELAY_STEPS STEPS_FROM_SECONDS(30)
// Seconds a shield takes to recharge from empty to full, once it has begun.
#define SHIELD_RECHARGE_SECONDS 120.0f
// Share of its shield's charge below which an armed agent gives up a fight and flees:
// early enough that it can still reach the elevator against a floor of raiders.
#define COMBAT_RETREAT_SHARE 0.7f
// Simulation steps between two looks around for an enemy, while a fighter has none.
#define COMBAT_SCAN_STEPS STEPS_FROM_MILLISECONDS(333)
// How near a fighter closes on its enemy before it stands and shoots, as a share of
// FIREARM_RANGE.
#define COMBAT_ENGAGE_SHARE 0.6f
// Simulation steps between two new routes after an enemy that keeps moving.
#define COMBAT_CHASE_STEPS STEPS_FROM_MILLISECONDS(1500)
// Farthest a fighter follows an enemy before it gives up, in cells.
#define COMBAT_CHASE_RANGE 28.0f
// How near an agent must be to a body to take what it has, in cells.
#define LOOT_REACH 1.6f
// Simulation steps an agent that has fled to the roof stays there before it goes back
// to work: 20 seconds.
#define FLEE_REST_STEPS STEPS_FROM_SECONDS(20)

// ----------------------------------------------------------------------------
// Constants: raiders
// Purpose:   The unaffiliated raiders of the tower's floors. Each keeps to the
//            floor it arrived on. The near floors, just below the roof, hold a few
//            weak ones, far below the tribes' level, so that a young tribe can
//            scavenge them, build and learn to fight; below them each floor holds
//            more and stronger ones, so that the tribes meet serious opposition only
//            as they push down the tower. Each stays a while and then leaves on a hoverbike
//            from a breach in the outer walls, and hoverbikes bring new ones to the
//            breaches in waves, so that every floor keeps close to the number it
//            holds.
// ----------------------------------------------------------------------------
// Floors just below the roof that are near: each holds RAIDER_FLOOR_QUOTA_BASE
// raiders of RAIDER_LEVEL_BASE.
#define RAIDER_NEAR_FLOOR_COUNT 8
// Raiders each near floor holds.
#define RAIDER_FLOOR_QUOTA_BASE 1
// Floors further down past the near ones for each raider more a floor holds.
#define RAIDER_FLOORS_PER_QUOTA 2
// Level of the raiders of the near floors.
#define RAIDER_LEVEL_BASE 1
// Level of the raiders of the first floor below the near ones: the tribes' own.
#define RAIDER_DEEP_LEVEL_BASE COMBAT_TRIBAL_LEVEL
// Levels each floor further down past the first below the near ones adds.
#define RAIDER_LEVELS_PER_DEEP_FLOOR 2
// Simulation steps between two waves of arrivals, each bringing new raiders to
// every floor that has fewer than it holds: 45 seconds.
#define RAIDER_ARRIVAL_STEPS STEPS_FROM_SECONDS(45)
// Most new raiders one wave brings to one floor.
#define RAIDER_ARRIVALS_PER_WAVE 2
// Fewest simulation steps a raider stays on its floor before it leaves: 8 minutes.
#define RAIDER_STAY_STEPS_MIN STEPS_FROM_SECONDS(480)
// Most simulation steps a raider stays on its floor before it leaves: 16 minutes.
#define RAIDER_STAY_STEPS_MAX STEPS_FROM_SECONDS(960)
// How near its breach a raider must stand for a ship to take it away, in cells.
#define RAIDER_BOARD_REACH 2.0f
// Height of a standing raider's center above the floor it stands on, in cells.
#define RAIDER_CENTER_HEIGHT 0.90f
// Horizontal speed of a raider, as a share of ACTOR_DEFAULT_MOVE_SPEED.
#define RAIDER_SPEED_SHARE 0.9f
// Fewest simulation steps a raider stands between two walks.
#define RAIDER_PAUSE_STEPS_MIN STEPS_FROM_SECONDS(1)
// Most simulation steps a raider stands between two walks.
#define RAIDER_PAUSE_STEPS_MAX STEPS_FROM_SECONDS(5)
// Breaches in the outer walls of every tower floor, where raiders come in.
#define BREACHES_PER_FLOOR 2
// Width of a breach, in cells.
#define BREACH_WIDTH 2
// Fewest cells a breach keeps from a corner of the tower.
#define BREACH_CORNER_MARGIN 8
// Hoverbikes in flight at once, at most: enough for a wave to every floor and for the
// raiders leaving them, each trip being two flights down a street.
#define HOVERBIKE_CAPACITY 64
// Simulation steps a hoverbike takes to fly in to a breach, and to fly away again:
// 20 seconds down the street.
#define HOVERBIKE_FLIGHT_STEPS STEPS_FROM_SECONDS(20)
// Simulation steps a hoverbike hangs at a breach while its raider gets out, or in.
#define HOVERBIKE_UNLOAD_STEPS STEPS_FROM_SECONDS(2)
// Share of the hang its raider spends standing in the cabin: before it walks out, or
// after it has walked in.
#define HOVERBIKE_HOLD_SHARE (1.0f / 3.0f)
// How far out from the cell inside its breach a hoverbike hangs, in cells, from that
// cell's center to the hoverbike's: its left side, with the hatch, reaches 1.125
// cells from its center, and stops a sixteenth of a cell short of the outer face of
// the wall, so that its rider steps straight out of the hatch on to the floor.
#define HOVERBIKE_STANDOFF 1.6875f
// Height of the deck of a hoverbike's cabin above its bottom, in cells. It flies and
// hangs with its deck level with the floor of the breach it serves.
#define HOVERBIKE_DECK_HEIGHT 0.5f
// How far ahead of a hoverbike's center its rider stands in the cabin, in cells: the
// cabin is in its middle, beside the hatch.
#define HOVERBIKE_CABIN_OFFSET 0.0f
// How far down the street in front of its breach a hoverbike comes from, and goes
// back to, in cells: out into the haze.
#define HOVERBIKE_STREET_DISTANCE 480.0f
// How far along the street a hoverbike's diagonal in to its breach begins, and its
// diagonal out ends, in cells: from the middle of the street there it drifts in, and
// back out, without turning.
#define HOVERBIKE_APPROACH_LENGTH 64.0f
// How far above the breach a hoverbike is at the far end of the street, in cells.
#define HOVERBIKE_FLIGHT_RISE 12.0f
// Projectiles in flight at once, at most.
#define PROJECTILE_CAPACITY 256

// ----------------------------------------------------------------------------
// Constants: memory
// Purpose:   The room every table of the simulation is given when its database
//            starts. Each database takes one block for all of its tables, and no
//            table grows after that, so these are set well above what a long game
//            needs: a game of hours on end raises a few dozen buildings, carves a
//            few hundred areas and sees a few hundred raiders come and die. A
//            full table is a fault of its capacity, logged before the game exits,
//            except where play itself can fill it, as raiders arriving can fill
//            the actor table; there, the arrivals stop.
// ----------------------------------------------------------------------------
// Most actors there are ever: judges, agents, raiders, living and dead. The tables
// keyed by actor_id hold as many.
#define ACTOR_CAPACITY 4096
// Most projects the nations ever plan, together.
#define STRUCTURE_CAPACITY 4096
// Most vertical slices the projects are ever made of.
#define STRUCTURE_SLICE_CAPACITY (STRUCTURE_CAPACITY * 128)
// Most areas the world ever has, on every floor together.
#define AREA_CAPACITY 16384
// Entries of the area floor index's squares: each area once for every square of
// AREA_SQUARE_CELLS cells it reaches into.
#define AREA_SQUARE_ENTRY_CAPACITY 262144
// Most links between areas the world ever has.
#define LINK_CAPACITY 32768
// Most area inserts, and most area deletes, one batch of area edits stages.
#define AREA_CHANGE_CAPACITY 4096
// Most ladders the world ever has.
#define LADDER_CAPACITY 8192
// Most items ever lying in the world at once.
#define ITEM_CAPACITY 1024
// Most entries the open list of one path search holds.
#define NAVIGATION_HEAP_CAPACITY (8 * WORLD_AREA_IN_CELLS)
// Size of the world's block: the cells, then the areas, links, ladders and items,
// which take about 34 MB.
#define WORLD_MEMORY_BYTES ((size_t)40 << 20)
// Size of the population's block: the actors and the tables keyed by them, the
// buildings, and the scratch storage of the path searches, which take about 44 MB.
#define POPULATION_MEMORY_BYTES ((size_t)52 << 20)

// ----------------------------------------------------------------------------
// Constants: physics
// Purpose:   Tuning of actor motion under gravity.
// ----------------------------------------------------------------------------
// Largest vertical speed, in cells per second.
#define MAX_VELOCITY 200.0f
// Vertical acceleration, in cells per second squared.
#define GRAVITY (-70.0f)
// Gravity multiplier while moving upwards.
#define RISING_GRAVITY_MODIFIER 1.0f
// Gravity multiplier while moving downwards.
#define FALLING_GRAVITY_MODIFIER 1.7f
// Longest move of a capsule collider in one sub-step, in cells: short enough next
// to its radius that it never passes far into a block before it is pushed out.
#define CAPSULE_STEP_LENGTH 0.1f
// Most blocks a capsule collider is pushed out of in one sub-step, the deepest
// first.
#define CAPSULE_PUSH_COUNT 6
// Least upward share of the way a capsule collider is pushed out of a block for
// the block to count as ground under it.
#define CAPSULE_GROUND_NORMAL_Z 0.5f

#endif

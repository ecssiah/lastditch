// ============================================================================
// File:    src/app/data/scavenge.h
// Layer:   app
// Purpose: The scavenge table: how far along each agent is in fetching
//          resources while its nation is under Scavenge Resources.
// ============================================================================

#ifndef APP_DATA_SCAVENGE_H
#define APP_DATA_SCAVENGE_H

#include "core/table.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Enum:    ScavengeStage
// Purpose: Domain of ScavengeTable.stage: the steps of one fetching trip.
// ----------------------------------------------------------------------------
typedef enum ScavengeStage
{
    SCAVENGE_STAGE_DESCEND,         // Heading down the elevator to the floor being scavenged.
    SCAVENGE_STAGE_SEARCH,          // Wandering the floor, looking for a resource.
    SCAVENGE_STAGE_APPROACH,        // Walking to a resource it has seen.
    SCAVENGE_STAGE_GATHER,          // Working to pick the resource up.
    SCAVENGE_STAGE_RETURN,          // Carrying the item back to the entrance of its temple.
    SCAVENGE_STAGE_DEPOSIT,         // Walking from the entrance to the spot it chose, to put the item down.
    SCAVENGE_STAGE_COUNT            // Number of stages.
} ScavengeStage;

// ----------------------------------------------------------------------------
// Table:    ScavengeTable
// Purpose:  The fetching trip of each agent. A row only means something while
//           the agent's nation is under Scavenge Resources.
// Key:      actor_id
// Order:    clustered on actor_id, ascending; rows are only ever appended
// Lifetime: filled by population_init; updated by scavenge_update; released by
//           scavenge_table_free
// ----------------------------------------------------------------------------
typedef struct ScavengeTable
{
    s32 row_count;                  // Number of rows stored.
    s32 row_capacity;               // Number of rows the columns can hold.
    s32* actor_id;                  // [PK] [FK -> ActorTable.actor_id] Agent on the trip.
    u8* stage;                      // ScavengeStage of the trip.
    s32* technical_ability;         // Gathering work the agent does per simulation step.
    s32* gather_progress;           // Gathering work done on the current resource.
    s32* scan_timer;                // Simulation steps until a searching agent next looks around.
    s32* stash_retry_timer;         // Simulation steps until an agent waiting at home tries to put its item down again.
    s32* target_x;                  // Column of the resource, or of the spot it will be put down, along X.
    s32* target_y;                  // Column of the resource, or of the spot it will be put down, along Y.
} ScavengeTable;

// ----------------------------------------------------------------------------
// Function: scavenge_table_insert
// Purpose:  Appends a row for an agent.
// Params:   table             - table to insert into
//           actor_id          - key of the agent; must be greater than every
//                               key in the table
//           technical_ability - gathering work the agent does per step
// Returns:  The row at which the entry was stored.
// Reads:    arguments only
// Writes:   table: every column, row_count
// ----------------------------------------------------------------------------
s32 scavenge_table_insert(ScavengeTable* table, s32 actor_id, s32 technical_ability);

// ----------------------------------------------------------------------------
// Function: scavenge_table_find_row
// Purpose:  Looks up a row by the key of its agent.
// Params:   table    - table to search
//           actor_id - key to look up
// Returns:  The row, or TABLE_ROW_NONE.
// Reads:    table.actor_id
// Writes:   nothing
// ----------------------------------------------------------------------------
s32 scavenge_table_find_row(const ScavengeTable* table, s32 actor_id);

// ----------------------------------------------------------------------------
// Function: scavenge_table_free
// Purpose:  Releases the storage of the table and resets it to empty.
// Params:   table - table to release
// Returns:  nothing
// Reads:    table
// Writes:   table
// ----------------------------------------------------------------------------
void scavenge_table_free(ScavengeTable* table);

#endif

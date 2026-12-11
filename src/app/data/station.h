// ============================================================================
// File:    src/app/data/station.h
// Layer:   app
// Purpose: Stations: the blocks agents work with rather than build with, for
//          storing provisions or for crafting. For now a station is only its
//          block; what each one does is still tied to the place a nation has it.
// ============================================================================

#ifndef APP_DATA_STATION_H
#define APP_DATA_STATION_H

#include "app/data/block_reference.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Enum:    StationType
// Purpose: Key of STATION_TABLE: the kinds of station.
// ----------------------------------------------------------------------------
typedef enum StationType
{
    // The block a nation's rations and water are kept in.
    STATION_TYPE_STORAGE,
    // The block a nation recovers metal plating at and forms the parts of its
    // buildings.
    STATION_TYPE_PLATING,
    // Number of kinds of station.
    STATION_TYPE_COUNT
} StationType;

// ----------------------------------------------------------------------------
// Record:  StationRecord
// Purpose: Row type of STATION_TABLE.
// ----------------------------------------------------------------------------
typedef struct StationRecord
{
    // Name the station is known by, as typed in the debug command line.
    const char *name;
    // Block the station is.
    BlockType block_type;
} StationRecord;

// ----------------------------------------------------------------------------
// Reference: STATION_TABLE
// Purpose:   What is fixed about each kind of station.
// Key:       StationType
// Order:     rows in StationType order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const StationRecord STATION_TABLE[STATION_TYPE_COUNT];

#endif

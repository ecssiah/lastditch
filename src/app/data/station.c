// ============================================================================
// File:    src/app/data/station.c
// Layer:   app
// Purpose: Reference table of the stations declared in app/data/station.h.
// ============================================================================

#include "app/data/station.h"

const StationRecord STATION_TABLE[STATION_TYPE_COUNT] =
{
    // name       block
    { "storage", BLOCK_TYPE_STORAGE },
    { "plating", BLOCK_TYPE_PLATING_STATION }
};

// ============================================================================
// File:    src/app/data/actor_reference.h
// Layer:   app
// Purpose: Nation type reference tables: the core data of each nation.
// ============================================================================

#ifndef ACTOR_REFERENCE_H
#define ACTOR_REFERENCE_H

#include "core/types.h"

// ----------------------------------------------------------------------------
// Enum:    NationTypeId
// Purpose: Keys of the nation type reference tables.
// ----------------------------------------------------------------------------
typedef enum NationTypeId
{
#define NATION(id, name, texture, direction) NATION_TYPE_ ## id,
#include "nation_types.def"
#undef NATION
    // Number of nations.
    NATION_TYPE_COUNT
} NationTypeId;

// ----------------------------------------------------------------------------
// Type:    NationType
// Purpose: Storage type of a NationTypeId in tables.
// ----------------------------------------------------------------------------
typedef u8 NationType;
typedef char NationTypeCapacityCheck[NATION_TYPE_COUNT < 256 ? 1 : -1];

// ----------------------------------------------------------------------------
// Constants: nation sentinels
// Purpose:   The value of NationType for an actor of no nation, and how many looks an
//            actor can have.
// ----------------------------------------------------------------------------
// Nation of an actor that belongs to none: a scavenger. Never an index of a per-nation
// table.
#define NATION_TYPE_NONE NATION_TYPE_COUNT
// Looks the actor model has: one per nation, then the scavengers', at NATION_TYPE_NONE.
#define ACTOR_LOOK_COUNT (NATION_TYPE_COUNT + 1)

// ----------------------------------------------------------------------------
// Reference: NATION_TYPE_NAME
// Purpose:   Name of each nation.
// Key:       NationTypeId
// Order:     rows in NationTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const NATION_TYPE_NAME[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: NATION_TEXTURE_NAME
// Purpose:   Base name of the texture file, under assets/textures/actor,
//            worn by the actors of each nation.
// Key:       NationTypeId
// Order:     rows in NationTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const NATION_TEXTURE_NAME[NATION_TYPE_COUNT];

// ----------------------------------------------------------------------------
// Reference: ACTOR_TEXTURE_NAME
// Purpose:   Base name of the texture file, under assets/textures/actor, of each look
//            of the actor model: the nations' textures, then the scavengers'.
// Key:       look: a NationType, or NATION_TYPE_NONE for the scavengers
// Order:     rows in NationTypeId order, then the scavengers
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const char *const ACTOR_TEXTURE_NAME[ACTOR_LOOK_COUNT];

// ----------------------------------------------------------------------------
// Reference: NATION_DIRECTION
// Purpose:   The side of the tower each nation belongs to, as a Direction. Every
//            position in a nation's territory is derived from it; see
//            app/data/nation.h.
// Key:       NationTypeId
// Order:     rows in NationTypeId order
// Lifetime:  compiled in, read-only
// ----------------------------------------------------------------------------
extern const u8 NATION_DIRECTION[NATION_TYPE_COUNT];

#endif

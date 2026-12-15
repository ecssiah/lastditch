// ============================================================================
// File:    src/core/snapshot.h
// Layer:   core
// Purpose: Snapshots of a database: a struct whose tables take all their storage
//          from one MemoryArena, written to a stream and read back into a database
//          of the same build. The struct is written as it is and the arena as far
//          as it is used, with long runs of one byte repeated, as every table's
//          unused capacity and the stretches of one block in the world are,
//          written as counts.
//
//          A database's tables are set up in the same order and at the same
//          capacities every time, so a database freshly set up has its arena laid
//          out as the saved one was: only where the arena lies in memory differs.
//          Reading a snapshot into such a database keeps the fresh database's
//          pointers into its own arena, takes every other value from the snapshot,
//          and fills the arena with the saved bytes.
// ============================================================================

#ifndef CORE_SNAPSHOT_H
#define CORE_SNAPSHOT_H

#include <stddef.h>

#include <SDL3/SDL_iostream.h>

#include "core/memory.h"
#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: snapshot runs
// Purpose:   How the arena's bytes are written.
// ----------------------------------------------------------------------------
// Fewest bytes of one value in a row written as a count rather than as they are.
#define SNAPSHOT_REPEAT_RUN_MIN 32
// Bytes of the database struct read at once while it is merged.
#define SNAPSHOT_CHUNK_BYTES 4096

// ----------------------------------------------------------------------------
// Function: snapshot_write
// Purpose:  Writes a snapshot of a database: its size, where its arena lay, how
//           much of the arena was used, the struct and the used part of the arena.
// Params:   stream   - stream to write to
//           database - the database struct
//           size     - size of the struct, in bytes
//           arena    - the arena every table of the database takes its storage from
// Returns:  true when all of it was written.
// Reads:    database, arena
// Writes:   stream
// Notes:    Every pointer the database holds must point into its arena, but for the
//           arena's own name and base.
// ----------------------------------------------------------------------------
int snapshot_write(SDL_IOStream *stream,
                   const void *database,
                   size_t size,
                   const MemoryArena *arena);

// ----------------------------------------------------------------------------
// Function: snapshot_read
// Purpose:  Reads a snapshot into a database freshly set up by the same build. A
//           word of the struct that holds a pointer into the fresh arena, at the
//           same offset as the saved word held into the saved arena, keeps the
//           fresh pointer; every other part of the struct takes the saved value;
//           the arena keeps its own record and gets the saved bytes.
// Params:   stream   - stream to read from
//           database - the database struct, its tables set up and nothing else
//           size     - size of the struct, in bytes
//           arena    - the database's arena, inside the struct
// Returns:  true when the snapshot was read; false when it is not of a database
//           of this size and layout, or ends early, in which case the database is
//           left part read.
// Reads:    stream
// Writes:   database, the arena's bytes
// ----------------------------------------------------------------------------
int snapshot_read(SDL_IOStream *stream,
                  void *database,
                  size_t size,
                  MemoryArena *arena);

#endif

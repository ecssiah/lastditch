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

// How the arena's bytes are written.
// Fewest bytes of one value in a row written as a count rather than as they are.
#define SNAPSHOT_REPEAT_RUN_MIN 32
// Bytes of the database struct read at once while it is merged.
#define SNAPSHOT_CHUNK_BYTES 4096

int snapshot_write(SDL_IOStream *stream,
                   const void *database,
                   size_t size,
                   const MemoryArena *arena);

int snapshot_read(SDL_IOStream *stream,
                  void *database,
                  size_t size,
                  MemoryArena *arena);

#endif

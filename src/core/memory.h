// ============================================================================
// File:    src/core/memory.h
// Layer:   core
// Purpose: The memory of the program. Each database takes one large block from
//          the system when it starts, a memory arena, and hands out chunks of it
//          to its tables as they are set up. Nothing is taken back or grown while
//          the program runs: a table has the room it was given at the start, and
//          the whole block is returned at once when its database is released.
// ============================================================================

#ifndef CORE_MEMORY_H
#define CORE_MEMORY_H

#include <stddef.h>

#include "core/types.h"

// ----------------------------------------------------------------------------
// Constants: memory alignment
// Purpose:   How chunks of an arena are lined up.
// ----------------------------------------------------------------------------
// Every chunk starts at a multiple of this many bytes: a cache line.
#define MEMORY_ALIGNMENT 64

// ----------------------------------------------------------------------------
// State:   MemoryArena
// Purpose: One block of memory and how much of it has been handed out, from the
//          start. Chunks are handed out in order and never given back one by one.
// ----------------------------------------------------------------------------
typedef struct MemoryArena
{
    // Name of the arena, for what is logged about it.
    const char *name;
    // The block, or NULL before memory_arena_init and after memory_arena_quit.
    u8 *base;
    // Size of the block, in bytes.
    size_t capacity;
    // Bytes handed out so far, from the start of the block.
    size_t used;
} MemoryArena;

// ----------------------------------------------------------------------------
// Function: memory_arena_init
// Purpose:  Takes one block of memory from the system, zeroed, for an arena.
//           Failing to get it is fatal.
// Params:   arena    - arena to set up; must not hold a block
//           name     - name of the arena; must outlive it
//           capacity - size of the block, in bytes
// Returns:  nothing
// Reads:    nothing
// Writes:   arena; the count of blocks taken
// ----------------------------------------------------------------------------
void memory_arena_init(MemoryArena *arena,
                       const char *name,
                       size_t capacity);

// ----------------------------------------------------------------------------
// Function: memory_arena_push
// Purpose:  Hands out the next chunk of an arena, zeroed and aligned to
//           MEMORY_ALIGNMENT, for count elements of a size. Running out is
//           fatal: an arena is sized for everything its database will ever hold.
// Params:   arena        - arena to take from
//           element_size - size of one element, in bytes
//           count        - number of elements
// Returns:  The chunk; never NULL.
// Reads:    arena
// Writes:   arena.used
// ----------------------------------------------------------------------------
void *memory_arena_push(MemoryArena *arena,
                        size_t element_size,
                        s32 count);

// ----------------------------------------------------------------------------
// Function: memory_arena_reset
// Purpose:  Takes back every chunk of an arena at once, keeping its block, so that
//           it can be handed out again: zeroed, as new.
// Params:   arena - arena to reset; must hold a block
// Returns:  nothing
// Reads:    arena
// Writes:   arena.used and the block's contents
// ----------------------------------------------------------------------------
void memory_arena_reset(MemoryArena *arena);

// ----------------------------------------------------------------------------
// Function: memory_arena_quit
// Purpose:  Returns an arena's block to the system, and with it every chunk
//           handed out of it.
// Params:   arena - arena to release; may hold no block
// Returns:  nothing
// Reads:    arena
// Writes:   arena
// ----------------------------------------------------------------------------
void memory_arena_quit(MemoryArena *arena);

// ----------------------------------------------------------------------------
// Function: memory_get_block_count
// Purpose:  Counts the blocks the arenas have taken from the system since the
//           program started, so that a test can tell that something ran without
//           taking any more.
// Params:   none
// Returns:  The number of blocks.
// Reads:    the count of blocks taken
// Writes:   nothing
// ----------------------------------------------------------------------------
u64 memory_get_block_count(void);

#endif

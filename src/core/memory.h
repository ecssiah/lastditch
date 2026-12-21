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

// Every chunk starts at a multiple of this many bytes: a cache line.
#define MEMORY_ALIGNMENT 64

// One block of memory and how much of it has been handed out, from the start. Chunks are handed out
// in order and never given back one by one.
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

void memory_arena_init(MemoryArena *arena,
                       const char *name,
                       size_t capacity);

void *memory_arena_push(MemoryArena *arena,
                        size_t element_size,
                        s32 count);

void memory_require_room(const char *name,
                         s32 required,
                         s32 capacity);

void memory_arena_reset(MemoryArena *arena);

void memory_arena_quit(MemoryArena *arena);

u64 memory_get_block_count(void);

#endif

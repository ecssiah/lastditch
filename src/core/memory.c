// ============================================================================
// File:    src/core/memory.c
// Layer:   core
// Purpose: Implementation of the memory arenas declared in core/memory.h.
// ============================================================================

#include "core/memory.h"

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "core/log.h"

// The number of blocks the arenas have taken from the system.
static u64 memory_block_count = 0;

// Takes one block of memory from the system, zeroed, for an arena. Failing to get it is fatal.
// arena must not hold a block. name must outlive it.
void
memory_arena_init(MemoryArena *arena,
                  const char *name,
                  const size_t capacity)
{
    assert(arena->base == NULL);
    assert(capacity > 0);

    arena->name = name;
    arena->capacity = capacity;
    arena->used = 0;
    arena->base = (u8 *)calloc(1, capacity);

    if (arena->base == NULL)
    {
        LOG_FATAL(
            "Out of memory taking %.1f MB for the %s arena",
            (double)capacity / (1024.0 * 1024.0),
            name
        );
    }

    ++memory_block_count;
}

// Hands out the next chunk of an arena, zeroed and aligned to MEMORY_ALIGNMENT, for count elements
// of a size. Running out is fatal: an arena is sized for everything its database will ever hold.
// Returns the chunk; never NULL.
void *
memory_arena_push(MemoryArena *arena,
                  const size_t element_size,
                  const s32 count)
{
    assert(arena->base != NULL);
    assert(element_size > 0);
    assert(count >= 0);

    // Chunks line up in memory, wherever the block itself starts.
    const uintptr_t next = (uintptr_t)(arena->base + arena->used);
    const size_t start = arena->used + (size_t)(
        ((next + (MEMORY_ALIGNMENT - 1)) & ~(uintptr_t)(MEMORY_ALIGNMENT - 1)) - next
    );
    // An empty chunk still gets an address of its own, so no column is ever NULL.
    const size_t size = element_size * (size_t)(count > 0 ? count : 1);

    if (start > arena->capacity || size > arena->capacity - start)
    {
        LOG_FATAL(
            "The %s arena is full: %.1f MB of %.1f MB used, and %.1f MB more asked for",
            arena->name,
            (double)arena->used / (1024.0 * 1024.0),
            (double)arena->capacity / (1024.0 * 1024.0),
            (double)size / (1024.0 * 1024.0)
        );
    }

    arena->used = start + size;

    return arena->base + start;
}

// Checks that a fixed-capacity array has room for more entries. Every array is given room for all
// it will ever hold when it is set up, so a full one is a fault of its capacity: it is logged and
// the program exits.
void
memory_require_room(const char *name,
                    const s32 required,
                    const s32 capacity)
{
    if (required > capacity)
    {
        LOG_FATAL("The %s array is full: it holds %d entries", name, (int)capacity);
    }
}

// Takes back every chunk of an arena at once, keeping its block, so that it can be handed out
// again: zeroed, as new. arena must hold a block.
void
memory_arena_reset(MemoryArena *arena)
{
    assert(arena->base != NULL);

    memset(arena->base, 0, arena->used);

    arena->used = 0;
}

// Returns an arena's block to the system, and with it every chunk handed out of it.
void
memory_arena_quit(MemoryArena *arena)
{
    free(arena->base);

    memset(arena, 0, sizeof(*arena));
}

// Counts the blocks the arenas have taken from the system since the program started, so that a test
// can tell that something ran without taking any more.
u64
memory_get_block_count(void)
{
    return memory_block_count;
}

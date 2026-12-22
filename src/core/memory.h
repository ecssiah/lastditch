#ifndef CORE_MEMORY_H
#define CORE_MEMORY_H

#include <stddef.h>

#include "core/types.h"

#define MEMORY_ALIGNMENT 64

typedef struct MemoryArena
{
    const char *name;
    u8 *base;
    size_t capacity;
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

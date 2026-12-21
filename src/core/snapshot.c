// ============================================================================
// File:    src/core/snapshot.c
// Layer:   core
// Purpose: Implementation of the database snapshots declared in core/snapshot.h.
// ============================================================================

#include "core/snapshot.h"

#include <stdint.h>
#include <string.h>

// ----------------------------------------------------------------------------
// Function: snapshot_write_u64
// Purpose:  Writes a number of the snapshot's own.
// Params:   stream - stream to write to
//           value  - the number
// Returns:  true when it was written.
// Reads:    arguments only
// Writes:   stream
// ----------------------------------------------------------------------------
static int
snapshot_write_u64(SDL_IOStream *stream,
                   const u64 value)
{
    return SDL_WriteU64LE(stream, value);
}

// ----------------------------------------------------------------------------
// Function: snapshot_read_u64
// Purpose:  Reads a number of the snapshot's own.
// Params:   stream - stream to read from
//           value  - receives the number
// Returns:  true when it was read.
// Reads:    stream
// Writes:   value
// ----------------------------------------------------------------------------
static int
snapshot_read_u64(SDL_IOStream *stream,
                  u64 *value)
{
    Uint64 read = 0;
    const int is_read = SDL_ReadU64LE(stream, &read);

    *value = read;

    return is_read;
}

// ----------------------------------------------------------------------------
// Function: snapshot_count_repeats
// Purpose:  Counts how many bytes in a row, from one on, are the same as it.
// Params:   bytes - the bytes
//           at    - where the run starts
//           end   - where the bytes end
// Returns:  The length of the run, at least 1.
// Reads:    bytes
// Writes:   nothing
// ----------------------------------------------------------------------------
static size_t
snapshot_count_repeats(const u8 *bytes,
                       const size_t at,
                       const size_t end)
{
    size_t next = at + 1;

    while (next < end && bytes[next] == bytes[at])
    {
        ++next;
    }

    return next - at;
}

// ----------------------------------------------------------------------------
// Function: snapshot_write_arena
// Purpose:  Writes the used part of an arena as pairs of runs, until every used
//           byte is written: a count of one byte repeated, and the byte; then a
//           count of bytes written as they are, and those bytes. Repeats shorter
//           than SNAPSHOT_REPEAT_RUN_MIN go with the bytes around them.
// Params:   stream - stream to write to
//           arena  - the arena
// Returns:  true when it was all written.
// Reads:    arena
// Writes:   stream
// ----------------------------------------------------------------------------
static int
snapshot_write_arena(SDL_IOStream *stream,
                     const MemoryArena *arena)
{
    const u8 *bytes = arena->base;
    const size_t used = arena->used;
    size_t at = 0;

    while (at < used)
    {
        size_t repeat_count = snapshot_count_repeats(bytes, at, used);

        // A short repeat is not worth its count: it starts the literal run.
        if (repeat_count < SNAPSHOT_REPEAT_RUN_MIN)
        {
            repeat_count = 0;
        }

        const size_t literal_start = at + repeat_count;
        size_t literal_end = literal_start;

        // The literal run ends where a long enough repeat begins.
        while (literal_end < used)
        {
            const size_t run = snapshot_count_repeats(bytes, literal_end, used);

            if (run >= SNAPSHOT_REPEAT_RUN_MIN)
            {
                break;
            }

            literal_end += run;
        }

        if (
            !snapshot_write_u64(stream, (u64)repeat_count) ||
            !SDL_WriteU8(stream, repeat_count > 0 ? bytes[at] : 0) ||
            !snapshot_write_u64(stream, (u64)(literal_end - literal_start)) ||
            SDL_WriteIO(stream, bytes + literal_start, literal_end - literal_start) !=
                literal_end - literal_start
        )
        {
            return false;
        }

        at = literal_end;
    }

    return true;
}

// ----------------------------------------------------------------------------
// Function: snapshot_read_arena
// Purpose:  Reads the runs snapshot_write_arena wrote back into an arena.
// Params:   stream - stream to read from
//           arena  - the arena, laid out as the saved one was
// Returns:  true when every used byte was read.
// Reads:    stream
// Writes:   the arena's bytes
// ----------------------------------------------------------------------------
static int
snapshot_read_arena(SDL_IOStream *stream,
                    MemoryArena *arena)
{
    u8 *bytes = arena->base;
    const size_t used = arena->used;
    size_t at = 0;

    while (at < used)
    {
        u64 repeat_count = 0;
        u64 literal_count = 0;
        Uint8 repeated = 0;

        if (!snapshot_read_u64(stream, &repeat_count) || !SDL_ReadU8(stream, &repeated) ||
            !snapshot_read_u64(stream, &literal_count) ||
            repeat_count > used - at || literal_count > used - at - repeat_count)
        {
            return false;
        }

        memset(bytes + at, repeated, (size_t)repeat_count);
        at += (size_t)repeat_count;

        if (SDL_ReadIO(stream, bytes + at, (size_t)literal_count) != (size_t)literal_count)
        {
            return false;
        }

        at += (size_t)literal_count;
    }

    return true;
}

// Documented in src/core/snapshot.h.
int
snapshot_write(SDL_IOStream *stream,
               const void *database,
               const size_t size,
               const MemoryArena *arena)
{
    return snapshot_write_u64(stream, (u64)size) &&
        snapshot_write_u64(stream, (u64)(uintptr_t)arena->base) &&
        snapshot_write_u64(stream, (u64)arena->used) &&
        SDL_WriteIO(stream, database, size) == size &&
        snapshot_write_arena(stream, arena);
}

// Documented in src/core/snapshot.h.
int
snapshot_read(SDL_IOStream *stream,
              void *database,
              const size_t size,
              MemoryArena *arena)
{
    const MemoryArena kept = *arena;
    const uintptr_t fresh_base = (uintptr_t)arena->base;
    const uintptr_t fresh_end = fresh_base + arena->capacity;
    u64 saved_size = 0;
    u64 saved_base = 0;
    u64 saved_used = 0;
    u8 chunk[SNAPSHOT_CHUNK_BYTES];
    u8 *target = (u8 *)database;

    if (
        !snapshot_read_u64(stream, &saved_size) ||
        !snapshot_read_u64(stream, &saved_base) ||
        !snapshot_read_u64(stream, &saved_used) ||
        saved_size != (u64)size ||
        saved_used != (u64)arena->used
    )
    {
        return false;
    }

    for (size_t offset = 0; offset < size; offset += SNAPSHOT_CHUNK_BYTES)
    {
        const size_t length = (
            size - offset < SNAPSHOT_CHUNK_BYTES
                ? size - offset
                : SNAPSHOT_CHUNK_BYTES
        );

        if (SDL_ReadIO(stream, chunk, length) != length)
        {
            return false;
        }

        // Pointers lie on whole words of the struct, and the chunk starts on one.
        size_t at = 0;

        for (; at + sizeof(uintptr_t) <= length; at += sizeof(uintptr_t))
        {
            uintptr_t fresh;
            uintptr_t saved;

            memcpy(&fresh, target + offset + at, sizeof(fresh));
            memcpy(&saved, chunk + at, sizeof(saved));

            const int is_pointer = (
                fresh >= fresh_base &&
                fresh <= fresh_end &&
                saved >= (uintptr_t)saved_base &&
                fresh - fresh_base == saved - (uintptr_t)saved_base
            );

            if (!is_pointer)
            {
                memcpy(target + offset + at, &saved, sizeof(saved));
            }
        }

        memcpy(target + offset + at, chunk + at, length - at);
    }

    *arena = kept;

    return snapshot_read_arena(stream, arena);
}

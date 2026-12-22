#include "core/snapshot.h"

#include <stdint.h>
#include <string.h>

static int
snapshot_write_u64(SDL_IOStream *stream,
                   const u64 value)
{
    return SDL_WriteU64LE(stream, value);
}

static int
snapshot_read_u64(SDL_IOStream *stream,
                  u64 *value)
{
    Uint64 read = 0;
    const int is_read = SDL_ReadU64LE(stream, &read);

    *value = read;

    return is_read;
}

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

        if (repeat_count < SNAPSHOT_REPEAT_RUN_MIN)
        {
            repeat_count = 0;
        }

        const size_t literal_start = at + repeat_count;
        size_t literal_end = literal_start;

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

int
snapshot_write(SDL_IOStream *stream,
               const void *state,
               const size_t size,
               const MemoryArena *arena)
{
    return snapshot_write_u64(stream, (u64)size) &&
        snapshot_write_u64(stream, (u64)(uintptr_t)arena->base) &&
        snapshot_write_u64(stream, (u64)arena->used) &&
        SDL_WriteIO(stream, state, size) == size &&
        snapshot_write_arena(stream, arena);
}

int
snapshot_read(SDL_IOStream *stream,
              void *state,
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
    u8 *target = (u8 *)state;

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

#ifndef CORE_SNAPSHOT_H
#define CORE_SNAPSHOT_H

#include <stddef.h>

#include <SDL3/SDL_iostream.h>

#include "core/memory.h"
#include "core/types.h"

#define SNAPSHOT_REPEAT_RUN_MIN 32
#define SNAPSHOT_CHUNK_BYTES 4096

int snapshot_write(SDL_IOStream *stream,
                   const void *state,
                   size_t size,
                   const MemoryArena *arena);

int snapshot_read(SDL_IOStream *stream,
                  void *state,
                  size_t size,
                  MemoryArena *arena);

#endif

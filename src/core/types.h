#ifndef CORE_TYPES_H
#define CORE_TYPES_H

#include <stddef.h>

#include <SDL3/SDL_stdinc.h>

typedef Uint8 u8;
typedef Uint16 u16;
typedef Uint32 u32;
typedef Uint64 u64;

typedef Sint8 s8;
typedef Sint16 s16;
typedef Sint32 s32;
typedef Sint64 s64;

typedef float f32;
typedef double f64;

#define INDEX_NONE (-1)

#define ARRAY_COUNT(array) ((s32)(sizeof(array) / sizeof((array)[0])))

#endif

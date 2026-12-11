// ============================================================================
// File:    src/app/data/actor_reference.c
// Layer:   app
// Purpose: Nation names, actor textures and directions in NationTypeId order.
// ============================================================================

#include "app/data/actor_reference.h"

#include "app/data/direction.h"

const char *const NATION_TYPE_NAME[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) #name,
#include "nation_types.def"
#undef NATION
};

const char *const NATION_TEXTURE_NAME[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) #texture,
#include "nation_types.def"
#undef NATION
};

const char *const ACTOR_TEXTURE_NAME[ACTOR_LOOK_COUNT] =
{
#define NATION(id, name, texture, direction) #texture,
#include "nation_types.def"
#undef NATION
    "scavenger"
};

const u8 NATION_DIRECTION[NATION_TYPE_COUNT] =
{
#define NATION(id, name, texture, direction) (u8)DIRECTION_ ## direction,
#include "nation_types.def"
#undef NATION
};

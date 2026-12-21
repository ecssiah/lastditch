// ============================================================================
// File:    tools/asset_tool.c
// Layer:   tool
// Purpose: The asset generator, build/lastditch_assets: writes the generated
//          models, textures and voxel designs into the assets directory from the
//          tables of tools/asset_data.h. Every row of every table is one asset;
//          the generator knows none of them by name.
//
//          Usage: lastditch_assets <assets directory> [name ...]
//          With names, only the assets of those names are written: a model, an
//          actor body with its looks, a tile or a recolored texture. `make assets` writes them
//          all into assets/.
// ============================================================================

#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "asset_data.h"

// ----------------------------------------------------------------------------
// Function: asset_tool_is_asked_for
// Purpose:  Tests whether an asset is to be written: every one is when no names
//           are given.
// Params:   name       - name of the asset
//           name_count - number of names given
//           names      - the names given
// Returns:  true when it is to be written.
// Reads:    arguments only
// Writes:   nothing
// ----------------------------------------------------------------------------
static int
asset_tool_is_asked_for(const char *name,
                        const int name_count,
                        char **names)
{
    int is_asked_for = name_count == 0;

    for (int index = 0; index < name_count; ++index)
    {
        is_asked_for = is_asked_for || strcmp(names[index], name) == 0;
    }

    return is_asked_for;
}

// ----------------------------------------------------------------------------
// Function: main
// Purpose:  Writes every asset asked for, from every table in turn.
// Params:   argc - number of arguments
//           argv - the assets directory, then the names of the assets to write
// Returns:  EXIT_SUCCESS, or EXIT_FAILURE on a bad command line or a name that is
//           no asset; the tool stops on any other error.
// Reads:    BOX_MODEL_TABLE, ACTOR_BODY_TABLE, ACTOR_LOOK_TABLE, TILE_PATTERN_TABLE,
//           RECOLOR_TABLE
// Writes:   the assets directory
// ----------------------------------------------------------------------------
int
main(int argc,
     char **argv)
{
    if (argc < 2)
    {
        fprintf(stderr, "usage: %s <assets directory> [name ...]\n", argv[0]);

        return EXIT_FAILURE;
    }

    const char *asset_directory = argv[1];
    const int name_count = argc - 2;
    char **names = argv + 2;
    int written_count = 0;

    for (s32 row = 0; row < BOX_MODEL_COUNT; ++row)
    {
        if (asset_tool_is_asked_for(BOX_MODEL_TABLE[row].name, name_count, names))
        {
            box_model_generate(&BOX_MODEL_TABLE[row], asset_directory);
            ++written_count;
        }
    }

    // The bodies come before the recolored textures, some of which are made from
    // their looks.
    for (s32 row = 0; row < ACTOR_BODY_TABLE_COUNT; ++row)
    {
        if (asset_tool_is_asked_for(ACTOR_BODY_TABLE[row].name, name_count, names))
        {
            actor_model_generate(
                &ACTOR_BODY_TABLE[row],
                ACTOR_LOOK_TABLE,
                ACTOR_LOOK_TABLE_COUNT,
                asset_directory
            );
            ++written_count;
        }
    }

    for (s32 row = 0; row < TILE_PATTERN_COUNT; ++row)
    {
        if (asset_tool_is_asked_for(TILE_PATTERN_TABLE[row].name, name_count, names))
        {
            tile_pattern_generate(&TILE_PATTERN_TABLE[row], asset_directory);
            ++written_count;
        }
    }

    for (s32 row = 0; row < RECOLOR_COUNT; ++row)
    {
        if (asset_tool_is_asked_for(RECOLOR_TABLE[row].name, name_count, names))
        {
            recolor_generate(&RECOLOR_TABLE[row], asset_directory);
            ++written_count;
        }
    }

    if (name_count > 0 && written_count < name_count)
    {
        fprintf(
            stderr,
            "lastditch_assets: %d of the names given are no asset\n",
            name_count - written_count
        );

        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

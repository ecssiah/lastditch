#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "asset_data.h"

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

    for (s32 i = 0; i < BOX_MODEL_COUNT; ++i)
    {
        if (asset_tool_is_asked_for(BOX_MODEL_RECORD[i].name, name_count, names))
        {
            box_model_generate(&BOX_MODEL_RECORD[i], asset_directory);
            ++written_count;
        }
    }

    for (s32 i = 0; i < ACTOR_BODY_RECORD_COUNT; ++i)
    {
        if (asset_tool_is_asked_for(ACTOR_BODY_RECORD[i].name, name_count, names))
        {
            actor_model_generate(
                &ACTOR_BODY_RECORD[i],
                ACTOR_LOOK_RECORD,
                ACTOR_LOOK_RECORD_COUNT,
                asset_directory
            );
            ++written_count;
        }
    }

    for (s32 i = 0; i < TILE_PATTERN_COUNT; ++i)
    {
        if (asset_tool_is_asked_for(TILE_PATTERN_RECORD[i].name, name_count, names))
        {
            tile_pattern_generate(&TILE_PATTERN_RECORD[i], asset_directory);
            ++written_count;
        }
    }

    for (s32 i = 0; i < RECOLOR_COUNT; ++i)
    {
        if (asset_tool_is_asked_for(RECOLOR_RECORD[i].name, name_count, names))
        {
            recolor_generate(&RECOLOR_RECORD[i], asset_directory);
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

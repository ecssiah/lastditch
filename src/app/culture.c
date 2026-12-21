// ============================================================================
// File:    src/app/culture.c
// Layer:   app
// Purpose: Implementation of the tribes' cultures declared in app/culture.h.
// ============================================================================

#include "app/culture.h"

#include <string.h>

#include <SDL3/SDL.h>

#include "core/log.h"

// ----------------------------------------------------------------------------
// Function: culture_get_template_path
// Purpose:  Builds the path of the template of a nation's design for a target.
// Params:   target          - what the design is for
//           nation_type     - nation whose template it is
//           asset_directory - the assets directory, ending with a separator
//           path            - receives the path
//           path_capacity   - size of the path buffer in bytes
// Returns:  nothing
// Reads:    DESIGN_TARGET_TABLE, NATION_TYPE_NAME
// Writes:   path
// ----------------------------------------------------------------------------
static void
culture_get_template_path(const DesignTarget target,
                          const NationType nation_type,
                          const char *asset_directory,
                          char *path,
                          const size_t path_capacity)
{
    const DesignTargetRecord *record = &DESIGN_TARGET_TABLE[target];

    SDL_snprintf(
        path, path_capacity,
        record->kind == DESIGN_KIND_VOXEL ? "%sdesigns/%s_%s.ldv" : "%stextures/block/%s_%s.png",
        asset_directory, record->template_name, NATION_TYPE_NAME[nation_type]
    );
}

// Documented in src/app/culture.h.
VoxelDesign *
culture_get_voxel_design(Culture *culture,
                         const DesignTarget target,
                         const NationType nation_type)
{
    const DesignTargetRecord *record = &DESIGN_TARGET_TABLE[target];

    return record->kind == DESIGN_KIND_VOXEL ? &culture->voxel[record->slot][nation_type] : NULL;
}

// Documented in src/app/culture.h.
PatternDesign *
culture_get_pattern_design(Culture *culture,
                           const DesignTarget target,
                           const NationType nation_type)
{
    const DesignTargetRecord *record = &DESIGN_TARGET_TABLE[target];

    return (
        record->kind == DESIGN_KIND_PATTERN
            ? &culture->pattern[record->slot][nation_type]
            : NULL
    );
}

// Documented in src/app/culture.h.
int
culture_load_template(const DesignTarget target,
                      const NationType nation_type,
                      const char *asset_directory,
                      VoxelDesign *voxel,
                      PatternDesign *pattern)
{
    char path[CULTURE_PATH_CAPACITY];

    culture_get_template_path(target, nation_type, asset_directory, path, sizeof(path));

    const int is_loaded = DESIGN_TARGET_TABLE[target].kind == DESIGN_KIND_VOXEL
        ? voxel != NULL && voxel_design_load(voxel, path)
        : pattern != NULL && pattern_design_load(pattern, path);

    if (!is_loaded)
    {
        LOG_ERROR("Failed to load design template %s: %s", path, SDL_GetError());
    }

    return is_loaded;
}

// Documented in src/app/culture.h.
int
culture_init(Culture *culture,
             const char *asset_directory)
{
    int is_complete = true;

    memset(culture, 0, sizeof(*culture));

    for (s32 target = 0; target < DESIGN_TARGET_COUNT; ++target)
    {
        for (s32 nation = 0; nation < NATION_TYPE_COUNT; ++nation)
        {
            is_complete = culture_load_template(
                (DesignTarget)target, (NationType)nation, asset_directory,
                culture_get_voxel_design(culture, (DesignTarget)target, (NationType)nation),
                culture_get_pattern_design(culture, (DesignTarget)target, (NationType)nation)
            ) && is_complete;

            const PatternDesign *pattern = culture_get_pattern_design(
                culture,
                (DesignTarget)target,
                (NationType)nation
            );

            if (pattern != NULL)
            {
                memcpy(
                    &culture->pattern_generation[DESIGN_TARGET_TABLE[target].slot][nation][0],
                    pattern,
                    sizeof(*pattern)
                );
            }

            culture->revision[target][nation] = 1;
        }
    }

    LOG_INFO("CULTURE INIT");

    return is_complete;
}

// Documented in src/app/culture.h.
void
culture_adopt(Culture *culture,
              const DesignTarget target,
              const NationType nation_type,
              const VoxelDesign *voxel,
              const PatternDesign *pattern)
{
    VoxelDesign *own_voxel = culture_get_voxel_design(culture, target, nation_type);
    PatternDesign *own_pattern = culture_get_pattern_design(culture, target, nation_type);

    if (own_voxel != NULL && voxel != NULL)
    {
        memcpy(own_voxel, voxel, sizeof(*own_voxel));
        voxel_design_compact(own_voxel);
    }

    if (own_pattern != NULL && pattern != NULL)
    {
        memcpy(own_pattern, pattern, sizeof(*own_pattern));
        memcpy(
            &culture->pattern_generation[DESIGN_TARGET_TABLE[target].slot][nation_type][
                culture->generation[target][nation_type]
            ],
            pattern,
            sizeof(*own_pattern)
        );
    }

    culture->revision[target][nation_type] += 1;
}

// Documented in src/app/culture.h.
int
culture_save(Culture *culture,
             const DesignTarget target,
             const NationType nation_type,
             const char *save_directory)
{
    char path[CULTURE_PATH_CAPACITY];

    SDL_snprintf(path, sizeof(path), "%s%s", save_directory, DESIGN_TARGET_TABLE[target].save_name);

    const VoxelDesign *voxel = culture_get_voxel_design(culture, target, nation_type);
    const PatternDesign *pattern = culture_get_pattern_design(culture, target, nation_type);
    const int is_saved = (
        voxel != NULL
            ? voxel_design_save(voxel, path)
            : (pattern != NULL && pattern_design_save(pattern, path))
    );

    if (is_saved)
    {
        LOG_INFO("Saved design: %s", path);
    }
    else
    {
        LOG_ERROR("Failed to save design %s: %s", path, SDL_GetError());
    }

    return is_saved;
}

// Documented in src/app/culture.h.
int
culture_load_saved(Culture *culture,
                   const DesignTarget target,
                   const NationType nation_type,
                   const char *save_directory)
{
    // Both kinds of design are too big for the stack; one of them is read at a time.
    static VoxelDesign voxel;
    static PatternDesign pattern;
    char path[CULTURE_PATH_CAPACITY];

    SDL_snprintf(path, sizeof(path), "%s%s", save_directory, DESIGN_TARGET_TABLE[target].save_name);

    if (SDL_GetPathInfo(path, NULL) == false)
    {
        return false;
    }

    const int is_loaded = DESIGN_TARGET_TABLE[target].kind == DESIGN_KIND_VOXEL
        ? voxel_design_load(&voxel, path)
        : pattern_design_load(&pattern, path);

    if (!is_loaded)
    {
        LOG_ERROR("Failed to load saved design %s: %s", path, SDL_GetError());

        return false;
    }

    culture_adopt(culture, target, nation_type, &voxel, &pattern);

    LOG_INFO("Loaded saved design: %s", path);

    return true;
}

// Documented in src/app/culture.h.
int
culture_begin_generation(Culture *culture,
                         const DesignTarget target,
                         const NationType nation_type)
{
    if (
        DESIGN_TARGET_TABLE[target].kind != DESIGN_KIND_PATTERN ||
        culture->generation[target][nation_type] >= DESIGN_GENERATION_CAPACITY - 1
    )
    {
        return false;
    }

    culture->generation[target][nation_type] += 1;

    return true;
}

// Documented in src/app/culture.h.
BlockType
culture_get_pattern_block(const Culture *culture,
                          const DesignTarget target,
                          const NationType nation_type)
{
    return design_get_generation_block(
        target,
        nation_type,
        culture->generation[target][nation_type]
    );
}

// Documented in src/app/culture.h.
BlockType
culture_get_insignia_block_type(const NationType nation_type)
{
    return (BlockType)(BLOCK_TYPE_INSIGNIA_BEAR + nation_type);
}
